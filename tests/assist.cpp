#include "assist_internal.h"
#include "resource.h"
#include "../tools/buffer.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>

namespace {
using namespace mori;
using namespace mori::assist;
using namespace std::chrono_literals;
using A=Action;
constexpr auto en=Language::english,ja=Language::japanese,zh=Language::chinese;
int checks=0, failures=0;
#define CHECK(expr) do {++checks;if (!(expr)) {++failures;std::printf("FAIL assist.cpp:%d  %s\n",__LINE__,#expr);}} while(false)

Options enabled(bool automatic=false) {
    Options o;
    o.assist.enabled=true;
    o.assist.manual=!automatic;
    return o;
}
Request offline(Action action,Scope scope=Scope::selection) {
    Request r;
    r.action=action;r.scope=scope;r.useModel=false;
    return r;
}
Job selected(const Session& s,View text,Action action) {
    return prepare(s,{{},text,{}},offline(action));
}
Text first(const Result& r) {return r.alternatives.empty()?Text{}:r.alternatives.front().text;}
bool offers(const Result& r,View text) {
    return std::any_of(r.alternatives.begin(),r.alternatives.end(),[&](const Alternative& a){return a.text==text;});
}

void gates(const Lexicon& lex) {
    Session s(lex);
    const Context context{L"private left",L"一张书",L"private right"};
    auto review=offline(A::review,Scope::nearby);
    CHECK(!s.options().assist.enabled);
    CHECK(!prepare(s,context,review));
    auto o=enabled();
    s.configure(o);
    for (Policy p:{Policy{true},Policy{false,true},Policy{false,false,true},
                   Policy{false,false,false,true},Policy{false,false,false,false,true}}) {
        auto blocked=context;blocked.policy=p;
        auto job=prepare(s,blocked,review);
        CHECK(!job && !job.error.empty());
        CHECK(job.original.empty() && job.left.empty() && job.right.empty() && job.styles.empty());
        CHECK(job.readings.choices.empty() && suggest(job).alternatives.empty());
    }
    // Each independent switch must leave the other four groups usable.
    struct Group {bool Assistance::* option;std::vector<Action> commands;};
    const Group groups[]={
        {&Assistance::ordering,{A::reconsider,A::english,A::japanese,A::chinese}},
        {&Assistance::completion,{A::complete}},
        {&Assistance::review,{A::review,A::typography}},
        {&Assistance::rewrite,{A::rewrite,A::replace,A::math,A::symbol,A::reply}},
        {&Assistance::translation,{A::translate,A::explain}}
    };
    for (auto& group:groups) {
        auto disabled=o;disabled.assist.*(group.option)=false;
        for (auto& other:groups) for (auto action:other.commands)
            CHECK(allowed(disabled,action)==(&other!=&group));
    }
    o.mode=Mode::literal;s.configure(o);
    CHECK(!prepare(s,context,review));
    o.mode=Mode::code;s.configure(o);
    CHECK(first(suggest(prepare(s,context,review)))==L"一本书");
    Context code{L"river hashi",{},{}};
    auto generation=s.observe(code).generation;
    CHECK(!s.request(code) && !s.hint(generation,L"橋",L" outside"));
    s.configure(enabled());
    generation=s.observe(code).generation;
    CHECK(!s.hint(generation,L"橋",L" outside"));
    auto manual=s.request(code);
    CHECK(!manual || !manual->assist.enabled);
    CHECK(!s.panel().assisted);
    auto reply=offline(A::reply);
    reply.instruction=L" \r\n\t";CHECK(!prepare(s,context,reply));
    reply.instruction=L"Ask about the delivery date.";
    const auto job=prepare(s,context,reply);
    CHECK(job && job.left.empty() && job.right.empty() && !job.request.useModel);
    reply.instruction.assign(1025,L'x');CHECK(!prepare(s,context,reply));
    reply.instruction.assign(1,wchar_t(0xd800));CHECK(!prepare(s,context,reply));
}

void scopes(const Lexicon& lex) {
    Session s(lex);s.configure(enabled());
    const Context word{L"我的",L"朋友",L"！",{},3};
    const auto only=prepare(s,word,offline(A::translate));
    CHECK(only && only.original==L"朋友" && only.left.empty() && only.right.empty());
    CHECK(only.before==0 && only.after==0 && first(suggest(only))==L"friend");
    CHECK(!prepare(s,{word.left,{},word.right},offline(A::translate)));
    const auto ending=prepare(s,{L"我的朋友",{},L"！"},offline(A::translate,Scope::nearby));
    CHECK(ending && ending.original==L"朋友" && ending.before==2 && ending.after==0 && ending.left==L"我的");
    auto nearby=offline(A::review,Scope::nearby);
    Text left=Text(100,L'x')+L"🌿"+Text(LeftLimit-1,L'a');
    Text right=Text(RightLimit-1,L'b')+L"🌿"+Text(100,L'y');
    auto job=prepare(s,{left,L"一张书",right},nearby);
    CHECK(job && job.left==Text(LeftLimit-1,L'a') && job.right==Text(RightLimit-1,L'b'));
    CHECK(!prepare(s,{left,{},right,{},left.size()+1},nearby));
    auto sentence=offline(A::review,Scope::sentence);
    auto paragraph=offline(A::review,Scope::paragraph);
    Context passage{L"First.\r\nEarlier.  Please ",L"meat",L" me tomorrow! Next.\r\nLater."};
    job=prepare(s,passage,sentence);
    CHECK(job && job.before==7 && job.after==13 && job.original==L"Please meat me tomorrow!");
    CHECK(job.left.empty() && job.right.empty());
    CHECK(first(suggest(job))==L"Please meet me tomorrow!");
    job=prepare(s,passage,paragraph);
    CHECK(job && job.original==L"Earlier.  Please meat me tomorrow! Next.");
    CHECK(job.before+job.after+passage.selected.size()==job.original.size());
    job=prepare(s,{L"昨日。学校",L"に",L"勉強します。次の文です。"},sentence);
    CHECK(job && job.original==L"学校に勉強します。" && first(suggest(job))==L"学校で勉強します。");
    CHECK(!prepare(s,{L"truncated",L"word",L".",{},500},sentence));
    CHECK(!prepare(s,{L"\r",L"word",Text(PassageLimit,L'x')},paragraph));
    Context draft{L"Before. Please send",{},L" the file. Next.\r\nLater."};
    job=prepare(s,draft,offline(A::complete,Scope::sentence));
    CHECK(job && job.original==L"Please send" && job.right==L" the file." && job.before==11 && !job.after);
    CHECK(first(suggest(job))==L" me");
    job=prepare(s,draft,offline(A::complete,Scope::paragraph));
    CHECK(job && job.original==draft.left && job.right==L" the file. Next." && !job.after);
    CHECK(first(suggest(job))==L" me");
    CHECK(!prepare(s,{{},{},L"Following text."},offline(A::complete,Scope::sentence)));
    CHECK(!selected(s,L"",A::review));
    CHECK(!selected(s,Text(1,wchar_t(0xd800)),A::review));
    CHECK(!selected(s,Text(1,wchar_t(0xdc00)),A::review));
    CHECK(!selected(s,Text(L"abc\0def",7),A::review));
    auto full=Text(PassageLimit-2,L'文')+L"🌿";
    CHECK(selected(s,full,A::review));
    auto tooLong=selected(s,full+L"x",A::review);
    CHECK(!tooLong && !tooLong.error.empty() && tooLong.original.empty());
    CHECK(!s.observe({{},full,{}}).visible());
}

void readings(const Lexicon& lex) {
    Session s(lex);
    auto o=enabled();s.configure(o);
    auto read=[&](View left,View text,View right={}) {
        return suggest(prepare(s,{left,text,right},offline(A::reconsider,Scope::nearby)));
    };
    auto alternatives=read(L"",L"hashi");
    CHECK(offers(alternatives,L"箸") && offers(alternatives,L"橋") && offers(alternatives,L"端"));
    CHECK(first(read(L"I couldn't pick up the noodles. ",L"hashi"))==L"箸");
    CHECK(first(read(L"",L"hashi",L" across the river"))==L"橋");
    CHECK(first(read(L"At the edge of the table ",L"hashi"))==L"端");
    CHECK(first(read(L"The client said ",L"mingtiankeyima",L" but I haven't confirmed yet."))==L"明天可以吗");
    CHECK(first(read(L"",L"Please meat me at the station."))==L"Please meet me at the station.");
    CHECK(offers(suggest(selected(s,L"gakkou",A::japanese)),L"学校"));
    CHECK(offers(suggest(selected(s,L"computr",A::english)),L"computer"));
    o.traditional=true;s.configure(o);
    CHECK(first(read(L"At the salon ",L"lifa"))==L"理髮");
    CHECK(first(read(L"Parliament discussed ",L"lifa"))==L"立法");
    o.zhuyin=true;o.traditional=false;s.configure(o);
    CHECK(!offers(suggest(selected(s,L"nihao",A::chinese)),L"你好"));
    for (auto keys:{L"su3cl3",L"ㄋㄧˇㄏㄠˇ"}) {
        const auto job=selected(s,keys,A::chinese);
        const auto result=suggest(job);
        CHECK(job.original==keys && job.readings.phonetic==L"ㄋㄧˇㄏㄠˇ");
        CHECK(first(result)==L"你好" && result.alternatives.front().note.find(job.readings.phonetic)!=Text::npos);
    }
    constexpr View tones[]={L"ㄇㄚˉ",L"a86",L"a83",L"a84",L"a87"};
    constexpr View ma[]={L"妈",L"麻",L"马",L"骂",L"吗"};
    for (size_t i=0;i<std::size(tones);++i) {
        auto out=suggest(selected(s,tones[i],A::chinese));
        for (size_t j=0;j<std::size(ma);++j) CHECK(offers(out,ma[j])==(i==j));
    }
    o.traditional=true;o.hongKong=true;s.configure(o);
    CHECK(first(suggest(selected(s,L"ㄌㄧˇㄇㄧㄢˋ",A::chinese)))==L"裏面");
    auto meaning=first(suggest(selected(s,L"手紙",A::explain)));
    CHECK(meaning.find(L"ㄕㄡˇ")!=Text::npos && meaning.find(L"てがみ")!=Text::npos);
}

void wording(const Lexicon& lex) {
    Session s(lex);s.configure(enabled());
    auto replace=offline(A::replace,Scope::nearby);
    CHECK(first(suggest(prepare(s,{L"hold ",L"fast",L"."},replace)))==L"firmly");
    auto phrase=prepare(s,{L"a ",L"fast",L" response"},replace);
    CHECK(first(suggest(phrase))==L"prompt");
    phrase.request.version=1;
    CHECK(first(suggest(phrase))==L"quick");
    auto explain=first(suggest(selected(s,L"手紙",A::explain)));
    for (View word:{L"てがみ",L"letter",L"shǒuzhǐ",L"toilet paper"}) CHECK(explain.find(word)!=Text::npos);
    auto translate=offline(A::translate);
    translate.target=ja;
    auto to=[&](View source){return first(suggest(prepare(s,{{},source,{}},translate)));};
    CHECK(to(L"break the ice")==L"緊張をほぐす");
    translate.literal=true;CHECK(to(L"break the ice")==L"氷を割る");
    translate.literal=false;translate.target=zh;CHECK(to(L"break the ice")==L"打破僵局");
    translate.target=en;CHECK(to(L"打破僵局")==L"break the ice");
    translate.target=ja;translate.tone=Tone::casual;CHECK(to(L"thank you")==L"ありがとう");
    translate.tone=Tone::formal;CHECK(to(L"thank you")==L"ありがとうございます");
    auto rewrite=offline(A::rewrite);rewrite.tone=Tone::polite;
    CHECK(first(suggest(prepare(s,{{},L"金曜日までに送ってください",{}},rewrite)))==L"金曜日までにお送りいただけますか");
    rewrite.tone=Tone::formal;
    auto formal=first(suggest(prepare(s,{{},L"We may ship on Friday",{}},rewrite)));
    CHECK(!formal.empty() && formal.find(L"may")!=Text::npos && formal.find(L"Friday")!=Text::npos);
    for (auto description:{L"less than or equal to",L"小なりイコール",L"小于等于"}) {
        const auto result=suggest(selected(s,description,A::symbol));
        CHECK(first(result)==L"≤" && !result.alternatives.front().note.empty());
    }
    CHECK(first(suggest(selected(s,L"approximately equal",A::symbol)))==L"≈");
    for (auto word:{L"rocket",L"ロケット",L"火箭"})
        CHECK(first(suggest(selected(s,word,A::symbol)))==L"🚀");
    CHECK(first(suggest(selected(s,L"identical to",A::symbol)))==L"≡");
    CHECK(first(suggest(selected(s,L"(x squared plus y squared) times z",A::math)))==L"(x² + y²) × z");
    CHECK(first(suggest(selected(s,L"x^-12 + y_10 = z^n",A::math)))==L"x⁻¹² + y₁₀ = zⁿ");
    CHECK(first(suggest(selected(s,L"x的平方加上y的平方",A::math)))==L"x² + y²");
    CHECK(suggest(selected(s,L"const a = x^2",A::math)).alternatives.empty());
    const Text protectedLines=L"\r\nhttps://example.net/a?x=3  v2.1\r\nconst x = 1;  // 4.2 kg";
    auto typography=selected(s,L"Ａ  \"keep  spacing\""+protectedLines,A::typography);
    CHECK(first(suggest(typography))==L"A “keep  spacing”"+protectedLines);
    CHECK(first(suggest(selected(s,L"你好,世界!",A::typography)))==L"你好，世界！");
}

void writingStyles(const Lexicon& lex) {
    Session session(lex);
    auto options=enabled();
    session.configure(options);
    auto rewrite=offline(A::rewrite);
    auto request=[&](View original){return suggest(prepare(session,{{},original,{}},rewrite));};
    constexpr View draft=L"Please send the file.";
    const auto choices=request(draft);
    constexpr std::pair<Tone,View> versions[]={
        {Tone::concise,L"Send the file."},{Tone::professional,L"Would you please send the file?"},
        {Tone::friendly,L"Can you send the file?"},{Tone::natural,L"Would you mind sending the file?"}
    };
    for (auto [tone,value]:versions) {
        CHECK(offers(choices,value));
        rewrite.tone=tone;
        auto result=request(draft);
        CHECK(first(result)==value && result.alternatives.front().tone==tone);
    }
    CHECK(offers(request(L"請確認檔案。"),L"可以確認檔案嗎？"));
    CHECK(offers(request(L"請確認檔案！"),L"可以確認檔案嗎？"));
    CHECK(offers(request(L"请确认文件吗？"),L"可以确认文件吗？"));
    CHECK(offers(request(L"Please help."),L"Would you mind helping?"));
    CHECK(offers(request(L"資料を送ってください。"),L"資料をお送りいただけますか。"));
    CHECK(offers(request(L"資料を送ってください。"),L"資料を送ってね。"));
    rewrite.tone=Tone(255);
    CHECK(request(draft).alternatives.empty());
    learnTone(session,Tone::friendly);
    CHECK(preferredTone(session)==Tone::neutral);
    learnTone(session,Tone::friendly);
    CHECK(preferredTone(session)==Tone::friendly);
    CHECK(initialTone(session,A::rewrite,ja)==Tone::friendly);
    CHECK(initialTone(session,A::translate,ja)==Tone::neutral);
    CHECK(initialTone(session,A::complete,en)==Tone::neutral);
    learnTone(session,Tone::natural);learnTone(session,Tone::natural);
    CHECK(preferredTone(session)==Tone::neutral);
    learnTone(session,Tone::natural);
    CHECK(preferredTone(session)==Tone::natural);
    session.forgetWords();
    CHECK(preferredTone(session)==Tone::neutral);
    CHECK(initialTone(session,A::rewrite,ja)==Tone::polite);
    for (auto mode:{Mode::incognito,Mode::writing}) {
        options.mode=mode;options.assist.pauseLearning=mode==Mode::writing;
        session.configure(options);
        learnTone(session,Tone::professional);learnTone(session,Tone::professional);
        CHECK(preferredTone(session)==Tone::neutral);
    }
    options=enabled();
    options.models.backend=Backend::rules;
    session.configure(options);
    auto translate=offline(A::translate,Scope::nearby);translate.target=ja;
    translate.useModel=true; // The profile overrides explicit generation.
    auto job=prepare(session,{L"the river ",L"bank",{}},translate);
    auto output=suggest(job);
    CHECK(!output.generated && first(output)==L"川岸" && offers(output,L"銀行"));
    translate.scope=Scope::selection;
    CHECK(first(suggest(prepare(session,{L"the river ",L"bank",{}},translate)))==L"銀行");
    CHECK(first(suggest(prepare(session,{{},L"Please update Python.",{}},translate)))==L"Pythonを更新してください。");
    CHECK(first(suggest(prepare(session,{{},L"please update Python.",{}},translate)))==L"Pythonを更新してください。");
    CHECK(first(suggest(prepare(session,{{},L"When in Rome",{}},translate)))==L"郷に入っては郷に従え");
    CHECK(first(suggest(prepare(session,{{},L"達成共識",{}},translate)))==L"認識が一致している");
    CHECK(first(suggest(selected(session,L"資料庫",A::explain))).starts_with(L"database · Japanese データベース"));
    CHECK(first(suggest(prepare(session,{{},L"a piece of cake",{}},translate)))==L"朝飯前");
    translate.literal=true;
    CHECK(first(suggest(prepare(session,{{},L"a piece of cake",{}},translate)))==L"ケーキ一切れ");
    translate.literal=false;
    CHECK(session.setStyle({StyleKind::translate,L"release notes",L"リリースノート",{},ja}));
    CHECK(first(suggest(prepare(session,{{},L"Please review the release notes.",{}},translate)))==
          L"リリースノートを確認してください。");
    translate.scope=Scope::nearby;
    translate.target=zh;
    CHECK(first(suggest(prepare(session,{L"A TCP ",L"port",{}},translate)))==L"端口");
    CHECK(first(suggest(prepare(session,{L"the river ",L"bank",{}},translate)))==L"河岸");
    job=prepare(session,{{},L"Check C++17, Python, OpenAI and foo_bar.",{}},translate);
    CHECK(safeReplacement(job,L"检查 C++17、Python、OpenAI 和 foo_bar。"));
    CHECK(!safeReplacement(job,L"检查 C17、Python、OpenAI 和 foo_bar。"));
    CHECK(!safeReplacement(job,L"检查 C++17、Python、OpenAI 和 foobar。"));
    CHECK(!safeReplacement(job,L"检查 C++17、Python、OpenAI 和 foo_bar、Python。"));
    CHECK(!safeReplacement(job,L"检查 C++17、python、OpenAI 和 foo_bar。"));
    CHECK(!safeReplacement(job,L"检查 C++17、Pythonic、OpenAI 和 foo_bar。"));
    job=prepare(session,{{},L"Update foo_bar and Node.js.",{}},translate);
    CHECK(safeReplacement(job,L"更新 foo_bar 和 Node.js。"));
    CHECK(!safeReplacement(job,L"更新 foo_bar.exe 和 Node.js。"));
    CHECK(!safeReplacement(job,L"更新 foo_bar 和 lib/Node.js。"));
    CHECK(!safeReplacement(job,L"更新 foo_bar 和 Node.js-old。"));
}

void paragraphPrediction(const Lexicon& lex) {
    Buffer b(lex);
    auto o=enabled(true);
    auto predict=[&](View start) {
        b.session.configure(o);
        b.before=start;b.after.clear();
        b.panel();
        if (auto request=b.session.request(b.context())) b.session.rerank(semanticRank(*request));
        return b.panel().ghost;
    };
    constexpr View lines=L"When it starts, check the logs. When it starts, ";
    CHECK(predict(lines).empty());
    o.assist.paragraph=true;
    CHECK(predict(lines)==L"check the logs.");
    CHECK(b.press(Key::tab) && b.before==Text(lines)+L"check the logs.");
    CHECK(predict(L"When it starts, check the logs.\r\nWhen it starts, ").empty());
    CHECK(predict(L"When it starts, call 123. When it starts, ").empty());
    CHECK(paragraphEnding(L"My password is secret. My password is ").empty());
    CHECK(paragraphEnding(L"When you log in, my password is apple. When you log in, ").empty());
    CHECK(paragraphEnding(L"登入系統後，密碼是蘋果。登入系統後，").empty());
    CHECK(paragraphEnding(L"按下按鈕後，請等待。按下按鈕後，")==L"請等待。");
    CHECK(paragraphEnding(L"実行する前に、設定を確認します。実行する前に、")==L"設定を確認します。");
    CHECK(paragraphEnding(L"When it starts, wait. When it starts, run. When it starts, ").empty());
    const auto explicitRequest=offline(A::complete,Scope::paragraph);
    const Text start=L"When it starts, check the logs. "+Text(120,L'x')+L". When it starts, ";
    CHECK(first(suggest(prepare(b.session,{start,{},{}},explicitRequest)))==L"check the logs.");
    CHECK(continuationLanguage(L"今日は Python ")==ja);
    CHECK(continuationLanguage(L"我在學習 TypeScript ")==zh);
    CHECK(continuationLanguage(L"明天見。English: ")==en);
    CHECK(continuationLanguage(L"Thank you. Japanese: ")==ja);
    CHECK(continuationLanguage(L"Thank you. japanese : ")==ja);
    CHECK(continuationLanguage(L"今日は晴れ. 期待您的")==zh);
    CHECK(continuationLanguage(L"今日は Node.js ")==ja);
    CHECK(predict(L"thank you. JAPANESE:")==L"ありがとうございます");
    CHECK(predict(L"Thank you. 日語：")==L"ありがとうございます");
    auto completion=selected(b.session,L"Please send",A::complete);
    CHECK(compactCompletion(completion));
    completion.request.tone=Tone::professional;
    CHECK(!compactCompletion(completion));
    CHECK(continuationLanguage(L"Thank you. Chinese: ")==zh);
    CHECK(predict(L"Thank you. 日本語：")==L"ありがとうございます");
    CHECK(predict(L"ありがとうございます。English:")==L" Thank you");
    o.traditional=true;
    CHECK(predict(L"Thank you. 中文：")==L"謝謝");
    CHECK(predict(L"Hey Jo! Thank you!")==L" Have a great day!");
    CHECK(b.session.setStyle({StyleKind::formality,L"tone",L"professional",{},en,true}));
    CHECK(predict(L"Hey Jo! Thank you!")==L" I look forward to your response.");
    o.mode=Mode::incognito;
    CHECK(predict(L"Hey Jo! Thank you!")==L" Have a great day!");
}

void edits(const Lexicon& lex) {
    Session s(lex);s.configure(enabled());
    constexpr View original=L"she go to a office in order to work";
    constexpr View fixed=L"she goes to an office in order to work";
    constexpr View shortForm=L"she goes to an office to work";
    auto job=selected(s,original,A::review);
    auto review=suggest(job);
    CHECK(!review.generated && offers(review,fixed) && offers(review,shortForm));
    for (auto& a:review.alternatives) {
        std::vector<bool> mask(a.changes.size(),false);
        CHECK(!mask.empty() && combine(job,a,mask)==original);
        for (size_t i=0;i<mask.size();++i) mask[i]=!a.changes[i].style;
        CHECK(combine(job,a,mask)==fixed);
        std::fill(mask.begin(),mask.end(),true);
        CHECK(combine(job,a,mask)==a.text);
        CHECK(combine(job,a,{})==original);
    }
    CHECK(job.original==original && s.learningRevision()==0);
    CHECK(first(suggest(selected(s,L"The list of items that were delivered yesterday are incomplete.",A::review)))==
        L"The list of items that were delivered yesterday is incomplete.");
    // The first simplification can occur after several identical lines.
    // Both alternatives must retain later corrections, protected lines and separators.
    job=selected(s,L"一张书\r\nshe go to a office in order to work\tconst a = 2\r\n学校に勉強します",A::review);
    review=suggest(job);
    CHECK(review.alternatives.size()==2);
    CHECK(offers(review,L"一本书\r\nshe goes to an office in order to work\tconst a = 2\r\n学校で勉強します"));
    CHECK(offers(review,L"一本书\r\nshe goes to an office to work\tconst a = 2\r\n学校で勉強します"));
    for (const auto& alt:review.alternatives) {
        std::vector<bool> mask;
        for (const auto& item:alt.changes) mask.push_back(!item.style);
        CHECK(combine(job,alt,mask)==first(review));
    }
    // An exact personal preference can supersede the grammar alternative.
    CHECK(s.setStyle({StyleKind::variant,Text(original),Text(fixed),{}}));
    auto preferred=suggest(selected(s,original,A::review));
    CHECK(first(preferred)==fixed && offers(preferred,shortForm));
    if (!preferred.alternatives.empty()) {
        for (const auto& item:preferred.alternatives.front().changes) CHECK(!item.style);
    }
    job=selected(s,L"一张书\r\n学校に勉強します\t一张书",A::review);
    review=suggest(job);
    CHECK(first(review)==L"一本书\r\n学校で勉強します\t一本书");
    if (!review.alternatives.empty()) {
        auto& a=review.alternatives.front();
        CHECK(a.changes.size()==3);
        CHECK(combine(job,a,{false,true,false})==L"一张书\r\n学校で勉強します\t一张书");
        CHECK(combine(job,a,{true,false,true})==L"一本书\r\n学校に勉強します\t一本书");
        auto bad=a;
        if (!bad.changes.empty()) bad.changes.front().start=job.original.size()+1;
        CHECK(combine(job,bad,std::vector<bool>(bad.changes.size(),true))==job.original);
    }
    // A group can contain insertions, removals, repeated tokens and
    // supplementary characters. Every complete selection must round-trip.
    for (const auto& pair:std::initializer_list<std::pair<View,View>>{
        {L"🌿 first 🌿",L"🌿 second 🌱"}, {L"one two",L"one big two"}, {L"one big two",L"one two"},
        {L"A B A B",L"B A B A"},{L"foo\r\nbar",L"new foo\r\nbar!"}}) {
        job=selected(s,pair.first,A::review);
        Alternative a{Text(pair.second),{},changes(pair.first,pair.second,false)};
        CHECK(combine(job,a,std::vector<bool>(a.changes.size(),true))==pair.second);
        CHECK(combine(job,a,std::vector<bool>(a.changes.size(),false))==pair.first);
    }
    job=selected(s,L"OpenAI may not ship 12 kg on Friday.\nSee {ref} https://example.org/a",A::rewrite);
    const Text proposed=L"OpenAI may not deliver 12 kg on Friday.\nSee {ref} https://example.org/a";
    CHECK(safeReplacement(job,proposed));
    for (View token:{L"OpenAI",L"may",L"not",L"12",L"kg",L"Friday",L"\n",L"{ref}",L"https://example.org/a"}) {
        auto damaged=proposed;
        damaged.erase(proposed.find(token),token.size());
        CHECK(!safeReplacement(job,damaged));
    }
    CHECK(!safeReplacement(selected(s,L"Do not edit \"this\".",A::review),L"Do not edit \"that\"."));
    CHECK(!safeReplacement(selected(s,L"Do not edit. Do not send.",A::rewrite),L"Do not edit. Send."));
    CHECK(!safeReplacement(selected(s,L"Do send.",A::rewrite),L"Don't send."));
    CHECK(!safeReplacement(selected(s,L"我不去，你也不去。",A::rewrite),L"我不去，你也去。"));
    auto conversation=prepare(s,{L"Jo: Hi!\r\nLee: What should I bring?\r\n",L"Please meat me.",L"\nGrace\nTeam"},
                              offline(A::review,Scope::nearby));
    CHECK(conversation && safeReplacement(conversation,L"Please meet me."));
    CHECK(!safeReplacement(conversation,L"Lee: What should I bring?"));
    CHECK(!safeReplacement(conversation,L" Grace "));
    conversation.left=L"阿玲：你呢？\n";
    conversation.original=L"我買了一張書桌給小雨。";
    CHECK(!safeReplacement(conversation,L"阿玲：你呢？"));
    job=selected(s,L"Rate -1.25%\t+42 7/12/2025\r\n10:03",A::rewrite);
    CHECK(safeReplacement(job,L"Amount -1.25%\t+42 7/12/2025\r\n10:03"));
    for (View bad:{L"Amount 1.25%\t+42 7/12/2025\r\n10:03",L"Amount -1.25\t+42 7/12/2025\r\n10:03",
                   L"Amount -1.25%\t+427/12/2025\r\n10:03",L"Amount -1.25%\r+42 7/12/2025\t\n10:03"})
        CHECK(!safeReplacement(job,bad));

    const Text prefix(95,L'甲'),tail(PassageLimit-prefix.size(),L'x');
    auto edits=changes(prefix+tail,tail,false);
    CHECK(edits.size()==1 && edits.front().start==0 && edits.front().length==prefix.size() && edits.front().text.empty());
}

void personalization(const Lexicon& lex) {
    Session s(lex);s.configure(enabled());
    CHECK(s.setStyle({StyleKind::translate,L"friend",L"仲間",{},ja}));
    CHECK(s.setStyle({StyleKind::translate,L"friend",L"親友",{},ja,true}));
    CHECK(s.setStyle({StyleKind::translate,L"friend",L"伙伴",{},zh}));
    CHECK(s.setStyle({StyleKind::translate,L"friend",L"友人",L"OtherApp.exe",ja,true}));
    CHECK(s.setStyle({StyleKind::variant,L"elsewhere",L"there",{}}));
    auto request=offline(A::translate);request.target=ja;
    auto job=prepare(s,{L"elsewhere",L"friend",{}},request);
    CHECK(job.styles.size()==2 && job.styles.front().pinned);
    CHECK(first(suggest(job))==L"親友");
    request.target=zh;
    auto chinese=prepare(s,{{},L"friend",{}},request);
    CHECK(chinese.styles.size()==1 && first(suggest(chinese))==L"伙伴");
    request.instruction=L"Prefer the ordinary dictionary translation";
    CHECK(first(suggest(prepare(s,{{},L"friend",{}},request)))==L"朋友");
    auto revision=s.learningRevision();
    CHECK(!s.setStyle({StyleKind::variant,L"name",L"",{}}));
    CHECK(!s.setStyle({StyleKind::name,L"name",L"bad\nentry",{}}));
    CHECK(!s.setStyle({StyleKind::avoid,L"term",{},L"C:\\editor.exe"}));
    CHECK(!s.removeStyle(999) && !s.setStyle({StyleKind::name,L"word",{},{}},999));
    CHECK(s.learningRevision()==revision && s.styles().size()==5);
    CHECK(s.setStyle({StyleKind::preserve,L"OpenAI",{},{}},0));
    CHECK(s.removeStyle(1));
    CHECK(!safeReplacement(selected(s,L"OpenAI",A::reconsider),L"open ai"));
    CHECK(!safeReplacement(selected(s,L"OpenAI",A::reconsider),L"OpenAIX"));
    CHECK(s.setStyle({StyleKind::avoid,L"utilize",{},{}}));
    CHECK(!safeReplacement(selected(s,L"use",A::rewrite),L"utilize"));
    CHECK(first(suggest(job))==L"親友"); // Previously prepared requests own their inputs.
    CHECK(s.addWord(L"mori",L"森",ja));
    auto privateOptions=enabled();privateOptions.mode=Mode::incognito;
    s.configure(privateOptions);
    CHECK(s.styles().empty() && s.vocabulary().words.empty());
    CHECK(!s.removeWord(L"mori") && !s.removeStyle(0) && !s.setStyle({StyleKind::name,L"x",L"Y",{}}));
    CHECK(selected(s,L"friend",A::translate).styles.empty());
    s.reject(L"private");
    CHECK(s.rejected(L"private"));
    s.configure(enabled());
    CHECK(!s.rejected(L"private") && !s.styles().empty());
    CHECK(s.removeWord(L"MORI") && s.vocabulary().words.empty());
    s.forgetWords();CHECK(s.styles().empty());
    Buffer b(lex);
    auto o=enabled();o.assist.pauseLearning=true;b.session.configure(o);
    b.before=L"hashi";revision=b.session.learningRevision();
    CHECK(b.choose(L"橋") && b.session.learningRevision()==revision);
    o.assist.pauseLearning=false;b.session.configure(o);b.before=L"hashi";
    CHECK(b.choose(L"橋") && b.session.learningRevision()>revision);
}

void completionAndRefusal(const Lexicon& lex) {
    Buffer b(lex);b.session.configure(enabled(true));
    auto complete=[&](View before,View after) {
        return suggest(prepare(b.session,{before,{},after},offline(A::complete,Scope::nearby)));
    };
    CHECK(first(complete(L"For the website, please send",{}))==L" me the link");
    CHECK(hasEnding(L"For the WEBSITE, PLEASE SEND ") && !hasEnding(L"For the website, please sen"));
    CHECK(first(complete(L"For the WEBSITE, PLEASE SEND ",{}))==L"me the link");
    CHECK(first(complete(L"Please send ",{}))==L"me the file");
    CHECK(complete(L"Please send",L" me the file.").alternatives.empty());
    CHECK(first(complete(L"Please send",L" the file."))==L" me");
    CHECK(first(complete(L"Please send",L" the LINK."))==L" me");
    CHECK(complete(L"Please send",L" your response.").alternatives.empty());
    CHECK(complete(L"Please send",L" the filetype.").alternatives.empty());
    CHECK(first(complete(L"ご連絡いただき",L"ございます。"))==L"ありがとう");
    CHECK(first(complete(L"如果您还有其他问题",L"告诉我。"))==L"，请随时");
    CHECK(first(complete(L"Please send",L" "))==L" me the file");
    CHECK(first(complete(L"Please send",L"the file."))==L" me ");
    CHECK(!hasEnding(L"displease send") && !hasEnding(L"ballet me know if"));
    CHECK(first(complete(L"WE LOOK FORWARD TO ",{}))==L"hearing from you.");
    CHECK(first(complete(L"Looking forward to ",L"from you."))==L"hearing ");
    CHECK(first(complete(L"Please let me know if you have ",L"questions."))==L"any ");
    CHECK(first(complete(L"The report is ready. Please send me the ",{}))==L"file");
    CHECK(first(complete(L"ご連絡をいただき",L"。"))==L"ありがとうございます");
    CHECK(first(complete(L"いつもお世話になって",L"ます。"))==L"おり");
    CHECK(first(complete(L"如果您有任何",L"，请随时告诉我。"))==L"问题");
    CHECK(first(complete(L"感谢您的",L"。"))==L"帮助");
    CHECK(first(complete(L"ご連絡いただき",{}))==L"ありがとうございます。");
    CHECK(first(complete(L"如果您还有其他问题",{}))==L"，请随时告诉我。");
    Job j;
    j.original=L"go";
    Text suffix=L"good morning";
    CHECK(prepareEnding(j,suffix) && suffix==L" good morning");
    j.original=L"Please send";
    j.right=L" me the FILE.";
    suffix=L" the file";
    CHECK(!prepareEnding(j,suffix));
    j.right=L" elsewhere";
    suffix=L"Please send it on time";
    CHECK(prepareEnding(j,suffix) && suffix==L" it on time");
    j.right=L"elsewhere";
    suffix=L" it on time";
    CHECK(!prepareEnding(j,suffix));
    j.right.clear();
    for (auto bad:{L"！",L"，",L"  ",L"\ttext",L"\ntext",L"text\u2028more"}) {
        suffix=bad;
        CHECK(!prepareEnding(j,suffix));
    }
    CHECK(firstWord(L" me the file")==L" me");
    CHECK(firstWord(L"こんにちは")==L"こ");
    CHECK(firstWord(L"，请随时告诉我。")==L"，请");
    CHECK(firstWord(L", thanks again.")==L", thanks");
    CHECK(firstPhrase(L"，请随时告诉我。谢谢！")==L"，请随时告诉我。");
    CHECK(firstPhrase(L", thanks for the update, everyone.")==L", thanks for the update,");
    CHECK(firstPhrase(L" no punctuation")==L" no punctuation");
    CHECK(firstWord(L" 🌿 plant")==L" 🌿");
    CHECK(firstWord(L"か\u3099んは\u3099る")==L"か\u3099");
    CHECK(firstWord(L"葛\U000e0100飾区")==L"葛\U000e0100");
    CHECK(firstWord(L" 👩🏽‍💻 today")==L" 👩🏽‍💻");
    CHECK(firstWord(L"🇹🇼🇯🇵")==L"🇹🇼");
    CHECK(firstWord(L"✈️東京")==L"✈️");
    CHECK(firstWord(L"1️⃣ option")==L"1️⃣");
    CHECK(firstWord(L" Taipei明天")==L" Taipei");
    CHECK(firstWord(L" 2,500.50 units")==L" 2,500.50");
    CHECK(firstPhrase(L" 2,500.50 units, please.")==L" 2,500.50 units,");
    CHECK(firstWord(L"\t ").empty());
    j.original=L"I look forward to ";
    j.right=L"from you.";
    CHECK(portion(j,L"hearing ",Portion::word)==L"hearing ");
    CHECK(portion(j,L"hearing ",Portion::phrase)==L"hearing ");
    CHECK(portion(j,L"hearing",Portion::word).empty());
    j.original=L"Please send";
    j.right=L" later.";
    j.styles.push_back({StyleKind::avoid,L"me later",{},{}});
    CHECK(portion(j,L" me the report",Portion::word).empty());
    CHECK(portion(j,L" me the report",Portion::full)==L" me the report");
    b.before=L"river hashi";
    auto generation=b.panel().generation;
    CHECK(b.session.hint(generation,L"橋",L" tomorrow"));
    CHECK(b.panel().assisted && b.panel().ghost==L" tomorrow" && b.before==L"river hashi");
    CHECK(b.press(Key::tab) && b.before==L"river hashi tomorrow");
    CHECK(!b.press(Key::tab) && b.before==L"river hashi tomorrow");
    b.before=L"teh";
    generation=b.panel().generation;
    CHECK(b.session.hint(generation,{},L" next"));
    b.type(L" ");CHECK(b.before==L"the ");
    CHECK(b.press(Key::backspace) && b.before==L"teh" && b.session.rejected(L"TEH"));
    b.type(L" teh.");CHECK(b.before==L"teh teh.");
    CHECK(suggest(selected(b.session,L"teh",A::rewrite)).alternatives.empty());
    CHECK(offers(suggest(selected(b.session,L"teh",A::review)),L"the"));
    b.session.reject(L"send");
    CHECK(complete(L"Please send",{}).alternatives.empty());
    auto repeated=selected(b.session,L"send send Send send",A::rewrite);
    CHECK(repeated.keep.size()==2 && repeated.keep[0]==L"send" && repeated.keep[1]==L"Send");
    CHECK(!safeReplacement(repeated,L"send Send send"));
    CHECK(!safeReplacement(repeated,L"send sender Send send"));
    b.before=L"Please send";generation=b.panel().generation;
    CHECK(!b.session.hint(generation,{},L" me the file"));
}

void contextualTyping(const Lexicon& lex) {
    CHECK(continuationLanguage(L"今日は晴れ。期待您的")==zh);
    CHECK(continuationLanguage(L"これから東京")==ja);
    CHECK(continuationLanguage(L"日本語です。")==ja);
    CHECK(continuationLanguage(L"请稍等。")==zh);
    CHECK(continuationLanguage(L"我会说中文。Thank you ")==en);
    auto match=[](View left,View raw,std::vector<Text> choices) {
        RankRequest request{1,Text(left),{},std::move(choices),Text(raw)};
        request.assist=enabled(true).assist;
        Ranking result{1};
        contextual(request,result);
        return result.bonus.front();
    };
    CHECK(!match(L"The driver ate wheat ",L"hashi",{L"橋",L"箸"}));
    CHECK(!match(L"A chair in the stable ",L"lifa",{L"理发",L"立法"}));
    CHECK(!match(L"Please keep it stable ",L"hashi",{L"端",L"橋"}));
    CHECK(match(L"Crossing the rivers ",L"hashi",{L"橋",L"箸"}));
    CHECK(match(L"After a haircut ",L"lifa",{L"理髮",L"立法"}));

    Buffer b(lex);
    auto o=enabled(true);
    b.session.configure(o);
    for (View text:{L"I am really happy",L"I wish you all the best",L"The food was good",L"We have a"}) {
        b.before=text;
        CHECK(b.panel().ghost.empty());
        if (auto job=b.session.request(b.context())) CHECK(semanticRank(*job).ghost.empty());
        CHECK(suggest(prepare(b.session,b.context(),offline(A::complete,Scope::nearby))).alternatives.empty());
    }
    b.before=L"Thanks for writing. Best";b.panel();
    auto greeting=b.session.request(b.context());
    CHECK(greeting && semanticRank(*greeting).ghost==L" regards");
    b.before=L"Good";
    CHECK(b.panel().ghost==L" morning");
    b.before=L"Have a";
    CHECK(b.panel().ghost==L" great day");
    o.traditional=true;
    for (bool hk:{false,true}) {
        o.hongKong=hk;
        b.session.configure(o);
        auto check=[&](View text,View expected) {
            b.before=text;b.panel();
            auto job=b.session.request(b.context());
            CHECK(job && job->left==text && b.session.rerank(semanticRank(*job)));
            CHECK(b.before==text && b.panel().canTakeWord() && b.panel().ghost==expected);
            CHECK(b.press(Key::tab) && b.before==Text(text)+Text(expected));
        };
        check(L"網站打不開，請發給我",hk ? L"鏈接。" : L"連結。");
        check(L"附件沒收到，請發給我",L"文件。");
        check(L"感謝",L"你的幫助。");
        check(L"麻煩你",L"幫我看一下。");
        check(L"如果您還有其他問題",L"，請隨時告訴我。");
    }
    b.session.configure(enabled(true));
    CHECK(b.session.setStyle({StyleKind::avoid,L"QUestions",{},{}}));
    CHECK(b.session.setStyle({StyleKind::avoid,L"send me",{},{}}));
    CHECK(b.session.setStyle({StyleKind::avoid,L"your time",{},{}}));
    CHECK(b.session.setStyle({StyleKind::avoid,L"help",{},L"DifferentApp.exe"}));
    CHECK(!permitsContinuation(L"any ques",L"tions",{},b.session.styles()));
    CHECK(!permitsContinuation(L"any ques",L"ti",L"ons",b.session.styles()));
    CHECK(permitsContinuation(L"Any questions ",L"can help",{},b.session.styles()));
    CHECK(permitsContinuation(L"Let's ask ",L"a doctor",L" questions",b.session.styles()));
    CHECK(suggest(prepare(b.session,{L"Please send",{},{}},offline(A::complete,Scope::nearby))).alternatives.empty());
    b.before=L"Let me know if";b.panel();
    auto job=b.session.request(b.context());
    CHECK(job && job->styles && semanticRank(*job).ghost.empty());
    b.before=L"thank you";CHECK(b.panel().ghost.empty());
    auto incognito=enabled(true);incognito.mode=Mode::incognito;
    b.session.configure(incognito);
    CHECK(!b.panel().ghost.empty());
    b.before=L"Let me know if";b.panel();
    job=b.session.request(b.context());
    CHECK(job && !job->styles && !semanticRank(*job).ghost.empty());
}

void continuedTyping(const Lexicon& lex) {
    Buffer b(lex);
    const auto options=enabled(true);
    b.before=L"thank you";
    CHECK(!b.panel().ghost.empty() && !b.panel().canTakeWord() && !b.press(Key::word));
    b.session.configure(options);
    CHECK(b.panel().canTakeWord() && !b.panel().assisted);
    CHECK(b.press(Key::word) && b.before==L"thank you for");
    CHECK(!b.panel().assisted && b.panel().ghost==L" your time");
    CHECK(b.press(Key::tab) && b.before==L"thank you for your time");
    auto preview=[&](View before,View ghost,View right={}) {
        b.session.configure(options);
        b.before=before;b.after=right;b.selected.clear();
        const auto id=b.panel().generation;
        CHECK(b.session.hint(id,{},ghost));
        CHECK(!b.session.hint(id,{},L" stale"));
        CHECK(b.panel().ghost==ghost && b.panel().assisted);
    };
    preview(L"After the rain, the sky ",L"was clear.");
    CHECK(b.panel().canTakeWord() && !b.session.request(b.context()));
    b.type(L"wa");
    CHECK(b.panel().ghost==L"s clear." && !b.session.request(b.context()));
    CHECK(b.press(Key::word) && b.before==L"After the rain, the sky was");
    CHECK(b.panel().ghost==L" clear." && b.press(Key::tab));
    CHECK(b.before==L"After the rain, the sky was clear." && !b.press(Key::tab));
    preview(L"I hope ",L"you're doing well.");
    CHECK(b.press(Key::word) && b.before==L"I hope you're");
    CHECK(b.press(Key::word) && b.before==L"I hope you're doing");
    CHECK(b.panel().ghost==L" well." && b.press(Key::cancel));
    CHECK(!b.press(Key::word) && !b.press(Key::tab));
    preview(L"ご連絡いただき",L"ありがとうございます。");
    CHECK(b.press(Key::word) && b.before==L"ご連絡いただきあ");
    CHECK(b.panel().ghost==L"りがとうございます。");
    b.type(L"りが");
    CHECK(b.panel().ghost==L"とうございます。" && b.press(Key::tab));
    CHECK(b.before==L"ご連絡いただきありがとうございます。");
    preview(L"お疲れさま",L"👩🏽‍💻です。");
    CHECK(b.press(Key::word) && b.before==L"お疲れさま👩🏽‍💻" && b.panel().ghost==L"です。");
    CHECK(b.press(Key::tab) && b.before==L"お疲れさま👩🏽‍💻です。");
    preview(L"今日",L"か\u3099いい。");
    CHECK(b.press(Key::word) && b.before==L"今日か\u3099" && b.panel().ghost==L"いい。");
    preview(L"谢谢您的",L"及时回复。");
    b.type(L"及");
    CHECK(b.panel().ghost==L"时回复。" && b.press(Key::word));
    CHECK(b.before==L"谢谢您的及时" && b.panel().ghost==L"回复。");
    preview(L"After the rain, the sky ",L"was clear.",L"\rnext line");
    CHECK(!b.panel().canTakeWord() && !b.press(Key::word) && b.press(Key::tab));
    CHECK(b.before==L"After the rain, the sky was clear." && b.after==L"\rnext line");
    preview(Text(125,L'x')+L" in the ",L"morning light");
    b.type(L"mor");
    CHECK(b.panel().ghost==L"ning light" && b.press(Key::word) && b.panel().ghost==L" light");
    CHECK(b.press(Key::tab) && b.before.ends_with(L"morning light"));
    for (int i=0;i<9;++i) {
        preview(L"After the rain, the sky ",L"was clear.");
        switch (i) {
        case 0:b.type(L"u");break;
        case 1:b.before+=L"wa";break; // bulk insertion
        case 2:b.before.front()=L'B';b.before+=L'w';break;
        case 3:b.after=L"elsewhere";b.before+=L'w';break;
        case 4:b.selected=L"text";b.before+=L'w';break;
        case 5:b.press(Key::cancel);b.type(L"w");break;
        case 6:b.session.blur();b.type(L"w");break;
        case 7:b.session.configure(enabled());b.type(L"w");break;
        case 8:b.policy.sensitive=true;b.before+=L'w';break;
        }
        CHECK(b.panel().ghost.empty() && !b.press(Key::word) && !b.press(Key::tab));
        b.policy={};
    }

    b.session.configure(options);
    b.before=L"If you have any ques";b.after.clear();b.selected.clear();
    auto id=b.panel().generation;
    auto request=b.session.request(b.context());
    CHECK(request && request->finishWord && request->allowContinuation && request->raw==L"ques");
    CHECK(lex.canExtendEnglish(L"ques") && lex.canExtendEnglish(L"meetin") &&
          !lex.canExtendEnglish(L"zzqxy") && !lex.canExtendEnglish({}));
    Request manual;
    manual.action=A::complete;
    auto saved=prepare(b.session,{L"Other line\rIf you have any ques",{},L"\rNext line"},manual);
    CHECK(saved.original==b.before && std::find(saved.wordEndings.begin(),saved.wordEndings.end(),L"tions")!=saved.wordEndings.end());
    CHECK(prepare(b.session,{b.before,{},L"following text"},manual).wordEndings.empty());
    manual.version=1;
    CHECK(prepare(b.session,b.context(),manual).wordEndings.empty());
    manual.version=0;
    Ranking r{id};
    r.assisted=r.finishWord=true;
    for (auto bad:{L"zzxy",L"tions.",L"tions here",L"\r",L"tions\t",L"tion7",L""}) {
        r.ghost=bad;
        CHECK(!b.session.rerank(r) && b.panel().ghost.empty());
    }
    r.ghost=L"tions";
    CHECK(b.session.rerank(r));
    b.type(L"ti");CHECK(b.panel().ghost==L"ons");
    CHECK(b.press(Key::tab) && b.before==L"If you have any questions");
    b.before=L"If you have any ques";b.session.reject(L"questions");
    auto restricted=prepare(b.session,b.context(),manual);
    CHECK(std::find(restricted.wordEndings.begin(),restricted.wordEndings.end(),L"tions")==restricted.wordEndings.end());
    r.generation=b.panel().generation;
    CHECK(!b.session.rerank(r) && b.panel().ghost.empty());
    for (View text:{L"Please bring the wooden hashi",L"For the new rules, the council discussed lifa",
                    L"file://note/abc ques",L"const my = ques",L"Only ques",L"Test these nihao",
                    L"Please contact User",L"Please visit example.com/ques",L"Here is my ques2"}) {
        b.before=text;b.panel();
        auto job=b.session.request(b.context());
        CHECK(!job || !job->finishWord);
    }
    b.before=L"Outside this line\r今天的天气真";b.after=L"\rNot part of this line";
    b.panel();request=b.session.request(b.context());
    CHECK(request && request->allowContinuation && request->left==L"今天的天气真" && request->right.empty());
    b.before=L"今天天";b.panel();
    CHECK(!b.session.request(b.context()));
    b.before=L"今日は朝からずっと雨が降って";b.after=L"います。";b.panel();
    CHECK(!b.session.request(b.context()));
}

void insideDraft(const Lexicon& lex) {
    Buffer b(lex);
    auto options=enabled(true);
    auto rank=[&](View left,View right) {
        b.session.configure(options);
        b.before=left;b.after=right;
        b.panel();
        auto request=b.session.request(b.context());
        if (request) b.session.rerank(semanticRank(*request));
        CHECK(b.before==left && b.after==right && !b.panel().canTakeWord() && !b.press(Key::word));
        return b.panel().ghost;
    };
    for (auto [left,right,expected]:std::initializer_list<std::array<View,3>>{
        {L"Please send",L" the file.",L" me"},
        {L"Please send",L" the LINK!",L" me"},
        {L"Please send ",L"the agenda tomorrow.",L"me "},
        {L"About our meeting, please send me ",L"agenda.",L"the "},
        {L"The website is down. Please send me the ",L".",L"link"},
        {L"The report is ready. Please send me the ",L".",L"file"},
        {L"Looking forward to ",L"from you.",L"hearing "},
        {L"お世話になって",L"ます。",L"おり"},
        {L"非常感谢你的",L"。",L"帮助"},
        {L"Thank you",L" your time.",L" for"},
        {L"I look forward to",L" from you.",L" hearing"},
        {L"Let me know if",L" any questions.",L" you have"},
        {L"Let me know if",L"! Thanks.",L" you have any questions"},
        {L"ご連絡いただき",L"。明日は",L"ありがとうございます"},
        {L"ご連絡いただき",L"ございます。",L"ありがとう"},
        {L"よろしく",L"します。",L"お願い"},
        {L"期待",L"回复。",L"你的"},
        {L"如果您还有其他问题",L"告诉我。",L"，请随时"},
        {L"如果您还有其他问题",L"！」",L"，请随时告诉我"}}) {
        CHECK(rank(left,right)==expected && b.panel().midLine);
        CHECK(b.press(Key::tab) && b.before==Text(left)+Text(expected) && b.after==right);
        CHECK(!b.press(Key::tab));
    }
    for (View right:{L" me the file.",L" me the FILE",L" me",L" ME the link",L" a different file",
                    L" the filenames",L" the filesystem",L" your note",L".exe",L"://host",L"_id",L"ing"})
        CHECK(rank(L"Please send",right).empty());
    CHECK(rank(L"Let me know if",L" you have any questions!").empty());
    CHECK(rank(L"Let me know if you have ",L"any questions!").empty());
    CHECK(rank(L"The website. Please send me",L" the file.").empty());
    CHECK(rank(L"ご連絡いただき",L"ありがとうございます。").empty());
    CHECK(rank(L"ご連絡いただき",L"すよ。").empty());
    CHECK(rank(L"如果您还有其他问题",L"我很好。").empty());
    CHECK(rank(L"Please send ",L"the.file").empty());
    CHECK(rank(L"Please send ",L"the_file").empty());
    CHECK(rank(L"Please send ",L"the@site").empty());
    options.traditional=true;
    CHECK(rank(L"如果您還有其他問題",L"告訴我。")==L"，請隨時");
    CHECK(rank(L"如果您有任何",L"，請隨時告訴我。")==L"問題");
    CHECK(rank(L"期待您的",L"。")==L"回覆");
    CHECK(rank(L"感謝",L"你的幫助。").empty());
    CHECK(rank(L"網站打不開，請發給我",L"。")==L"連結");
    options.hongKong=true;
    CHECK(rank(L"網站打不開，請發給我",L"。")==L"鏈接");
    options=enabled(true);
    CHECK(rank(L"I look forward to ",L"from you.")==L"hearing ");
    b.type(L"hea");
    CHECK(b.panel().ghost==L"ring " && !b.session.request(b.context()));
    CHECK(b.press(Key::tab) && b.before==L"I look forward to hearing " && b.after==L"from you.");
    CHECK(rank(L"Please send",L" the file.")==L" me");
    b.after=L" me the file.";
    CHECK(!b.press(Key::tab) && b.before==L"Please send" && b.after==L" me the file.");
    CHECK(rank(L"Please send",L" the file.")==L" me" && b.press(Key::cancel));
    CHECK(!b.press(Key::tab) && !b.session.request(b.context()));
    CHECK(rank(L"Please send",L" the file.")==L" me");
    b.type(L" ");CHECK(b.panel().ghost==L"me");
    b.after=L" the link.";b.type(L"m");
    CHECK(b.panel().ghost.empty() && !b.press(Key::tab));
    CHECK(b.session.setStyle({StyleKind::avoid,L"send me the file",{},{}}));
    CHECK(rank(L"Please send",L" the file.").empty());
    CHECK(rank(L"Please send",L" the link.")==L" me");
    options.mode=Mode::incognito;
    CHECK(rank(L"Please send",L" the file.")==L" me");
    for (int setting=0;setting<5;++setting) {
        options=enabled(true);
        if (setting==0) options.assist.enabled=false;
        if (setting==1) options.assist.manual=true;
        if (setting==2) options.assist.completion=false;
        if (setting==3) options.mode=Mode::code;
        if (setting==4) options.mode=Mode::literal;
        CHECK(rank(L"Please send",L" the link.").empty());
    }
    options=enabled(true);
    b.session.configure(options);
    b.before=L"If you have any ques";
    for (View after:{L".",L", please ask.",L" or concerns",L"?",L")",L"”"}) {
        b.after=after;b.panel();
        auto request=b.session.request(b.context());
        CHECK(request && request->finishWord && request->right==after);
        CHECK(fitsWordEnding(L"ques",L"tions",after));
    }
    CHECK(!fitsWordEnding(L"ques",L"tions",L" Questions?"));
    CHECK(fitsWordEnding(L"ques",L"tions",L" questioning"));
    for (View after:{L"tions.",L".org",L"_id",L"/path",L"123",L"@host",L"=3",L"://site",L".1",L",000"}) {
        b.after=after;b.panel();
        auto request=b.session.request(b.context());
        CHECK((!request || !request->finishWord) && !fitsWordEnding(L"ques",L"tions",after));
    }
    b.before=L"Please find the details bel";b.after=L".";
    auto generation=b.panel().generation;
    auto request=b.session.request(b.context());
    CHECK(request && request->finishWord && request->allowContinuation);
    Ranking shortWord{generation};
    shortWord.assisted=shortWord.finishWord=true;
    shortWord.ghost=L"l";
    CHECK(!b.session.rerank(shortWord) && b.panel().ghost.empty());
    shortWord.ghost=L"ow";
    CHECK(b.session.rerank(shortWord) && b.press(Key::tab));
    CHECK(b.before==L"Please find the details below" && b.after==L".");
    auto candidate=Text(L" you have time.");
    CHECK(!fitFollowing(candidate,L" timeline",true));
    candidate=L" you have time.";
    CHECK(fitFollowing(candidate,L" time.",true) && candidate==L" you have");
    candidate=L" you have time.";
    CHECK(!fitFollowing(candidate,L" you have time!",true));
    candidate=L" you have time.";
    CHECK(fitFollowing(candidate,L"\rAnother line.",true) && candidate==L" you have time.");
}

void completionBoundaries(const Lexicon& lex) {
    Buffer b(lex);
    auto options=enabled(true);
    auto preview=[&](View left,View right={}) {
        b.session.configure(options);
        b.before=left;b.after=right;
        b.panel();
        if (auto request=b.session.request(b.context())) b.session.rerank(semanticRank(*request));
        return b.panel().ghost;
    };
    const auto explicitRequest=offline(A::complete,Scope::nearby);
    for (auto [left,right,insert]:std::initializer_list<std::array<View,3>>{
            {L"ques",L"ons",L"ti"},
            {L"Any ques",L"ons?",L"ti"},
            {L"More infor",L"ion here.",L"mat"},
            {L"Software deve",L"ment.",L"lop"},
            {L"Can I ask you a ques",{},L"tion"},
            {L"If you have any ques",L", please ask.",L"tions"},
            {L"We have several sugg",{},L"estions"}}) {
        CHECK(preview(left,right)==insert);
        const auto j=prepare(b.session,b.context(),explicitRequest);
        const auto result=suggest(j);
        CHECK(first(result)==insert && !result.generated);
        CHECK(portion(j,insert,Portion::word)==insert && portion(j,insert,Portion::phrase)==insert);
        CHECK(b.before==left && b.after==right && b.press(Key::tab));
        CHECK(b.before==Text(left).append(insert) && b.after==right && !b.press(Key::tab));
    }
    for (auto [left,right]:std::initializer_list<std::pair<View,View>>{
            {L"ques",L"tions"},{L"ques",L"ons.exe"},{L"ques",L"ons_id"},{L"ques",L"ons@domain"},
            {L"Ask a ques",L"ons"},{L"ques",L"ons questions"},
            {L"Ques",L"ons"},{L"ass",L"ance"},{L"foo.ques",L"ons"},{L"https://ques",L"ons"},
            {L"const a = ques",L"ons"},{L"Can I ask you a ques",L" question?"}}) {
        CHECK(preview(left,right).empty());
        CHECK(suggest(prepare(b.session,b.context(),explicitRequest)).alternatives.empty());
    }
    CHECK(preview(L"ques",L"ons")==L"ti");
    b.after=L"tions";CHECK(!b.press(Key::tab) && b.before==L"ques" && b.after==L"tions");
    CHECK(b.session.setStyle({StyleKind::avoid,L"questions",{},{}}));
    CHECK(preview(L"ques",L"ons").empty());
    CHECK(suggest(prepare(b.session,b.context(),explicitRequest)).alternatives.empty());
    CHECK(b.session.removeStyle(0));
    for (auto [left,expected]:std::initializer_list<std::pair<View,View>>{
            {L"If you have any questions,",L" please let me know."},
            {L"If possible: ",L"please let me know."},
            {L"The report is ready.",L" Please let me know if you have any questions."},
            {L"Thank you! ",L"I look forward to hearing from you."},
            {L"お手数ですが、",L"ご確認をお願いいたします。"},
            {L"ありがとうございます。",L"よろしくお願いいたします。"},
            {L"如有任何问题，",L"请随时告诉我。"},
            {L"谢谢！",L"期待您的回复。"}}) {
        CHECK(preview(left)==expected);
        const auto result=suggest(prepare(b.session,b.context(),explicitRequest));
        CHECK(first(result)==expected && result.alternatives.size()>=2 &&
              result.alternatives[0].confidence>result.alternatives[1].confidence);
        CHECK(b.before==left && b.press(Key::tab) && b.before==Text(left).append(expected));
    }
    CHECK(preview(L"Thank you!",L" I look forward to hearing from you.").empty());
    CHECK(continuationLanguage(L"日本語です、谢谢！")==zh);
    CHECK(continuationLanguage(L"今天天气很好，ありがとうございます。")==ja);
    CHECK(continuationLanguage(L"今日は晴れ、Please confirm.")==en);
    CHECK(continuationLanguage(L"我正在学习 Python，")==zh);
    CHECK(continuationLanguage(L"今日のテーマは C++、")==ja);
    const auto alternatives=suggest(selected(b.session,L"About the staff meeting, please send",A::complete));
    CHECK(first(alternatives)==L" me the agenda" && offers(alternatives,L" me the link") &&
          alternatives.alternatives.front().confidence>alternatives.alternatives.back().confidence);
    auto sentence=prepare(b.session,{L"A draft. Thank you! ",{},{}},offline(A::complete,Scope::sentence));
    CHECK(sentence.original==L"Thank you! " && first(suggest(sentence))==L"I look forward to hearing from you.");
    options.traditional=true;
    CHECK(preview(L"謝謝！")==L"期待您的回覆。");
    options.assist.minConfidence=96;
    CHECK(preview(L"ques",L"ons").empty());
    CHECK(preview(L"Thank you!").empty());
    CHECK(!suggest(prepare(b.session,b.context(),explicitRequest)).alternatives.empty());
    options=enabled(true);
    options.assist.maxLength=3;
    CHECK(preview(L"If you have any ques").empty());
    options=enabled(true);
    options.assist.punctuation=false;
    CHECK(preview(L"Thank you!").empty());
    options.assist.space=false;
    CHECK(preview(L"Thank you! ").empty());
    options=enabled(true);
    Text paragraph=L"The website is down. I cannot open it with my browser. Please send";
    b.session.configure(options);
    b.before=paragraph;b.after.clear();b.panel();
    auto job=b.session.request(b.context());
    CHECK(job && job->left.size()<=48 && job->left.find(L"website")==Text::npos);
    options.assist.paragraph=true;
    CHECK(preview(paragraph)==L" me the link");
}

void undoContinuation(const Lexicon& lex) {
    Buffer b(lex);
    const auto automatic=enabled(true);
    b.session.configure(automatic);
    b.before=L"thank you";
    CHECK(b.panel().ghost==L" for your time");
    CHECK(b.press(Key::tab) && b.before==L"thank you for your time");
    b.panel();
    b.before=L"thank you"; // Host undo
    CHECK(b.panel().ghost.empty() && !b.press(Key::tab));
    CHECK(!b.session.rejected(L"thank you") && !b.session.rejected(L" for your time"));
    CHECK(first(suggest(prepare(b.session,b.context(),offline(A::complete,Scope::nearby))))==L" for your time");
    b.after=L".";
    b.panel();
    auto job=b.session.request(b.context());
    CHECK(job && b.session.rerank(semanticRank(*job)) && b.panel().ghost==L" for your time");
    b.after.clear();
    CHECK(b.panel().ghost.empty());
    auto privateOptions=automatic;
    privateOptions.mode=Mode::incognito;
    b.session.configure(privateOptions);
    CHECK(b.panel().ghost==L" for your time");
    b.session.configure(automatic);
    CHECK(b.panel().ghost.empty());
    b.session.forgetWords();
    CHECK(b.panel().ghost==L" for your time");
    b.before=L"please let";
    CHECK(!b.press(Key::tab) && b.before==L"please let");
    CHECK(b.panel().ghost==L" me know" && b.press(Key::tab));
    CHECK(b.before==L"please let me know");

    // A single word and the rest of a longer preview are independent
    // undo units. Only the exact preview at the undone anchor is muted.
    for (auto key:{Key::word,Key::tab}) {
        b.session.reset();
        b.before=Text(124,L'x')+L" and I hope ";
        const auto source=b.before;
        auto id=b.panel().generation;
        CHECK(b.session.hint(id,{},L"you are well."));
        CHECK(b.press(key));
        CHECK(b.panel().ghost==(key==Key::word ? L" are well." : L""));
        b.session.interruptContinuation();
        b.before=source;
        id=b.panel().generation;
        b.session.hint(id,{},L"you are well.");
        CHECK(b.panel().ghost.empty() && !b.press(Key::tab));
        CHECK(b.session.hint(b.panel().generation,{},L"to see you soon.") && b.press(Key::tab));
        CHECK(b.before==source+L"to see you soon.");
    }
    for (int i=0;i<4;++i) {
        b.session.reset();
        b.before=L"thank you";b.after.clear();
        CHECK(b.panel().ghost==L" for your time");
        CHECK(b.press(Key::tab));
        if (i!=0) b.panel();
        if (i==1) b.session.blur();
        if (i==2) {b.before+=L"!";b.panel();}
        if (i==3) {b.after=L"different";b.panel();b.after.clear();}
        b.before=L"thank you";
        CHECK(b.panel().ghost==L" for your time");
    }
}

std::optional<Result> receive(Engine& engine) {
    auto deadline=std::chrono::steady_clock::now()+3s;
    while (std::chrono::steady_clock::now()<deadline) {
        if (auto r=engine.poll()) return r;
        std::this_thread::sleep_for(1ms);
    }
    return {};
}
void asynchronous(const Lexicon& lex) {
    Buffer b(lex);b.session.configure(enabled(true));
    auto old=selected(b.session,L"一张书",A::review);
    auto current=selected(b.session,L"学校に勉強します",A::review);
    {
        // Cancel immediately after publishing a preview, before generation.
        auto pending=old;
        pending.request.useModel=true;
        std::atomic<uint64_t> epoch{1};
        int previews=0;
        auto cancel=[&](const Result& snapshot) {
            ++previews;
            CHECK(!snapshot.generated && first(snapshot)==L"一本书");
            ++epoch;
        };
        auto cancelled=evaluate(pending,{&epoch,1},cancel);
        CHECK(previews==1 && !cancelled.generated && cancelled.alternatives.empty());
        auto builtins=selected(b.session,L"手紙",A::explain);
        builtins.request.useModel=true;
        auto usage=evaluate(builtins,{&epoch,2},cancel);
        CHECK(previews==1 && !usage.generated && !usage.alternatives.empty());
    }
    Engine engine;
    engine.cancel();CHECK(!engine.poll());
    engine.submit(old,50);
    b.type(L"Hello konnichiwa,nihao!");
    CHECK(b.before==L"Hello こんにちは、你好！");
    engine.submit(current);
    auto result=receive(engine);
    CHECK(result && !result->generated && first(*result)==L"学校で勉強します");
    CHECK(!engine.poll());
    // Replace and cancel many times, including jobs already executing.
    for (int i=0;i<128;++i) {
        engine.submit(old,i%2 ? 20 : 0);
        if (i%3) engine.cancel();
    }
    engine.cancel();engine.cancel();
    std::this_thread::sleep_for(60ms);
    CHECK(!engine.poll());
    engine.submit(old);
    result=receive(engine);
    CHECK(result && first(*result)==L"一本书" && !engine.poll());
    // A reply may already be en route when the editor cancels. Exercise
    // the separate session guard with the generation actually submitted.
    for (int change=0;change<6;++change) {
        b.session.configure(enabled(true));b.before=L"river hashi";b.selected.clear();
        b.panel();
        auto job=prepare(b.session,b.context(),offline(A::reconsider,Scope::nearby));
        CHECK(job && job.generation);
        engine.submit(job,5);
        Text chosen;
        switch(change) {
        case 0:CHECK(b.press(Key::cancel));break;
        case 1:
            CHECK(b.press(Key::next) && b.panel().expanded);
            if (!b.panel().choices.empty()) chosen=b.panel().choices[b.panel().cursor].text;
            break;
        case 2:b.before=L"river ";b.selected=L"hashi";b.panel();break;
        case 3:b.session.blur();b.panel();break;
        case 4:b.before+=L'x';b.panel();b.before.pop_back();b.panel();break;
        case 5:b.session.configure({});b.panel();break;
        }
        result=receive(engine);
        CHECK(result && first(*result)==L"橋");
        CHECK(!b.session.hint(job.generation,L"橋",L" stale"));
        CHECK(b.before+b.selected==L"river hashi" && b.panel().ghost.empty());
        if (!change) CHECK(!b.panel().visible());
        if (change==1) CHECK(!chosen.empty() && b.press(Key::accept) && b.before==L"river "+chosen);
    }
}
} // namespace

int wmain() {
    const auto lex=mori::embedded();
    if (!lex.ready()) return 2;
    gates(lex);scopes(lex);readings(lex);wording(lex);writingStyles(lex);paragraphPrediction(lex);edits(lex);
    personalization(lex);completionAndRefusal(lex);contextualTyping(lex);continuedTyping(lex);
    insideDraft(lex);completionBoundaries(lex);undoContinuation(lex);asynchronous(lex);
    std::printf("%d offline assistance checks, %d failures\n",checks,failures);
    return failures ? 1 : 0;
}
