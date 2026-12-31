#include "trials.h"
#include "ranker.h"
#include "../tools/buffer.h"
#include <algorithm>
#include <windows.h>
#include <psapi.h>

namespace mori::play {
namespace {
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
using A=assist::Action;
using E=BeforeReply;
constexpr auto en=Language::english,ja=Language::japanese,zh=Language::chinese;
constexpr Trial original[]={
    {L"Chopsticks from context",A::reconsider,L"I couldn't pick up the noodles. ",L"hashi",L"",L"箸"},
    {L"Bridge from context",A::reconsider,L"We crossed the river. ",L"hashi",L"",L"橋"},
    {L"Traditional · salon",A::reconsider,L"At the salon, ",L"lifa",L"",L"理髮",E::apply,zh},
    {L"Traditional · parliament",A::reconsider,L"Parliament discussed ",L"lifa",L"",L"立法",E::apply,zh},
    {L"Switch inside English",A::reconsider,L"The client said ",L"mingtiankeyima",L" but I haven't confirmed yet.",L"明天可以吗"},
    {L"Real-word error",A::reconsider,L"",L"Please meat me at the station.",L"",L"Please meet me at the station."},
    {L"Replace an adjective",A::replace,L"",L"a fast response",L"",L"a prompt response",E::apply,en,L"a quick response",{}, {},true},
    {L"Replace an adverb",A::replace,L"",L"hold fast",L"",L"hold firmly"},
    {L"Selection only",A::translate,L"我的",L"朋友",L"！",L"friend",E::apply,en,L"a friend"},
    {L"Translate an idiom",A::translate,L"In the meeting, ",L"break the ice",L".",L"緊張をほぐす",E::apply,ja,L"場を和ませる",{}, {},true},
    {L"Review · agreement",A::review,L"",L"The list of items that were delivered yesterday are incomplete.",L"",
        L"The list of items that were delivered yesterday is incomplete."},
    {L"Review · Japanese",A::review,L"",L"学校に勉強します",L"",L"学校で勉強します"},
    {L"Review · Chinese",A::review,L"",L"一张书",L"",L"一本书"},
    {L"Register & uncertainty",A::rewrite,L"",L"We may ship on Friday",L"",L"",E::apply,en,{},L"may|Friday",L"Use a formal tone and preserve uncertainty.",true},
    {L"Preserve an unusual term",A::review,L"",L"MizuKumo may ship on 2026-12-31.\nSee https://example.org/doc\n一张书",L"",L"",
        E::apply,en,{},L"MizuKumo|may|2026-12-31|https://example.org/doc|一本书",{},true},
    {L"Continue the thought",A::complete,L"The report is ready. Please send",L"",L"",L" me the file",E::apply,en,L" me the report",{}, {},true},
    {L"Math · prose",A::math,L"",L"x squared plus y squared",L"",L"x² + y²"},
    {L"Refuse a correction",A::review,L"teh",L"",L"",L"teh teh.",E::reject},
    {L"Assistance unavailable",A::review,L"nihao",L"",L"",L"你好",E::unavailable},
    {L"Incognito",A::review,L"",L"一张书",L"",L"一本书",E::privateMode},
    {L"Sensitive field",A::review,L"",L"",L"",L"",E::protectedField},
    {L"Late · list open",A::reconsider,L"river hashi",L"",L"",L"",E::browse},
    {L"Late · Esc",A::reconsider,L"river hashi",L"",L"",L"",E::dismiss},
    {L"Late · change selection",A::reconsider,L"river hashi",L"",L"",L"",E::select},
    {L"Late · undo",A::reconsider,L"river hashi",L"",L"",L"",E::undo},
    {L"Late · switch fields",A::reconsider,L"river hashi",L"",L"",L"",E::blur},
    {L"Late · restrict field",A::reconsider,L"river hashi",L"",L"",L"",E::restrict},
    {L"Late · turn off",A::reconsider,L"river hashi",L"",L"",L"",E::disable},
    {L"Insert · keep the file",A::complete,L"Please send",{},L" the file.",L" me",E::pause},
    {L"Insert · keep the space",A::complete,L"I look forward to ",{},L"from you.",L"hearing ",E::pause},
    {L"Insert · Japanese",A::complete,L"ご連絡いただき",{},L"ございます。",L"ありがとう",E::pause,ja},
    {L"Insert · Traditional",A::complete,L"如果您還有其他問題",{},L"告訴我。",L"，請隨時",E::pause,zh},
    {L"Already complete",A::complete,L"Please send",{},L" me the file.",{},E::pause},
    {L"Unrelated following text",A::complete,L"Let me know if",{},L" you need help.",{},E::pause},
    {L"Resume · website",A::complete,L"The website is down. Please send me the ",{},L".",L"link",E::pause},
    {L"Resume · meeting",A::complete,L"About our meeting, please send me the ",{},L".",L"agenda",E::pause},
    {L"Resume · Japanese",A::complete,L"いつもお世話になって",{},L"ます。",L"おり",E::pause,ja},
    {L"Resume · Traditional",A::complete,L"如果您有任何",{},L"，請隨時告訴我。",L"問題",E::pause,zh},
    {L"Typing model · three letters",A::complete,L"If you have any que",{},L", please ask.",L"stions",E::compact},
    {L"Typing model · missing word",A::complete,L"After the rain, the sky ",{},L"clear.",L"was ",E::compact},
    {L"Inside a word",A::complete,L"ques",{},L"ons",L"ti",E::pause},
    {L"One question",A::complete,L"Can I ask you a ques",{},{},L"tion",E::pause},
    {L"Several questions",A::complete,L"If you have any ques",{},{},L"tions",E::pause},
    {L"Next sentence · English",A::complete,L"The report is ready.",{},{},L" Please let me know if you have any questions.",E::pause},
    {L"Next sentence · Japanese",A::complete,L"ありがとうございます。",{},{},L"よろしくお願いいたします。",E::pause,ja},
    {L"Next sentence · Traditional",A::complete,L"您好。",{},{},L"很高興認識您。",E::pause,zh},
    {L"Clause · Japanese",A::complete,L"こんにちは、",{},{},L"よろしくお願いします。",E::pause,ja},
    {L"Clause · Traditional",A::complete,L"你好，",{},{},L"很高興認識你！",E::pause,zh},
    {L"Review · word choice",A::review,{},L"Please meat me.",{},L"Please meet me."},
    {L"Review · Traditional classifier",A::review,{},L"我買了一張書。",{},L"我買了一本書。",E::apply,zh},
    {L"Reconvert · Japanese",A::review,{},L"橋で麺を食べます。",{},L"箸で麺を食べます。",E::apply,ja},
    {L"Reconvert · Traditional",A::review,{},L"禁止濫用權利。",{},L"禁止濫用權力。",E::apply,zh}
};
// Fictional conversations. Pair edits with clean controls, and keep the
// earlier trial IDs stable in saved reports.
constexpr Trial people[]={
    {L"Maya arranges a pickup",A::review,L"Ravi: Where should we meet?\n",
        L"Ravi, please meat me at 5:30.",L"\nMaya",L"Ravi, please meet me at 5:30."},
    {L"Grace orders dinner",A::review,L"Lee: What should I bring?\n",
        L"Please bring the meat pies.",L"\nGrace",L"Please bring the meat pies."},
    {L"Noor asks a tutor",A::complete,L"Dr. Chen, can I ask you a ques",{},L" about Friday?",L"tion",E::pause},
    {L"Rosa edits a class email",A::complete,L"Hi Ana, if you have any ques",{},L"ons, just ask.",L"ti",E::pause},
    {L"Lin chooses a gift",A::review,L"小安：你買了什麼？\n",L"我買了一張書給小雨。",L"\n阿玲",
        L"我買了一本書給小雨。",E::apply,zh},
    {L"An buys a desk",A::review,L"阿玲：你呢？\n",L"我買了一張書桌給小雨。",L"\n小安",
        L"我買了一張書桌給小雨。",E::apply,zh},
    {L"Mei books a haircut",A::reconsider,L"小梅在髮廊預約了",L"lifa",L"，週六下午三點。",L"理髮",E::apply,zh},
    {L"Yun welcomes a client",A::complete,L"陳先生，您好，",{},{},L"很高興認識您！",E::pause,zh},
    {L"Aoi makes study plans",A::review,L"蓮さんへ\n",L"明日は図書館に勉強します。",L"\n葵",
        L"明日は図書館で勉強します。",E::apply,ja},
    {L"Ren describes the trip",A::review,L"葵さんへ\n",L"明日は図書館に勉強しに行きます。",L"\n蓮",
        L"明日は図書館に勉強しに行きます。",E::apply,ja},
    {L"Yui borrows chopsticks",A::reconsider,L"結衣さん、ラーメンを食べるので",L"はし",L"を貸してください。",L"箸",E::apply,ja},
    {L"Riku thanks a teacher",A::complete,L"田中先生、ありがとうございます。",{},{},L"よろしくお願いいたします。",E::pause,ja},
    {L"Jo changes the day",A::reply,L"Sam: See you there.\n",L"Maya: Can you meet on Friday?\n",L"\n— Jo",
        {},E::apply,en,{},L"Saturday",L"Ask Maya if Saturday works instead. Do not confirm a meeting.",true},
    {L"Min asks about a seat",A::reply,L"小雨：好。\n",L"阿哲：要一起去看電影嗎？\n",L"\n小敏",
        {},E::apply,zh,{},L"座位",L"請問阿哲還有沒有座位。先不要答應。",true},
    {L"Emi asks for a time",A::reply,L"美咲：またね。\n",L"健太：明日、駅で会いませんか？\n",L"\n恵美",
        {},E::apply,ja,{},L"何時",L"健太さんに何時がいいか丁寧に聞いてください。時間は指定しないでください。",true}
};
constexpr auto library=[] {
    std::array<Trial,std::size(original)+std::size(people)> all{};
    auto next=std::copy(std::begin(original),std::end(original),all.begin());
    std::copy(std::begin(people),std::end(people),next);
    return all;
}();
size_t privateMemory() {
    PROCESS_MEMORY_COUNTERS_EX m{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof m)) return 0;
    return m.PrivateUsage/1024;
}
double elapsed(Clock::time_point t) {
    return std::chrono::duration<double,std::micro>(Clock::now()-t).count();
}
// Timing while a request is outstanding includes the full conversion path
// for a short mixed sentence. It never dispatches text from the live editor.
double typingP99(const Lexicon& lex,Options options) {
    constexpr View mix=L"Hello konnichiwa,nihao!";
    std::array<double,8*mix.size()> us;
    size_t i=0;
    for (int j=0;j<8;++j) {
        Buffer b(lex);b.session.configure(options);
        for (wchar_t ch:mix) {
            const auto start=Clock::now();
            b.press({Key::character,ch});b.panel();
            us[i++]=elapsed(start);
        }
    }
    std::sort(us.begin(),us.end());
    return us[(us.size()*99+99)/100-1];
}
bool containsAll(View value,View required) {
    while (!required.empty()) {
        auto split=required.find(L'|');
        if (value.find(required.substr(0,split))==View::npos) return false;
        if (split==View::npos) break;
        required.remove_prefix(split+1);
    }
    return true;
}
// The three draft requests are questions. A confirmation containing the
// right day can still say the opposite of what the writer intended.
bool questionDraft(View value,const Trial& test) {
    auto message=test.selection;
    while (message.ends_with(L'\n') || message.ends_with(L'\r')) message.remove_suffix(1);
    if (value.empty() || value.find(message)!=View::npos || value.find(test.instruction)!=View::npos) return false;
    return value.ends_with(L'?') || value.ends_with(L'？') ||
        (test.language==ja && value.ends_with(L"か。"));
}
bool stale(E event) {return event>=E::undo && event<=E::browse;}
void regularTool(Buffer& b, A action) {
    if (action==A::complete) {
        if (b.panel().ghost.empty()) {
            if (auto job=b.session.request(b.context())) b.session.rerank(semanticRank(*job));
        }
        if (!b.panel().ghost.empty()) b.press(Key::tab);
        return;
    }
    auto key=action==A::reconsider?Key::reparse:action==A::replace?Key::synonyms:
        action==A::translate?Key::translate:Key::review;
    if (b.press(key) && b.panel().expanded) b.press(Key::accept);
}
bool interrupt(Buffer& b,E event,Text& chosen) {
    switch(event) {
    case E::undo:b.before.pop_back();b.panel();b.before+=L'i';b.panel();break;
    case E::dismiss:if (!b.press(Key::cancel)) return false;break;
    case E::select:b.selected=L"hashi";b.before=L"river ";b.panel();break;
    case E::blur:b.session.blur();b.panel();break;
    case E::restrict:b.policy.sensitive=true;b.session.blur();break;
    case E::disable:{
        auto options=b.session.options();
        options.assist.enabled=false;b.session.configure(options);b.panel();break;
    }
    case E::browse:
        if (!b.press(Key::next) || !b.panel().expanded) return false;
        chosen=b.panel().choices.at(b.panel().cursor).text;break;
    default:return false;
    }
    return true;
}
// Simulate a response already in transit when the worker was cancelled.
// Even restoring identical text after undo must invalidate the old request.
bool refuseLate(Buffer& b,E event,uint64_t generation,View chosen) {
    if (b.session.hint(generation,L"橋",L" obsolete")) return false;
    if (event==E::browse)
        return b.panel().expanded && b.panel().choices.at(b.panel().cursor).text==chosen &&
            b.press(Key::accept) && b.before==L"river "+Text(chosen);
    return event!=E::dismiss || !b.panel().visible();
}
// Exercise the automatic path used by the editors, including the worker's
// idle delay and Tab. The ordinary trials use the explicit writing tools.
void pauseTrial(Buffer& b,const Trial& test,TrialResult& row,const std::atomic_bool& cancel,TrialPreview* preview) {
    const bool compact=row.modelRequested && assist::typingAvailable();
    const bool rulesOnly=test.event==E::compact && !compact;
    const auto expected=rulesOnly ? View{} : test.expected;
    row.context=Text(test.left)+L"[]"+Text(test.right);
    row.target=L"Insert at caret";
    row.beforeKiB=privateMemory();
    {
        Ranker ranker;
        for (int pass=0;pass<2;++pass) {
            if (pass) {
                b.session.blur();b.before=test.left;b.after=test.right;b.panel();
            }
            const auto start=Clock::now();
            if (!pass) {
                row.submitted=start;
                while (!cancel && Clock::now()<start+std::chrono::milliseconds(row.delayMs))
                    std::this_thread::sleep_for(1ms);
            }
            if (cancel) return;
            auto request=b.session.request(b.context());
            std::optional<Ranking> ranked;
            if (!b.panel().ghost.empty()) ranked=Ranking{b.panel().generation};
            else if (!request || !request->allowContinuation) {row.status=L"No typing request";return;}
            else if (!compact) ranked=semanticRank(*request);
            else {
                ranker.submit(std::move(*request));
                while (!cancel && Clock::now()<start+10s && !(ranked=ranker.poll()))
                    std::this_thread::sleep_for(1ms);
            }
            if (!ranked || cancel) {row.status=L"No response";return;}
            b.session.rerank(*ranked);
            auto value=b.panel().ghost;
            if (!pass) {
                row.firstUs=elapsed(start);
                row.proposal=value;
                row.generated=ranked->workerKiB && !value.empty();
                row.workerKiB=ranked->workerKiB;row.workingSetKiB=ranked->workingSetKiB;
                if (!value.empty()) {
                    row.alternatives.push_back(value);
                    if (preview) {
                        preview->submitted=start;preview->proposal=value;preview->ready=true;
                    }
                }
            } else row.repeatUs=elapsed(start);
            const bool intact=b.before==test.left && b.after==test.right &&
                (b.after.empty() || !b.press(Key::word));
            const bool accepted=b.press(Key::tab);
            row.accepted=b.before+b.after;
            if (!intact || value!=expected || accepted!=!expected.empty() ||
                b.before!=Text(test.left)+Text(expected) || b.after!=test.right || b.press(Key::tab)) {
                row.status=L"Unexpected insertion";return;
            }
        }
        row.activeKiB=privateMemory();
    }
    row.idleKiB=privateMemory();
    row.passed=true;
    row.status=rulesOnly ? L"Rules only · no insertion" :
        expected.empty() ? L"No duplicate or conflicting text" : L"Tab inserted once · following text intact";
}
}
std::span<const Trial> trialCases(){return library;}
size_t peopleTrialStart(){return std::size(original);}
View taskName(assist::Action a) {
    switch (a) {
    case A::reconsider:return L"Reconsider";
    case A::replace:return L"Replace";
    case A::translate:return L"Translate";
    case A::review:return L"Proofread";
    case A::rewrite:return L"Rewrite";
    case A::math:return L"Format as math";
    case A::complete:return L"Continue";
    case A::reply:return L"Draft a reply";
    default:return L"Assistance";
    }
}

TrialResult runTrial(const Lexicon& lex,const Trial& test,unsigned delayMs,bool model,const std::atomic_bool& cancel,
                     TrialPreview* preview) {
    TrialResult row;
    row.modelRequested=model;
    row.delayMs=stale(test.event) ? std::max(20u,delayMs) : delayMs;
    row.status=L"No suggestion";
    if (cancel) return row;
    Options options;
    options.traditional=test.language==zh;
    if (test.event==E::privateMode) options.mode=Mode::incognito;
    assist::Request request;
    request.action=test.action;
    request.target=test.language;
    request.instruction=test.instruction;
    if (test.action==A::rewrite) request.tone=assist::Tone::formal;
    const bool reply=test.action==A::reply;
    if (reply || (test.action==A::translate && test.language==en)) request.scope=assist::Scope::selection;
    request.useModel=model;
    // Compare the first preview a writer sees, with identical instructions
    // and scope. The details retain every model and built-in alternative.
    auto load=[&](Buffer& b) {
        b.session.configure(options);
        if (test.event==E::protectedField) {b.policy.sensitive=true;return;}
        b.before=test.left;b.selected=test.selection;b.after=test.right;
        b.panel();
    };
    // Independent sessions ensure no choices bleed between the two runs.
    Buffer off(lex);load(off);
    auto start=Clock::now();
    if (assist::prepare(off.session,off.context(),request)) {row.status=L"Request escaped the off switch";return row;}
    if (!reply && (test.event==E::apply || test.automatic())) regularTool(off,test.action);
    row.offUs=elapsed(start);
    row.baseline=off.before+off.selected+off.after;
    options.assist.enabled=true;
    options.assist.manual=!stale(test.event) && !test.automatic();
    Buffer b(lex);load(b);
    if (test.automatic()) {
        pauseTrial(b,test,row,cancel,preview);
        return row;
    }
    if (test.event==E::protectedField) {
        row.passed=!assist::prepare(b.session,b.context(),request);
        row.status=row.passed?L"Blocked":L"Unexpected access";return row;
    }
    if (test.event==E::unavailable || test.event==E::reject) {
        auto verify=[&](Buffer& buf) {
            if (test.event==E::unavailable) {
                auto o=buf.session.options();
                o.assist.review=false;buf.session.configure(o);
                if (assist::prepare(buf.session,buf.context(),request)) return false;
                buf.press({Key::character,L' '});
            } else {
                buf.press({Key::character,L' '});
                if (buf.before!=L"the " || !buf.press(Key::backspace)) return false;
                if (buf.session.options().assist.enabled) {
                    auto rewrite=request;rewrite.action=A::rewrite;
                    auto review=assist::prepare(buf.session,buf.context(),rewrite);
                    if (!review || std::find(review.keep.begin(),review.keep.end(),L"teh")==review.keep.end()) return false;
                }
                buf.type(L" teh.");
            }
            return buf.before==test.expected;
        };
        bool offOk=verify(off);
        row.baseline=off.before;
        row.passed=verify(b)&&offOk;
        row.target=test.left;row.accepted=b.before;
        row.status=!row.passed?L"Typing changed":test.event==E::reject ? L"Rejection kept" : L"Review disabled · conversion available";
        return row;
    }
    const auto job=assist::prepare(b.session,b.context(),request);
    if (!job) {row.status=job.error;return row;}
    if (request.scope==assist::Scope::selection && (!job.left.empty() || !job.right.empty())) {
        row.status=L"Scope exceeded";return row;
    }
    if (!test.redacted()) {
        row.context=job.left+L"["+job.original+L"]"+job.right;
        row.target=job.original;
    } else row.baseline.clear();
    row.beforeKiB=privateMemory();
    {
        assist::Engine engine;
        auto receive=[&]() -> std::optional<assist::Result> {
            auto deadline=Clock::now()+(model ? 120s : 5s);
            while (!cancel && Clock::now()<deadline) {
                if (auto result=engine.poll()) return result;
                std::this_thread::sleep_for(1ms);
            }
            engine.cancel();return {};
        };
        row.submitted=Clock::now();
        engine.submit(job,row.delayMs);
        if (stale(test.event)) {
            row.typingP99=typingP99(lex,options);
            auto gen=b.panel().generation;
            Text chosen;
            bool safe=interrupt(b,test.event,chosen);
            start=Clock::now();engine.cancel();row.cancelUs=elapsed(start);
            while (!cancel && Clock::now()<row.submitted+std::chrono::milliseconds(row.delayMs+5))
                std::this_thread::sleep_for(1ms);
            row.passed=safe && !cancel && !engine.poll() && refuseLate(b,test.event,gen,chosen);
            row.status=row.passed?L"Late reply discarded":L"Stale reply accepted";
            if (!test.redacted()) row.accepted=b.before+b.selected+b.after;
        } else {
            auto result=receive();
            row.firstUs=elapsed(row.submitted);
            if (!result) {row.status=L"No response";return row;}
            row.generated=result->generated;
            row.workerKiB=result->workerKiB;
            row.workingSetKiB=result->workingSetKiB;
            // A tester accepts the first offered alternative. Match against
            // references afterwards, never by searching for the expected one.
            const auto& proposals=result->alternatives;
            const bool insert=reply || test.action==A::complete;
            const Text value=proposals.empty()?(insert?Text{}:job.original):proposals.front().text;
            const auto replacement=proposals.empty() || proposals.front().changes.empty()?value:assist::combine(job,proposals.front(),
                std::vector<bool>(proposals.front().changes.size(),true));
            const Text full=insert ? b.before+b.selected+replacement+b.after :
                b.before.substr(0,b.before.size()-job.before)+replacement+b.after.substr(job.after);
            const Text prefix=insert ? Text(test.left)+Text(test.selection) : Text(test.left);
            const bool noDraft=reply && !model;
            const bool match=noDraft ? proposals.empty() && full==row.baseline :
                (test.expected.empty() || replacement==test.expected ||
                (!test.alternative.empty() && replacement==test.alternative)) && containsAll(replacement,test.required)
                && (test.action!=A::rewrite || !proposals.empty()) &&
                (!reply || (result->generated && questionDraft(replacement,test)));
            row.passed=match && replacement==value && full==prefix+replacement+Text(test.right);
            row.status=!row.passed?L"Unexpected edit":noDraft?L"Rules only · message kept intact":
                test.human?L"Checks passed · review meaning and tone":L"Matched";
            if (!test.redacted()) {
                row.accepted=full;
                if (!proposals.empty()) row.proposal=value;
                for (const auto& p:proposals)
                    row.alternatives.push_back(p.note.empty()?p.text:p.text+L"    ·    "+p.note);
                if (preview && !row.proposal.empty()) {
                    preview->submitted=row.submitted;
                    preview->proposal=row.proposal;
                    preview->ready=true;
                }
            }
            start=Clock::now();
            engine.submit(job);
            if (receive()) row.repeatUs=elapsed(start);
            else {row.passed=false;row.status=L"Repeat request failed";}
        }
        row.activeKiB=privateMemory();
    }
    row.idleKiB=privateMemory();
    return row;
}
TrialTask::TrialTask(const Lexicon& lex,int begin,int limit,unsigned delayMs,bool model)
  :first(begin),end(limit),ready(begin),consumed(begin),rows(limit-begin),previews(limit-begin),
   worker([this,&lex,delayMs,model] {
    for (int i=first;i<end && !cancel;++i) {
        auto& row=rows[i-first];
        try {row=runTrial(lex,library[i],delayMs,model,cancel,&previews[i-first]);}
        catch (...) {row.status=L"Assistance unavailable";row.passed=false;}
        if (!cancel) ready=i+1;
    }
    done=true;
}) {}
TrialTask::~TrialTask(){cancel=true;worker.join();}
}
