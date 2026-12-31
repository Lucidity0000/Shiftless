#include "assist_internal.h"
#include "proofread.h"
#include "resource.h"
#include "../tools/buffer.h"
#include <algorithm>
#include <cstdio>

namespace {
using namespace mori;
using namespace mori::assist;
int checks=0,failures=0;
#define CHECK(expr) do {++checks; if (!(expr)) {++failures;std::printf("FAIL proofread.cpp:%d %s\n",__LINE__,#expr);}} while(false)

Job job(const Session& s,View original,View left={},View right={},Action action=Action::review) {
    Request r;
    r.action=action;
    r.scope=Scope::nearby;
    r.useModel=false;
    return prepare(s,{left,original,right},r);
}
Text first(const Job& j) {
    auto result=suggest(j);
    CHECK(j && !result.generated);
    if (result.alternatives.empty()) return {};
    auto& a=result.alternatives.front();
    if (j.request.action==Action::review) {
        CHECK(!a.changes.empty());
        CHECK(combine(j,a,std::vector<bool>(a.changes.size(),true))==a.text);
        CHECK(combine(j,a,std::vector<bool>(a.changes.size(),false))==j.original);
    }
    return a.text;
}
void corrections(Session& s) {
    CHECK(trustedWord(L"Can I ask you a ques")==L"question");
    CHECK(trustedWord(L"If you have any ques")==L"questions");
    CHECK(trustedWord(L"Do you have any questi")==L"questions");
    CHECK(trustedWord(L"Can you send an attachm")==L"attachment");
    CHECK(trustedWord(L"Schedule an appointm")==L"appointment");
    CHECK(trustedWord(L"How do I open a docum")==L"document");
    CHECK(trustedWord(L"Do you have any suggesti")==L"suggestions");
    for (auto text:{L"ques",L"a ques",L"I have a quest",L"Have a Ques",L"Have a que",L"Have a question",
                   L"Can I ask you a\nques",L"Have a ques2",L"I look forward too",L"Please meat me"})
        CHECK(!trustedWord(text));
    CHECK(first(job(s,L"Can I ask you a ques?"))==L"Can I ask you a question?");
    CHECK(first(job(s,L"If you have any ques, let me know."))==L"If you have any questions, let me know.");
    CHECK(first(job(s,L"Please meat me."))==L"Please meet me.");
    CHECK(first(job(s,L"The cost of the books are high."))==L"The cost of the books is high.");
    CHECK(first(job(s,L"A number of files has changed."))==L"A number of files have changed.");
    CHECK(first(job(s,L"The list of apps that are installed.")).empty());
    CHECK(first(job(s,L"This will effect the outcome."))==L"This will affect the outcome.");
    CHECK(first(job(s,L"effect",L"This will ",L" the outcome."))==L"affect");
    CHECK(first(job(s,L"I want to loose weight."))==L"I want to lose weight.");
    CHECK(first(job(s,L"Please except my apologies."))==L"Please accept my apologies.");
    CHECK(first(job(s,L"Your welcome message was nice.")).empty());
    CHECK(first(job(s,L"The effect was immediate.")).empty());
    CHECK(first(job(s,L"我以經試過了，請在試一次。"))==L"我已經試過了，請再試一次。");
    CHECK(first(job(s,L"機会を修理した。"))==L"機械を修理した。");
    CHECK(first(job(s,L"機械を逃した。"))==L"機会を逃した。");
    CHECK(first(job(s,L"昨日は行きました。今日は帰りました。")).empty());
    CHECK(first(job(s,L"資料を確認した。メールを送ります。"))==L"資料を確認した。メールを送る。");
    CHECK(first(job(s,L"私は学生です。学校に行く。"))==L"私は学生です。学校に行きます。");
    CHECK(first(job(s,L"「明日行く」と言いました。")).empty());
    CHECK(first(job(s,L"我使用軟體。他在更新軟件。"))==L"我使用軟體。他在更新軟體。");
    CHECK(first(job(s,L"I use e-mail. Please check your email."))==L"I use e-mail. Please check your e-mail.");
    CHECK(first(job(s,L"サーバーを起動します。サーバを確認する。"))==
          L"サーバーを起動します。サーバーを確認します。");
    CHECK(first(job(s,L"サーバールームでサーバを確認します。")).empty());
    auto pinned=job(s,L"The color of the colour chart.");
    pinned.styles={{StyleKind::variant,L"color",L"colour",{},Language::english,true},
                   {StyleKind::variant,L"colour",L"color",{},Language::english,false}};
    CHECK(first(pinned)==L"The colour of the colour chart.");
    auto consistent=job(s,L"The color is red. Please meat me to discuss the colour.");
    auto variants=suggest(consistent);
    CHECK(variants.alternatives.size()==2);
    if (variants.alternatives.size()==2) {
        const auto& alternative=variants.alternatives.back();
        CHECK(alternative.text==L"The color is red. Please meet me to discuss the color.");
        std::vector<bool> grammar;
        for (const auto& diff:alternative.changes) grammar.push_back(!diff.style);
        CHECK(combine(consistent,alternative,grammar)==L"The color is red. Please meet me to discuss the colour.");
    }
    CHECK(s.setStyle({StyleKind::variant,L"invoice",L"bill",{}}));
    CHECK(first(job(s,L"Send the invoice. Keep the invoices."))==L"Send the bill. Keep the invoices.");
    CHECK(s.removeStyle(0));
    CHECK(first(job(s,L"please send an attachm."))==L"Please send an attachment.");
    CHECK(first(job(s,L"I will wait. can you help?"))==L"I will wait. Can you help?");
    CHECK(first(job(s,L"meat",L"Please ",L" me tomorrow."))==L"meet");
    CHECK(first(job(s,L"Could please you let meknow?"))==L"Could you please let me know?");
    CHECK(changes(L"Could please you come?",L"Could you please come?",false).size()==1);
    CHECK(first(job(s,L"I look forward hearing form you."))==L"I look forward to hearing from you.");
    CHECK(first(job(s,L"Thankyou for the the help."))==L"Thank you for the help.");
    CHECK(first(job(s,L"Hello,world !"))==L"Hello, world!");
    CHECK(first(job(s,L"我買了一張書。"))==L"我買了一本書。");
    CHECK(first(job(s,L"我買了一張書",{},L"桌。")).empty());
    CHECK(first(job(s,L"我买了一张书",{},L"桌。")).empty());
    CHECK(first(job(s,L"我去昨天公司",{},L"開會的地方。")).empty());
    CHECK(first(job(s,L"学校に勉強",{},L"しに行く。")).empty());
    CHECK(first(job(s,L"我買了一張書",{},L"。"))==L"我買了一本書");
    CHECK(first(job(s,L"她买了两张书。"))==L"她买了两本书。");
    CHECK(first(job(s,L"他寫的很好。"))==L"他寫得很好。");
    CHECK(first(job(s,L"我去明天上班。"))==L"我明天去上班。");
    CHECK(first(job(s,L"学校に勉強します。"))==L"学校で勉強します。");
    CHECK(first(job(s,L"教室に勉強しました。"))==L"教室で勉強しました。");
    CHECK(first(job(s,L"昨日は学校に行くました。"))==L"昨日は学校に行きました。");
    CHECK(first(job(s,L"我用OpenAI測試,很好!"))==L"我用 OpenAI 測試，很好！");
    const auto group=job(s,L"Please meat me. 我買了一張書。学校に勉強します。");
    const auto result=suggest(group);
    CHECK(!result.alternatives.empty());
    if (!result.alternatives.empty()) {
        auto& a=result.alternatives.front();
        CHECK(a.changes.size()==3);
        CHECK(combine(group,a,{false,true,false})==L"Please meat me. 我買了一本書。学校に勉強します。");
        CHECK(combine(group,a,{true,false,true})==L"Please meet me. 我買了一張書。学校で勉強します。");
    }
    for (View text:{L"Try the new meat menu.",L"I have a quest.",L"Please MeatMe at noon.",
                    L"The list of items is long. They are here.",L"A sweetmeat merchant.",L"Buy a meat meal.",
                    L"Do not alter \"Please meat me.\"",L"OpenAI v2.1 costs 3.50.",L"meat_me = 1",
                    L"https://example.org/teh",L"我買了一張書桌。",L"這是一個書店。",L"学校に行きます。",
                    L"我去昨天開會的地方。",L"学校に勉強しに行きます。",L"会社に働きかけます。"})
        CHECK(first(job(s,text)).empty());
    CHECK(s.setStyle({StyleKind::preserve,L"meat",{}, {}}));
    CHECK(first(job(s,L"Please meat me.")).empty());
    CHECK(first(job(s,L"Meat me.")).empty());
    CHECK(s.removeStyle(0));
    CHECK(s.setStyle({StyleKind::name,L"Teh",{}, {}}));
    CHECK(first(job(s,L"Please contact Teh.")).empty());
    CHECK(s.removeStyle(0));
}
void readings(Session& s) {
    auto reconsider=[&](View target,View left,View right={}) {
        return first(job(s,target,left,right,Action::reconsider));
    };
    CHECK(reconsider(L"はし",L"川に架かる")==L"橋");
    CHECK(reconsider(L"ハシ",{},L"で麺を食べる")==L"箸");
    CHECK(reconsider(L"橋",{},L"でラーメンを食べる")==L"箸");
    CHECK(reconsider(L"機会",L"工場の",L"を修理した。")==L"機械");
    CHECK(reconsider(L"きかい",L"貴重な")==L"機会");
    CHECK(reconsider(L"理发",L"国会讨论")==L"立法");
    CHECK(reconsider(L"权利",L"不能滥用")==L"权力");
    CHECK(first(job(s,L"橋で麺を食べます。"))==L"箸で麺を食べます。");
    CHECK(first(job(s,L"箸を渡りました。"))==L"橋を渡りました。");
    CHECK(first(job(s,L"橋を取った。",{},L"ラーメンを食べるためだ。"))==L"箸を取った。");
    CHECK(first(job(s,L"橋を取った。",{},L"\nラーメンを食べるためだ。")).empty());
    CHECK(first(job(s,L"川の橋で麺を食べた。")).empty());
    CHECK(first(job(s,L"他今天去立法。",{},L"他要去剪头发。"))==L"他今天去理发。");
    CHECK(first(job(s,L"議會旁有一家理髮店。")).empty());
    CHECK(first(job(s,L"禁止滥用权利。"))==L"禁止滥用权力。");
    auto o=s.options();o.traditional=true;s.configure(o);
    CHECK(reconsider(L"立法",L"At a hair salon, ")==L"理髮");
    CHECK(reconsider(L"quanli",L"人人有投票的")==L"權利");
    CHECK(first(job(s,L"他今天去立法。",{},L"他要去剪頭髮。"))==L"他今天去理髮。");
    o.zhuyin=true;s.configure(o);
    // Explicit tones must never be replaced with candidates from Pinyin.
    auto marked=job(s,L"ㄌㄧˋㄈㄚˇ",L"剪頭髮",{},Action::chinese);
    CHECK(first(marked)==L"立法");
    auto result=suggest(marked);
    CHECK(std::none_of(result.alternatives.begin(),result.alternatives.end(),
        [](const Alternative& a){return a.text==L"理髮";}));
    CHECK(first(job(s,L"ㄑㄩㄢˊㄌㄧˋ",L"保障基本",{},Action::chinese))==L"權利");
    CHECK(first(job(s,L"ㄑㄩㄢˊㄌㄧˋ",L"禁止濫用",{},Action::chinese))==L"權力");
}
void incomplete(const Lexicon& lex) {
    Buffer b(lex);
    auto o=b.session.options();
    o.assist.enabled=true;
    auto offered=[&](View typed,View value) {
        b.before=typed;
        const auto& p=b.panel();
        return std::any_of(p.choices.begin(),p.choices.end(),[&](const Choice& candidate) {
            return candidate.text==value && candidate.source==Source::conversion && !candidate.automatic;
        });
    };
    b.session.configure(o);
    CHECK(!offered(L"niha",L"你好"));
    o.assist.manual=false;b.session.configure(o);
    CHECK(offered(L"niha",L"你好") && b.choose(L"你好") && b.before==L"你好");
    CHECK(offered(L"konnich",L"こんにちは") && b.choose(L"こんにちは") && b.before==L"こんにちは");
    CHECK(offered(L"arigat",L"ありがとう"));
    CHECK(!offered(L"https://example.org/niha",L"你好"));
    CHECK(!offered(L"Niha",L"你好"));
    b.after=L"o";CHECK(!offered(L"niha",L"你好"));b.after.clear();
    b.session.reject(L"niha");CHECK(!offered(L"niha",L"你好"));
    o.traditional=true;b.session.configure(o);
    CHECK(offered(L"zhongg",L"中國"));
    o.zhuyin=true;b.session.configure(o);
    CHECK(!offered(L"zhongg",L"中國"));
    CHECK(offered(L"ㄋㄧˇㄏ",L"你好"));
    CHECK(offered(L"ㄋㄧㄏ",L"你好"));
    CHECK(!offered(L"ㄋㄧˋㄏ",L"你好"));
    CHECK(offered(L"su3c",L"你好") && b.choose(L"你好") && b.before==L"你好");
    CHECK(!offered(L"su4c",L"你好"));
    CHECK(offered(L"ㄉㄧㄢˋㄋ",L"電腦"));
    o.assist.completion=false;b.session.configure(o);
    CHECK(!offered(L"ㄋㄧˇㄏ",L"你好"));
    o.assist.completion=true;o.assist.minConfidence=100;b.session.configure(o);
    CHECK(!offered(L"ㄋㄧˇㄏ",L"你好"));
    o.assist.minConfidence=80;b.session.configure(o);b.policy.sensitive=true;
    CHECK(!offered(L"ㄋㄧˇㄏ",L"你好"));
}
}
int wmain() {
    auto lex=mori::embedded();
    if (!lex.ready()) return 2;
    mori::Session s(lex);
    auto o=s.options();o.assist.enabled=true;s.configure(o);
    corrections(s);
    readings(s);
    incomplete(lex);
    std::printf("%d proofreading checks, %d failures\n",checks,failures);
    return failures ? 1 : 0;
}
