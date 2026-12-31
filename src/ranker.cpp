#include "ranker.h"
#include "model.h"
#if MORI_WITH_LLM
#include "assist_internal.h"
#include "writing.h"
#endif
#include <algorithm>
#include <utility>

namespace mori {
bool credentialContext(View text) {
    // A credential may itself consist of several dictionary words. Do
    // not learn later words from the same clause as a credential label.
    const auto folded=lower(text);
    for (View cue:{L"password",L"passphrase",L"passcode",L"secret",L"token",L"private key",
                   L"api key",L"recovery code",L"pin ",L"pin:",L"密碼",L"密码",L"口令",L"金鑰",L"密钥",
                   L"パスワード",L"暗証番号",L"認証コード",L"驗證碼",L"验证码"})
        if (folded.find(cue)!=Text::npos) return true;
    return false;
}
bool factualSlot(View left) {
    // Do not autocomplete a value that only the writer can supply.
    left=left.substr(left.find_last_of(L"\r\n")+1);
    if (credentialContext(left)) return true;
    while (left.ends_with(L' ') || left.ends_with(L'\t')) left.remove_suffix(1);
    if (!left.empty() && View(L",;:.!?，、；：。！？").find(left.back())!=View::npos) left.remove_suffix(1);
    constexpr View fields[]={L"number is",L"address is",L"email is",L"e-mail is",L"password is",
        L"passcode is",L"pin is",L"code is",L"name is",L"date of birth is",L"price is",L"cost is",
        L"diagnosed with",L"diagnosed me with",L"diagnosed him with",L"diagnosed her with",
        L"電話番号は",L"住所は",L"パスワードは",L"メールアドレスは",L"暗証番号は",
        L"号码是",L"號碼是",L"电话是",L"電話是",L"密码是",L"密碼是",L"地址是",L"邮箱是",L"信箱是"};
    for (const auto field:fields) {
        if (left.size()<field.size() || (field.front()<128 && left.size()>field.size() &&
            View(L" \t([{,;:").find(left[left.size()-field.size()-1])==View::npos)) continue;
        if (std::equal(field.rbegin(),field.rend(),left.rbegin(),[](wchar_t a,wchar_t b) {
                return a==(b>=L'A' && b<=L'Z' ? b+32 : b);
            })) return true;
    }
    return false;
}
#if MORI_WITH_LLM
namespace {
bool canOrder(size_t count,size_t context,View raw,bool zhuyin) {
    return count>=2 && context>=6 && raw.size()>=2 && !zhuyin;
}
bool canContinue(View left,View raw) {
    if (!raw.empty() || left.empty()) return false;
    const bool space=left.ends_with(L' ');
    if (space) left.remove_suffix(1);
    if (left.empty()) return false;
    const bool punct=View(L",;:.!?，、；：。！？").find(left.back())!=View::npos;
    if (punct) left.remove_suffix(1);
    if (left.empty()) return false;
    auto latin=[](wchar_t c){return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z');};
    if (latin(left.back()))
        return (space || punct) && left.size()>=11 && left.find(L' ')!=View::npos;
    auto asian=[](wchar_t c){return (c>=0x3040 && c<=0x30ff) || (c>=0x3400 && c<=0x9fff);};
    if (!asian(left.back())) return false;
    // Four Han or kana convey considerably more than four English letters.
    left=left.substr(left.find_last_of(L"。！？!?")+1);
    return std::count_if(left.begin(),left.end(),asian)>=4;
}
// Only infer on an idle, unresolved ambiguity or a phrase boundary.
// A known ending or a confident small-model result returns immediately.
bool needsModel(const RankRequest& job,const Ranking& result) {
    const auto& a=job.assist;
    if (!a.enabled || a.manual || !result.ghost.empty() ||
        std::any_of(result.bonus.begin(),result.bonus.end(),[](int n){return n!=0;}) ||
        factualSlot(job.left)) return false;
    if (job.finishWord) return a.completion && job.allowContinuation && a.minConfidence<=assist::WordScore;
    if (job.choices.size()>=2)
        return a.ordering && canOrder(job.choices.size(),job.left.size()+job.right.size(),job.raw,job.zhuyin);
    // Don't guess inside unspaced text. Only an existing phrase with a
    // matching end is eligible there, checked by the initial pass.
    return a.completion && a.minConfidence<=assist::PhraseScore && job.allowContinuation &&
        !assist::cjkJoin(job.right) && canContinue(job.left,job.raw);
}
void infer(RankRequest& request,Ranking& result,assist::Ticket ticket) {
    if (ticket.cancelled()) return;
    assist::Result stats;
    if (request.finishWord) {
        result.ghost=assist::finishWord(request.left+request.raw,stats,ticket,request.models);
        result.finishWord=result.assisted=!result.ghost.empty();
        if (result.assisted) result.confidence=assist::WordScore;
        result.workerKiB=stats.workerKiB;
        result.workingSetKiB=stats.workingSetKiB;
        return;
    }
    assist::Job job;
    job.options.models=request.models;
    job.options.assist=request.assist;
    job.options.traditional=request.traditional;
    job.options.hongKong=request.hongKong;
    job.options.zhuyin=request.zhuyin;
    const bool ordering=request.choices.size()>=2;
    job.request.action=ordering ? assist::Action::reconsider : assist::Action::complete;
    if (ordering) {
        job.original=std::move(request.raw);
        job.left=std::move(request.left);
        job.right=std::move(request.right);
        // The compact helper accepts a single page per ordering request.
        const auto count=std::min(PageChoices,request.choices.size());
        job.readings.choices.reserve(count);
        for (size_t i=0;i<count;++i)
            job.readings.choices.push_back({std::move(request.choices[i]),Language::english,Source::literal,0,false});
    } else if (request.styles || !request.right.empty()) job.original=request.left;
    else job.original=std::move(request.left);
    Text value;
    if (ordering) value=assist::generate(job,stats,ticket,true);
    else {
        stats=assist::evaluate(job,ticket);
        if (!stats.alternatives.empty()) value=std::move(stats.alternatives.front().text);
    }
    result.workerKiB=stats.workerKiB;
    result.workingSetKiB=stats.workingSetKiB;
    if (value.empty() || ticket.cancelled()) return;
    if (ordering) {
        for (size_t i=0;i<std::min(job.readings.choices.size(),MaxChoices);++i) {
            if (value!=job.readings.choices[i].text) continue;
            result.bonus[i]=100;
            result.assisted=true;
            return;
        }
    } else {
        if (job.original.ends_with(L" ") && value.starts_with(L" ")) value.erase(0,1);
        if (value.empty() || value.size()>request.assist.maxLength || value.find_first_of(L"\n\r\t")!=Text::npos ||
            value.find(job.original)!=Text::npos || job.original.ends_with(value)) return;
        result.ghost=std::move(value);
        result.confidence=stats.alternatives.front().confidence;
        result.assisted=true;
        result.localized=true;
    }
}
}
bool canFinishWord(const Lexicon& lex,const Panel& panel,View prefix) {
    if (!prefix.ends_with(L' ') || prefix.size()<6 || panel.raw.size()<3 || panel.raw.size()>16 ||
        !panel.phonetic.empty() || panel.intent!=Intent::typing || assist::hasSense(panel.raw) ||
        panel.raw.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz")!=View::npos) return false;
    if (!panel.choices.empty()) {
        const auto& best=panel.choices.front();
        if (best.automatic || (best.language!=Language::english && best.score>=120)) return false;
    }
    // Require running English text so initials, filenames and isolated
    // readings do not invite a word guess.
    int words=0;
    bool letter=false;
    for (auto i=prefix.rbegin();i!=prefix.rend();++i) {
        if ((*i>=L'a' && *i<=L'z') || (*i>=L'A' && *i<=L'Z')) {
            if (!letter && ++words==2) return lex.canExtendEnglish(panel.raw);
            letter=true;
        } else if (*i==L' ') letter=false;
        else if (*i!=L'\'' && *i!=L',') break;
    }
    return false;
}
bool shouldRank(const Panel& panel,View text,View right,const Options& options) {
    if (text.size()<panel.raw.size()) return false;
    const auto& a=options.assist;
    if (!a.enabled || a.manual) return model::canSuggest(text,right,panel);
    // Disabling completion covers the built-in INT8 endings too. Preserve
    // ranking work only when a candidate actually needs ordering.
    if (!a.completion && (!a.ordering || panel.choices.size()<2 || panel.choices.front().automatic))
        return false;
    if (model::canSuggest(text,right,panel)) return true;
    if (a.ordering && !panel.choices.empty() && !panel.choices.front().automatic &&
        (assist::hasSense(panel.raw) || canOrder(panel.choices.size(),text.size()-panel.raw.size()+right.size(),
                                               panel.raw,options.zhuyin))) return true;
    // Some two- and three-character Traditional endings only match the
    // small model after normalization on the worker.
    const bool traditional=options.traditional && panel.raw.empty() && text.size()>=2 &&
        ((text.back()>=0x3400 && text.back()<=0x9fff) ||
         View(L"，、；：。！？").find(text.back())!=View::npos);
    if (!a.completion) return false;
    const bool join=panel.raw.empty() && panel.choices.empty() && assist::cjkJoin(right);
    if (!join && !assist::canInsertBefore(right,text.ends_with(L' '))) return false;
    return (panel.choices.empty() && (traditional ||
            (!join && a.minConfidence<=assist::PhraseScore && canContinue(text,panel.raw)))) ||
        (a.paragraph && panel.raw.empty() && panel.choices.empty() && text.size()>=10 &&
            View(L" ,;:，、；：").find(text.back())!=View::npos) ||
        assist::hasEnding(text) || (!right.empty() && model::canSuggest(text,{},panel));
}
#endif
namespace {
void filterEnding(const RankRequest& job,Ranking& result) {
#if MORI_WITH_LLM
    if (result.ghost.empty()) return;
    bool fits=job.right.empty() ||
        (result.finishWord ? assist::fitsWordEnding(job.raw,result.ghost,job.right) :
                             assist::fitFollowing(result.ghost,job.right,true));
    if (!fits && !result.finishWord && job.allowContinuation && job.assist.completion) {
        result.ghost=assist::matchingEnding(job.left+job.raw,job.right);
        if (assist::fitFollowing(result.ghost,job.right,true)) {
            fits=result.assisted=true;
            result.confidence=90;
        }
    }
    const auto& a=job.assist;
    if (a.enabled && !a.manual && (!a.completion || result.confidence<a.minConfidence ||
        result.ghost.size()>a.maxLength)) fits=false;
    if (fits && (!job.styles ||
        assist::permitsContinuation(job.left+job.raw,result.ghost,job.right,*job.styles))) return;
    result.ghost.clear();
    result.finishWord=false;
    result.confidence=0;
#else
    (void)job;
    (void)result;
#endif
}
Ranking initialRank(const RankRequest& request,bool shared) {
#if MORI_WITH_LLM
    if (request.traditional && request.assist.enabled && !request.assist.manual &&
        request.assist.completion && request.raw.empty() && request.choices.empty() &&
        (request.right.empty() || request.allowContinuation) &&
        assist::continuationLanguage(request.left)==Language::chinese) {
        // Only the small ranker's lookup uses the normalized copy. Keep the
        // exact document, selection and original candidate spellings intact.
        RankRequest simple=request;
        simple.left=mapChinese(request.left,false);
        Ranking result=model::rank(simple,shared);
        assist::contextual(simple,result);
        if (!result.ghost.empty()) {
            result.ghost=assist::traditionalEnding(result.ghost,request.hongKong,request.left);
            result.localized=true;
        }
        return result;
    }
#endif
    Ranking result=model::rank(request,shared);
#if MORI_WITH_LLM
    assist::contextual(request,result);
#endif
    return result;
}
}
Ranking semanticRank(const RankRequest& request) {
    auto result=initialRank(request,false);
    filterEnding(request,result);
    return result;
}
Ranker::~Ranker() {
    if (!worker_.joinable()) return;
    {
        std::lock_guard guard(mutex_);
        stop_=true;
        ++epoch_;
    }
    ready_.notify_one();
    worker_.join();
}
void Ranker::submit(RankRequest job) {
    {
        std::lock_guard lock(mutex_);
        // Some hosts own a ranker even in sessions that never need it.
        if (!worker_.joinable()) {
            try {worker_=std::thread([this]{run();});}
            catch (...) {return;} // Optional ranking must not interrupt typing.
        }
        ++epoch_;
        pending_=true;
        result_.reset();
        job_=std::move(job);
    }
    ready_.notify_one();
}
std::optional<Ranking> Ranker::poll() {
    std::unique_lock lock(mutex_,std::try_to_lock);
    return lock ? std::exchange(result_,{}) : std::nullopt;
}
void Ranker::clear() {
    {
        std::lock_guard guard(mutex_);
        if (!pending_ && !result_) return;
        ++epoch_;
        pending_=false;
        job_.reset();
        result_.reset();
    }
    ready_.notify_one();
}
void Ranker::setShared(bool enabled) {
    {
        std::lock_guard guard(mutex_);
        if (shared_==enabled) return;
        ++epoch_;
        pending_=false;
        job_.reset();
        result_.reset();
        shared_=enabled;
    }
    ready_.notify_one();
}
void Ranker::run() {
#if MORI_WITH_LLM
    using Clock=std::chrono::steady_clock;
    Clock::time_point typingUntil{};
#endif
    for (;;) {
        std::unique_lock lock(mutex_);
        ready_.wait(lock,[this]{return stop_ || job_.has_value();});
        if (stop_) return;
        auto job=std::exchange(job_,{});
        const auto version=epoch_.load();
        const bool shared=shared_;
        lock.unlock();
        std::optional<Ranking> output;
        try {
            output=initialRank(*job,shared);
#if MORI_WITH_LLM
            assist::Ticket ticket{&epoch_,version};
            if (ticket.cancelled()) continue;
            if (needsModel(*job,*output)) {
                const bool compact=job->models.compact() && assist::typingAvailable();
                if (compact || (!job->finishWord && job->models.qwen() && assist::available())) {
                    // A recently interrupted prediction is evidence that
                    // the writer is still typing. Back off during a burst,
                    // then return to the short wait after a quiet interval.
                    const bool typing=Clock::now()<typingUntil;
                    const int wordDelay=job->raw.size()==3 ? 100 : 60;
                    const auto delay=std::chrono::milliseconds(!compact ? 480 : typing ? 120 :
                        job->finishWord ? wordDelay : 12);
                    std::unique_lock wait(mutex_);
                    auto obsolete=ready_.wait_for(wait,delay,[&]{return ticket.cancelled();});
                    wait.unlock();
                    if (!obsolete) {
                        infer(*job,*output,ticket);
                        if (ticket.cancelled()) typingUntil=Clock::now()+std::chrono::milliseconds(400);
                    } else if (typing) typingUntil=Clock::now()+std::chrono::milliseconds(400);
                }
            }
#endif
            filterEnding(*job,*output);
        } catch (...) {
            // Ranking is optional. A failed allocation must not terminate a host.
            output.reset();
        }
        job.reset();
        lock.lock();
        if (!stop_ && epoch_==version) {
            result_=std::move(output);
            pending_=false;
        }
    }
}
} // namespace mori
