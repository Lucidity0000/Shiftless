#include "../tools/buffer.h"
#include "writing.h"
#include "typing_fixtures.h"
#include <algorithm>
#include <cstdio>

extern int failures,checks;
#define CHECK(expr) do {++checks; if (!(expr)) {++failures; std::printf("Traditional FAIL %d: %s\n",__LINE__,#expr);}} while(false)

namespace mori {
void testTraditional(const Lexicon& lex) {
    const Options tw{.traditional=true},hk{.traditional=true,.hongKong=true};
    auto type=[&](Options o, View input) {
        Buffer b(lex);
        b.session.configure(o);
        b.type(input);
        return b.before;
    };
    const View input=L"toufa fazhan huanghou yihou ganbu ganjing mianbao limian gongli ";
    CHECK(type(tw,input)==L"頭髮發展皇后以後幹部乾淨麵包裡面公里");
    CHECK(type(hk,input)==L"頭髮發展皇后以後幹部乾淨麵包裏面公里");
    CHECK(type({},input)==L"头发发展皇后以后干部干净面包里面公里");
    CHECK(type(tw,L"taifeng taideng ganbei ganshe ")==L"颱風檯燈乾杯干涉");
    CHECK(type(tw,L"tou fa fa zhan huang hou yi hou gan bu gan jing mian bao li mian gong li ")==
          L"頭髮發展皇后以後幹部乾淨麵包裡面公里");
    CHECK(type(tw,L"toufafazhan huanghouyihou ganbuganjing mianbaolimiangongli ")==
          L"頭髮發展皇后以後幹部乾淨麵包裡面公里");
    CHECK(type(tw,L"頭fa 皇hou 公li ")==L"頭髮皇后公里");
    CHECK(type(tw,L"hello konnichiwa,nihao!")==L"hello こんにちは、你好！");
    CHECK(type(tw,L"women in technology ")==L"women in technology ");
    CHECK(type(tw,L"const x = toufa ")==L"const x = toufa ");
    CHECK(type(tw,L"https://site/toufa ")==L"https://site/toufa ");
    CHECK(type(tw,L"women jintian qu beijing.")==L"我們今天去北京。");
    for (const auto& sample:fixtures::english)
        CHECK(type(tw,sample.input)==(sample.expected.empty() ? sample.input : sample.expected));
    for (const auto& sample:fixtures::japanese)
        CHECK(type(hk,sample.input)==(sample.expected.empty() ? sample.input : sample.expected));
    const View text=L"头发和发展。头发、皇后、以后、干部、干净、面包、里面、公里";
    const View translated=L"頭髮和發展。頭髮、皇后、以後、幹部、乾淨、麵包、裡面、公里";
    CHECK(mapChinese(text,true)==translated);
    CHECK(mapChinese(translated,false)==text);
    CHECK(mapChinese(L"台湾台风台灯",true)==L"臺灣颱風檯燈");
    CHECK(mapChinese(L"里面",true,true)==L"裏面");
    CHECK(mapChinese(L"裏面",false)==L"里面");
    CHECK(mapChinese(L"发",true,false,L"頭")==L"髮");
    CHECK(mapChinese(L"发",true,false,{},L"型")==L"髮");
    CHECK(mapChinese(L"后",true,false,L"皇")==L"后");
    CHECK(mapChinese(L"里",true,true,L"公")==L"里");

    Buffer b(lex);
    b.session.configure(tw);
    auto offers=[&](View reading, View output) {
        b.before=reading;
        if (!b.press(Key::reparse)) return false;
        const auto& choices=b.panel().choices;
        return std::any_of(choices.begin(),choices.end(),[&](const Choice& c){return c.text==output;});
    };
    for (auto [raw,forms]:std::initializer_list<std::pair<View,View>>{
             {L"fa",L"發髮"},{L"gan",L"乾幹干"},{L"hou",L"後后"},{L"li",L"裡裏里"},
             {L"mian",L"麵面"},{L"tai",L"台臺檯颱"},{L"发",L"發髮"},{L"后",L"後后"}}) {
        for (auto c:forms) {
            const bool offered=offers(raw,Text(1,c));
            if (!offered) std::printf("missing form: U+%04x\n",unsigned(c));
            CHECK(offered);
        }
    }
    CHECK(offers(L"lifa",L"理髮") && offers(L"lifa",L"立法"));
    CHECK(offers(L"faxing",L"髮型") && offers(L"faxing",L"發行"));
    CHECK(offers(L"ruanti",L"軟體"));
    {
        Buffer chosen(lex);
        chosen.session.configure(tw);
        chosen.before=L"請開";chosen.selected=L"台";chosen.after=L"燈";
        CHECK(chosen.press(Key::reparse) && chosen.press(Key::accept) &&
              chosen.before==L"請開檯" && chosen.after==L"燈");
        chosen.before.clear();chosen.after.clear();chosen.selected=L"China";
        CHECK(chosen.press(Key::translate) && chosen.press(Key::accept) && chosen.before==L"中國");
        chosen.selected=L"China";
        CHECK(chosen.press(Key::translate) && chosen.choose(L"中国") && chosen.before==L"中國中国");
        for (auto [term,expected]:std::initializer_list<std::pair<View,View>>{
                {L"database",L"資料庫"},{L"診断",L"診斷"},{L"sensor",L"感測器"},
                {L"cooldown",L"冷卻時間"},{L"peer review",L"同行評審"},
                {L"資料庫",L"database"},{L"血壓",L"血圧"},{L"感測器",L"センサー"},
                {L"冷卻時間",L"cooldown"},{L"同行評審",L"査読"}}) {
            chosen.before.clear();chosen.selected=term;
            CHECK(chosen.press(Key::translate) && chosen.choose(expected) && chosen.before==expected);
        }
        chosen.session.configure(hk);
        chosen.before=L"China";
        CHECK(chosen.press(Key::translate) && chosen.press(Key::accept) && chosen.before==L"中國");
        chosen.before=L"database";
        CHECK(chosen.press(Key::translate) && chosen.choose(L"數據庫"));
    }
    {
        Buffer learned(lex);
        learned.session.configure(tw);
        learned.before=L"fa";
        CHECK(learned.press(Key::reparse) && learned.choose(L"髮"));
        learned.before=L"fa";
        CHECK(learned.press(Key::reparse) && learned.panel().choices.front().text==L"髮");
        // A selection for the isolated reading must not override the word.
        learned.before=L"fazhan";
        CHECK(learned.press(Key::reparse) && learned.panel().choices.front().text==L"發展");
        learned.session.configure({.mode=Mode::incognito,.traditional=true});
        learned.before=L"fa";
        CHECK(learned.press(Key::reparse) && learned.panel().choices.front().text==L"發");
    }
    b.before=L"頭fa";
    CHECK(b.press(Key::reparse) && b.panel().choices.front().text==L"髮");
    b.before=L"皇hou";
    CHECK(b.press(Key::reparse) && b.panel().choices.front().text==L"后");
    b.before=L"看頭";
    b.selected=L"发";
    b.after=L"。";
    CHECK(b.press(Key::reparse) && b.choose(L"髮") && b.before==L"看頭髮" && b.after==L"。");
    b.before=L"今";
    b.selected=L"头发和发展";
    b.after=L"。";
    CHECK(b.press(Key::reparse) && b.choose(L"頭髮和發展") && b.before==L"今頭髮和發展" && b.after==L"。");
    b.after.clear();
    b.before.clear();
    b.type(L"toufa ");
    CHECK(b.before==L"頭髮" && b.press(Key::backspace) && b.before==L"toufa");
    b.type(L" ");
    CHECK(b.before==L"toufa ");
    b.session.configure(hk);
    b.before=L"里面";
    CHECK(b.press(Key::reparse) && b.choose(L"裏面"));
    b.before=L"裏面";
    CHECK(b.press(Key::reparse) && b.choose(L"里面"));

    Options bpm{.traditional=true,.zhuyin=true};
    CHECK(type(bpm,L"ㄊㄡˊㄈㄚˇ ㄈㄚㄓㄢˇ ")==L"頭髮發展");
    CHECK(type(bpm,L"ㄊㄡˊㄈㄚˋ ㄊㄡˊ˙ㄈㄚ ")==L"頭髮頭髮");
    CHECK(type({.zhuyin=true},L"ㄊㄡˊㄈㄚˇ ㄈㄚㄓㄢˇ ")==L"头发发展");
    CHECK(type(bpm,L"ㄍㄢˋㄅㄨˋ ㄍㄢㄐㄧㄥˋ ")==L"幹部乾淨");
    CHECK(type(bpm,L"w.6z83 z8503 ")==L"頭髮發展");
    CHECK(type(bpm,L"su3cl3 w.6z83 5j/ jp6 5j/ eji6 ")==L"你好頭髮中文中國");
    CHECK(type(bpm,L"ㄌㄧˇㄇㄧㄢˋ ")==L"裡面");
    CHECK(type(bpm,L"2u04sl3 ")==L"電腦");
    bpm.hongKong=true;
    CHECK(type(bpm,L"ㄌㄧˇㄇㄧㄢˋ ")==L"裏面");
    CHECK(type(bpm,L"w96j0 ")==L"台灣");
    b.session.configure(bpm);
    CHECK(offers(L"ㄈㄚˇ",L"髮") && !offers(L"ㄈㄚˇ",L"發"));
    CHECK(offers(L"ㄈㄚˉ",L"發") && !offers(L"ㄈㄚˉ",L"髮"));
}
} // namespace mori
