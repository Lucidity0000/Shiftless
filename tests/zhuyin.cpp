#include "../tools/buffer.h"
#include <cstdio>

extern int failures,checks;
#define CHECK(expr) do {++checks; if (!(expr)) {++failures; std::printf("Zhuyin FAIL %d: %s\n",__LINE__,#expr);}} while(false)

namespace mori {
void testZhuyin(const Lexicon& lex) {
    const Options enabled{.zhuyin=true};
    auto expect=[&](View input,View output) {
        Buffer b(lex);
        b.session.configure(enabled);
        b.type(input);
        if (b.before!=output) {
            std::printf("Unexpected Zhuyin output for ");
            for (auto c:input) std::printf("%c",c<=127 ? int(c) : '?');
            std::printf(" ->");
            for (auto c:b.before) std::printf(" %04x",unsigned(c));
            std::puts("");
        }
        CHECK(b.before==output && b.after.empty());
    };
    expect(L"su3cl3 ",L"你好");
    expect(L"ㄋㄧˇㄏㄠˇ!",L"你好！");
    expect(L"sucl ",L"你好");
    expect(L"ㄋㄧㄏㄠ ",L"你好");
    expect(L"su3 cl3 ",L"你好");
    expect(L"5j/eji6 ",L"中国");
    expect(L"5j/jp6 ",L"中文");
    expect(L"2u04sl3 ",L"电脑");
    expect(L"su3cl3,g4ru,4!",L"你好，世界！");
    expect(L"vu,4vu,4.",L"谢谢。");
    expect(L"5j4up vu,4vu,4 ",L"注音谢谢");
    expect(L"w96j0 ",L"台湾");
    expect(L"ji394su3 ",L"我爱你");
    expect(L"su3cl3a87?",L"你好吗？");
    expect(L"ㄋㄧˇㄏㄠˇ˙ㄇㄚ?",L"你好吗？");
    expect(L"ㄋㄧˇㄏㄠˇ˙ㄇㄚㄋㄧˇ ",L"你好吗你");
    expect(L"ㄨㄛˇㄞˋㄋㄧˇ ",L"我爱你");
    expect(L"hello su3cl3 world nihongo!",L"hello 你好 world 日本語！");
    expect(L"Hello konnichiwa,su3cl3!",L"Hello こんにちは、你好！");
    expect(L"ㄇㄚˉ ",L"妈");
    expect(L"a8 ",L"妈");
    expect(L"a86 ",L"麻");
    expect(L"a83 ",L"马");
    expect(L"a84 ",L"骂");
    expect(L"a87 ",L"吗");
    expect(L"xm4 ",L"绿");
    expect(L"ㄩㄝˋ ",L"月");
    expect(L"选举ㄧㄩㄢ ",L"选举议员");
    expect(L"选举ㄧˉㄩㄢˋ ",L"选举医院");
    expect(L"投票ㄑㄩㄢˊㄌㄧˋ ",L"投票权利");
    expect(L"teh ",L"the ");
    expect(L"nihao ",L"nihao ");
    expect(L"women in technology ",L"women in technology ");
    expect(L"watashi wa nihongo wo benkyou shiteimasu.",L"私は日本語を勉強しています。");
    for (View literal:{L"2024 3.14 1,000 ",L"python3 ",L"win32 ",L"user_su3cl3 ",L"const x = su3cl3 ",
                      L"git checkout su3cl3 ",L"su3cl3@host.com ",L"https://site/su3cl3 ",
                      L"su33cl3 ",L"su3cl33 ",L"ni hao ",L"good morning ",L"test.txt ",
                      L"option a. item b. a; i7 m3 h3 ",L"a,b,c. ",L"94 "})
        expect(literal,literal);

    Buffer b(lex);
    b.type(L"su3cl3 ");
    CHECK(b.before==L"su3cl3 " && b.panel().phonetic.empty());
    b.session.configure(enabled);
    for (auto input:{L"ㄌㄧˇㄏㄠˇ",L"xu3cl3"}) {
        b.before=input;
        CHECK(b.press(Key::reparse) && b.choose(L"你好") && b.before==L"你好");
    }
    b.before=L"ㄌㄧˋㄏㄠˇ";
    CHECK(b.press(Key::reparse) && !b.choose(L"你好"));
    b.before=L"ㄗㄨㄥㄍㄨㄛˊ";
    CHECK(b.press(Key::reparse) && b.choose(L"中国"));
    b.before=L"ㄗㄨㄥㄍㄨㄛˋ";
    CHECK(b.press(Key::reparse) && !b.choose(L"中国"));
    b.before=L"94";
    CHECK(b.press(Key::reparse) && b.choose(L"爱") && b.before==L"爱");
    b.before=L"su3cl3";
    CHECK(b.panel().phonetic==L"ㄋㄧˇㄏㄠˇ" && b.panel().before==6);
    CHECK(b.press(Key::translate) && b.choose(L"hello") && b.before==L"hello");
    b.before=L"su3cl3";
    b.type(L"!");
    CHECK(b.before==L"你好！" && b.press(Key::backspace) && b.before==L"su3cl3");
    b.type(L" ");
    CHECK(b.before==L"su3cl3 ");
    CHECK(b.press(Key::reparse) && b.choose(L"你好") && b.before==L"你好 ");
    b.before=L"Plan ";
    b.selected=L"ㄋㄧˇ ㄏㄠˇ";
    b.after=L" end";
    CHECK(b.press(Key::reparse) && b.choose(L"你好") && b.before==L"Plan 你好" && b.after==L" end");
    b.selected=L"su3cl3";
    CHECK(b.press(Key::reparse) && b.choose(L"你好") && b.before==L"Plan 你好你好" && b.after==L" end");
    b.after.clear();
    b.before.clear();
    b.session.configure({.traditional=true,.zhuyin=true});
    b.type(L"2u04sl3 ");
    CHECK(b.before==L"電腦");
    CHECK(b.press(Key::reparse) && b.choose(L"2u04sl3") && b.before==L"2u04sl3");
    b.session.configure({.automatic=false,.zhuyin=true});
    b.before.clear();
    b.type(L"5j/eji6 ");
    CHECK(b.before==L"5j/eji6 ");
    CHECK(b.press(Key::reparse) && b.choose(L"中国"));
    b.session.configure({.mode=Mode::code,.zhuyin=true});
    b.before.clear();
    b.type(L"su3cl3");
    CHECK(!b.panel().visible() && b.press(Key::reparse) && b.choose(L"你好"));
    b.session.configure(enabled);
    b.before=L"su3cl3";
    b.policy.sensitive=true;
    CHECK(!b.panel().visible() && !b.press(Key::reparse));
    b.policy={};
    b.session.configure({});
    b.before.clear();
    b.type(L"nihao ");
    CHECK(b.before==L"你好");
}
} // namespace mori
