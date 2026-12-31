#include "../tools/buffer.h"
#include "resource.h"
#include "host.h"
#include <cstdio>
#if MORI_WITH_LLM
#include "assist.h"
#endif
using namespace mori;
namespace {
int errors;
#define CHECK(expr) do {if (!(expr)) {std::printf("FAIL %d: %s\n",__LINE__,#expr);++errors;}} while (false)
void browsing(const Lexicon& lex) {
    Buffer b(lex); b.type(L"shi");
    CHECK(!b.press({Key::pick,L'1'}) && !b.press(Key::nextPage));
    CHECK(b.press(Key::reparse) && b.panel().choices.size()>PageChoices);
    auto choices=b.panel().choices;
    if (choices.size()<=PageChoices) return;
    CHECK(b.press(Key::previousPage));
    auto count=b.panel().pageSize();
    CHECK(count>0 && count<=PageChoices && b.panel().pageStart()+count==choices.size());
    if (count<9) CHECK(!b.press({Key::pick,L'9'}));
    CHECK(b.press(Key::nextPage) && b.panel().cursor==0);
    CHECK(b.press(Key::nextPage) && b.panel().cursor==PageChoices);
    CHECK(b.press({Key::pick,L'1'}) && b.before==choices[PageChoices].text);
    b.before=L"shi";CHECK(b.press(Key::reparse));
    b.before=L"other";CHECK(!b.press({Key::pick,L'2'}) && b.before==L"other");
    b.before=L"thank you";CHECK(!b.panel().ghost.empty());
    b.before=L"你好";CHECK(!b.press(Key::tab) && b.before==L"你好");
    b.before=L"shi";CHECK(b.press(Key::reparse));
    b.before=L"thank you";CHECK(!b.press(Key::tab) && b.before==L"thank you");
    b.before=L"shi";CHECK(b.press(Key::reparse));
    b.before=L"nihao";CHECK(!b.press({Key::character,L' '}) && b.before==L"nihao ");
    b.session.configure({.zhuyin=true}); b.before.clear();
    b.type(L"su3cl3 ");CHECK(b.before==L"你好");
    Options o;
    CHECK(validShortcuts(o.shortcuts) && win::commandKey(VK_F8,o)==Key::translate);
    o.shortcuts[2]=VK_F4;
    CHECK(!win::commandKey(VK_F8,o) && win::commandKey(VK_F4,o)==Key::translate);
    for (unsigned vk:{VK_F2,VK_F10,VK_F7,VK_PRIOR,int('A')}) {
        o.shortcuts[2]=vk;CHECK(!validShortcuts(o.shortcuts));
    }
}
void settings(const Lexicon& lex) {
    auto check=[&](Options o,View input,View expected){
        Buffer b(lex);b.session.configure(o);b.type(input);
        CHECK(b.before==expected);
    };
    check({.spelling=false},L"teh nihao!",L"teh 你好！");
    check({.conversion=false},L"teh nihao!",L"the nihao!");
    check({.punctuation=false},L"nihao!",L"你好!");
    check({.punctuation=false},L"中文.",L"中文.");
    check({.pairing=false},L"nihao!(",L"你好！(");
    check({.automatic=false},L"teh nihao.",L"teh nihao.");
    Buffer b(lex); b.session.configure({.conversion=false});
    b.type(L"nihao");
    CHECK(b.press(Key::reparse) && b.choose(L"你好") && b.before==L"你好");
}
void snippets(const Lexicon& lex) {
    Buffer undo(lex);
    CHECK(undo.session.addWord(L"hello",L"Dear {cursor},"));
    undo.type(L"hello ");undo.panel();
    CHECK(undo.before==L"Dear " && undo.after==L", ");
    undo.before=L"hello";undo.after.clear();undo.panel(); // host Ctrl+Z
    undo.type(L" ");CHECK(undo.before==L"hello " && undo.after.empty());
    Buffer caret(lex);
    CHECK(caret.session.addWord(L"tag",L"t{cursor}ag"));
    caret.type(L"tag ");CHECK(caret.before==L"t" && caret.after==L"ag ");
    CHECK(caret.press(Key::backspace) && caret.before==L"tag" && caret.after.empty());
    caret.session.configure({.automatic=false,.zhuyin=true});
    CHECK(caret.session.addWord(L"su",L"Status {cursor}report"));
    caret.before=L"su";
    CHECK(caret.press(Key::reparse) && caret.choose(L"Status report"));
    CHECK(caret.before==L"Status " && caret.after==L"report");
    Buffer b(lex);
    CHECK(b.session.addWord(L"greet",L"Hello {cursor}!"));
    CHECK(b.session.addWord(L"stamp",L"{date} at {time}"));
    b.type(L"greet ");CHECK(b.before==L"Hello " && b.after==L"! ");
    CHECK(b.press(Key::backspace) && b.before==L"greet" && b.after.empty());
    b.type(L" ");CHECK(b.before==L"greet ");
    b.before.clear();b.after.clear();b.type(L"stamp");
    CHECK(!b.panel().choices.empty());
    if (b.panel().choices.empty()) return;
    auto s=b.panel().choices.front().text;
    CHECK(s.size()==19 && s[4]==L'-' && s[7]==L'-' && s.substr(10,4)==L" at " && s[16]==L':');
    b.type(L" ");CHECK(b.before==s+L" ");
    CHECK(b.press(Key::backspace) && b.before==L"stamp");
    b.session.configure({.mode=Mode::incognito});
    b.before.clear();b.type(L"greet ");CHECK(b.before==L"greet ");
}
void adaptation(const Lexicon& lex) {
    Buffer b(lex);
    for (int i=0;i<2;++i) {
        b.type(L"project status ");
        CHECK(b.panel().ghost!=L"update");
        b.type(L"update ");b.panel();
        b.before.clear();b.session.blur();
    }
    b.type(L"project status ");CHECK(b.panel().ghost==L"update");
    CHECK(b.press(Key::tab) && b.before==L"project status update");
    b.before=L"project status ";b.after=L"later";CHECK(b.panel().ghost.empty());
    b.after.clear();b.session.configure({.mode=Mode::incognito});CHECK(b.panel().ghost.empty());
    b.session.configure({});CHECK(b.panel().ghost.empty());
    for (int i=0;i<2;++i) {
        b.before=Text(120,L'x')+L" ";
        b.type(L"project status update ");b.panel();
    }
    b.before=L"project status ";CHECK(b.panel().ghost==L"update");
    for (int i=0;i<2;++i) {
        b.before=L"你好";b.session.blur();b.type(L"shijie ");b.panel();
        CHECK(b.before==L"你好世界");
    }
    b.before=L"你好"; CHECK(b.panel().ghost==L"世界");
    for (bool host:{false,true}) {
        Buffer undo(lex);
        for (int i=0;i<2;++i) {
            undo.before=L"你好";undo.session.blur();undo.type(L"shijie ");undo.panel();
            CHECK(undo.before==L"你好世界");
        }
        if (host) {undo.before=L"你好shijie";undo.panel();}
        else CHECK(undo.press(Key::backspace) && undo.before==L"你好shijie");
        undo.before=L"你好";CHECK(undo.panel().ghost!=L"世界");
    }
    b.session.forgetWords();CHECK(b.panel().ghost==L"，很高兴认识你！");
    for (int i=0;i<2;++i) {b.before.clear();b.type(L"my password is mountain ");b.panel();}
    b.before=L"my password is ";CHECK(b.panel().ghost.empty());
    for (int i=0;i<2;++i) {b.before.clear();b.type(L"my passphrase is mountain river ");b.panel();}
    b.before=L"is mountain ";CHECK(b.panel().ghost!=L"river");
    b.session.configure({.adaptive=false});
    for (int i=0;i<3;++i) {b.before.clear();b.type(L"project status update ");b.panel();}
    b.before=L"project status ";CHECK(b.panel().ghost.empty());
}
}
int wmain() {
    const auto lex=embedded();
    CHECK(lex.ready());browsing(lex);settings(lex);snippets(lex);adaptation(lex);
#if MORI_WITH_LLM
    Options o;o.assist.enabled=true;o.assist.manual=false;
    o.models={Backend::rules,25,128};
    Buffer b(lex);b.session.configure(o);b.before=L"After the rain, the sky ";b.panel();
    auto rank=b.session.request(b.context());
    CHECK(rank && rank->models==o.models);
    assist::Request r;r.action=assist::Action::review;
    auto job=assist::prepare(b.session,{{},L"一张书",{}},r);
    CHECK(job && job.options.models==o.models);
    auto result=assist::suggest(job);
    CHECK(!result.generated && !result.workerKiB && !result.alternatives.empty());
#endif
    std::printf("Keyboard regressions: %d failures\n",errors);
    return errors ? 1 : 0;
}
