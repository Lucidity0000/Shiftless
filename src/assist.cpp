#include "assist_internal.h"
#include "ranker.h"
#include "writing.h"
#include <windows.h>
#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>

namespace mori::assist {
namespace {
bool high(wchar_t c) {return c>=0xd800 && c<=0xdbff;}
bool low(wchar_t c) {return c>=0xdc00 && c<=0xdfff;}
bool valid(View v) {
    bool pair=false;
    for (auto c:v) {
        if (!c || low(c)!=pair) return false;
        pair=high(c);
    }
    return !pair;
}
Text executable() {
    wchar_t file[2048];
    DWORD n=GetModuleFileNameW(nullptr,file,DWORD(std::size(file)));
    if (!n || n>=std::size(file)) return {};
    View path(file,n);
    return lower(path.substr(path.rfind(L'\\')+1));
}
bool applies(const Style& entry) {
    if (entry.app.empty()) return true;
    static const auto app=executable();
    return lower(entry.app)==app;
}
bool isWord(wchar_t c) {return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z') || c==L'\'';}
bool isLookup(Action a) {
    return a<=Action::explain;
}
bool extension(Job& j,Context c) {
    const View marks=j.request.scope==Scope::sentence ? L"\r\n。！？.!?" : L"\r\n";
    size_t begin=c.left.find_last_of(marks)+1;
    if (j.request.action==Action::complete && c.selected.empty() && begin &&
        (c.right.empty() || c.right.front()==L'\n' || c.right.front()==L'\r') &&
        c.left.find_first_not_of(L" \t",begin)==View::npos &&
        c.left[begin-1]!=L'\r' && c.left[begin-1]!=L'\n')
        begin=c.left.substr(0,begin-1).find_last_of(marks)+1;
    while (begin<c.left.size() && (c.left[begin]==L' ' || c.left[begin]==L'\t')) ++begin;
    j.before=c.left.size()-begin;
    const auto end=c.right.find_first_of(marks);
    j.after=end==View::npos ? c.right.size() : end+size_t(c.right[end]!=L'\n' && c.right[end]!=L'\r');
    if (!c.selected.empty() && marks.find(c.selected.back())!=View::npos) j.after=0;
    if ((!begin && (c.position>c.left.size()+1 || c.left.size()>=PassageLimit)) ||
        (end==View::npos && j.after && c.right.size()>=PassageLimit) ||
        j.before+j.after+c.selected.size()>PassageLimit) return false;
    j.original.reserve(j.before+c.selected.size()+j.after);
    j.original.append(c.left.substr(begin)).append(c.selected).append(c.right.substr(0,j.after));
    return true;
}
// Recognize identifiers as complete tokens. Preserving only their uppercase
// letters would let a translation change C++ to C or foo_bar to two words.
void collectTechnicalTerms(Job& j) {
    constexpr View names[]={L"Python",L"Java",L"JavaScript",L"TypeScript",L"Rust",L"Linux",L"Windows",
        L"Git",L"GitHub",L"Docker",L"PostgreSQL",L"Kubernetes",L"Redis",L"Azure",L"Node.js",L"macOS",
        L"iOS",L"Android",L"React",L"TensorFlow",L"OpenAI",L"PyTorch",L"npm",L"pip",L"kubectl"};
    auto latin=[](wchar_t c){return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z');};
    auto digit=[](wchar_t c){return c>=L'0' && c<=L'9';};
    View input=j.original;
    for (size_t i=0;i<input.size();) {
        if (!latin(input[i])) {++i;continue;}
        const auto first=i++;
        while (i<input.size()) {
            const auto c=input[i];
            if (latin(c) || digit(c) || c==L'_' || c==L'+' || c==L'#') {++i;continue;}
            if ((c==L'.' || c==L'/' || c==L'-') && i+1<input.size() &&
                (latin(input[i+1]) || digit(input[i+1]))) {++i;continue;}
            if (input.substr(i).starts_with(L"::") && i+2<input.size() && latin(input[i+2])) {i+=2;continue;}
            break;
        }
        const auto term=input.substr(first,i-first);
        if (term.size()<2 || term.starts_with(L"http")) continue;
        const bool known=std::find(std::begin(names),std::end(names),term)!=std::end(names);
        const bool identifier=term.find_first_of(L"_+#:0123456789")!=View::npos ||
            term.substr(1).find_first_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ")!=View::npos;
        if (!known && !identifier) continue;
        if (std::find(j.technicalTerms.begin(),j.technicalTerms.end(),term)==j.technicalTerms.end())
            j.technicalTerms.emplace_back(term);
    }
}
}
bool permitsContinuation(View before,View insertion,View after,const std::vector<Style>& styles) {
    // Only newly formed matches count. An avoided phrase already in the
    // document must not suppress an unrelated continuation. Include words
    // split by the caret and matches extending into following text.
    Text joined;
    for (const auto& entry:styles) {
        if (entry.kind!=StyleKind::avoid || entry.key.empty() || !applies(entry)) continue;
        if (joined.empty()) {
            constexpr size_t reach=119; // maximum style length minus one
            before=before.substr(before.size()-std::min(reach,before.size()));
            joined=lower(Text(before).append(insertion).append(after.substr(0,reach)));
        }
        const auto start=before.size()+1-std::min(before.size()+1,entry.key.size());
        if (joined.find(lower(entry.key),start)<before.size()+insertion.size()) return false;
    }
    return true;
}
Tone contextTone(View left,const std::vector<Style>* styles) {
    // Explicit preferences are per-application and per-language. A pinned
    // entry wins even when an automatic rank request holds the unsorted list.
    const auto language=continuationLanguage(left);
    if (styles) for (bool pinned:{true,false}) for (const auto& entry:*styles) {
        if (entry.pinned!=pinned || entry.kind!=StyleKind::formality ||
            entry.language!=language || !applies(entry)) continue;
        const auto choice=lower(entry.value.empty() ? entry.key : entry.value);
        if (choice==L"concise") return Tone::concise;
        if (choice==L"professional" || choice==L"polite" || choice==L"formal") return Tone::professional;
        if (choice==L"friendly" || choice==L"casual") return Tone::friendly;
        if (choice==L"natural") return Tone::natural;
        if (choice==L"neutral") return Tone::neutral;
    }
    const auto text=lower(left.substr(left.find_last_of(L"\r\n")+1));
    if (text.starts_with(L"dear ") || text.find(L"お願いいたします")!=Text::npos ||
        text.find(L"お世話になっております")!=Text::npos || text.starts_with(L"尊敬的") ||
        text.starts_with(L"敬啟者")) return Tone::professional;
    if (text.starts_with(L"hey ") || text.starts_with(L"hey!") ||
        text.starts_with(L"やっほー") || text.starts_with(L"嗨，")) return Tone::friendly;
    return Tone::neutral;
}
Tone preferredTone(const Session& s) {
    if (!s.options().adaptive || !s.options().learning() || !s.options().assist.enabled) return Tone::neutral;
    const auto& counts=s.writingHabits;
    const auto best=std::max_element(counts.begin(),counts.end());
    if (*best<2 || std::count(counts.begin(),counts.end(),*best)!=1) return Tone::neutral;
    return Tone(int(Tone::concise)+int(best-counts.begin()));
}
Tone initialTone(const Session& s,Action action,Language source) {
    if (action!=Action::rewrite) return Tone::neutral;
    const auto preferred=preferredTone(s);
    return preferred==Tone::neutral && source==Language::japanese ? Tone::polite : preferred;
}
void learnTone(Session& s,Tone tone) {
    if (tone<Tone::concise || tone>Tone::natural || !s.options().learning() ||
        !s.options().adaptive || !s.options().assist.enabled) return;
    auto& counts=s.writingHabits;
    auto& chosen=counts[size_t(tone)-size_t(Tone::concise)];
    if (chosen==8) for (auto& n:counts) n/=2;
    ++chosen;
}
bool allowed(Options options,Action action) {
    const auto& a=options.assist;
    if (!a.enabled || options.mode==Mode::literal) return false;
    switch(action) {
        case Action::english:case Action::japanese:case Action::chinese:
        case Action::reconsider:return a.ordering;
        case Action::complete:return a.completion;
        case Action::translate:case Action::explain:return a.translation;
        case Action::review:case Action::typography:return a.review;
        case Action::replace:case Action::symbol:case Action::math:
        case Action::rewrite:case Action::reply:return a.rewrite;
    }
    return false;
}
Job prepare(const Session& s,Context c,Request r) {
    Job j;
    auto refuse=[](View message) {Job job; job.error=message;return job;};
    if (!c.policy.allows() || !allowed(s.options(),r.action))
        return refuse(L"Assistance is paused or this action is disabled.");
    if (c.selected.size()>PassageLimit) return refuse(L"Select up to 4,096 UTF-16 units for a single request.");
    if (r.scope>Scope::paragraph || r.target>Language::chinese || r.tone>Tone::natural ||
        r.instruction.size()>1024 || !valid(r.instruction)) return refuse(L"Check the options or shorten the instruction to 1,024 units.");
    if (r.action==Action::reply && r.instruction.find_first_not_of(L" \n\r\t")==Text::npos)
        return refuse(L"Enter the intended response. Shiftless will only draft it.");
    j.request=std::move(r);
    j.options=s.options();
    j.generation=s.panel().generation;
    const auto action=j.request.action;
    if (j.request.scope==Scope::selection) {
        if (c.selected.empty()) return refuse(L"Select the passage you want to use first.");
        j.original=c.selected;
    } else if (j.request.scope==Scope::nearby) {
        c=c.bounded();
        if (!c.left.empty() && low(c.left.front())) c.left.remove_prefix(1);
        if (!c.right.empty() && high(c.right.back())) c.right.remove_suffix(1);
        j.original=c.selected;
        if (j.original.empty()) {
            View span=c.left.substr(c.left.find_last_of(L"\n\r")+1);
            if (isLookup(action)) {
                Intent intent=action==Action::replace ? Intent::synonyms :
                    (action==Action::translate || action==Action::explain) ? Intent::translate : Intent::reparse;
                auto local=decode(s.lexicon(),s.history(),c,intent,{},{},j.options);
                if (!local.raw.empty() && span.ends_with(local.raw)) span=span.substr(span.size()-local.raw.size());
                else span=span.substr(span.find_last_of(L" \t，。！？、")+1);
            } else if (span.size()==c.left.size() && (c.position>c.left.size()+1 ||
                       (!c.position && span.size()==LeftLimit)) && action!=Action::complete)
                return refuse(L"Select the whole passage to include the start of this line.");
            j.original=span;
            j.before=span.size();
        }
        j.left=c.left.substr(0,c.left.size()-j.before);
        j.right=c.right;
    } else if (!extension(j,c))
        return refuse(L"The scope extends beyond the available text. Select up to 4,096 UTF-16 units.");
    if (action==Action::complete && j.after) {
        // Enlarging the context must never move the insertion point.
        // Following text can constrain an ending, never become its prefix.
        j.right=j.original.substr(j.original.size()-j.after);
        j.original.resize(j.original.size()-j.after);
        j.after=0;
        if (!valid(j.right)) return refuse(L"Place the caret between complete characters.");
    }
    if (j.original.empty() || !valid(j.original)) return refuse(L"Select a complete word, message or passage.");
    j.stamp=Context{j.left,j.original,j.right,{},c.position}.stamp();
    if (action==Action::translate || action==Action::rewrite || action==Action::review)
        collectTechnicalTerms(j);
    if (action==Action::complete && !j.right.empty() && isWord(j.original.back()) && isWord(j.right.front())) {
        j.wordInsertion=wordGap(s.lexicon(),s.history(),{j.original,{},j.right,{},c.position});
        // A known phrase may still join the right-hand word ("send|the
        // file"). Never let an unconstrained model split a word in two.
        j.constrainedWord=true;
    }
    if (action==Action::complete && !j.request.version &&
        j.request.instruction.empty() && j.original.size()<=LeftLimit &&
        (j.left.empty() || j.left.ends_with(L'\n') || j.left.ends_with(L'\r')) &&
        canInsertBefore(j.right) &&
        j.original.back()>=L'a' && j.original.back()<=L'z' &&
        !hasEnding(j.original) && !technical({j.original,{},{}})) {
        const auto& lex=s.lexicon();
        const Context line{j.original,{},{}};
        auto panel=decode(lex,s.history(),line,Intent::typing,{},{},j.options);
        if (j.options.zhuyin) lex.zhuyin(panel,s.history(),line,{},j.options.traditional);
        if (panel.before==panel.raw.size() && View(j.original).ends_with(panel.raw) &&
            canFinishWord(lex,panel,View(j.original).substr(0,j.original.size()-panel.before))) {
            j.incompleteWord=!lex.english(panel.raw);
            const auto target=contextualWord(j.original);
            if (j.request.useModel && j.original.size()<=ReadingLimit) {
                j.wordEndings=lex.englishEndings(panel.raw);
                if (s.history().hasRejections())
                    std::erase_if(j.wordEndings,[&](const Text& suffix){return s.rejected(panel.raw+suffix);});
            }
            if (!target.empty() && target.starts_with(panel.raw) && lex.english(target)) {
                j.constrainedWord=true;
                auto suffix=target.substr(panel.raw.size());
                if (!s.rejected(target) && fitsWordEnding(panel.raw,suffix,j.right))
                    j.wordInsertion=std::move(suffix);
            }
        }
    }
    if (isLookup(action) && j.original.size()<=SelectionLimit) {
        const Context target{j.left,j.original,j.right};
        auto intent=action==Action::replace ? Intent::synonyms :
            action==Action::translate || action==Action::explain ? Intent::translate : Intent::reparse;
        j.readings=decode(s.lexicon(),s.history(),target,intent,{},{},j.options);
        if (j.options.zhuyin && intent==Intent::reparse)
            s.lexicon().zhuyin(j.readings,s.history(),target,{},j.options.traditional);
        if (j.options.traditional || intent==Intent::reparse)
            traditionalChoices(j.readings,target,j.options,s.history());
    }
    const auto& history=s.history();
    const bool protect=history.hasRejections() &&
        (action==Action::rewrite || action==Action::complete || action==Action::typography);
    if (s.styles().empty() && !protect) return j;
    const auto fold=lower(j.original);
    if (!s.styles().empty()) {
        for (const auto& entry:s.styles()) {
            if (!applies(entry) ||
                (entry.kind==StyleKind::translate && entry.language!=j.request.target)) continue;
            if (entry.kind!=StyleKind::avoid && entry.kind!=StyleKind::formality &&
                fold.find(lower(entry.key))==Text::npos) continue;
            j.styles.push_back(entry);
        }
        std::stable_partition(j.styles.begin(),j.styles.end(),[](auto& v){return v.pinned;});
    }
    // No private history leaves the session. Carry only rejected words
    // already present in this authorized span. F6/F9 are explicit retries.
    if (protect) {
        if (history.rejected(fold)) j.keep.push_back(j.original);
        for (size_t i=0;i<fold.size();) {
            auto start=i;
            while (i<fold.size() && isWord(fold[i])) ++i;
            if (i==start) {++i;continue;}
            if (!history.rejected(View(fold).substr(start,i-start))) continue;
            // Preservation counts all exact occurrences of each spelling.
            const auto term=View(j.original).substr(start,i-start);
            if (std::find(j.keep.begin(),j.keep.end(),term)==j.keep.end()) j.keep.emplace_back(term);
        }
    }
    return j;
}
Text combine(const Job& j,const Alternative& a,const std::vector<bool>& selected) {
    if (a.changes.empty()) return a.text;
    if (selected.size()!=a.changes.size()) return j.original;
    Text text;
    text.reserve(a.text.size());
    size_t cursor=0;
    for (size_t i=0;i<a.changes.size();++i) {
        const auto& c=a.changes[i];
        if (c.start<cursor || c.start>j.original.size() || c.length>j.original.size()-c.start) return j.original;
        if (!selected[i]) continue;
        text.append(j.original,cursor,c.start-cursor);
        text+=c.text;
        cursor=c.start+c.length;
    }
    text.append(j.original,cursor);
    // Toggling half of a move can drop a date or a protected name even
    // though the complete proposal preserved it. Recheck every subset.
    if (!safeReplacement(j,text)) return j.original;
    return text;
}
Result suggest(const Job& j) {return evaluate(j,{});}

struct Engine::State {
    std::mutex mutex;
    std::condition_variable ready;
    std::atomic<uint64_t> epoch{0};
    bool stopping=false,early=false;
    std::optional<Job> pending;
    std::optional<Result> result;
    unsigned delay=0;
    std::thread worker;
    State() : worker([this]{run();}) {}
    ~State() {
        {std::lock_guard lock(mutex);stopping=true;++epoch;}
        ready.notify_one();
        worker.join();
    }
    void run() {
        std::unique_lock lock(mutex);
        for (;;) {
            ready.wait(lock,[this]{return stopping || pending;});
            if (stopping) return;
            Ticket ticket{&epoch,epoch.load()};
            if (delay && ready.wait_for(lock,std::chrono::milliseconds(delay),[&]{return ticket.cancelled();})) continue;
            auto job=std::exchange(pending,{});
            const bool preview=early && job->request.useModel && !job->request.version &&
                job->request.instruction.empty() && job->request.action!=Action::rewrite;
            lock.unlock();
            Result out;
            try {
                // Publish a snapshot without repeating the rule pass, diff or
                // safety checks. Copy outside the lock so cancel stays cheap.
                auto publish=[this,&ticket](const Result& builtins) {
                    Result first=builtins;
                    first.interim=true;
                    std::lock_guard guard(mutex);
                    if (!ticket.cancelled()) result=std::move(first);
                };
                out=preview ? evaluate(*job,ticket,publish) : evaluate(*job,ticket);
            }
            catch (...) {out.message=L"Preview unavailable. Try a shorter selection.";}
            job.reset();
            lock.lock();
            if (!ticket.cancelled()) result=std::move(out);
        }
    }
};
Engine::Engine()=default;
Engine::~Engine()=default;
void Engine::submit(Job job,unsigned delayMs,bool earlyPreview) {
    if (!state_) state_=std::make_unique<State>();
    auto& s=*state_;
    {
        std::lock_guard lock(s.mutex);
        ++s.epoch;
        s.pending=std::move(job);
        s.delay=delayMs;
        s.early=earlyPreview;
        s.result.reset();
    }
    s.ready.notify_one();
}
void Engine::cancel() {
    if (!state_) return;
    auto& s=*state_;
    {std::lock_guard lock(s.mutex);++s.epoch;s.pending.reset();s.result.reset();}
    s.ready.notify_one();
}
std::optional<Result> Engine::poll() {
    if (!state_) return {};
    std::unique_lock lock(state_->mutex,std::try_to_lock);
    return lock ? std::exchange(state_->result,{}) : std::nullopt;
}
} // namespace mori::assist
