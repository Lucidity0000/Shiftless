#include "../tools/buffer.h"
#include "resource.h"
#include "settings.h"
#include "app_profile.h"
#include "writing.h"
#if MORI_WITH_LLM
#include <wincrypt.h>
#endif
#include <cstdio>
#include <fstream>
#include <filesystem>
using namespace mori;
using namespace mori::win;
namespace {
int checks=0,errors=0;
#define CHECK(expr) do { ++checks; if (!(expr)) {++errors;std::printf("FAIL %d: %s\n",__LINE__,#expr);} } while (false)
void appSettingsTests() {
    std::optional<Assistance> a;
    constexpr auto profilesText=L"[applications]\n"
        L"draft.exe=writing,llm-auto,completion,review\n"
        L"memo.exe=chat,llm-auto,review,Proofreading,correction,trusted,no-space,paragraph,confidence = 93,length=37\n"
        L"notes.exe=writing,llm-auto,completion,no-punctuation,confidence=0,length=1\n";
    CHECK(profiles::parse(profilesText,L"draft.exe",&a)==Mode::writing);
#if MORI_WITH_LLM
    CHECK(a && a->completion && a->review && !a->proofreading && !a->correction &&
          !a->trusted && !a->paragraph && a->space && a->punctuation);
#else
    CHECK(!a);
#endif
    CHECK(profiles::parse(profilesText,L"MEMO.exe",&a)==Mode::chat);
#if MORI_WITH_LLM
    CHECK(a && a->enabled && !a->manual && !a->completion && a->review && a->proofreading &&
          a->correction && a->trusted && !a->space && a->punctuation && a->paragraph &&
          a->minConfidence==93 && a->maxLength==37);
#else
    CHECK(!a);
#endif
    CHECK(profiles::parse(profilesText,L"notes.exe",&a)==Mode::writing);
#if MORI_WITH_LLM
    CHECK(a && a->space && !a->punctuation && !a->minConfidence && a->maxLength==1);
#endif
    for (const auto invalid:{L"confidence=101",L"length=0",L"length=97",L"length=-1",L"length=3.2",
            L"confidence=",L"confidence=89,confidence=90",L"length=12,LENGTH=12",L"proofreading",
            L"trusted",L"correction",L"review,trusted,correction,no-space,no-punctuation",L"no-space,no-space",
            L"paragraph,paragraph",L"review,correction,correction"}) {
        const auto file=Text(profilesText)+L"other.exe=writing,llm-auto,completion,"+invalid;
        CHECK(profiles::parse(file,L"draft.exe",&a)==Mode::literal && !a);
    }
}
void settingsTests(const Lexicon& lex) {
    // Never touch the real settings directory, even when a test fails.
    wchar_t cwd[4096]{};
    const auto n=GetCurrentDirectoryW(DWORD(std::size(cwd)),cwd);
    if (!n || n>=std::size(cwd)) {CHECK(false);return;}
    const auto dir=Text(cwd)+L"\\isolated-settings-"+std::to_wstring(GetCurrentProcessId());
    if (!CreateDirectoryW(dir.c_str(),nullptr) || !SetEnvironmentVariableW(L"LOCALAPPDATA",dir.c_str())) {
        CHECK(false);return;
    }
    const auto profile=dir+L"\\Shiftless\\"+profileName;
    const auto other=dir+L"\\Shiftless\\"+(MORI_WITH_LLM ? L"classic.dat" : L"profile.dat");
    Settings first,second,reader;
    Buffer a(lex),b(lex),c(lex);
    first.load(a.session,Mode::writing);
    second.load(b.session,Mode::code);
    CHECK(first.healthy() && second.healthy() && b.session.options().mode==Mode::code);
    CHECK(!a.session.options().zhuyin && !a.session.options().hongKong);
    CHECK(a.session.addWord(L"helloalias",L"My Secret Name"));
#if MORI_WITH_LLM
    CHECK(a.session.setStyle({StyleKind::translate,L"friend",L"親友",L"wordpad.exe",Language::japanese,true}));
#endif
    a.before=L"hashi";CHECK(a.choose(L"箸"));
    CHECK(first.save(a.session) && GetFileAttributesW(profile.c_str())==INVALID_FILE_ATTRIBUTES);
    a.session.configure({Mode::writing,true,true,true,true,true});
#if MORI_WITH_LLM
    auto extended=a.session.options();
    extended.assist.enabled=true;
    extended.assist.rewrite=false;
    extended.assist.pauseLearning=true;
    extended.assist.proofreading=false;
    extended.assist.space=false;
    extended.assist.trusted=true;
    extended.assist.paragraph=true;
    extended.assist.minConfidence=92;
    extended.assist.maxLength=37;
    a.session.configure(extended);
#endif
    CHECK(first.save(a.session));
    CHECK(GetFileAttributesW(other.c_str())==INVALID_FILE_ATTRIBUTES);
    {
        std::ifstream file(std::filesystem::path(profile),std::ios::binary);
        std::string encrypted{std::istreambuf_iterator<char>(file),{}};
        CHECK(encrypted.size()>100 && encrypted.size()<131072);
        const Text secret=L"My Secret Name";
        CHECK(encrypted.find(reinterpret_cast<const char*>(secret.data()),0,secret.size()*2)==std::string::npos);
    }
    CHECK(!second.save(b.session,true));
    reader.load(c.session,Mode::chat);
#if MORI_WITH_LLM
    CHECK(c.session.options().assist==extended.assist);
    CHECK(c.session.styles().size()==1 && c.session.styles()[0].app==L"wordpad.exe" &&
          c.session.styles()[0].pinned && c.session.styles()[0].language==Language::japanese &&
          c.session.styles()[0].value==L"親友");
#endif
    CHECK(reader.healthy() && c.session.options().mode==Mode::chat && c.session.options().remember &&
          c.session.options().shared && c.session.options().traditional && !c.session.options().zhuyin &&
          !c.session.options().hongKong);
    c.type(L"helloalias ");
    CHECK(c.before==L"My Secret Name ");
    c.before=L"hashi";
    CHECK(!c.panel().choices.empty() && c.panel().choices.front().text==L"箸");
    auto options=c.session.options();
    options.zhuyin=true;
    options.traditional=false;
    c.session.configure(options);
    CHECK(reader.save(c.session,true));
    first.load(a.session,Mode::writing);
    CHECK(first.healthy() && a.session.options().zhuyin && !a.session.options().traditional &&
          a.session.vocabulary().lookup(L"helloalias"));
    a.before.clear();a.type(L"su3cl3 ");
    CHECK(a.before==L"你好");
    second.load(b.session,Mode::incognito);
    CHECK(b.session.vocabulary().words.empty() && !b.session.options().remember &&
          !b.session.options().shared && !b.session.options().zhuyin);
    CHECK(second.save(b.session,true));
    c.session.configure({Mode::writing,false,false,false,false,false});
    CHECK(reader.save(c.session,true));
    first.load(a.session,Mode::writing);
    CHECK(first.healthy() && a.session.vocabulary().words.empty() && !a.session.options().automatic &&
          !a.session.options().spacing && !a.session.options().remember && !a.session.options().zhuyin);
#if MORI_WITH_LLM
    CHECK(a.session.styles().empty() && !a.session.options().assist.enabled);
#endif
    // Layout and region are regular settings even when saving personal data is off.
    options=a.session.options();
    options.shortcuts={VK_F4,VK_F7,VK_F11,VK_F12};
    options.spelling=false;
    options.conversion=false;
    options.punctuation=false;
    options.pairing=false;
    options.adaptive=false;
    options.zhuyin=true;
    options.traditional=true;
    options.hongKong=true;
#if MORI_WITH_LLM
    options.assist.correction=false;
    options.assist.punctuation=false;
    options.assist.minConfidence=100;
    options.assist.maxLength=1;
    options.models={Backend::compact,25,256};
#endif
    a.session.configure(options);
    CHECK(first.save(a.session,true));
    second.load(b.session,Mode::code);
    CHECK(second.healthy() && b.session.options().zhuyin && !b.session.options().remember &&
          b.session.options().mode==Mode::code && b.session.vocabulary().words.empty());
    CHECK(b.session.options().traditional && b.session.options().hongKong);
    reader.load(c.session,Mode::incognito);
    CHECK(!c.session.options().hongKong && !c.session.options().traditional && !c.session.options().zhuyin);
#if MORI_WITH_LLM
    CHECK(c.session.options().assist==Assistance{});
#endif
    reader.load(c.session,Mode::writing);
    CHECK(c.session.options().hongKong && c.session.options().traditional && c.session.options().zhuyin);
    CHECK(c.session.options().shortcuts==options.shortcuts && !c.session.options().spelling &&
          !c.session.options().conversion && !c.session.options().pairing &&
          !c.session.options().punctuation && !c.session.options().adaptive);
#if MORI_WITH_LLM
    CHECK(c.session.options().models==options.models);
    CHECK(c.session.options().assist==options.assist);
    // Legacy LLM profile, live completion and explicit review, no saved words.
    BYTE v3[]={'M','R','I','3',0x12,0x19};
    DATA_BLOB in{sizeof(v3),v3},encrypted{};
    CHECK(CryptProtectData(&in,L"Mori",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&encrypted));
    if (encrypted.pbData) {
        std::ofstream legacy(std::filesystem::path(profile),std::ios::binary);
        legacy.write(reinterpret_cast<const char*>(encrypted.pbData),encrypted.cbData);
        LocalFree(encrypted.pbData);
    }
    reader.load(c.session,Mode::writing);
    const auto migrated=c.session.options().assist;
    CHECK(c.session.options().models==Models{} && c.session.options().shortcuts==Options{}.shortcuts &&
          c.session.options().conversion && c.session.options().adaptive);
    CHECK(reader.healthy() && migrated.enabled && !migrated.manual && migrated.completion && migrated.review &&
          !migrated.proofreading && !migrated.correction && !migrated.trusted && !migrated.paragraph);
    CHECK(reader.save(c.session,true));
    first.load(a.session,Mode::writing);
    CHECK(first.healthy() && a.session.options().assist==migrated);
#endif
    // Reuse an existing encrypted profile in place, even when the new
    // directory already exists. A damaged new file must not revive old data.
    const auto legacyDir=dir+L"\\Mori";
    const auto oldProfile=legacyDir+L"\\"+profileName;
    CHECK(CreateDirectoryW(legacyDir.c_str(),nullptr));
    CHECK(MoveFileW(profile.c_str(),oldProfile.c_str()));
    reader.load(c.session,Mode::writing);
    CHECK(reader.healthy() && c.session.options().zhuyin==a.session.options().zhuyin);
    auto updated=c.session.options();
    updated.zhuyin=!updated.zhuyin;
    c.session.configure(updated);
    CHECK(reader.save(c.session,true) && GetFileAttributesW(profile.c_str())==INVALID_FILE_ATTRIBUTES);
    first.load(a.session,Mode::writing);
    CHECK(first.healthy() && a.session.options().zhuyin==updated.zhuyin);
    {std::ofstream bad(std::filesystem::path(profile),std::ios::binary);bad<<"truncated";}
    first.load(a.session,Mode::writing);
    CHECK(!first.healthy() && !first.save(a.session,true) && a.session.vocabulary().words.empty());
    CHECK(DeleteFileW(profile.c_str()));
    CHECK(DeleteFileW(oldProfile.c_str()));
    CHECK(RemoveDirectoryW(legacyDir.c_str()));
    CHECK(RemoveDirectoryW((dir+L"\\Shiftless").c_str()));
    CHECK(RemoveDirectoryW(dir.c_str()));
}
}
int wmain() {
    const Lexicon lex=embedded();
    CHECK(lex.indexSize()>4000000);
    {
        Buffer b(lex);
        b.type(L"x^-12 y_10 x^n ");
        CHECK(b.before==L"x⁻¹² y₁₀ xⁿ ");
        b.before.clear();b.type(L"x^2 + y^2 = z^2 ");
        CHECK(b.before==L"x² + y² = z² ");
        b.before.clear();b.type(L"wo xiang xue zhongwen.");
        CHECK(b.before==L"我想学中文。");
        b.before.clear();b.type(L"const a = x^2 ");
        CHECK(b.before==L"const a = x^2 ");
        b.before.clear();b.type(L"user_2 ");
        CHECK(b.before==L"user_2 ");
        b.before=L"A good morning";
        CHECK(b.press(Key::translate) && b.choose(L"早上好") && b.before==L"A 早上好");
        b.before=L"我的朋友";
        CHECK(b.press(Key::translate) && b.choose(L"friend") && b.before==L"我的friend");
        b.selected=L"ＡＢＣ１２３";
        CHECK(b.press(Key::reparse) && b.choose(L"ABC123"));
        b.selected=L"ｶﾀｶﾅ";
        CHECK(b.press(Key::reparse) && b.choose(L"カタカナ"));
        b.selected=Text(120,L'z');
        CHECK(b.press(Key::reparse) && b.choose(Text(120,L'ｚ')));
    }
    {
        Buffer b(lex);b.session.configure({Mode::writing,true});
        b.type(L"diannao ");
        CHECK(b.before==L"電腦");
        CHECK(b.press(Key::translate) && b.choose(L"computer"));
        b.before.clear(); b.selected=L"電腦";
        CHECK(b.press(Key::reparse) && b.choose(L"电脑") && b.before==L"电脑");
        b.before.clear();b.type(L"zhongguo ");
        CHECK(b.before==L"中國");
        CHECK(mapChinese(L"学习",true)==L"學習");
    }
    {
        Buffer b(lex);
        b.before=L"she go to a office in order to work";
        CHECK(b.press(Key::review) && b.choose(L"she goes to an office to work"));
        b.selected=L"i should of studied at an university";
        CHECK(b.press(Key::review) && b.choose(L"I should have studied at a university"));
        b.selected=L"他们跑的很快";
        CHECK(b.press(Key::review) && b.choose(L"他们跑得很快"));
        b.selected=L"こんにちわ";
        CHECK(b.press(Key::review) && b.choose(L"こんにちは"));
        for (View question:{L"Can she help?",L"Could he really come?",L"Does she go?",L"Did he work?",
                            L"You and I are here.",L"She and I really are here.",L"He left and I am here.",
                            L"A tin can is empty.",L"The last will has been signed.",
                            L"A useful tool.",L"A unique idea.",L"An uninformed guess.",L"An onerous job."}) {
            b.before=question;
            CHECK(!b.press(Key::review) && !b.press(Key::accept) && b.before==question);
        }
        for (View line:{L"Can she go",L"Could he do",L"Can he have",L"You and I are"}) {
            b.before=line;
            for (const auto& c:b.panel().choices) CHECK(c.source!=Source::grammar);
        }
        b.selected=L"Can she has this? Could he does it? Could she is here?";
        CHECK(b.press(Key::review) && b.choose(L"Can she have this? Could he do it? Could she be here?"));
        b.selected=L"She can has this. He could really does it. We mustn't are late.";
        CHECK(b.press(Key::review) && b.choose(L"She can have this. He could really do it. We mustn't be late."));
        b.selected=L"Could she helps? Have you ever went there?";
        CHECK(b.press(Key::review) && b.choose(L"Could she help? Have you ever gone there?"));
        b.selected=L"He have forgot. They has drove.";
        CHECK(b.press(Key::review) && b.choose(L"He has forgotten. They have driven."));
        b.selected=L"他買了兩張書。她买了一条猫。";
        CHECK(b.press(Key::review) && b.choose(L"他買了兩本書。她买了一只猫。"));
        b.selected=L"我買了一張書桌。";
        CHECK(!b.press(Key::review));
        b.selected=L"我買了一張書";b.after=L"桌。";
        CHECK(!b.press(Key::review));
        b.after.clear();
        b.selected=L"明日は図書館に勉強します。昨日は学校に行くました。";
        CHECK(b.press(Key::review) && b.choose(L"明日は図書館で勉強します。昨日は学校に行きました。"));
        b.selected=L"she_go_to_work";
        CHECK(!b.press(Key::review));
        b.selected=Text(SelectionLimit+1,L'a');
        CHECK(!b.press(Key::review) && !b.panel().visible());
    }
    {
        Buffer b(lex);
        for (View raw:{L"computr",L"compyter",L"compuuter",L"comupter"}) {
            b.before=raw;
            CHECK(b.press(Key::reparse) && b.choose(L"computer"));
        }
        for (const auto& [mistake,correction]:std::initializer_list<std::pair<View,View>>{
                {L"compytre",L"computer"},{L"tehcnolgy",L"technology"},{L"recieev",L"receive"},
                {L"wrodl",L"world"},{L"heoll",L"hello"},{L"mipell",L"misspell"},
                {L"Copmuer",L"Computer"},{L"zongguo",L"中国"},{L"lihao",L"你好"},{L"zhuanxin",L"转型"}}) {
            b.before=mistake;
            CHECK(b.press(Key::reparse) && b.choose(correction) && b.before==correction);
        }
        b.before=L"shi";
        CHECK(b.press(Key::reparse) && b.panel().choices.size()>PageChoices &&
              b.panel().choices.size()<=MaxChoices && b.panel().choices.back().text==L"shi");
        b.before=L"comput";
        Panel completions;completions.intent=Intent::reparse;
        lex.suggestEnglish(completions,b.before);
        bool found=false;
        for (auto& c:completions.choices) found|=c.text.starts_with(L"comput") && c.text.size()>7;
        CHECK(found);
        b.before.clear();b.type(L"women keyi!");
        CHECK(b.before==L"我们可以！" && b.press(Key::reparse) && b.choose(L"women keyi"));
        CHECK(b.before==L"women keyi！");
    }
    {
        Buffer b(lex);
        for (const auto& [term,translation]:std::initializer_list<std::pair<View,View>>{
                {L"source code",L"源代码"},{L"API",L"应用程序接口"},
                {L"blood pressure",L"血圧"},{L"电压",L"voltage"},{L"respawn",L"重生"},
                {L"査読",L"peer review"},{L"literature review",L"文献综述"}}) {
            b.before=L"Term: ";b.selected=term;b.after=L".";
            CHECK(b.press(Key::translate) && b.choose(translation) &&
                  b.before==L"Term: "+Text(translation) && b.after==L".");
        }
        b.before=L"measure blood pressure";
        CHECK(b.press(Key::translate) && b.choose(L"血压") && b.before==L"measure 血压");
        b.before=L"measure high blood pressure";
        CHECK(b.press(Key::translate) && b.choose(L"高血圧") && b.before==L"measure 高血圧");
        b.before=L"患者血壓";
        CHECK(b.press(Key::translate) && b.choose(L"blood pressure") && b.before==L"患者blood pressure");
        b.after.clear();b.before.clear();
        b.type(L":smi");
        CHECK(!b.panel().choices.empty() && !b.panel().choices.front().automatic && b.choose(L"😊"));
        CHECK(b.before==L"😊");
        for (const auto& [term,mark]:std::initializer_list<std::pair<View,View>>{
                {L"愛心",L"❤️"},{L"笑顔",L"😊"},{L"大笑",L"😂"},{L"right arrow",L"→"},
                {L"無限大",L"∞"},{L"平方根",L"√"},{L":thumbs up:",L"👍"}}) {
            b.before=L"OK ";b.selected=term;
            CHECK(b.press(Key::reparse) && b.choose(mark) && b.before==L"OK "+Text(mark));
        }
        b.before.clear();b.type(L"heart :smile ");
        CHECK(b.before==L"heart :smile ");
        for (bool phonetic:{false,true}) {
            auto opts=b.session.options();
            opts.zhuyin=phonetic;
            b.session.configure(opts);
            b.before=L"OK :thumbs up:";
            CHECK(b.press(Key::reparse) && b.choose(L"👍") && b.before==L"OK 👍");
            b.before=L"OK :right arr";
            CHECK(!b.panel().choices.empty() && b.choose(L"→") && b.before==L"OK →");
        }
    }
    {
        Buffer b(lex);
        for (auto [context,expected]:std::initializer_list<std::pair<View,View>>{
                {L"printer kami",L"紙"},{L"神社のkami",L"神"},{L"美容院でkami",L"髪"},
                {L"candy ame",L"飴"},{L"天気予報ame",L"雨"},{L"工場のkikai",L"機械"},
                {L"病人yiyuan",L"医院"},{L"选举yiyuan",L"议员"},{L"数学gongshi",L"公式"},
                {L"达成gongshi",L"共识"},{L"投票quanli",L"权利"},{L"滥用quanli",L"权力"}}) {
            b.before=context;
            CHECK(!b.panel().choices.empty() && b.panel().choices.front().text==expected);
        }
        b.before=L"A ";b.selected=L"kami";b.after=L" for the printer.";
        CHECK(b.press(Key::reparse) && b.press(Key::accept) && b.before==L"A 紙" && b.after==L" for the printer.");
        b.before=L"printer Kami";b.after.clear();
        CHECK(b.press(Key::reparse) && b.press(Key::accept) && b.before==L"printer 紙");
        b.before=L"printer ";b.selected=L"KAMI";
        CHECK(b.press(Key::reparse) && b.press(Key::accept) && b.before==L"printer 紙");
        b.before=L"printer. shrine ";b.selected=L"kami";
        CHECK(b.press(Key::reparse) && b.press(Key::accept) && b.before==L"printer. shrine 神");
        b.before=L"神社の";b.selected=L"かみ";b.after=L"。";
        CHECK(b.press(Key::reparse) && b.press(Key::accept) && b.before==L"神社の神");
        b.before=L"美容院で";b.selected=L"カミ";b.after=L"を切る";
        CHECK(b.press(Key::reparse) && b.press(Key::accept) && b.before==L"美容院で髪");
        b.before=L"选举";b.selected=L"yi yuan";b.after=L"。";
        CHECK(b.press(Key::reparse) && b.press(Key::accept) && b.before==L"选举议员" && b.after==L"。");
        CHECK(script(L"駅まで電車")==Language::japanese && script(L"駅まで電車。今天")==Language::chinese);
        CHECK(script(L"駅まで電車 then walk")==Language::english);
    }
    {
        Buffer b(lex);
        CHECK(!b.session.addWord(L"",L"empty") && !b.session.addWord(L"bad!",L"invalid"));
        CHECK(!b.session.addWord(L"hello",L"bad\nentry") && !b.session.addWord(L"test",Text(1,0xd800)));
        CHECK(b.session.addWord(L"teh",L"Teh"));
        CHECK(b.session.addWord(L"myalias",L"森",Language::japanese));
        b.type(L"teh myalias,");
        CHECK(b.before==L"Teh 森、");
        b.before.clear();
        b.session.configure({Mode::incognito,false,true,true,true});
        CHECK(!b.session.addWord(L"new",L"word") && b.session.vocabulary().words.empty());
        CHECK(!b.session.options().remember && !b.session.options().shared);
        b.type(L"teh ");
        CHECK(b.before==L"the " && b.press(Key::backspace));
        b.type(L" ");
        CHECK(b.before==L"teh ");
        b.session.configure({Mode::writing});
        b.before.clear();b.type(L"teh ");
        CHECK(b.before==L"Teh ");
        b.session.forgetWords();
        CHECK(b.session.vocabulary().words.empty());
        b.before=L"on my";b.session.configure({Mode::chat});
        CHECK(b.panel().ghost==L" way!" && b.press(Key::tab));
        b.session.configure({Mode::code});b.before.clear(); b.type(L"teh nihao (");
        CHECK(b.before==L"teh nihao (" && b.after.empty() && !b.panel().visible());
        b.before=L"nihao";
        CHECK(b.press(Key::reparse) && b.choose(L"你好"));
        b.session.configure({Mode::literal});
        b.before=L"nihao";
        CHECK(!b.press(Key::reparse) && !b.panel().visible() && !b.session.request(b.context()));
        b.session.configure({Mode::writing,false,true,false,false,false});
        b.before.clear();b.type(L"teh nihao (中文,");
        CHECK(b.before==L"teh nihao (中文," && b.after.empty());
    }
    for (View code:{L"const x = nihao ",L"let value = teh ",L"git checkout nihao ",L"foo::teh ",
                    L"my_name nihao@example.com ",L"PS C:\\src\\teh ",L"http://site/nihao "}) {
        Buffer b(lex);b.type(code);CHECK(b.before==code);
    }
    {
        Buffer b(lex);
        b.type(L"nihao hello ");
        CHECK(b.before==L"你好 hello " && b.press(Key::backspace) && b.before==L"你好hello");
        b.type(L" "); CHECK(b.before==L"你好hello ");
        b.before.clear(); b.session.reset();
        b.type(L"nihao wo ai ni ");
        CHECK(b.before==L"你好我爱你");
        b.session.configure({Mode::writing,false,false});
        b.before.clear();b.type(L"nihongo hello ");
        CHECK(b.before==L"日本語hello ");
    }
    {
        Preferences p;p.learn(L"hashi",L"箸");p.connect(L"お寿司",L"hashi",L"箸");
        CHECK(p.contextBoost(L"お寿司",L"hashi",L"箸")>p.contextBoost(L"寿",L"hashi",L"箸"));
        CHECK(p.contextBoost(L"川",L"hashi",L"箸")==0);
        for (int i=0;i<16;++i) p.learn(L"hashi",L"橋");
        CHECK(p.contextBoost(L"お寿司",L"hashi",L"箸")==0);
        Buffer b(lex); b.before=L"The report is ready. Please send";
        b.panel();
        auto job=b.session.request(b.context());
        CHECK(job && b.session.rerank(semanticRank(*job)));
        CHECK(b.panel().ghost==L" me the file" && b.press(Key::tab) && b.before.ends_with(L"send me the file"));
        if (job) CHECK(!b.session.rerank(semanticRank(*job)));
        b.before=L"For the website, please send";b.panel();
        job=b.session.request(b.context());
        CHECK(job && b.session.rerank(semanticRank(*job)) && b.panel().ghost==L" me the link");
    }
    appSettingsTests();
    settingsTests(lex);
    std::printf("%d feature checks, %d failures\n",checks,errors);
    return errors ? 1 : 0;
}
