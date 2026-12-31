#include "../tools/buffer.h"
#include "resource.h"
#include "ranker.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <thread>
using namespace mori;
namespace mori {void testLattice(const Lexicon&);void testZhuyin(const Lexicon&);void testTraditional(const Lexicon&);}

int failures=0,checks=0;
#define CHECK(expr) do {++checks; if (!(expr)) {++failures; std::printf("FAIL %d: %s\n",__LINE__,#expr);}} while(false)
int wmain() {
    const Lexicon lex=embedded();
    CHECK(lex.ready());
    testZhuyin(lex);
    testTraditional(lex);
    try {testLattice(lex);}
    catch (const std::exception& e) {std::printf("Phrase search failed: %s\n",e.what());++failures;}
    CHECK(lex.english(L"water"));
    CHECK(!lex.english(L"asdfzzzzz"));
    CHECK(!Lexicon(nullptr,123).ready());
    CHECK(hiragana(L"gakkou")==L"がっこう");
    CHECK(hiragana(L"konnichiha")==L"こんにちは");
    CHECK(hiragana(L"kan'i")==L"かんい");
    CHECK(hiragana(L"ryokou")==L"りょこう");
    CHECK(katakana(hiragana(L"ko-hi-"))==L"コーヒー");
    CHECK(hiragana(L"kyx").empty());
    auto replay=[&](View v) {Buffer b(lex);b.type(v);return b.before+b.after;};
    CHECK(replay(L"Hello konnichiwa,nihao!")==L"Hello こんにちは、你好！");
    CHECK(replay(L"nihongo shijie hello ")==L"日本語世界 hello ");
    CHECK(replay(L"the women in Tokyo have a plan.")==L"the women in Tokyo have a plan.");
    CHECK(replay(L"watashiwagakuseidesu.")==L"私は学生です。");
    CHECK(replay(L"zhongguoren.")==L"中国人。");
    CHECK(replay(L"ni hao,shi jie!")==L"你好，世界！");
    CHECK(replay(L"ni shi laoshi ma?")==L"你是老师吗？");
    CHECK(replay(L"ni shi xuesheng ma?")==L"你是学生吗？");
    CHECK(replay(L"my ma?")==L"my ma?");
    CHECK(replay(L"先にitteimashita.")==L"先に行っていました。");
    CHECK(replay(L"本をyondeimashita.")==L"本を読んでいました。");
    CHECK(replay(L"駅にikanakatta.")==L"駅に行かなかった。");
    CHECK(replay(L"朝食をtabenai.")==L"朝食を食べない。");
    CHECK(replay(L"ここでmatanaidekudasai.")==L"ここで待たないでください。");
    CHECK(replay(L"お茶をnondeimasen.")==L"お茶を飲んでいません。");
    CHECK(replay(L"寝てからkonakatta.")==L"寝てから来なかった。");
    CHECK(replay(L"wo ai ni! wo xi huan zhong wen.")==L"我爱你！ 我喜欢中文。");
    CHECK(replay(L"zai jian.")==L"再见。");
    CHECK(replay(L"xie xie ")==L"谢谢");
    CHECK(replay(L"arigatou gozaimasu.")==L"ありがとうございます。");
    CHECK(replay(L"nihaozhongguo ")==L"你好中国");
    CHECK(replay(L"ginkou fanqie ")==L"銀行番茄");
    CHECK(replay(L"hello 3.14,1,000")==L"hello 3.14,1,000");
    CHECK(replay(L"HTTP my_teh x@teh.com https://teh.site/nihao ")==L"HTTP my_teh x@teh.com https://teh.site/nihao ");
    CHECK(replay(L"\\alpha \\pi \\neq ^2 -> ")==L"α π ≠ ² → ");
    CHECK(replay(L";brb ")==L"be right back ");
    CHECK(replay(L"Teh wrold!")==L"The world!");
    {
        Buffer b(lex);
        b.type(L"teh ");
        b.before=L"teh"; // host-native undo
        b.type(L" ");
        CHECK(b.before==L"teh ");
        b.type(L"ni hao!");
        CHECK(b.press(Key::backspace));
        b.type(L"!");
        CHECK(b.before==L"teh ni hao!");
    }
    {
        Buffer b(lex);
        b.selected=L"がっこう";
        CHECK(b.press(Key::reparse));CHECK(b.choose(L"学校"));
        b.selected=L"ガッコウ";
        CHECK(b.press(Key::reparse));CHECK(b.choose(L"学校"));
        b.selected=L"走走走";
        CHECK(!b.press(Key::synonyms));
        b.selected.clear();
        b.before=L"他跑的很快";
        CHECK(b.panel().choices.at(0).source==Source::grammar);
        CHECK(b.choose(L"跑得很快"));CHECK(b.before==L"他跑得很快");
        b.before=L"こんにちわ";
        CHECK(b.choose(L"こんにちは"));
        b.before=L"";
        b.selected=L"friend";
        CHECK(b.press(Key::translate));CHECK(b.choose(L"朋友"));
    }
    {
        Buffer b(lex);
        b.type(L"teh ");
        CHECK(b.before==L"the ");
        CHECK(b.press(Key::backspace));
        CHECK(b.before==L"teh");
        b.type(L" teh. teh ");
        CHECK(b.before==L"teh teh. teh ");
        b.session.reset(); b.type(L"teh ");
        CHECK(b.before.ends_with(L"the "));
    }
    {
        Buffer b(lex);
        b.type(L"teh ");
        b.after=L"external";
        CHECK(!b.press(Key::backspace));
        CHECK(b.before==L"the");
        b.before=L"teh"; b.after=L"more";
        b.type(L" ");
        CHECK(b.before==L"teh ");
    }
    {
        Buffer b(lex);
        b.type(L"nihao ");
        CHECK(b.press(Key::reparse));
        CHECK(b.choose(L"nihao"));
        b.type(L" ");
        CHECK(b.before==L"nihao ");
    }
    {
        Buffer b(lex);
        b.type(L"she are");
        CHECK(b.panel().choices.at(0).source==Source::grammar);
        CHECK(b.choose(L"is"));
        CHECK(b.before==L"she is");
        b.type(L" fast");
        CHECK(b.press(Key::synonyms)); CHECK(b.choose(L"rapid"));
        CHECK(b.before==L"she is rapid");
        b.selected=L"water";
        CHECK(b.press(Key::translate)); CHECK(b.choose(L"水"));
        b.before=L"ありがとう";
        CHECK(b.press(Key::translate)); CHECK(b.choose(L"thanks"));
        CHECK(b.before==L"thanks");
    }
    {
        Buffer b(lex);
        b.type(L"thank you");
        CHECK(b.panel().ghost==L" for your time");
        CHECK(b.press(Key::tab)); CHECK(b.before==L"thank you for your time");
        CHECK(!b.press(Key::tab));
        b.before=L"please let"; b.after=L"xyz";
        CHECK(b.panel().ghost.empty());
    }
    {
        Buffer b(lex);
        b.type(L"руддщ");
        CHECK(b.choose(L"hello"));
        b.before=L"くいりりら";
        CHECK(b.press(Key::reparse));CHECK(b.choose(L"hello"));
        b.before=L"nihao";
        CHECK(b.press(Key::translate));CHECK(b.choose(L"こんにちは"));
        b.before=L"women";
        CHECK(b.press(Key::reparse));CHECK(b.choose(L"我们"));
        b.before=L"nihao!";b.session.blur();
        CHECK(!b.press(Key::backspace));
        b.before=L"nih ao"; b.selected=L"nihao";
        CHECK(b.press(Key::reparse)); CHECK(b.choose(L"你好"));
        b.before=L"hlelo";
        CHECK(b.press(Key::reparse));CHECK(b.choose(L"hello"));
        b.before=L"nih as"; b.selected=L"gakkou";
        CHECK(b.press(Key::reparse));CHECK(b.choose(L"がっこう"));
    }
    {
        Buffer b(lex);
        b.type(L"("); CHECK(b.after==L")");
        CHECK(b.press(Key::backspace));CHECK(b.before.empty() && b.after.empty());
        b.type(L"(test)"); CHECK(b.before==L"(test)" && b.after.empty());
        b.before.clear(); b.selected=L"中文"; b.type(L"("); CHECK(b.before==L"（中文）");
        b.before.clear(); b.type(L"nihongo "); b.type(L","); CHECK(b.before==L"日本語、");
    }
    for (auto policy : {Policy{true}, Policy{false,true},Policy{false,false,true},
                        Policy{false,false,false,true},Policy{false,false,false,false,true}}) {
        Buffer b(lex); b.policy=policy; b.type(L"nihao teh (");
        CHECK(b.before==L"nihao teh ("); CHECK(!b.panel().visible()); CHECK(!b.press(Key::reparse));
        CHECK(!b.session.request(b.context()));
    }
    {
        Buffer b(lex);
        b.before=L"hashi"; CHECK(b.choose(L"箸"));
        b.before=L"hashi"; CHECK(b.panel().choices.at(0).text==L"箸");
        b.session.reset(); CHECK(b.panel().choices.at(0).text==L"橋");
        b.before=L"sushi hashi";
        b.panel(); auto req=b.session.request(b.context());
        CHECK(req.has_value());
        if (req) {
            const auto ranked=semanticRank(*req);
            b.type(L"x"); b.panel(); CHECK(!b.session.rerank(ranked));
            b.before=L"sushi hashi"; b.panel();
            req=b.session.request(b.context());
            CHECK(req && b.session.rerank(semanticRank(*req)));
            CHECK(b.panel().choices.at(0).text==L"箸");
            b.before=L"river hashi";b.panel();
            req=b.session.request(b.context());
            b.press(Key::next);
            CHECK(req && !b.session.rerank(semanticRank(*req)));
            Ranker ranker;
            std::optional<Ranking> result;
            for (int i=0;i<200 && !result;++i) {
                if (i%20==0) ranker.submit(*req);
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                result=ranker.poll();
            }
            CHECK(result && result->generation==req->generation);
        }
    }
    {
        Buffer b(lex);
        b.before=L"time nihao";
        auto old=b.panel().choices.front().text;
        Ranking lift{b.panel().generation};
        lift.bonus[1]=500;
        CHECK(b.session.rerank(lift));
        CHECK(b.panel().choices.front().text==old);
        CHECK(!b.session.rerank(lift));
        b.type(L" ");CHECK(b.before==L"time 你好");
        b.before=L"nihao";b.after=L"later";
        CHECK(!b.press({Key::character,L'.'}));
        b.before=L"hello "; b.after.clear();
        CHECK(b.press(Key::synonyms));CHECK(b.choose(L"hi"));
        CHECK(b.before==L"hi ");
    }
    {
        Buffer b(lex);
        b.type(L"teh"); CHECK(b.press(Key::cancel)); b.type(L" ");CHECK(b.before==L"teh ");
        b.selected=Text(257,L'x');CHECK(!b.press(Key::reparse));
    }
    // Replay arbitrary snapshots to check range invariants at boundaries,
    // with and without selections, and in long documents.
    std::mt19937 rng(321789);
    constexpr View alphabet=L"abcznihao' -.,()!?^2中文語か";
    int invalid=0;
    Session session(lex);
    for (int i=0;i<10000;++i) {
        auto randomText=[&](size_t n) {
            Text s;
            for (size_t k=0;k<n;++k) s+=alphabet[rng()%alphabet.size()];
            return s;
        };
        const Text left=randomText(rng()%130),right=randomText(rng()%35);
        const Text selected=randomText(i%4==0 ? rng()%270 : 0);
        Context ctx{left,selected,right,{},left.size()+1};
        const auto &p=session.observe(ctx);
        if (p.choices.size()>MaxChoices || (p.visible() && p.before>left.size())) ++invalid;
        auto event=Event{Key(rng()%(unsigned(Key::review)+1)),alphabet[rng()%alphabet.size()]};
        auto e=session.press(ctx,event);
        if (e.before>left.size() || e.after>right.size() || e.back>e.text.size() ||
            (e.write && !e.handled) || (e.stepOver && right.empty()) ||
            (!ctx.allowed() && e.handled)) ++invalid;
    }
    CHECK(!invalid);
    std::printf("%d checks, %d failed\n",checks,failures);
    return failures ? 1 : 0;
}
