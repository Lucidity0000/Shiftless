#include "voice.h"
#include "settings.h"
#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <fstream>
#include <filesystem>

using namespace mori;
namespace {
int checks=0,errors=0;
#define CHECK(expr) do {++checks; if (!(expr)) {++errors; std::printf("voice FAIL %d: %s\n",__LINE__,#expr);}} while(false)

void editing() {
    const Lexicon lex(nullptr,0);
    Session session(lex);
    CHECK(session.addWord(L"shiftless",L"Shiftless"));
    CHECK(session.addWord(L"openai",L"OpenAI"));
    CHECK(session.addWord(L"iphone",L"iPhone"));
    CHECK(session.addWord(L"pr",L"pull request"));
    CHECK(session.addWord(L"insert",L"Hello {cursor}{date}"));
    const auto revision=session.learningRevision();
    auto preview=[&](View raw,Context ctx={},Options options={}) {
        return voice::format(raw,L"en",ctx,options,session.vocabulary());
    };
    CHECK(preview(L"looks good")==L"Looks good.");
    CHECK(preview(L"looks good",{L"The draft ",{},L" to me."})==L"looks good");
    CHECK(preview(L"looks good",{},{.mode=Mode::chat})==L"Looks good");
    CHECK(preview(L"looks good",{},{.mode=Mode::code})==L"looks good");
    CHECK(preview(L"looks good",{},{.automatic=false})==L"looks good");
    CHECK(preview(L"looks good",{},{.punctuation=false})==L"looks good");
    CHECK(preview(L" me ",{L"Please send",{},L" the file."})==L" me");
    CHECK(preview(L"Me.",{L"Please send",{},L" the file."})==L" me");
    CHECK(preview(L"Looks good.",{L"The draft ",{},L" to me."})==L"looks good");
    CHECK(preview(L"Please meat me.",{{},L"Keep.",L" Next"})==L"Please meat me.");
    CHECK(preview(L"looks good",{{},L"Keep.",L" Next"})==L"Looks good.");
    CHECK(preview(L"May.",{L"Talk to ",{},L" tomorrow."})==L"May");
    CHECK(preview(L"U.S.",{L"In the ",{},L" market."})==L"U.S.");
    CHECK(preview(L"me",{L"Please send ",{},L"the file."})==L"me ");
    CHECK(preview(L"updated report.",{L"Please send me the ",L"file",L"."})==L"updated report");
    CHECK(preview(L"updated report",{L"Please send me the ",L"file",{}})==L"updated report");
    CHECK(preview(L"great",{L"The report is ready.",{},L"\r"})==L" Great.");
    CHECK(preview(L"open a PR. check shiftless from openai. insert")==L"Open a PR. Check Shiftless from OpenAI. Insert.");
    CHECK(preview(L"iphone and iOS")==L"iPhone and iOS.");
    CHECK(preview(L"send the PR to shiftless@example.org or get_user_by_id")==L"Send the PR to shiftless@example.org or get_user_by_id.");
    CHECK(preview(L"try shiftless",{},{.spelling=false})==L"Try shiftless.");
    CHECK(preview(L"send the PR to openai",{},{.mode=Mode::code})==L"send the PR to openai");
    CHECK(preview(L"we did not, did not, order 3.14 pies!") == L"We did not, did not, order 3.14 pies!");
    CHECK(preview(L"meat",{L"Bring the ",{},L" pies."})==L"meat");
    CHECK(preview(L"meet",{L"Please ",{},L" me at five."})==L"meet");
    CHECK(session.learningRevision()==revision);
}

void multilingual() {
    const Options tw{.traditional=true},hk{.traditional=true,.hongKong=true};
    auto preview=[](View raw,Options o={},View lang=L"zh") {
        return voice::format(raw,lang,{},o,{});
    };
    for (View sample:{L"明天的 design review 改到三點，田中さんにも伝えて。",
                     L"Please 幫我確認一下 meeting schedule.",
                     L"この function は asynchronous です。",
                     L"我把開發進度放在「開発会議」的 meeting notes 裡了。"})
        CHECK(preview(sample,tw)==sample);
    CHECK(preview(L"头发和发展都在里面",tw)==L"頭髮和發展都在裡面。");
    CHECK(preview(L"头发和发展都在里面",hk)==L"頭髮和發展都在裏面。");
    CHECK(preview(L"頭髮和發展都在裏面")==L"头发和发展都在里面。");
    CHECK(preview(L"你好,世界!")==L"你好，世界！");
    CHECK(preview(L"こんにちは,世界!",tw,L"ja")==L"こんにちは、世界！");
    CHECK(preview(L"このfunctionはasynchronousです.",tw,L"ja")==L"この function は asynchronous です。");
    CHECK(preview(L"このfunctionはasynchronousです.",{.spacing=false},L"ja")==L"このfunctionはasynchronousです。");
    CHECK(preview(L"我把开发进度放在「開発会議」的 meeting notes 里了。",hk)==
          L"我把開發進度放在「開発会議」的 meeting notes 裏了。");
    CHECK(preview(L"你好世界。会議の資料を読んで。check the API.",tw)==L"你好世界。会議の資料を読んで。Check the API.");
    CHECK(preview(L"会議資料",tw,L"ja")==L"会議資料。");
    CHECK(preview(L"会議資料",tw,L"")==L"会議資料。");
    CHECK(preview(L"開発会議",tw)==L"開発会議。");
    CHECK(preview(L"「東京大学」的 review",tw)==L"「東京大学」的 review.");
    CHECK(preview(L"我要去「東京大学」参加会议。")==L"我要去「東京大学」参加会议。");
    CHECK(preview(L"開発会議は明日。请确认里面的文件。",tw,L"ja")==L"開発会議は明日。請確認裡面的文件。");
    CHECK(preview(L"里面",{.traditional=true,.conversion=false})==L"里面。");
    CHECK(voice::format(L"review",L"en",{L"明天的",{},L"改到三點。"},tw,{})==L" review ");
    CHECK(voice::format(L"里面",L"zh",{L"放在",{},L"就好。"},tw,{})==L"裡面");
}

void safeguards() {
    auto preview=[](View raw,Context ctx={},Options o={}) {
        return voice::format(raw,{},ctx,o,{});
    };
    for (Policy p:{Policy{.game=true},Policy{.uiLess=true},Policy{.sensitive=true},
                   Policy{.readOnly=true},Policy{.disabled=true}}) {
        const Context denied{{},{},{},p};
        CHECK(preview(L"hello",denied).empty());
        CHECK(voice::identifiers(L"get user",denied).empty());
    }
    CHECK(preview(L"hello",{},{.mode=Mode::literal}).empty());
    CHECK(preview(L"hello",{},{.mode=Mode::incognito}).empty());
    CHECK(preview(L"hello",{{},Text(257,L'a'),{}}).empty());
    CHECK(preview(L"  \u3000 ").empty());
    CHECK(preview(View(L"hello\0there",11)).empty());
    CHECK(preview(L"hello\r\nthere").empty());
    CHECK(preview(L"hello\ufffc").empty());
    CHECK(preview(L"\u202ehi").empty());
    CHECK(preview(Text(1,0xdc00)).empty());
    CHECK(preview(Text(1,0xd800)).empty());
    CHECK(preview(Text(4097,L'a')).empty());
    CHECK(preview(Text(4096,L'a')).empty()); // Automatic full stop would overflow.
    CHECK(preview(Text(4095,L'a')).size()==4096);
    CHECK(preview(L"hi 🐾")==L"Hi 🐾");
}

void explicitChoices() {
    constexpr View spoken=L"get user by ID";
    const auto forms=voice::identifiers(spoken,{L"find_user_by_id(); ",{},{}});
    CHECK((forms==std::vector<Text>{L"get_user_by_id",L"getUserById",L"GetUserById",Text(spoken)}));
    CHECK(voice::identifiers(spoken,{L"findUserById(); ",{},{}}).at(0)==L"getUserById");
    CHECK(voice::identifiers(spoken,{{},{},L" FindUserById()"}).at(0)==L"GetUserById");
    CHECK(voice::identifiers(L" Get user by ID. ",{}).at(0)==L" getUserById ");
    CHECK(voice::identifiers(L"获取 user ID",{L"find_user_by_id ",{},{}}).at(0)==L"获取_user_id");
    CHECK(voice::identifiers(L"get 名前",{}).at(0)==L"get名前");
    CHECK(voice::identifiers(L"3 users",{}).empty());
    CHECK(voice::identifiers(L"delete();",{}).empty());
    CHECK((voice::spellings(L"M A E")==std::vector<Text>{L"Mae",L"MAE",L"mae",L"M A E"}));
    CHECK(voice::formatSpelling(L" M A E.",{L"Hello",{},L" here."},{})==L" Mae");
    CHECK(voice::formatSpelling(L"M A E",{L"Hello ",L"May",L" here."},{})==L"Mae");
    CHECK(voice::formatSpelling(L"M A E",{}, {.mode=Mode::incognito}).empty());
    CHECK(voice::formatSpelling(L"M A E",{{},{},{},{.sensitive=true}},{}).empty());
    CHECK(voice::spellings(L" Mae ").at(1)==L" MAE ");
    CHECK(voice::spellings(L"Ｍ、Ａ、Ｅ。").at(0)==L"Mae");
    CHECK(voice::spellings(L"た な か").at(0)==L"たなか");
    CHECK(voice::spellings(L"陳 小 明").at(0)==L"陳小明");
    CHECK(voice::spellings(L"  ").empty());
    CHECK(voice::spellings(L"{cursor}").empty());
}

void ambiguityReview() {
    constexpr auto mode=Mode::chat;
    auto ranked=[&](View text,Context context={}) {
        const auto spans=voice::ambiguities(text,context,mode);
        return spans.size()==1 ? spans.front().choices : std::vector<Text>{};
    };
    CHECK((ranked(L"meat",{L"Please ",{},L" me at five."})==std::vector<Text>{L"meet",L"meat"}));
    CHECK((ranked(L"meet",{L"Bring the ",{},L" pies."})==std::vector<Text>{L"meat",L"meet"}));
    CHECK((ranked(L"Meat me at five.")==std::vector<Text>{L"Meet",L"Meat"}));
    CHECK((ranked(L"滥用权利")==std::vector<Text>{L"权力",L"权利"}));
    CHECK((ranked(L"保障權力")==std::vector<Text>{L"權利",L"權力"}));
    CHECK((ranked(L"箸を渡る")==std::vector<Text>{L"橋",L"箸",L"端"}));
    CHECK((ranked(L"橋で食べる")==std::vector<Text>{L"箸",L"橋",L"端"}));
    CHECK(ranked(L"right_now weekly your.name meet@home.org").empty());
    CHECK(ranked(L"MEET").empty());
    CHECK(ranked(L"大橋使用中").empty());
    CHECK(ranked(L"meet",{{},{},{},{.sensitive=true}}).empty());
    CHECK(voice::ambiguities(L"meet",{},Mode::code).empty());
    CHECK(voice::ambiguities(L"meet",{},Mode::incognito).empty());
    const auto spans=voice::ambiguities(L"🐾 write and 保障權利。",{},mode);
    CHECK(spans.size()==2 && spans[0].start==3 && spans[1].start==15);
}

void aliases() {
    voice::Profile p;
    auto preview=[&](View text,Mode mode=Mode::writing) {
        return voice::format(text,L"zh",{},Options{.mode=mode,.traditional=true},{},&p);
    };
    CHECK(p.setAlias(L"shift less",L"Shiftless"));
    CHECK(p.setAlias(L"shift less",L"shiftLess",Mode::chat));
    CHECK(preview(L"shift less")==L"Shiftless.");
    CHECK(preview(L"shift less",Mode::chat)==L"shiftLess");
    CHECK(preview(L"shift less",Mode::code)==L"shift less");
    CHECK(p.suggest(L"shift less",Mode::code).at(0)==L"Shiftless");
    CHECK(p.suggest(L" shift less",Mode::chat).at(0)==L" shiftLess");
    CHECK(p.suggest(L"shift less",Mode::incognito).empty());
    CHECK(preview(L"shift less",Mode::incognito).empty());
    CHECK(p.setAlias(L" Shift LESS ",L"SL",Mode::chat));
    CHECK(p.aliases().size()==2);
    CHECK(preview(L"SHIFT LESS please",Mode::chat)==L"SL please");
    CHECK(p.removeAlias(L"Shift Less",Mode::chat));
    CHECK(preview(L"shift less",Mode::chat)==L"Shiftless");
    CHECK(!p.removeAlias(L"Shift Less",Mode::chat));
    CHECK(p.setAlias(L"Shiftless",L"do not recurse"));
    CHECK(preview(L"try shift less or shift less.")==L"Try Shiftless or Shiftless.");
    CHECK(preview(L"请用shift less打字。")==L"請用 Shiftless 打字。");
    CHECK(preview(L"try nightshift less or shift lessons")==L"Try nightshift less or shift lessons.");
    CHECK(preview(L"try shift less_id or shift less@example.org")==L"Try shift less_id or shift less@example.org.");
    CHECK(p.setAlias(L"64",L"sixty four"));
    CHECK(preview(L"x64 and 64bit")==L"x64 and 64bit.");
    CHECK(p.setAlias(L"shift less voice",L"Shiftless Voice"));
    CHECK(preview(L"shift less voice!")==L"Shiftless Voice!");
    CHECK(p.setAlias(L"kai fa",L"開発会議"));
    CHECK(preview(L"kai fa")==L"開発会議。");
    CHECK(p.setAlias(L"版本",L"vNext"));
    CHECK(preview(L"版本")==L"vNext.");
    CHECK(p.setAlias(L"ふじ",L"富士"));
    CHECK(preview(L"ふじ")==L"富士。");
    CHECK(p.setAlias(L"see plus plus",L"C++"));
    CHECK(preview(L"use see plus plus here")==L"Use C++ here.");
    CHECK(p.setAlias(L"jose",L"José"));
    CHECK(preview(L"call jose")==L"Call José.");
    CHECK(!p.setAlias(L"insert",L"{cursor}"));
    CHECK(!p.setAlias(L"text",L"line\nbreak"));
    CHECK(!p.setAlias(L"try",L"word",Mode::incognito));
    CHECK(!p.setAlias(L"try",Text(1,0xd800)));
    CHECK(!p.setAlias(Text(ReadingLimit+1,L'a'),L"long"));
    CHECK(!p.setAlias(L"",L"word"));
    CHECK(preview(Text(1,0xffff)).empty());
    p.clearAliases();
    CHECK(p.aliases().empty());
    CHECK(preview(L"shift less")==L"Shift less.");
}

void corrections() {
    constexpr auto writing=Mode::writing,chat=Mode::chat;
    voice::Profile p;
    CHECK(!p.learnEdit(L"Call May now.",L"Call Mae now.",writing));
    CHECK(p.preferences().empty());
    p.learning=true;
    CHECK(!p.learn(L"May",L"Mae",Mode::incognito));
    CHECK(!p.learn(L"May",L"Mae",Mode::code));
    CHECK(!p.learnEdit(L"Call May now.",L"Meet Mae now.",writing));
    CHECK(!p.learnEdit(L"May.",L"Mae!",writing));
    CHECK(!p.learnEdit(L"May.",L"May.",writing));
    CHECK(!p.learnEdit(L"May",L"{date}",writing));
    CHECK(!p.learnEdit(L"May@example.net",L"Mae@example.net",writing));
    CHECK(!p.learnEdit(L"app_May",L"app_Mae",writing));
    CHECK(!p.learnEdit(L"Call May",L"Call Mae now",writing));
    CHECK(p.learnEdit(L"Call May now.",L"Call Mae now.",writing));
    CHECK(p.preferences().size()==1 && p.preferences()[0].original==L"May" &&
          p.preferences()[0].correction==L"Mae" && p.preferences()[0].count==1);
    CHECK(p.suggest(L"May",writing).empty());
    CHECK(p.learnEdit(L"Tell May.",L"Tell Mae.",writing));
    CHECK(p.suggest(L"May",writing).at(0)==L"Mae");
    CHECK(p.suggest(L" May.",writing).at(0)==L" Mae.");
    CHECK(p.suggest(L"May",chat).empty());
    CHECK(p.suggest(L"may",writing).empty());
    CHECK(voice::format(L"May 5",L"en",{},{},{},&p)==L"May 5.");
    p.learning=false;
    CHECK(p.suggest(L"May",writing).empty());
    p.undo();
    CHECK(p.preferences()[0].count==1);
    p.undo();p.undo();
    CHECK(p.preferences().empty());
    p.learning=true;
    CHECK(p.learn(L"May",L"Mae",writing));
    CHECK(p.learn(L"May",L"Mae",writing));
    for (int i=0;i<3;++i) CHECK(p.learn(L"May",L"Mei",writing));
    CHECK((p.suggest(L"May",writing)==std::vector<Text>{L"Mei",L"Mae",L"May"}));
    CHECK(p.setAlias(L"may",L"Mai"));
    CHECK(p.suggest(L"May",writing).at(0)==L"Mai");
    CHECK(!p.learn(L"May",L"Mei",writing));
    CHECK(!p.learn(L"Mai",L"Mae",writing));
    CHECK(p.removeCorrection(1));
    CHECK(!p.removeCorrection(1));
    CHECK(p.learnEdit(L"橋",L"箸",writing));
    CHECK(!p.learnEdit(L"開會",L"開會議",chat));
    CHECK(p.learnEdit(L"想開會嗎",L"想開匯嗎",chat));
    CHECK(p.preferences().back().original==L"會" && p.preferences().back().correction==L"匯");
    p.undo();
    CHECK(p.preferences().size()==2);
    p.clearCorrections();
    CHECK(p.preferences().empty() && p.aliases().size()==1);
    voice::Profile fresh;
    CHECK(!fresh.learning && fresh.suggest(L"May",writing).empty());
}

void applications() {
    voice::Profile p;
    constexpr auto writing=Mode::writing;
    auto preview=[&](View text,Context ctx={}) {return voice::format(text,{},ctx,{}, {},&p);};
    CHECK(p.setAlias(L"test name",L"Global"));
    CHECK(p.setAlias(L"test name",L"Pad",writing));
    CHECK(p.setAlias(L"test name",L"Notes",{},L"Notepad.EXE"));
    CHECK(!p.setAlias(L"secret",L"Private",{},L"C:\\secret.exe"));
    CHECK(preview(L"test name")==L"Pad.");
    CHECK(p.setApplication(L"NOTEPAD.exe") && preview(L"test name")==L"Notes.");
    CHECK(p.setAlias(L"test name",L"Note",writing,L"notepad.exe"));
    CHECK(preview(L"test name")==L"Note.");
    CHECK(p.removeAlias(L"test name",writing,L"notepad.EXE") && preview(L"test name")==L"Notes.");
    p.learning=true;
    CHECK(p.learn(L"May",L"Mae",writing) && p.learn(L"May",L"Mae",writing));
    CHECK(p.suggest(L"May",writing).at(0)==L"Mae");
    CHECK(p.setApplication(L"winword.exe") && p.suggest(L"May",writing).empty());
    CHECK(!p.setApplication(L"bad\\path.exe") && preview(L"test name").empty());
    CHECK(!p.learn(L"May",L"Mae",writing));
    CHECK(p.setApplication(L"notepad.exe") && p.suggest(L"May",writing).at(0)==L"Mae");
    CHECK(p.learn(L"May",L"Mei",writing) && p.learn(L"Lin",L"Lynn",writing));
    CHECK(p.removeCorrection(1));
    p.undo();p.undo();
    CHECK(p.preferences().size()==1 && p.preferences()[0].count==2);
    p.undo();
    CHECK(p.preferences()[0].count==2);
    CHECK(preview(L"Looks good.",{L"The draft ",{},L" to me."})==L"looks good");
    p.context=false;
    CHECK(preview(L"looks good",{L"The draft ",{},L" to me."})==L"Looks good.");
    CHECK(preview(L"hello",{L"Say",{},L"."})==L" Hello");
    CHECK(preview(L"hello",{{},{},{},{.sensitive=true}}).empty());
    CHECK(voice::ambiguities(L"meet",{L"Bring the ",{},L" pies"},writing,&p).at(0).choices[0]==L"meet");
    CHECK(voice::ambiguities(L"meet pies",{},writing,&p).at(0).choices[0]==L"meet");
    CHECK(p.learn(L"meet",L"meat",writing) && p.learn(L"meet",L"meat",writing));
    CHECK(voice::ambiguities(L"meet",{},writing,&p).at(0).choices[0]==L"meat");
    p.context=true;
    CHECK(voice::ambiguities(L"meet",{L"Please ",{},L" me at five."},writing,&p).at(0).choices[0]==L"meet");
    p.context=false;
    CHECK(voice::identifiers(L"get user",{L"find_user",{},{}},&p).at(0)==L"getUser");
    CHECK(voice::validShortcut('D') && voice::validShortcut('J') && !voice::validShortcut('A'));
    CHECK(voice::validPack(L"") && voice::validPack(L"qwen3-asr-0.6b") && !voice::validPack(L"../pack"));
    CHECK(!voice::validPack(Text(65,L'a')) && !voice::validPack(L"_bad") && !voice::validPack(L"sub\\bad"));
    CHECK(!voice::validPack(L"bad."));
}

void formattingOptions() {
    voice::Profile p;
    auto preview=[&](View text,Options o={}) {return voice::format(text,{},{},o,{},&p);};
    CHECK(preview(L"send twenty-one files on march twenty fifth")==L"Send 21 files on March 25.");
    CHECK(preview(L"May I call in ten minutes?")==L"May I call in 10 minutes?");
    CHECK(preview(L"two minutes, three seconds")==L"2 minutes, 3 seconds.");
    CHECK(preview(L"February thirtieth")==L"February thirtieth.");
    CHECK(preview(L"二〇二六年十二月三十一日")==L"2026年12月31日。");
    CHECK(preview(L"二零二六年三月一日です")==L"2026年3月1日です。");
    CHECK(preview(L"四月一日")==L"4月1日。");
    CHECK(preview(L"先に四月一日さんに聞いて。")==L"先に四月一日さんに聞いて。");
    CHECK(preview(L"「四月一日」")==L"「四月一日」");
    CHECK(preview(L"十三月一日")==L"十三月一日。");
    CHECK(preview(L"uh, send five files")==L"Uh, send 5 files.");
    p.removeFillers=true;
    CHECK(preview(L"uh, send five files")==L"Send 5 files.");
    CHECK(preview(L"嗯，請確認一下")==L"请确认一下。");
    CHECK(preview(L"えっと、会議です")==L"会議です。");
    CHECK(preview(L"嗯")==L"嗯。");
    CHECK(preview(L"we said um, then um, twice")==L"We said um, then um, twice.");
    CHECK(preview(L"um, send five files",{.mode=Mode::code})==L"um, send five files");
    p.numbers=false;
    CHECK(preview(L"um, send five files")==L"Send five files.");
    CHECK(preview(L"四月一日")==L"四月一日。");
    CHECK(preview(L"请确认会议时间",{.traditional=true})==L"請確認會議時間。");
    CHECK(preview(L"請問臺灣的會議時間")==L"请问台湾的会议时间。");
    CHECK(preview(L"東京大学と日本語の会議。请把计划给我。",{.traditional=true})==
        L"東京大学と日本語の会議。請把計劃給我。");
    CHECK(voice::format(L"東京大学",L"zh",{},{.traditional=true},{})==L"東京大学。");
}

void persistence() {
    // Use a disposable process-local profile, never the user's directory.
    using namespace mori::win;
    wchar_t cwd[4096]{};
    auto n=GetCurrentDirectoryW(DWORD(std::size(cwd)),cwd);
    if (!n || n>=std::size(cwd)) {CHECK(false);return;}
    const auto dir=Text(cwd)+L"\\voice-settings-"+std::to_wstring(GetCurrentProcessId());
    if (!CreateDirectoryW(dir.c_str(),nullptr) || !SetEnvironmentVariableW(L"LOCALAPPDATA",dir.c_str())) {
        CHECK(false);return;
    }
    const auto file=dir+L"\\Shiftless\\"+profileName;
    const Lexicon lex(nullptr,0);
    Session a(lex),b(lex);
    Settings first,second;
    constexpr auto writing=Mode::writing;
    voice::Profile p,q;
    first.load(a,writing);
    CHECK(first.healthy() && first.save(a,true)); // Pre-voice profile
    first.load(a,writing,&p);
    CHECK(first.healthy() && p.sameSettings({}));
    p.shortcutEnabled=p.toggleShortcut=p.insertOnRelease=p.removeFillers=p.learning=true;
    p.numbers=p.context=false;
    p.shortcut='J';
    p.pack=L"sensevoice-small";
    CHECK(p.setAlias(L"shift less",L"Shiftless",Mode::chat,L"notepad.exe"));
    CHECK(p.setApplication(L"notepad.exe"));
    CHECK(p.learnEdit(L"Call May tomorrow.",L"Call Mae tomorrow.",writing));
    CHECK(first.save(a,true,&p));
    second.load(b,writing,&q);
    CHECK(second.healthy() && q.aliases().empty() && q.preferences().empty());
    CHECK(q.learning && q.shortcutEnabled && q.toggleShortcut && q.insertOnRelease && q.removeFillers &&
          !q.context && !q.numbers && q.shortcut=='J' && q.pack==p.pack);
    auto options=a.options();options.remember=true;a.configure(options);
    CHECK(first.save(a,true,&p));
    CHECK(p.learnEdit(L"Ask May now.",L"Ask Mae now.",writing));
    CHECK(first.save(a,false,&p));
    CHECK(!second.save(b,true,&q));
    second.load(b,writing);
    CHECK(second.healthy() && second.save(b,true)); // host without a speech UI
    second.load(b,writing,&q);
    CHECK(second.healthy() && q.sameSettings(p));
    CHECK(q.suggest(L"May",writing).empty());
    CHECK(q.setApplication(L"notepad.exe") && q.suggest(L"May",writing).at(0)==L"Mae");
    q.undo();
    CHECK(q.sameSettings(p)); // never restore an earlier editor's undo state
    {
        std::ifstream input(std::filesystem::path(file),std::ios::binary);
        std::string bytes{std::istreambuf_iterator<char>(input),{}};
        auto contains=[](const std::string& blob,View needle) {
            return blob.find(reinterpret_cast<const char*>(needle.data()),0,needle.size()*sizeof(wchar_t))!=std::string::npos;
        };
        CHECK(!contains(bytes,L"shift less") && !contains(bytes,L"notepad.exe"));
        DATA_BLOB encrypted{DWORD(bytes.size()),reinterpret_cast<BYTE*>(bytes.data())},clear{};
        CHECK(CryptUnprotectData(&encrypted,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&clear));
        if (clear.pbData) {
            const std::string data(reinterpret_cast<const char*>(clear.pbData),clear.cbData);
            CHECK(contains(data,L"notepad.exe") && contains(data,L"Mae") &&
                  !contains(data,L"tomorrow") && !contains(data,L"Ask"));
            LocalFree(clear.pbData);
        }
    }
    q.pack=L"..\\escape";
    CHECK(!second.save(b,true,&q));
    q.pack.clear();q.shortcut='Q';
    CHECK(!second.save(b,true,&q));
    q.shortcut='D';
    q.clearCorrections();q.clearAliases();
    CHECK(second.save(b,true,&q));
    first.load(a,writing,&p);
    CHECK(first.healthy() && p.aliases().empty() && p.preferences().empty());
    CHECK(p.setAlias(L"again",L"Again") && first.save(a,true,&p));
    options=a.options();options.remember=false;a.configure(options);
    CHECK(first.save(a,true,&p) && !p.aliases().empty());
    second.load(b,writing,&q);
    CHECK(second.healthy() && q.aliases().empty());
    first.load(a,Mode::incognito,&p);
    CHECK(p.sameSettings({}) && first.save(a,true,&p));
    second.load(b,writing,&q);
    CHECK(q.shortcutEnabled);
    CHECK(DeleteFileW(file.c_str()));
    CHECK(RemoveDirectoryW((dir+L"\\Shiftless").c_str()) && RemoveDirectoryW(dir.c_str()));
}
}

int wmain() {
    editing();
    multilingual();
    safeguards();
    explicitChoices();
    ambiguityReview();
    aliases();
    corrections();
    applications();
    formattingOptions();
    persistence();
    std::printf("Voice previews: %d checks, %d failures\n",checks,errors);
    return errors ? 1 : 0;
}
