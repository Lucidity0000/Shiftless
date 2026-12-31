#include "../playground/cases.h"
#if MORI_WITH_LLM
#include "../playground/trials.h"
#include "../tools/buffer.h"
#endif
#include "resource.h"
#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <tuple>

using namespace mori;
using namespace mori::play;
namespace {
int failures=0;
#define CHECK(condition) do { if (!(condition)) {++failures; std::printf("FAIL line %d: %s\n",__LINE__,#condition);} } while (false)
void print(View value) {
    std::string output(value.size()*4,0);
    const auto n=WideCharToMultiByte(CP_UTF8,0,value.data(),int(value.size()),output.data(),int(output.size()),nullptr,nullptr);
    if (n>0) std::fwrite(output.data(),1,n,stdout);
}
// Count distinct executions, independent of titles, groups, checkpoints, expected values
// and token spellings (e.g. a literal space and {Space} mean the same thing).
auto replayKey(const Case& c) {
    std::vector<std::tuple<Op,Key,wchar_t,Text>> script;
    for (auto& a:actions(c.keys)) if (!a.checkpoint())
        script.emplace_back(a.op,a.event.key,a.event.ch,std::move(a.argument));
    const auto& o=c.options;
    const auto& p=c.policy;
    return std::tuple{View(c.left),View(c.selected),View(c.right),std::move(script),
        o.mode,o.automatic,o.spacing,o.zhuyin,o.traditional,o.hongKong,
        p.game,p.uiLess,p.sensitive,p.readOnly,p.disabled};
}
void checkCatalog(const std::vector<Case>& catalog) {
    std::map<decltype(replayKey(Case{})),size_t> replays;
    std::set<std::pair<View,View>> names;
    std::set<View> groups;
    for (size_t i=0;i<catalog.size();++i) {
        const auto& c=catalog[i];
        groups.insert(c.group);
        CHECK(!c.title.empty() && !c.group.empty() && !c.hint.empty() && !c.keys.empty());
        if (!names.emplace(c.group,c.title).second) {
            std::printf("Duplicate group and title for case %zu\n",i+1);
            ++failures;
        }
        const auto [it,inserted]=replays.emplace(replayKey(c),i);
        // Some of the original guided examples also appear verbatim among
        // the shared typing fixtures. Preserve those existing report IDs.
        if (!inserted && i>=235) {
            std::printf("Duplicate replay in cases %zu and %zu\n",it->second+1,i+1);
            ++failures;
        }
    }
    CHECK(replays.size()>=2763);
    CHECK(catalog.size()>=2765 && catalog[2724].title==L"Finish a report request" &&
          catalog[2729].title==L"Review before accepting" && catalog[2730].group==L"Voice formatting" &&
          catalog[2749].group==L"Voice formatting" && catalog[2750].group==L"Voice sessions");
    CHECK(std::count_if(catalog.begin(),catalog.end(),[](const Case& c){return c.group==L"People";})>=15);
    CHECK(std::count_if(catalog.begin(),catalog.end(),[](const Case& c){return c.group==L"Dictation edits";})>=6);
    CHECK(std::count_if(catalog.begin(),catalog.end(),[](const Case& c){
        if (c.group!=L"Voice formatting") return false;
        const auto steps=actions(c.keys);
        return std::any_of(steps.begin(),steps.end(),[](const auto& step){return step.op==Op::dictate;});
    })>=20);
    CHECK(std::count_if(catalog.begin(),catalog.end(),[](const Case& c){
        if (c.group!=L"Voice sessions") return false;
        const auto steps=actions(c.keys);
        return !steps.empty() && steps.front().op==Op::listen &&
               std::any_of(steps.begin(),steps.end(),[](const auto& step){return step.op==Op::final;});
    })>=15);
    CHECK(std::count_if(catalog.begin(),catalog.end(),[](const Case& c){return c.options.zhuyin;})>=200);
    CHECK(std::count_if(catalog.begin(),catalog.end(),[](const Case& c){return c.group==L"Traditional";})>=200);
    CHECK(std::any_of(catalog.begin(),catalog.end(),[](const Case& c) {
        return c.options.hongKong && c.options.traditional && c.options.zhuyin;
    }));
    std::printf("%zu distinct replays across %zu scenarios in %zu groups\n",replays.size(),catalog.size(),groups.size());
}
void scriptedEdits(const Lexicon& lex) {
    Case c{};
    c.left=c.expected=L"A🌱B";
    for (auto token:{L"{Caret:-1}",L"{Caret:2}",L"{Caret:5}",L"{Caret:1:0}",L"{Select:1:1}",
                     L"{Select:2:1}",L"{Select:3:2}",L"{Select:0}",L"{Select::0}",L"{Select:0:}",
                     L"{Select:1:0:2}",L"{Caret:18446744073709551616}",L"{At:1:9999999999999999999999}"}) {
        c.keys=Text(token)+L"After";
        auto result=run(lex,c,true);
        CHECK(!result.passed && result.actual==c.expected && result.steps.size()==1 &&
              result.steps[0].selection==(Span{4,0}) && result.detail.starts_with(L"Step 1 "));
    }
    c.keys=L"{sELect:1:2}{At:1:2}{Paste:XY}{caret:4}{Expect:AXYB}{ShiftSpace}🌱{Backspace}";
    c.expected=L"AXYB ";
    auto good=run(lex,c,true);
    CHECK(good.passed && good.steps.size()==8 && good.steps.front().selection==(Span{1,2}) &&
          good.steps.back().selection==(Span{5,0}));
    c={};
    c.keys=L"{{Caret:2}\r\n{{Expect:Text}{LiteralTab}{pAsTe:A:B}";
    c.options.mode=Mode::code;
    c.expected=L"{Caret:2}\n{Expect:Text}\tA:B";
    CHECK(run(lex,c).passed);

    // A wrong intermediate state fails even if the final document matches.
    // Neither observing nor failing a checkpoint can accept the suggestion.
    c={};
    c.left=c.expected=L"Thank you";
    for (auto check:{L"{At:0:0}",L"{Expect:Thank you }",L"{Choice:missing}",L"{NoPanel}",
                     L"{Ghost:for your time}",L"{Ghost:}",L"{Choice:}"}) {
        c.keys=L"{Ghost: for your time}"+Text(check)+L"{Tab}";
        auto r=run(lex,c,true),fast=run(lex,c);
        CHECK(!r.passed && r.actual==c.expected && r.steps.size()==2 && r.steps.back().action==L"Mismatch" &&
              r.failedStep==2 && fast.failedStep==2 && r.detail.starts_with(L"Step 2 ") &&
              !fast.passed && r.detail==fast.detail && r.actual==fast.actual);
    }
    c.keys=L"{Blur}{NoPanel}{Ghost: for your time}";
    CHECK(!run(lex,c).passed);
    c.keys=L"{Esc}{Ghost: for your time}";
    CHECK(!run(lex,c).passed);
    c.keys=L"{Esc}{NoPanel}{Tab}";
    CHECK(run(lex,c).passed);
    c.left=c.expected=L"sushi hashi";
    for (auto test:{L"{Rank}{Rank}",L"{Blur}{Pick:橋}",L"{Down}{Esc}{Pick:橋}"}) {
        c.keys=test;
        auto failed=run(lex,c,true);
        CHECK(!failed.passed && failed.actual==c.expected && failed.failedStep==failed.steps.size());
    }
    c.keys=L"{Rank}{Pick:missing}";
    auto missing=run(lex,c,true);
    CHECK(!missing.passed && missing.failedStep==2 && missing.steps.size()==2 &&
          missing.steps[0].preview==missing.steps[1].preview);
}
void failedOperations(const Lexicon& lex) {
    // A matching document alone cannot pass a script that failed an
    // operation. No action following the failed step should be executed.
    Case c{};
    c.left=c.expected=L"Before";
    for (auto token:{L"{Word:=missing}",L"{Word:k=}",L"{Word:123=bad}",L"{Word:'k=bad}",
                     L"{Word:k'=bad}",L"{Word:key=no\ttabs}",L"{Pick:}",L"{Pick:missing}"}) {
        c.keys=Text(token)+L"After";
        auto result=run(lex,c,true);
        CHECK(!result.passed && result.actual==c.expected && result.steps.size()==1 &&
              result.steps[0].action==L"Unavailable" && result.detail.starts_with(L"Step 1 "));
    }
    c.keys=L"{Word:"+Text(ReadingLimit+1,L'a')+L"=long}";
    CHECK(!run(lex,c).passed);
    c.keys=L"{Word:key="+Text(121,L'x')+L"}";
    CHECK(!run(lex,c).passed);
    for (auto token:{L"{Dictate:en}",L"{Dictate:fr:hello}",L"{Dictate:auto: }",L"{Dictate:ja:}",
                     L"{Dictate:en:one\ntwo}",L"{Dictate:spell:?}",L"{Listen:0}",L"{Listen:x}",
                     L"{Listen:1:2}",L"{AcceptVoice}",L"{Final:1:auto:speech}"}) {
        c.keys=Text(token)+L"After";
        auto result=run(lex,c,true);
        CHECK(!result.passed && result.actual==c.left && result.failedStep==1);
    }
    for (auto sequence:{L"{Listen:1}",L"{CancelVoice}{Listen:1}",L"{Listen:2}",L"{Partial:1:}",L"{Partial:1:a\nb}",
                        L"{Partial:1:part}{AcceptVoice}",L"{Final:1:en:hello}{CancelVoice}{AcceptVoice}",
                        L"{Final:2:auto:new}",L"{Final:1:fr:bonjour}",L"{Preview:unexpected}"}) {
        c.keys=L"{Listen:1}"+Text(sequence);
        auto result=run(lex,c,true);
        CHECK(!result.passed && result.actual==c.left && result.failedStep==actions(c.keys).size());
    }
    c.keys=L"{dIcTaTe:EN:at 3:30}";
    c.expected=L"Before at 3:30.";
    CHECK(run(lex,c).passed);
    for (auto mode:{Mode::incognito,Mode::literal}) {
        c.options.mode=mode;
        auto result=run(lex,c,true);
        CHECK(!result.passed && result.actual==c.left && result.failedStep==1 && c.redacted());
    }
    c.options.mode=Mode::writing;
    c.selected=Text(SelectionLimit+1,L'x');
    auto oversized=run(lex,c,true);
    CHECK(!oversized.passed && oversized.actual==c.left+c.selected && c.redacted());
    c.selected.clear();
    c.policy.sensitive=true;
    for (auto operation:{L"{Word:key=private}",L"{Rank}",L"{Pick:private}",L"{Blur}",
                         L"{Caret:0}",L"{Select:0:1}",L"{At:7:0}",L"{NoPanel}",
                         L"{Expect:private}",L"{Ghost:private}",L"{Choice:private}",L"{Dictate:en:private}",
                         L"{Listen:1}",L"{Partial:1:hidden}",L"{Final:1:auto:hidden}",L"{Preview:}",
                         L"{CancelVoice}",L"{AcceptVoice}"}) {
        c.keys=L"!"+Text(operation)+L"After";
        auto result=run(lex,c,true);
        CHECK(!result.passed && result.actual==L"Before!" && result.steps.size()==2 &&
              result.detail==L"Step 2 could not run");
        for (const auto& step:result.steps)
            CHECK(step.text.empty() && step.key==L"Hidden" && !step.selection && step.preview.empty());
    }
}
}
int wmain(int argc,wchar_t** argv) {
    bool peopleOnly=false;
#if MORI_WITH_LLM
    bool model=false;
#endif
    for (int i=1;i<argc;++i) {
        if (View(argv[i])==L"--people" && !peopleOnly) peopleOnly=true;
#if MORI_WITH_LLM
        else if (View(argv[i])==L"--model" && !model) model=true;
#endif
        else return 2;
    }
#if MORI_WITH_LLM
    if (model && !assist::available()) {std::puts("Local model unavailable");return 77;}
#endif
    const auto lex=embedded();
    const auto& catalog=cases();
    checkCatalog(catalog);
    failedOperations(lex);
    scriptedEdits(lex);
    size_t passed=0,executed=0;
    for (const auto& c:catalog) {
        if (peopleOnly && c.group!=L"People") continue;
        ++executed;
        const auto result=run(lex,c,true);
        const auto fast=run(lex,c);
        CHECK(fast.steps.empty() && fast.passed==result.passed && fast.actual==result.actual &&
              fast.detail==result.detail && !fast.failedStep && !result.failedStep);
        CHECK(result.steps.size()==actions(c.keys).size());
        CHECK(c.policy.sensitive || (!result.steps.empty() && result.steps.back().text==result.actual));
        CHECK(std::all_of(result.steps.begin(),result.steps.end(),[&](const Step& step) {
            return step.us>=0 && !step.key.empty() && !step.action.empty() &&
                   (c.policy.sensitive ? step.text.empty() && step.key==L"Hidden" && !step.selection && step.preview.empty() :
                       step.selection && step.selection->start+step.selection->length<=step.text.size());
        }));
        if (!result.passed) {
            ++failures;
            print(c.title); print(L" · ");print(result.detail);
            if (!c.policy.sensitive) { print(L" · expected [");print(c.expected);print(L"] got [");print(result.actual);print(L"]"); }
            std::puts("");
        } else ++passed;
    }
    auto script=actions(L"{{F6}{TAB}{Backspace}{Pick:AbC}{Word:abc=新}{F9}{?}");
    CHECK(script.size()==12);
    CHECK(script.size()>=9 && script[0].event.ch==L'{' && script[3].event.ch==L'}' &&
          script[4].event.key==Key::tab && script[5].event.key==Key::backspace &&
          script[6].op==Op::pick && script[6].argument==L"AbC" &&
          script[7].op==Op::word && script[7].argument==L"abc=新" &&
          script[8].event.key==Key::review);
    Case bad{};
    bad.keys=L"{Pick:missing}";
    auto result=run(lex,bad,true);
    CHECK(!result.passed && !result.detail.empty() && result.steps.size()==1);
    bad.keys=L"{Word:key}";
    CHECK(!run(lex,bad).passed);
    bad.keys=L"abcdefg{Rank}";
    bad.expected=L"abcdefg";
    CHECK(!run(lex,bad).passed);
    Case custom{};
    custom.left=L"At the edge · ";
    custom.selected=L"🌱";
    custom.right=L" next";
    custom.keys=L"(";
    custom.expected=L"At the edge · (🌱) next";
    CHECK(run(lex,custom).passed);
    custom={};
    custom.keys=L"{Word:abc=first}{Word:abc=second}abc!";
    custom.expected=L"second!";
    CHECK(run(lex,custom).passed);
    custom.options.mode=Mode::incognito;
    CHECK(!run(lex,custom).passed);
    bad.keys=L"same";
    bad.expected=L"sane";
    CHECK(!run(lex,bad).passed && run(lex,bad).detail.ends_with(L"3"));
    bad.keys=L"abc";
    bad.expected=L"abc";
    bad.policy.sensitive=true;
    auto hidden=run(lex,bad,true);
    CHECK(hidden.passed && hidden.steps.size()==3 && hidden.steps.front().text.empty());
    bad.keys=L"{Word:key=blocked}";
    CHECK(!run(lex,bad).passed);
    std::printf("%zu/%zu synthetic playground cases matched, %d failures\n",passed,executed,failures);
#if MORI_WITH_LLM
    const auto trials=trialCases();
    CHECK(peopleTrialStart()>=52 && trials.size()>=peopleTrialStart()+15);
    Buffer allowed(lex);
    Options autoHints;autoHints.assist.enabled=true;autoHints.assist.manual=false;
    allowed.session.configure(autoHints);
    allowed.before=L"river hashi";
    CHECK(allowed.session.hint(allowed.panel().generation,L"橋",L" now"));
    std::atomic_bool stop=false;
    std::vector<std::optional<TrialResult>> results(trials.size());
    const size_t first=peopleOnly ? peopleTrialStart() : 0;
    size_t hiddenCount=0,delayed=0,reviewed=0,generated=0,replies=0;
    for (size_t i=first;i<trials.size();++i) {
        const auto& test=trials[i];
        auto row=runTrial(lex,test,0,model,stop);
        if (model && row.generated && !test.redacted()) {
            ++generated;
            print(test.title);
            std::printf("  %.1f ms / %.1f ms\n",row.firstUs/1000,row.repeatUs/1000);
        }
        if (!row.passed) {
            ++failures;
            print(test.title);print(L" · ");print(row.status);
            if (!test.redacted()) {
                print(L" · proposed [");print(row.proposal);
                if (!test.required.empty()) {print(L"] required [");print(test.required);}
                else {print(L"] expected [");print(test.expected);}
                print(L"]");
            }
            std::puts("");
        }
        if (test.action==assist::Action::reply) {
            ++replies;
            if (peopleOnly && model) {print(test.title);print(L" · ");print(row.proposal);std::puts("");}
            const Text message=Text(test.left)+Text(test.selection);
            CHECK(row.context==L"["+Text(test.selection)+L"]" && row.target==test.selection);
            CHECK(row.baseline==message+Text(test.right));
            CHECK(row.accepted==message+row.proposal+Text(test.right));
            CHECK(model ? row.generated && !row.proposal.empty() :
                row.proposal.empty() && row.alternatives.empty() && row.accepted==row.baseline);
        }
        if (test.redacted()) {
            ++hiddenCount;
            CHECK(row.context.empty() && row.target.empty() && row.accepted.empty() && row.alternatives.empty());
            row.accepted=row.baseline=row.target=row.context=row.proposal=L"PRIVATE EXCERPT";
            row.alternatives={L"PRIVATE EXCERPT"};
        }
        if (row.cancelUs>0) {
            ++delayed;
            CHECK(row.delayMs>=20 && row.typingP99>0);
        }
        if (row.firstUs>0) {
            ++reviewed;
            CHECK(row.repeatUs>0 && row.beforeKiB>0 && row.idleKiB>0);
        }
        results[i]=std::move(row);
    }
    CHECK(replies>=3 && reviewed>=12);
    if (!peopleOnly) CHECK(hiddenCount>=3 && delayed>=7);
    if (model) CHECK(generated>=(peopleOnly?3u:12u));
    auto json=exportTrials(results);
    CHECK(json.find("PRIVATE EXCERPT")==std::string::npos);
    CHECK(json.find("\"redacted\": true")!=std::string::npos && json.find("\"human_review\": true")!=std::string::npos);
    CHECK(json.find("\"action\": \"Draft a reply\"")!=std::string::npos);
    CHECK(json.find("\"typing_p99_us\"")!=std::string::npos && json.find("\"repeat_us\"")!=std::string::npos);
    CHECK(exportTrials({}).find("\"status\": \"not_run\"")!=std::string::npos);
    stop=true;
    CHECK(!runTrial(lex,trials.front(),500,false,stop).passed);
    std::printf("%zu assistance trials, %d total failures\n",trials.size()-first,failures);
#endif
    return failures ? 1 : 0;
}
