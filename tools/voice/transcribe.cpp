#include "speech.h"
#include <transcribe.h>
#include <transcribe/vad.h>
#include <algorithm>
#include <cmath>
#include <thread>

namespace speech {
namespace {
struct Decision {
    std::string best,alternative;
    float score;
};
thread_local std::vector<Decision>* current=nullptr;
extern "C" bool shiftlessCollectScores() {return current!=nullptr;}
extern "C" void shiftlessScore(const char* word,const char* alt,float margin) {
    // Relative support among the two best tokens, not calibrated accuracy.
    if (current && current->size()<wire::maxUnits)
        current->push_back({word,alt,1.f/(1.f+std::exp(-margin))});
}
std::wstring fromUtf8(const char* s) {
    if (!s || !*s) return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,-1,nullptr,0);
    if (n<=1 || size_t(n-1)>wire::maxUnits) return {};
    std::wstring result(n,0);
    if (!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,-1,result.data(),n)) return {};
    result.pop_back();
    for (auto& c:result) if (c==L'\t' || c==L'\n' || c==L'\r') c=L' ';
    return result;
}

bool latin(wchar_t c) {
    return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z') || c==L'\'';
}
bool lexical(wchar_t c) {
    return latin(c) || (c>=0x3040 && c<=0x30ff) || (c>=0x3400 && c<=0x9fff);
}
// Align decoder pieces in order. Skip punctuation and reject any uncertain
// alignment, including byte fragments and a tokenizer rewriting whitespace.
void mark(Hypothesis& out,const std::vector<Decision>& steps) {
    size_t pos=0;
    for (const auto& d:steps) {
        if (d.best.empty()) continue;
        auto word=fromUtf8(d.best.c_str());
        if (word.empty()) break;
        while (!word.empty() && word.front()==L' ') word.erase(0,1);
        if (word.empty()) continue;
        while (pos<out.text.size() && out.text[pos]==L' ') ++pos;
        const auto first=pos;
        if (out.text.compare(first,word.size(),word)!=0) break;
        pos+=word.size();
        if (!(d.score>=0 && d.score<0.85f) || !std::all_of(word.begin(),word.end(),lexical)) continue;
        auto begin=first,end=pos;
        if (latin(word.front())) while (begin && latin(out.text[begin-1])) --begin;
        if (latin(word.back())) while (end<out.text.size() && latin(out.text[end])) ++end;
        if (end-begin>wire::maxAlternative) continue;
        auto alt=fromUtf8(d.alternative.c_str());
        if (!alt.empty() && std::all_of(alt.begin(),alt.end(),lexical)) {
            alt=out.text.substr(begin,first-begin)+alt+out.text.substr(pos,end-pos);
            if (alt.size()>wire::maxAlternative || alt==out.text.substr(begin,end-begin)) alt.clear();
        } else alt.clear();
        if (!out.hints.empty() && out.hints.back().start+out.hints.back().length>begin) {
            if (out.hints.back().start!=begin || out.hints.back().score<=d.score) continue;
            out.hints.pop_back();
        }
        wire::Candidate c{DWORD(begin),DWORD(end-begin),DWORD(alt.size()),d.score,{}};
        alt.copy(c.alternative,wire::maxAlternative);
        out.hints.push_back(c);
        if (out.hints.size()==wire::maxHints) break;
    }
}

class Transcribe final : public Recognizer {
    transcribe_session* session{};
    transcribe_model* detector{};
    transcribe_vad_session* vad{};
    bool gpu{};
    bool open(transcribe_backend_request device) {
        transcribe_session_free(session);
        session=nullptr;
        transcribe_model_load_params model;
        transcribe_model_load_params_init(&model);
        model.backend=device;
        transcribe_session_params params;
        transcribe_session_params_init(&params);
        params.n_threads=int(std::clamp(std::thread::hardware_concurrency()/2,1u,8u));
        params.n_ctx=2048;
        gpu=device==TRANSCRIBE_BACKEND_VULKAN;
        return transcribe_open("model.gguf",&model,&params,&session)==TRANSCRIBE_OK;
    }
public:
    const char* backend() const override {
        return transcribe_model_backend(transcribe_get_model(session));
    }
    ~Transcribe() override {
        transcribe_vad_session_free(vad);
        transcribe_model_free(detector);
        transcribe_session_free(session);
    }
    bool initialize() {
        transcribe_log_set([](transcribe_log_level,const char*,void*){},nullptr);
        if (transcribe_model_load_file("vad.gguf",nullptr,&detector)!=TRANSCRIBE_OK ||
            transcribe_vad_session_init(detector,nullptr,&vad)!=TRANSCRIBE_OK) return false;
        if (transcribe_backend_available(TRANSCRIBE_BACKEND_VULKAN) && open(TRANSCRIBE_BACKEND_VULKAN)) return true;
        return open(TRANSCRIBE_BACKEND_CPU);
    }
    Hypothesis decode(std::span<const float> audio,std::atomic_bool* abort) override {
        // A quiet recording can still carry clear speech. Bound the gain,
        // then gate on speech probability instead of raw amplitude alone.
        std::vector<float> normalized(audio.begin(),audio.end());
        struct Erase {
            std::vector<float>& samples;
            ~Erase() {SecureZeroMemory(samples.data(),samples.size()*sizeof(float));}
        } erase{normalized};
        float peak=0;
        for (float x:audio) peak=std::max(peak,std::abs(x));
        if (peak<0.25f) {
            const float gain=0.25f/std::max(peak,0.0078125f);
            for (auto& x:normalized) x*=gain;
        }
        transcribe_vad_params params;
        transcribe_vad_params_init(&params);
        params.min_speech_ms=80;
        params.min_silence_ms=1100;
        params.speech_pad_ms=240;
        transcribe_vad_result result;
        transcribe_vad_result_init(&result);
        if (transcribe_vad_run(vad,normalized.data(),int(audio.size()),&params)!=TRANSCRIBE_OK ||
            transcribe_vad_get_result(vad,&result)!=TRANSCRIBE_OK) return {{},{},Error::inference};
        if (!result.n_segments) return {{},{},Error::silence};

        // Long pauses give the decoder a fresh language decision. Keep
        // shorter pauses inside a single multilingual request.
        Hypothesis out;
        for (int i=0;i<result.n_segments;++i) {
            transcribe_vad_segment span;
            transcribe_vad_segment_init(&span);
            if ((abort && abort->load()) || transcribe_vad_get_segment(vad,i,&span)!=TRANSCRIBE_OK ||
                span.start_sample<0 || span.end_sample<=span.start_sample || size_t(span.end_sample)>audio.size())
                return {{},{},Error::inference};
            auto part=phrase(std::span(normalized).subspan(size_t(span.start_sample),
                             size_t(span.end_sample-span.start_sample)),abort);
            if (part.error!=Error::none) return part;
            if (!i) out.language=part.language;
            else if (out.language!=part.language) out.language.clear();
            if (!out.text.empty() && out.text.back()!=L' ' && part.text.front()!=L' ' &&
                (part.text.front()<128 || out.text.back()<128)) out.text+=L' ';
            for (auto h:part.hints) {
                if (out.hints.size()==wire::maxHints) break;
                h.start+=DWORD(out.text.size());
                out.hints.push_back(h);
            }
            out.text+=part.text;
            if (out.text.size()>wire::maxUnits) return {{},{},Error::inference};
        }
        return out;
    }
private:
    Hypothesis phrase(std::span<const float> audio,std::atomic_bool* abort) {
        transcribe_run_params params;
        transcribe_run_params_init(&params);
        params.task=TRANSCRIBE_TASK_TRANSCRIBE;
        params.timestamps=TRANSCRIBE_TIMESTAMPS_NONE;
        params.language=nullptr;
        for (;;) {
            if (!session) return {{},{},Error::pack};
            transcribe_set_abort_callback(session,[](void* p){
                return p && static_cast<std::atomic_bool*>(p)->load();
            },abort);
            std::vector<Decision> steps;
            current=abort || gpu ? nullptr : &steps;
            auto status=transcribe_run(session,audio.data(),int(audio.size()),&params);
            current=nullptr;
            if (status==TRANSCRIBE_OK) {
                auto text=fromUtf8(transcribe_full_text(session));
                if (text.find_first_not_of(L" 　")==std::wstring::npos) return {{},{},Error::silence};
                Hypothesis out{std::move(text),fromUtf8(transcribe_detected_language(session))};
                if (!abort && steps.empty()) {
                    const int n=std::min(transcribe_n_tokens(session),int(wire::maxUnits));
                    for (int i=0;i<n;++i) {
                        transcribe_token token;
                        transcribe_token_init(&token);
                        if (transcribe_get_token(session,i,&token)!=TRANSCRIBE_OK || !token.text) break;
                        steps.push_back({token.text,{},token.p});
                    }
                }
                mark(out,steps);
                return out;
            }
            if ((abort && abort->load()) || !gpu || !open(TRANSCRIBE_BACKEND_CPU))
                return {{},{},Error::inference};
        }
    }
};
} // namespace

std::unique_ptr<Recognizer> load() {
    auto decoder=std::make_unique<Transcribe>();
    if (!decoder->initialize()) return {};
    return decoder;
}
} // namespace speech
