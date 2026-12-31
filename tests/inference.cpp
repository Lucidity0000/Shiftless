#include "assist.h"
#include "ranker.h"
#include "../tools/buffer.h"
#include "resource.h"
#include <psapi.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>

using namespace mori;
using namespace mori::assist;
using namespace std::chrono_literals;
using Clock=std::chrono::steady_clock;
namespace {
size_t memory() {
    PROCESS_MEMORY_COUNTERS_EX m{};
    return GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof(m)) ?
        m.PrivateUsage/1024 : 0;
}
template<class T> auto receive(T& worker) {
    auto end=Clock::now()+50s;
    do {
        if (auto result=worker.poll()) return result;
        std::this_thread::sleep_for(1ms);
    } while (Clock::now()<end);
    return decltype(worker.poll()){};
}
}
#define CHECK(expr) do {if (!(expr)) {std::printf("FAIL line %d: %s\n",__LINE__,#expr);return 1;}} while (false)
int wmain() {
    if (!available()) {std::puts("Optional offline model absent");return 77;}
    const auto lex=embedded();
    Buffer buf(lex);
    Options o;
    o.assist.enabled=true;
    buf.session.configure(o);
    Request r;
    r.action=Action::translate;
    r.target=Language::japanese;
    r.scope=Scope::selection;
    const auto translation=prepare(buf.session,{L"ignored before",L"Please close the door.",L"ignored after"},r);
    CHECK(translation && translation.left.empty() && translation.right.empty());
    auto compactOnly=translation;
    compactOnly.options.models={Backend::compact,25,128};
    const auto offline=suggest(compactOnly);
    CHECK(!offline.generated && !offline.workerKiB && !offline.workingSetKiB);
    std::vector<double> samples;
    samples.reserve(200000);
    constexpr View phrase=L"Hello konnichiwa,nihao!";
    for (int i=0;i<10;++i) {buf.before.clear();buf.type(phrase);}
    const auto before=memory();
    {
        Engine engine;
        for (int pass=0;pass<2;++pass) {
            auto start=Clock::now();
            auto request=translation;
            if (pass) request.options.models={Backend::qwen,50,128};
            engine.submit(request);
            std::optional<Result> result;
            if (!pass) {
                // Include cold startup, prefill and generation. Bound the
                // measurement array independently of CPU and model speed.
                for (int round=0;round<8000 && !(result=engine.poll());++round) {
                    buf.before.clear();
                    buf.session.blur();
                    for (auto c:phrase) {
                        auto t=Clock::now();
                        buf.press({Key::character,c});buf.panel();
                        samples.push_back(std::chrono::duration<double,std::micro>(Clock::now()-t).count());
                    }
                    CHECK(buf.before==L"Hello こんにちは、你好！");
                }
            }
            if (!result) result=receive(engine);
            double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            CHECK(result && result->generated && !result->alternatives.empty());
            CHECK(script(result->alternatives.front().text)==Language::japanese);
            std::printf("Local translation %d: %.2f ms, helper peak private %llu KiB, peak working set %llu KiB, host %zu KiB\n",
                pass+1,ms,(unsigned long long)result->workerKiB,(unsigned long long)result->workingSetKiB,memory());
        }
        CHECK(!samples.empty());
        std::sort(samples.begin(),samples.end());
        std::printf("Warmed typing with model pending: %zu keys, p50 %.2f p95 %.2f p99 %.2f max %.2f us/key\n",
            samples.size(),samples[samples.size()/2],samples[samples.size()*95/100],samples[samples.size()*99/100],samples.back());
        Request request;
        auto shortReview=prepare(buf.session,{{},L"一张书",{}},request);
        auto start=Clock::now();
        engine.submit(shortReview,0,true);
        auto early=receive(engine);
        auto earlyUs=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        CHECK(early && early->interim && !early->alternatives.empty() && early->alternatives.front().text==L"一本书");
        auto final=receive(engine);
        CHECK(final && !final->interim && final->generated && !final->alternatives.empty() &&
            final->alternatives.front().text==early->alternatives.front().text);
        std::printf("Built-in review preview ready in %.2f ms, final result in %.2f ms\n",
            earlyUs/1000,std::chrono::duration<double,std::milli>(Clock::now()-start).count());
        double worst=0;
        for (int i=0;i<12;++i) {
            engine.submit(translation);
            std::this_thread::sleep_for(35ms);
            auto t=Clock::now();
            engine.cancel();
            worst=std::max(worst,std::chrono::duration<double,std::micro>(Clock::now()-t).count());
            buf.session.blur();
            CHECK(!engine.poll());
        }
        auto fast=translation;
        fast.original=L"一张书";fast.request.action=Action::review;fast.request.useModel=false;
        engine.submit(fast);
        auto current=receive(engine);
        CHECK(current && !current->generated && !current->alternatives.empty() && current->alternatives.front().text==L"一本书");
        std::printf("After 12 cancels and document switches: %zu KiB, longest cancel call %.2f us\n",memory(),worst);
    }
    {
        // Real idle suggestion. The document remains untouched until Tab.
        o.assist.manual=false;
        buf.session.configure(o);
        buf.before=L"After the rain, the sky ";
        auto source=buf.before;
        auto generation=buf.panel().generation;
        auto job=buf.session.request(buf.context());
        CHECK(job && job->allowContinuation);
        Ranker ranker;
        const auto start=Clock::now();
        ranker.submit(*job);
        auto late=receive(ranker);
        if (!late || !late->assisted || late->ghost.empty())
            std::printf("Automatic completion: response=%d, assisted=%d, units=%zu, prefix=%zu, raw=%zu, choices=%zu\n",
                        bool(late),late && late->assisted,late ? late->ghost.size() : 0,job->left.size(),job->raw.size(),job->choices.size());
        CHECK(late && late->generation==generation && late->assisted && !late->ghost.empty());
        std::printf("Automatic completion in %.2f ms, helper peak private %llu KiB, peak working set %llu KiB\n",
            std::chrono::duration<double,std::milli>(Clock::now()-start).count(),
            (unsigned long long)late->workerKiB,(unsigned long long)late->workingSetKiB);
        CHECK(buf.session.rerank(*late) && source==buf.before);
        auto ghost=buf.panel().ghost;
        if (!typingAvailable()) {
            CHECK(buf.press(Key::tab) && buf.before==source+ghost && !buf.session.rerank(*late));
        } else {
            // An old or accidentally selected Qwen helper must not silently
            // pass the compact-model test. Keep timing out of pass/fail.
            CHECK(late->workingSetKiB && late->workingSetKiB<200*1024);
            Request manual;
            manual.action=Action::complete;
            auto fast=suggest(prepare(buf.session,{source,{},{}},manual));
            CHECK(fast.generated && fast.workingSetKiB<200*1024 && !fast.alternatives.empty());
            CHECK(fast.alternatives.front().text==ghost && !ghost.starts_with(L' '));
            // Follow an actual model preview through a typed character,
            // Right and Tab without another helper request.
            CHECK(ghost.size()>2);
            buf.press({Key::character,ghost.front()});
            CHECK(buf.panel().ghost==ghost.substr(1) && !buf.session.request(buf.context()));
            CHECK(buf.press(Key::word) && buf.before.starts_with(source));
            CHECK(!buf.panel().ghost.empty() && buf.press(Key::tab) && buf.before==source+ghost);
            CHECK(!buf.session.rerank(*late));
            buf.session.blur();
            Session explicitOnly(lex);
            auto settings=o;
            settings.assist.manual=true;
            explicitOnly.configure(settings);
            // A strong four-letter cue resolves without launching a helper.
            // The shorter, more ambiguous prefix still exercises ShiftlessTyping.
            buf.before=L"If you have any ques";
            buf.panel();
            auto contextual=buf.session.request(buf.context());
            CHECK(contextual && contextual->finishWord);
            ranker.submit(*contextual);
            auto local=receive(ranker);
            CHECK(local && !local->workerKiB && local->finishWord && local->ghost==L"tions");
            auto direct=suggest(prepare(explicitOnly,buf.context(),manual));
            CHECK(!direct.workerKiB && !direct.generated && !direct.alternatives.empty() &&
                  direct.alternatives.front().text==L"tions");
            buf.session.blur();
            constexpr struct {View prefix,ending;} words[]={
                {L"If you have any que",L"stions"},{L"I have a meeti",L"ng"},
                {L"Thank you for your assis",L"tance"},{L"Please do not hesi",L"tate"},
                {L"Could we resche",L"dule"}
            };
            for (auto [prefix,ending]:words) {
                buf.before=prefix;
                buf.panel();
                auto word=buf.session.request(buf.context());
                CHECK(word && word->finishWord && word->allowContinuation);
                ranker.submit(*word);
                auto suffix=receive(ranker);
                CHECK(suffix && suffix->finishWord && suffix->assisted && suffix->workerKiB &&
                      suffix->ghost==ending);
                auto asked=suggest(prepare(explicitOnly,{prefix,{},{}},manual));
                CHECK(asked.generated && asked.workerKiB && asked.workingSetKiB<200*1024 &&
                      !asked.alternatives.empty() && asked.alternatives.front().text==ending);
                CHECK(buf.session.rerank(*suffix) && buf.before==prefix);
                CHECK(buf.press(Key::tab) && buf.before==Text(prefix)+suffix->ghost);
                CHECK(lex.english(word->raw+suffix->ghost));
                CHECK(!buf.session.rerank(*suffix));
                buf.session.blur();
            }
            CHECK(buf.session.setStyle({StyleKind::avoid,L"questions",{},{}}));
            buf.before=words[0].prefix;buf.panel();
            auto word=buf.session.request(buf.context());
            CHECK(word && word->finishWord);
            ranker.submit(*word);
            auto muted=receive(ranker);
            CHECK(muted && muted->workerKiB && muted->ghost.empty() && !muted->finishWord);
            CHECK(buf.session.removeStyle(0));
            // The compact helper sees the prefix. The client reconciles
            // each suffix with the actual draft and still owns the edit.
            for (auto [left,right,expected]:std::initializer_list<std::array<View,3>>{
                {L"If you have any que",L", please ask.",L"stions"},
                {L"If you have any que",L" questions.",L""},
                {L"After the rain, the sky ",L"clear.",L"was "},
                {L"After the rain, the sky ",L". More text.",L"was clear"},
                {L"After the rain, the sky ",L"was clear.",L""},
                {L"After the rain, the sky ",L"clearly visible.",L""}}) {
                buf.session.blur();
                buf.before=left;buf.after=right;buf.panel();
                auto gap=buf.session.request(buf.context());
                CHECK(gap && gap->allowContinuation && gap->right==right);
                ranker.submit(*gap);
                auto answer=receive(ranker);
                CHECK(answer && answer->workerKiB && answer->workingSetKiB<200*1024);
                CHECK(answer->ghost==expected);
                buf.session.rerank(*answer);
                CHECK(buf.before==left && buf.after==right && !buf.press(Key::word));
                CHECK(buf.press(Key::tab)==!expected.empty());
                CHECK(buf.before==Text(left)+Text(expected) && buf.after==right);
                auto asked=suggest(prepare(explicitOnly,{left,{},right},manual));
                CHECK(asked.workerKiB && asked.workingSetKiB<200*1024);
                CHECK(expected.empty() ? asked.alternatives.empty() :
                    asked.generated && !asked.alternatives.empty() && asked.alternatives.front().text==expected);
            }
            buf.after.clear();
            // Automatic literal slots should not even start a helper.
            for (View text:{L"My phone number is ",L"My PASSWORD IS ",L"Their address is ",
                           L"我的電話號碼是",L"私の電話番号は"}) {
                buf.before=text;buf.panel();
                if (auto request=buf.session.request(buf.context())) {
                    ranker.submit(*request);
                    auto answer=receive(ranker);
                    CHECK(answer && !answer->workerKiB && answer->ghost.empty());
                }
                CHECK(!buf.press(Key::tab) && buf.before==text);
                buf.session.blur();
            }
            for (int i=0;i<6;++i) {
                ranker.submit(*job);
                std::this_thread::sleep_for(i%2 ? 55ms : 1ms);
                ranker.clear();
                buf.session.blur();
                CHECK(!ranker.pending() && !ranker.poll());
            }
            // Exercise both tokenizers and verify switching documents cannot
            // transfer an earlier English completion to the new context.
            for (View text:{L"今日は朝からずっと雨が降って",L"如果明天天气好的话我们就"}) {
                buf.before=text;
                const auto current=buf.panel().generation;
                auto request=buf.session.request(buf.context());
                CHECK(request && request->allowContinuation);
                ranker.submit(*request);
                auto next=receive(ranker);
                CHECK(next && next->generation==current && next->assisted && !next->ghost.empty() &&
                      next->ghost!=ghost && next->workingSetKiB && next->workingSetKiB<200*1024);
                CHECK(!buf.session.rerank(*late) && buf.session.rerank(*next) && buf.before==text);
                CHECK(buf.press(Key::cancel) && !buf.press(Key::tab) && buf.before==text);
                buf.session.blur();
            }
            // Unlike the translation benchmark above, each keystroke here
            // also runs the editor's submit / supersede / poll path. Leave
            // no pause between keys and let only the final request finish.
            samples.clear();
            size_t submitted=0;
            constexpr struct {View text,right,expected;} bursts[]={
                {L"If you have any ques",L", please ask.",L"If you have any ques"},
                {L"After the rain, the sky ",L"clear.",L"After the rain, the sky "},
                {L"Hello konnichiwa,nihao!",{},L"Hello こんにちは、你好！"},
                {L"Thank you for your assis",L".",L"Thank you for your assis"}
            };
            for (int round=0;round<400;++round) for (auto& draft:bursts) {
                ranker.clear();buf.session.blur();
                buf.before.clear();buf.after=draft.right;
                for (auto c:draft.text) {
                    auto t=Clock::now();
                    if (auto result=ranker.poll()) {
                        CHECK(result->generation==buf.session.panel().generation);
                        buf.session.rerank(*result);
                    }
                    buf.press({Key::character,c});
                    buf.panel();
                    if (auto request=buf.session.request(buf.context())) {
                        ranker.submit(std::move(*request));
                        ++submitted;
                    } else ranker.clear();
                    samples.push_back(std::chrono::duration<double,std::micro>(Clock::now()-t).count());
                }
                CHECK(buf.before==draft.expected && buf.after==draft.right);
            }
            CHECK(submitted>400);
            // An unusually long scheduling pause can allow a previous,
            // matching preview to survive the last typed letter.
            if (buf.panel().ghost.empty()) {
                auto final=receive(ranker);
                CHECK(final && final->workerKiB && final->finishWord && buf.session.rerank(*final));
            }
            CHECK(buf.panel().ghost==L"tance" && buf.press(Key::tab));
            CHECK(buf.before==L"Thank you for your assistance" && buf.after==L"." && !buf.press(Key::tab));
            CHECK(!ranker.pending() && !ranker.poll());
            std::sort(samples.begin(),samples.end());
            std::printf("Automatic queue under typing: %zu keys, %zu submissions, p50 %.2f p95 %.2f p99 %.2f max %.2f us/key\n",
                samples.size(),submitted,samples[samples.size()/2],samples[samples.size()*95/100],
                samples[samples.size()*99/100],samples.back());
            std::printf("After compact requests, cancellations and switches: %zu KiB private\n",memory());
        }
    }
    std::printf("Private commit before requests %zu KiB, after teardown %zu KiB (includes timing array)\n",before,memory());
    return 0;
}
