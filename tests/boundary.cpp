#include "boundary.h"
#include "resource.h"
#include "../tools/buffer.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>

namespace {
using namespace mori;
using namespace mori::assist;
int failures=0,checks=0;
#define CHECK(expr) do {++checks;if (!(expr)) {++failures;std::printf("FAIL boundary.cpp:%d %s\n",__LINE__,#expr);}} while(false)
Options enabled() {
    Options options;
    options.assist.enabled=true;
    options.assist.manual=false;
    return options;
}
void triggers(const Lexicon& lex) {
    for (wchar_t ch:View(L"，、；：。！？")) {
        for (bool zhuyin:{false,true}) {
            Buffer b(lex);
            auto o=enabled();o.zhuyin=zhuyin;b.session.configure(o);
            for (auto reading:{zhuyin ? L"su3cl3" : L"nihao",L"konnichiwa"}) {
                if (zhuyin && View(reading)==L"konnichiwa") continue;
                b.before.clear();
                b.type(reading);
                CHECK(b.press({Key::character,ch}));
                CHECK(b.before==Text(View(reading)==L"konnichiwa" ? L"こんにちは" : L"你好")+ch);
                CHECK(b.press(Key::backspace) && b.before==reading);
                CHECK(!b.press({Key::character,ch}) && b.before==Text(reading)+ch);
            }
        }
    }
    for (wchar_t ch:View(L" .,;:!?，、；：。！？")) {
        Buffer b(lex);
        auto o=enabled();o.assist.trusted=true;b.session.configure(o);
        b.type(L"If you have any ques");
        CHECK(b.press({Key::character,ch}) && b.before==Text(L"If you have any questions")+ch);
        CHECK(b.press(Key::backspace) && b.before==L"If you have any ques");
        CHECK(!b.press({Key::character,ch}) && b.before==Text(L"If you have any ques")+ch);
    }
    for (int i=0;i<14;++i) {
        Buffer b(lex);
        auto o=enabled();o.assist.trusted=true;
        switch (i) {
        case 0:o.assist.trusted=false;break;
        case 1:o.assist.manual=true;break;
        case 2:o.assist.enabled=false;break;
        case 3:o.assist.correction=false;break;
        case 4:o.automatic=false;break;
        case 5:o.assist.space=false;break;
        case 6:o.assist.minConfidence=100;break;
        case 7:o.mode=Mode::code;break;
        case 8:b.policy.sensitive=true;break;
        case 9:b.after=L"tion";break;
        case 10:b.session.pausePredictions(true);break;
        case 11:CHECK(b.session.setStyle({StyleKind::preserve,L"ques",{}, {}}));break;
        case 12:o.assist.review=false;break;
        case 13:CHECK(b.session.setStyle({StyleKind::avoid,L"question",{}, {}}));break;
        }
        b.session.configure(o);
        b.before=L"Can I ask you a ques";
        CHECK(!b.press({Key::character,L' '}) && b.before==L"Can I ask you a ques ");
    }
    Buffer b(lex);
    auto o=enabled();o.assist.punctuation=false;o.assist.trusted=true;b.session.configure(o);
    b.before=L"Can I ask you a ques";
    CHECK(!b.press({Key::character,L'?'}) && b.before==L"Can I ask you a ques?");
    b.before.pop_back();
    CHECK(b.press({Key::character,L' '}) && b.before==L"Can I ask you a question ");
    b.session.pausePredictions(true);
    b.session.configure(o);
    CHECK(b.session.predictionsPaused());
    b.session.configure({});
    b.session.configure(o);
    CHECK(!b.session.predictionsPaused());
    o.assist.punctuation=true;
    b.session.configure(o);
    b.before=L"Can you send an attachm";
    CHECK(b.press({Key::character,L'?'}) && b.before==L"Can you send an attachment?");
    CHECK(b.press(Key::backspace) && b.before==L"Can you send an attachm");
    b.before=L"Can I ask you a quest";
    CHECK(!b.press({Key::character,L' '}) && b.before==L"Can I ask you a quest ");
    b.session.pausePredictions(true);
    b.session.reset();
    CHECK(!b.session.predictionsPaused());
}
std::optional<ReviewPreview> wait(BoundaryReview& review,Buffer& b) {
    for (int i=0;review.pending() && i<500;++i) {
        review.poll(b.session,b.context());
        if (review.pending()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return review.preview(b.session,b.context());
}
void delayed(const Lexicon& lex) {
    BoundaryReview review;
    Buffer b(lex);
    auto o=enabled();b.session.configure(o);
    auto observe=[&] {b.panel();review.observe(b.session,b.context());};
    auto remapped=o;remapped.shortcuts[3]=0x7a;
    b.session.configure(remapped);b.before=L"This will effect the outcome.";observe();
    CHECK(wait(review,b) && review.caption().starts_with(L"F11 "));
    review.clear();b.session.configure(o);
    for (auto clock:{L"5:30.",L"23:59!",L"08:00?"}) {
        b.before=Text(L"Ravi, please meat me at ")+clock;
        observe();
        auto marker=wait(review,b);
        CHECK(marker && marker->proposal.text==Text(L"Ravi, please meet me at ")+clock);
        review.clear();
    }
    for (auto token:{L"24:00.",L"5:60.",L"12:3.",L"abc12:00.",L"v2.3.",L"code_name 5:30."}) {
        b.before=Text(L"Please meat me at ")+token;
        observe();
        CHECK(!review.pending());
        review.clear();
    }
    for (View trigger:{L" ",L",",L";",L":",L".",L"!",L"?",L"，",L"、",L"；",L"：",L"。",L"！",L"？",L"\r",L"\r\n"}) {
        review.clear();
        b.before=L"Please meat me";
        CHECK(!b.press(Key::accept));
        b.before+=trigger;observe();CHECK(review.pending());
        const auto original=b.before;
        b.before+=L" Next";observe();
        auto preview=wait(review,b);
        CHECK(preview && b.before==original+L" Next");
        if (!preview) continue;
        const auto edit=preview->replacement(preview->proposal.text);
        CHECK(edit.write && edit.before>=edit.trailing && edit.trailing>=5);
        auto result=b.before;
        result.replace(result.size()-edit.before,edit.before-edit.trailing,edit.text);
        CHECK(result==Text(L"Please meet me")+Text(trigger)+L" Next");
    }
    for (int i=0;i<8;++i) {
        review.clear();b.session.configure(o);b.before=L"Please meat me.";observe();
        CHECK(review.pending());
        switch (i) {
        case 0:b.before.pop_back();break;
        case 1:b.before[2]=L'x';break;
        case 2:b.selected=L"Selected";break;
        case 3:b.policy.readOnly=true;break;
        case 4:b.after=L" intervening edit";break;
        case 5:b.session.pausePredictions(true);break;
        case 6:b.session.configure({Mode::literal});break;
        case 7:review.clear();break;
        }
        CHECK(!wait(review,b) && !review.visible() && !review.pending());
        b.policy={};b.after.clear();b.selected.clear();b.session.pausePredictions(false);
    }
    for (int i=0;i<7;++i) {
        auto opt=o;
        b.before=L"Please meat me.";
        if (!i) opt.assist.proofreading=false;
        if (i==1) opt.assist.punctuation=false;
        if (i==2) opt.assist.minConfidence=91;
        if (i==3) opt.mode=Mode::code;
        if (i==4) opt.assist.manual=true;
        if (i==5) {b.before.back()=L' ';opt.assist.correction=false;}
        if (i==6) {b.before.back()=L' ';opt.assist.space=false;}
        b.session.configure(opt);observe();
        CHECK(!review.pending() && !review.visible());
    }
    b.before=L"Please meat me. I have a question.";
    b.session.configure(o);observe();CHECK(!wait(review,b));
    o.assist.paragraph=true;b.session.configure(o);observe();
    const auto preview=wait(review,b);
    CHECK(preview && preview->proposal.text==L"Please meet me. I have a question.");
    b.session.reject(L"meat");observe();CHECK(!wait(review,b));
    b.before=L"Please meat me.";observe();CHECK(!wait(review,b));
    for (auto [text,fixed]:{std::pair{L"我買了一張書。",L"我買了一本書。"},
                           {L"学校に勉強します。",L"学校で勉強します。"},
                           {L"橋を取った。ラーメンを食べるためだ。",L"箸を取った。ラーメンを食べるためだ。"}}) {
        b.before=text;observe();
        const auto ready=wait(review,b);
        CHECK(ready && ready->proposal.text==fixed && b.before==text);
    }
}
void conversations(const Lexicon& lex) {
    // Each writer edits a reply above a saved signature. Continue typing
    // before the worker's first poll, then accept only the earlier fix.
    struct Exchange { View incoming,draft,corrected,continuation,signature,clean; };
    const Exchange exchanges[]={
        {L"Mia: Where should we meet?\r\n",L"Mia, please meat me at 5:30 by the gate.",
         L"Mia, please meet me at 5:30 by the gate.",L" Bring",L"\r\nNoah",
         L"Mia, please bring the meat pies at 5:30 for dinner."},
        {L"小安：你幫小晴買了什麼？\r\n",L"小安，我下午三點幫小晴買了一張書。",
         L"小安，我下午三點幫小晴買了一本書。",L"我還",L"\r\n阿哲",
         L"小安，我下午三點幫小晴買了一張書桌。"},
        {L"葵：放課後は何をしますか？\r\n",L"葵さん、午後三時から蓮さんと学校に勉強します。",
         L"葵さん、午後三時から蓮さんと学校で勉強します。",L"その後",L"\r\n美咲",
         L"葵さん、午後三時に蓮さんと学校に行きます。"}
    };
    for (const auto& chat:exchanges) {
        Buffer b(lex);
        BoundaryReview review;
        b.session.configure(enabled());
        b.after=chat.signature;
        auto observe=[&] {b.panel();review.observe(b.session,b.context());};
        b.before=Text(chat.incoming).append(chat.draft);
        observe();
        CHECK(review.pending());
        for (auto ch:chat.continuation) {
            b.press({Key::character,ch});
            observe();
        }
        auto ready=wait(review,b);
        CHECK(ready && ready->job.original==chat.draft && ready->proposal.text==chat.corrected);
        CHECK(b.before==Text(chat.incoming).append(chat.draft).append(chat.continuation) && b.after==chat.signature);
        if (ready) {
            CHECK(ready->trailing==chat.continuation.size() && ready->proposal.changes.size()==1);
            auto edit=ready->replacement(ready->proposal.text);
            CHECK(edit.write && edit.before<=b.before.size() && edit.trailing>=chat.continuation.size());
            if (edit.write && edit.before<=b.before.size() && edit.trailing<=edit.before)
                b.before.replace(b.before.size()-edit.before,edit.before-edit.trailing,edit.text);
            CHECK(b.before==Text(chat.incoming).append(chat.corrected).append(chat.continuation));
            CHECK(b.after==chat.signature && b.selected.empty());
        }
        // Both the corrected reply and a distinct, valid use of the
        // potentially confusing word must complete a review without a flag.
        for (View clean:{chat.corrected,chat.clean}) {
            review.clear();
            b.before=Text(chat.incoming).append(clean);
            observe();
            CHECK(review.pending());
            CHECK(!wait(review,b) && !review.pending() && !review.visible());
            CHECK(b.before==Text(chat.incoming).append(clean) && b.after==chat.signature);
        }
    }
    Buffer b(lex);
    BoundaryReview review;
    auto o=enabled();o.assist.trusted=true;b.session.configure(o);
    b.before=L"Ada, please meat me at the cafe.";
    b.panel();review.observe(b.session,b.context());
    CHECK(review.pending());
    // Correcting the recipient's name keeps the caret offset unchanged.
    b.before.replace(0,3,L"Ivy");
    b.panel();
    CHECK(!wait(review,b) && !review.pending() && b.before==L"Ivy, please meat me at the cafe.");
    review.observe(b.session,b.context());
    CHECK(review.pending());
    b.session.blur();
    b.before=L"Noah, can I ask you a ques";
    b.panel();
    CHECK(!wait(review,b) && !review.visible());
    CHECK(b.press({Key::character,L'?'}) && b.before==L"Noah, can I ask you a question?");
    CHECK(b.press(Key::backspace) && b.before==L"Noah, can I ask you a ques");
    CHECK(!b.press({Key::character,L'?'}) && b.before==L"Noah, can I ask you a ques?");
}
void personalization(const Lexicon& lex) {
    for (int mode=0;mode<3;++mode) {
        Buffer b(lex);
        auto o=enabled();o.assist.pauseLearning=mode==1;
        if (mode==2) o.mode=Mode::incognito;
        b.session.configure(o);
        for (int i=0;i<2;++i) {
            b.before=L"The garden is";
            CHECK(b.session.hint(b.panel().generation,{},L" blooming."));
            CHECK(b.press(Key::tab));b.panel();
            b.session.blur();
        }
        b.before=L"The garden is";
        CHECK(b.panel().ghost==(mode ? L"" : L" blooming."));
        b.session.pausePredictions(true);
        CHECK(b.panel().ghost.empty() && !b.session.request(b.context()));
        b.session.pausePredictions(false);
        b.session.forgetWords();
        CHECK(b.panel().ghost.empty());
    }
}
// Compare known corrections with clean controls. Include the worker queue
// and host validation, excluding UI message timers and rendering.
void replay(const Lexicon& lex) {
    using Clock=std::chrono::steady_clock;
    struct Example {View source,expected;};
    struct Set {const char* language;Example cases[6];View prefix,keys,ending;};
    const Set samples[]={
        {"English",{{L"Please meat me.",L"Please meet me."},{L"I look forward hearing from you.",L"I look forward to hearing from you."},
         {L"She have a dog.",L"She has a dog."},{L"Please meet me.",{}},{L"We like meat pies.",{}},{L"OpenAI is here.",{}}},
         L"If you have any ques",L"tions",L"tions"},
        {"Mandarin",{{L"我買了一張書。",L"我買了一本書。"},{L"我去昨天上課。",L"我昨天去上課。"},
         {L"他寫的很好。",L"他寫得很好。"},{L"我買了一張書桌。",{}},{L"我昨天上課。",{}},{L"我喜欢看书。",{}}},
         L"你好，",L"hengaoxingrenshini!",L"很高兴认识你！"},
        {"Japanese",{{L"学校に勉強します。",L"学校で勉強します。"},{L"昨日は学校に行くました。",L"昨日は学校に行きました。"},
         {L"橋で麺を食べます。",L"箸で麺を食べます。"},{L"学校に行きます。",{}},{L"橋を渡りました。",{}},{L"お疲れさまです。",{}}},
         L"こんにちは、",L"yoroshikuonegaishimasu.",L"よろしくお願いします。"}
    };
    BoundaryReview review;
    Buffer b(lex);b.session.configure(enabled());
    for (const auto& set:samples) {
        std::vector<double> timings;
        int correct=0,unexpected=0;
        for (int pass=0;pass<11;++pass) for (auto example:set.cases) {
            review.clear();
            b.before=example.source;b.panel();
            auto start=Clock::now();
            review.observe(b.session,b.context());
            CHECK(review.pending());
            while (review.pending() && Clock::now()-start<std::chrono::seconds(2)) {
                review.poll(b.session,b.context());
                if (review.pending()) std::this_thread::yield();
            }
            auto elapsed=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            if (pass) timings.push_back(elapsed);
            CHECK(!review.pending() && b.before==example.source);
            auto marker=review.preview(b.session,b.context());
            if (example.expected.empty()) {
                CHECK(!marker);
                if (!pass && marker) ++unexpected;
            } else {
                CHECK(marker && marker->proposal.text==example.expected);
                if (!pass && marker && marker->proposal.text==example.expected) ++correct;
            }
        }
        std::sort(timings.begin(),timings.end());
        Buffer off(lex);off.before=set.prefix;off.type(set.keys);
        b.before=set.prefix;b.panel();
        if (auto request=b.session.request(b.context())) b.session.rerank(semanticRank(*request));
        CHECK(b.panel().ghost==set.ending && b.press(Key::tab) && b.before==off.before);
        std::printf("%s: corrections %d/3, false suggestions %d/3, review p50 %.1f us p95 %.1f us, saved %zu input events\n",
            set.language,correct,unexpected,timings[29],timings[56],set.keys.size()-1);
    }
}
}
int wmain() {
    const auto lex=mori::embedded();
    if (!lex.ready()) return 2;
    triggers(lex);delayed(lex);conversations(lex);personalization(lex);replay(lex);
    std::printf("%d boundary checks, %d failures\n",checks,failures);
    return failures ? 1 : 0;
}
