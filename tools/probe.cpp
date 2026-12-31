#include "buffer.h"
#if MORI_WITH_LLM
#include "assist.h"
#include "ranker.h"
#include <thread>
#endif
#include "resource.h"
#include <psapi.h>
#include <algorithm>
#include <chrono>
#include <cstdio>

using namespace mori;
void print(View text) {
    if (text.empty()) return;
    std::string utf8(text.size()*4,0);
    const int n=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),utf8.data(),int(utf8.size()),nullptr,nullptr);
    std::fwrite(utf8.data(),1,n,stdout);
}
void memory(const char* phase) {
    PROCESS_MEMORY_COUNTERS_EX m{};
    if (GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof m))
        std::printf("%s  private commit %zu KiB  working set %zu KiB\n",phase,m.PrivateUsage/1024,m.WorkingSetSize/1024);
}
void bench(const Lexicon& lex) {
    using Clock=std::chrono::steady_clock;
    std::printf("Pack %zu bytes + English index %zu bytes  session %zu bytes\n",lex.size(),lex.indexSize(),sizeof(Session));
    memory("Cold");
    constexpr View samples[] = {L"hello ",L"konnichiwa ",L"nihao,",L"shijie!",L"teh ",L"arigatougozaimasu ",
        L"unification ",L"jintiantianqihenhao ",L"computer ",L"\\alpha ",L"asynchronous ",L"school ",
        L"make ",L"arbitrary ",L"zhongguoren ",L"hashi ",L"gakkou ",L"please let ",L"me know ",
        L"watashiwagakuseidesu ",L"what ",L"do ",L"you ",L"think?",L"melody ",L"shi ",L"tokidoki ",
        L"women jintian qu beijing ",L"women in technology ",L"I think women keyi ",
        L"watashi wa nihongo wo benkyou shiteimasu.",L"nihaokonnichiwa ",L"computr "};
    size_t sum=0;
    for (const auto s:samples) {
        Buffer buf(lex);
        buf.type(s);
        sum+=buf.before.size();
    }
    memory("Warm");
    std::vector<double> timings;
    timings.reserve(200000);
    for (int i=0;i<500;++i) for (auto sample:samples) {
        Buffer buf(lex);
        for (auto ch:sample) {
            const auto start=Clock::now();
            buf.press({Key::character,ch});
            sum+=buf.panel().choices.size();
            const auto elapsed=Clock::now()-start;
            timings.push_back(std::chrono::duration<double,std::micro>(elapsed).count());
        }
    }
    std::sort(timings.begin(),timings.end());
    auto percentile=[&](double p){return timings[size_t((timings.size()-1)*p)];};
    std::printf("%zu replayed keys, microseconds/key  p50 %.2f  p95 %.2f  p99 %.2f  max %.2f  checksum %zu\n",
                timings.size(),percentile(.5),percentile(.95),percentile(.99),timings.back(),sum);
}
#if MORI_WITH_LLM
std::optional<Ranking> rankAtPause(Ranker& ranker,RankRequest request) {
    using namespace std::chrono_literals;
    const auto start=std::chrono::steady_clock::now();
    ranker.submit(std::move(request));
    while (std::chrono::steady_clock::now()-start<50s) {
        if (auto result=ranker.poll()) return result;
        std::this_thread::sleep_for(1ms);
    }
    ranker.clear();
    return {};
}

// Exercise the same automatic path as the editors with an isolated session.
// Quoting the suffix makes missing letters and initial spaces visible.
int suggestions(const Lexicon& lex,Options options,int count,wchar_t** samples,bool marked) {
    if (!count) return 2;
    options.assist.enabled=true;
    options.assist.manual=false;
    Ranker ranker;
    for (int i=0;i<count;++i) {
        Buffer buf(lex);
        buf.session.configure(options);
        const View sample=samples[i];
        const auto split=marked ? sample.find(L'|') : View::npos;
        if (marked && (split==View::npos || sample.find(L'|',split+1)!=View::npos)) {
            std::fputs("Mark the caret with a single | in each --suggest-at sample.\n",stderr);
            return 2;
        }
        buf.before=sample.substr(0,split);
        if (marked) buf.after=sample.substr(split+1);
        const auto before=buf.before,after=buf.after;
        const auto generation=buf.panel().generation;
        bool ordered=false;
        auto start=std::chrono::steady_clock::now();
        if (auto job=buf.session.request(buf.context())) {
            auto result=rankAtPause(ranker,std::move(*job));
            if (!result || result->generation!=generation) return 1;
            ordered=buf.session.rerank(*result) &&
                std::any_of(result->bonus.begin(),result->bonus.end(),[](int n){return n>0;});
        }
        auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        const auto& p=buf.panel();
        print(sample);print(L"  →  ");
        if (buf.before!=before || buf.after!=after) return 1;
        if (!p.ghost.empty()) {
            const auto ghost=p.ghost;
            print(L"\""+ghost+L"\"");
            if ((!after.empty() && buf.press(Key::word)) || !buf.press(Key::tab) ||
                buf.before!=before+ghost || buf.after!=after) return 1;
        } else if (ordered && !p.choices.empty()) print(L"Reading "+p.choices.front().text);
        else print(L"(none)");
        std::printf("  %.2f ms\n",ms);
    }
    return 0;
}

int benchTyping(const Lexicon& lex) {
    using Clock=std::chrono::steady_clock;
    // Each snapshot represents a different pause at the caret. Include the
    // real idle delay and every empty result in the submit-to-poll timings.
    constexpr struct {View text;bool reading;} cases[]={
        {L"After the rain, the sky ",false},
        {L"I'll call you back as soon as ",false},
        {L"The concert was cancelled because ",false},
        {L"今日は朝からずっと雨が降って",false},
        {L"如果明天天气好的话我们就",false},
        {L"Please bring the wooden hashi",true},
        {L"For the new rules, the council discussed lifa",true}
    };
    Options options;
    options.assist.enabled=true;
    options.assist.manual=false;
    Ranker ranker;
    std::vector<double> times;
    std::vector<uint64_t> commit,workingSet;
    size_t hits=0;
    memory("Host before");
    for (const auto& sample:cases) {
        Buffer buf(lex);
        buf.session.configure(options);
        buf.before=sample.text;
        const auto generation=buf.panel().generation;
        auto job=buf.session.request(buf.context());
        if (!job || (sample.reading ? job->choices.size()<2 || !job->assist.ordering : !job->allowContinuation)) {
            print(sample.text);std::puts("  ineligible typing case");
            return 1;
        }
        const auto start=Clock::now();
        auto result=rankAtPause(ranker,std::move(*job));
        const double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        if (!result || result->generation!=generation) {
            print(sample.text);std::puts("  timed out or returned a stale result");
            return 1;
        }
        times.push_back(ms);
        commit.push_back(result->workerKiB);
        workingSet.push_back(result->workingSetKiB);
        const bool applied=buf.session.rerank(*result);
        if (buf.before!=sample.text) return 1;
        Text suggestion;
        if (sample.reading) {
            if (applied && std::any_of(result->bonus.begin(),result->bonus.end(),[](int n){return n>0;}))
                suggestion=buf.panel().choices.front().text;
        } else {
            suggestion=buf.panel().ghost;
            if (!suggestion.empty() && (!applied || !buf.press(Key::tab) || buf.before!=Text(sample.text)+suggestion)) {
                print(sample.text);std::puts("  Tab failed to accept the displayed completion");
                return 1;
            }
        }
        buf.session.blur();
        if (buf.session.rerank(*result)) {std::puts("Stale result accepted after blur");return 1;}
        hits+=!suggestion.empty();
        std::printf("%s  %.2f ms  helper peak private %llu KiB  peak working set %llu KiB  ",
            sample.reading ? "Reading" : "Completion",ms,
            static_cast<unsigned long long>(commit.back()),static_cast<unsigned long long>(workingSet.back()));
        print(sample.text);print(L" → ");print(suggestion.empty() ? View(L"(none)") : View(suggestion));std::puts("");
    }
    auto median=[](auto& values){std::sort(values.begin(),values.end());return values[values.size()/2];};
    std::printf("Median including misses  %.2f ms  helper peak private %llu KiB  peak working set %llu KiB  coverage %zu/%zu\n",
        median(times),static_cast<unsigned long long>(median(commit)),
        static_cast<unsigned long long>(median(workingSet)),hits,times.size());
    memory("Host after");
    return 0;
}
int preview(const Lexicon& lex,int argc,wchar_t** argv) {
    using namespace mori::assist;
    constexpr View names[]={L"reconsider",L"english",L"japanese",L"chinese",L"replace",L"translate",L"explain",
        L"review",L"rewrite",L"symbol",L"math",L"typography",L"complete",L"reply"};
    if (argc<4) return 2;
    auto it=std::find(std::begin(names),std::end(names),View(argv[2]));
    if (it==std::end(names)) return 2;
    Request r;
    r.action=Action(it-names);
    Options options;
    options.assist.enabled=true;
    View before,after;
    for (int i=4;i<argc;++i) {
        View flag=argv[i];
        if (flag==L"--rules") r.useModel=false;
        else if (flag==L"--zhuyin") options.zhuyin=true;
        else if (flag==L"--traditional") options.traditional=true;
        else if (flag==L"--hong-kong") options.traditional=options.hongKong=true;
        else if (flag==L"--ja") r.target=Language::japanese;
        else if (flag==L"--zh") r.target=Language::chinese;
        else if (flag==L"--formal") r.tone=Tone::formal;
        else if (flag==L"--polite") r.tone=Tone::polite;
        else if (flag==L"--concise") r.tone=Tone::concise;
        else if (flag==L"--professional") r.tone=Tone::professional;
        else if (flag==L"--friendly") r.tone=Tone::friendly;
        else if (flag==L"--natural") r.tone=Tone::natural;
        else if (flag==L"--compact") options.models.backend=Backend::compact;
        else if (flag==L"--qwen") options.models.backend=Backend::qwen;
        else if (flag==L"--literal") r.literal=true;
        else if (flag==L"--instruction" && i+1<argc) r.instruction=argv[++i];
        else if (flag==L"--before" && i+1<argc) before=argv[++i];
        else if (flag==L"--after" && i+1<argc) after=argv[++i];
        else return 2;
    }
    Session s(lex);s.configure(options);
    auto job=prepare(s,{before,argv[3],after},r);
    if (!job) {print(job.error);std::puts("");return 2;}
    const auto start=std::chrono::steady_clock::now();
    auto result=suggest(job);
    auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start);
    std::printf("%s  %.2f ms  helper peak private %llu KiB  working set %llu KiB\n",
        result.generated ? "Local LLM" : "Built-in",ms.count(),
        static_cast<unsigned long long>(result.workerKiB),static_cast<unsigned long long>(result.workingSetKiB));
    if (!result.message.empty()) {print(result.message);std::puts("");}
    for (auto& a:result.alternatives) {
        print(a.note);print(L"   ");print(a.text);std::puts("");
        for (auto& c:a.changes) {
            print(c.style ? L"  style   " : L"  fix     ");
            print(View(job.original).substr(c.start,c.length));print(L" → ");print(c.text);std::puts("");
        }
    }
    return 0;
}
#endif
int wmain(int argc, wchar_t** argv) {
    if (argc==2 && View(argv[1])==L"--edition") {
        std::puts(MORI_WITH_LLM ? "LLM" : "Classic");
        return 0;
    }
    const auto lex=embedded();
    if (!lex.ready()) return 1;
    if (argc==2 && View(argv[1])==L"bench") {bench(lex);return 0;}
#if MORI_WITH_LLM
    if (argc==2 && View(argv[1])==L"bench-typing") return benchTyping(lex);
#endif
    if (argc>1 && View(argv[1])==L"assist") {
#if MORI_WITH_LLM
        return preview(lex,argc,argv);
#else
        std::fputs("The assist command is unavailable in Shiftless Classic.\n",stderr);
        return 2;
#endif
    }
    int arg=1;
    Options options;
    Key command=Key::character;
    bool semantic=false;
    for (;arg<argc && View(argv[arg]).starts_with(L"--");++arg) {
        View flag=argv[arg];
        if (flag==L"--chat") options.mode=Mode::chat;
        else if (flag==L"--code") options.mode=Mode::code;
        else if (flag==L"--incognito") options.mode=Mode::incognito;
        else if (flag==L"--traditional") {options.traditional=true;options.hongKong=false;}
        else if (flag==L"--hong-kong") options.traditional=options.hongKong=true;
        else if (flag==L"--zhuyin") options.zhuyin=true;
        else if (flag==L"--no-spacing") options.spacing=false;
        else if (flag==L"--manual") options.automatic=false;
        else if (flag==L"--semantic") semantic=true;
#if MORI_WITH_LLM
        else if (flag==L"--suggest" || flag==L"--suggest-at")
            return suggestions(lex,options,argc-arg-1,argv+arg+1,flag==L"--suggest-at");
#endif
        else if (flag==L"--reparse") command=Key::reparse;
        else if (flag==L"--review") command=Key::review;
        else if (flag==L"--translate") command=Key::translate;
        else if (flag==L"--synonyms") command=Key::synonyms;
        else if (flag==L"--") {++arg;break;}
        else {std::puts("Unknown option");return 2;}
    }
    if (arg+2==argc && View(argv[arg])==L"type") {
        Buffer buf(lex);
        buf.session.configure(options);
        buf.type(argv[arg+1]);
        print(buf.before); print(buf.after); std::puts("");
        return 0;
    }
    if (arg>=argc) {
        std::puts("ShiftlessProbe [options] <readings...> | [options] type \"hello nihao,shijie!\" | bench | --edition\n"
                  "--chat --code --incognito --traditional --hong-kong --zhuyin --no-spacing --manual\n"
                  "--traditional selects Taiwan forms, --hong-kong selects Hong Kong forms\n"
                  "--zhuyin uses Taiwan Standard keys (su3cl3) or Bopomofo for Mandarin\n"
                  "--reparse --review --translate --synonyms --semantic"
#if MORI_WITH_LLM
                  "\n"
                  "ShiftlessProbe bench-typing (automatic completions and reading order)\n"
                  "ShiftlessProbe [options] --suggest <prefixes...> (pause with automatic assistance)\n"
                  "ShiftlessProbe [options] --suggest-at \"Please send| the file.\" (| marks the caret)\n"
                  "ShiftlessProbe assist <action> <selection> [--rules] [--ja|--zh] [--before text] [--after text]\n"
                  "  [--instruction text] [--formal|--polite|--concise|--professional|--friendly|--natural]\n"
                  "  [--literal] [--traditional|--hong-kong] [--zhuyin] [--compact|--qwen]\n"
                  "  reconsider english japanese chinese replace translate explain review rewrite symbol math typography complete reply"
#endif
                  );
        return 0;
    }
    for (int i=arg;i<argc;++i) {
        Buffer buf(lex);
        buf.session.configure(options);
        buf.before=argv[i];
        if (command!=Key::character && !buf.press(command)) {
            print(buf.before);std::puts("  (no match)");continue;
        }
        buf.panel();
        if (semantic) if (auto job=buf.session.request(buf.context()))
            buf.session.rerank(semanticRank(*job));
        print(buf.before);
        std::printf("  %s",lex.english(lower(buf.before)) ? "[EN] " : "");
        if (!buf.panel().phonetic.empty()) {print(buf.panel().phonetic);print(L"  ");}
        for (const auto& c:buf.panel().choices) {
            print(c.text);
            std::printf("%s(%d) ",c.automatic ? "*":"",c.score);
        }
        if (!buf.panel().ghost.empty()) {print(L" +");print(buf.panel().ghost);}
        std::puts("");
    }
    return 0;
}
