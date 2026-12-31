#include "mori.h"
#include "../tools/buffer.h"
#include <stdexcept>

namespace mori {
void testLattice(const Lexicon& lex) {
    auto check=[](bool pass,const char* description) {
        if (!pass) throw std::runtime_error(description);
    };
    auto expect=[&](View typed,View expected,const char* description) {
        Buffer b(lex);
        b.type(typed);
        check(b.before==expected && b.after.empty(),description);
    };
    expect(L"women jintian qu beijing ",L"我们今天去北京","Pinyin across four boundaries");
    expect(L"women jin tian qu bei jing ",L"我们今天去北京","spaced Pinyin syllables");
    expect(L"I think women keyi ",L"I think 我们可以","revise women, preserve English prefix");
    expect(L"womenjintianqubeijing ",L"我们今天去北京","contiguous Pinyin");
    expect(L"nimen mingtian qu shanghai ",L"你们明天去上海","new pronoun, time and destination");
    expect(L"wo yao he kafei ",L"我要喝咖啡","modal, verb and object");
    expect(L"wo yao yi bei shui.",L"我要一杯水。","numeral, classifier and noun");
    expect(L"watashi wa nihongo wo benkyou shiteimasu.",L"私は日本語を勉強しています。","Japanese particles");
    expect(L"watashiwasushiwotabemasu ",L"私は寿司を食べます","contiguous Japanese");
    expect(L"mizu wo nomimashita ",L"水を飲みました","polite past");
    expect(L"gakkouniitta ",L"学校に行った","irregular past");
    expect(L"tabemasen ",L"食べません","negative ending");
    expect(L"tanoshikunakatta desu.",L"楽しくなかったです。","adjective negative past");
    expect(L"yondekudasai.",L"読んでください。","voiced request ending");
    expect(L"hataraiteimasu.",L"働いています。","progressive verb ending");
    expect(L"oyoideimasu.",L"泳いでいます。","voiced progressive ending");
    expect(L"oyoganai.",L"泳がない。","voiced negative ending");
    expect(L"hashiranaide.",L"走らないで。","godan negative request");
    expect(L"hatarakanakatta.",L"働かなかった。","godan negative past");
    expect(L"hajimenai.",L"始めない。","ichidan negative");
    expect(L"awanai.",L"会わない。","godan negative stem with wa");
    expect(L"nihaokonnichiwa ",L"你好こんにちは","Chinese into Japanese");
    expect(L"konnichiwanihao ",L"こんにちは你好","Japanese into Chinese");
    expect(L"hellonihao ",L"hello 你好","English into Chinese");
    for (View s:{L"women in technology ",L"women are beautiful ",L"I think women ",
                 L"women he admired.",L"are made in japan.",L"tokyo to osaka by train.",
                 L"men and women ",L"I like sushi and ramen. ",L"the women in Tokyo have a plan."})
        expect(s,s,"English phrase incorrectly converted");

    Buffer b(lex);
    b.type(L"women keyi ");
    check(b.before==L"我们可以" && b.press(Key::backspace) && b.before==L"women keyi",
          "backspace restores all raw words");
    b.type(L" ");
    check(b.before==L"women keyi ","rejected phrase converted a second time");
    Buffer selection(lex);
    selection.selected=L"women jintian qu beijing";
    check(selection.press(Key::reparse) && selection.choose(L"我们今天去北京") &&
          selection.before==L"我们今天去北京" && selection.selected.empty(),"F6 phrase selection");
    Buffer mixed(lex);
    mixed.selected=L"I think women keyi";
    check(mixed.press(Key::reparse) && mixed.choose(L"I think 我们可以") &&
          mixed.before==L"I think 我们可以","F6 preserves English capitalization");

    // Compare the incremental cache to a cold search on every prefix and
    // on a branch after backspacing into a different continuation.
    Lattice warm;
    auto compare=[&](View left) {
        Context ctx{left,{},{}};
        Panel a=decode(lex,Preferences{},ctx,Intent::typing), b=a;
        Lattice cold;
        check(warm.extend(lex,ctx,a)==cold.extend(lex,ctx,b),"wrong cached phrase status");
        check(a.raw==b.raw && a.before==b.before && a.choices.size()==b.choices.size(),
              "wrong cached phrase span");
        for (size_t i=0;i<a.choices.size();++i)
            check(a.choices[i].text==b.choices[i].text && a.choices[i].automatic==b.choices[i].automatic &&
                  a.choices[i].score==b.choices[i].score,"wrong cached phrase candidate");
    };
    for (View s:{L"womenjintianqubeijing",L"womenkeyi",L"watashiwasushiwotabemasu"}) {
        for (size_t n=1;n<=s.size();++n) compare(s.substr(0,n));
        for (size_t n=s.size();n>5;--n) compare(s.substr(0,n-1));
    }
    for (View s:{L"私wo",L"今天wo",L"women keyi",L"women in tech"}) compare(s);
}
} // namespace mori
