#include "model.h"
#include "ranker.h"
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>

using namespace mori;
namespace {
int errors=0;
#define CHECK(test) do {if (!(test)) {std::printf("Failed line %d: %s\n",__LINE__,#test);++errors;}}while(false)

bool checkWorker(const model::Tokens& ids) {
    wchar_t name[MAX_PATH]{};
    const auto length=GetModuleFileNameW(nullptr,name,MAX_PATH);
    if (!length || length>=MAX_PATH) return false;
    Text path(name);
    path.resize(path.find_last_of(L'\\')+1);
    path+=L"ShiftlessWorker.exe";
    const auto pid=GetCurrentProcessId();
    // Use an isolated test endpoint. The executable serves at most one
    // request, and shuts itself down if the test fails to connect.
    Text command=L"\""+path+L"\" --test-once "+std::to_wstring(pid);
    STARTUPINFOW startup{};
    startup.cb=sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(path.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                        nullptr,nullptr,&startup,&process)) return false;
    CloseHandle(process.hThread);
    std::optional<model::Prediction> answer;
    for (int i=0;i<150 && !answer;++i) {
        if (WaitForSingleObject(process.hProcess,10)==WAIT_OBJECT_0) break;
        answer=model::remote(ids,pid);
    }
    WaitForSingleObject(process.hProcess,4000);
    DWORD status=0;
    const bool ok=GetExitCodeProcess(process.hProcess,&status) && status==0;
    CloseHandle(process.hProcess);
    std::printf("Private worker exit %lu, response %s\n",status,answer ? "received":"missing");
    return ok && answer && *answer==model::infer(ids);
}

// End-to-end hand-written checks held out from generated training windows.
// This includes normal inflections, ambiguous contexts and unrecognized words.
struct RankCase {View before, target, distractor;};
constexpr RankCase ranking[]={
    {L"Take the old stone path across the river with the ",L"橋",L"箸"},
    {L"お寿司を食べるときには",L"箸",L"橋"},
    {L"请把书放到桌子的一",L"端",L"橋"},
    {L"I always prefer eating ramen with wooden ",L"箸",L"橋"},
    {L"川の両岸を結ぶのがこの",L"橋",L"箸"},
    {L"The corner of the screen is near the ",L"端",L"箸"},
    {L"Storm clouds rolled in before the ",L"雨",L"飴"},
    {L"このお菓子は甘い",L"飴",L"雨"},
    {L"别忘了带伞，天气预报说会下",L"雨",L"飴"},
    {L"That sheet from the printer is recycled ",L"紙",L"神"},
    {L"Keep the shampoo out of your eyes when washing your ",L"髪",L"紙"},
    {L"神社で祈るときの",L"神",L"髪"},
    {L"The rose garden is full of ",L"花",L"鼻"},
    {L"風邪でくしゃみと",L"鼻",L"花"},
    {L"我在读唐代诗人杜甫的",L"诗",L"时"},
    {L"What does the clock say about the ",L"時",L"詩"},
    {L"市长主持了今天城市规划的",L"市",L"诗"},
    {L"学生たちは学校で",L"先生",L"石"},
    {L"Look at the coarse granite in the ",L"石",L"市"},
    {L"为了听见他播放的歌曲，我想",L"听",L"写"},
    {L"Come home early today and ",L"帰る",L"蛙"},
    {L"池には緑の",L"蛙",L"帰る"},
    {L"Can we modify the settings to ",L"変える",L"帰る"},
    {L"The bartender poured a Japanese rice wine called ",L"酒",L"鮭"},
    {L"焼き魚の中でも好きなのは",L"鮭",L"酒"},
    {L"Want to adopt a puppy and ",L"飼う",L"買う"},
    {L"商店有折扣，准备",L"买",L"养"},
    {L"The playground is at the far end of the ",L"公園",L"講演"},
    {L"教授在研讨会上作了主题",L"演讲",L"公园"},
    {L"After the concert, there was an encore ",L"公演",L"講演"},
    {L"That outcome was a surprise, totally ",L"意外",L"以外"},
    {L"Everyone except the hosts qualifies for ",L"以外",L"意外"},
    {L"The bank accepted my deposit at the ",L"銀行",L"公園"},
    {L"The canal was too wide so we needed a ",L"橋",L"端"},
    {L"When we got hungry, we asked for ",L"箸",L"端"},
    {L"In the orchard, the blossoms are delicate ",L"花",L"鼻"}
};
struct Completion {View prefix, raw, suffix;};
constexpr Completion completions[]={
    {L"The website is down. Please ",L"send",L" me the link"},
    {L"The quarterly report is ready. Please ",L"send",L" me the file"},
    {L"About the staff meeting, please ",L"send",L" me the agenda"},
    {L"To finish this, please ",L"send",L" me the details"},
    {L"For the website, could you ",L"send",L" me the link?"},
    {L"The attached spreadsheet is wrong. Could you ",L"send",L" me the attachment?"},
    {L"My train gets in at eight. Let's plan. Can we ",L"meet",L" at the station?"},
    {L"If you're free today, can we ",L"meet",L" this afternoon?"},
    {L"For the meeting, can we ",L"meet",L" tomorrow?"},
    {L"The report is done. I'll ",L"send",L" you the report"},
    {L"The webpage changed. I'll ",L"send",L" you the link"},
    {L"Dear Alex, I ",L"hope",L" you're doing well"},
    {L"Good news! Feel ",L"free",L" to reach out"},
    {L"Have a nice ",L"",L"day!"},
    {L"お忙しいところご確認",L"",L"をお願いします。"},
    {L"お仕事の件、ご連絡",L"",L"ありがとうございます。"},
    {L"いつもお世話に",L"",L"なっております。"},
    {L"明日は会社で。また",L"",L"明日！"},
    {L"お友達へ、お誕生日",L"",L"おめでとうございます！"},
    {L"网站打不开，请发给我",L"",L"链接。"},
    {L"附件没收到，请发给我",L"",L"文件。"},
    {L"这个申请如何办理？请发给我",L"",L"详细信息。"},
    {L"以后多多合作，期待",L"",L"你的回复。"},
    {L"非常感谢",L"",L"你的帮助。"}
};
void evaluate() {
    int rankHits=0,completionHits=0;
    for (auto [prefix,target,other]:ranking) {
        RankRequest job{17,Text(prefix),L"",{Text(other),Text(target)}};
        const auto response=semanticRank(job);
        rankHits+=response.bonus[1]>response.bonus[0];
    }
    for (auto [prefix,raw,suffix]:completions) {
        const auto response=semanticRank({18,Text(prefix),L"",{},Text(raw)});
        completionHits+=response.ghost==suffix;
    }
    std::printf("Unseen sentences: rank %d/%zu, completion %d/%zu\n",rankHits,std::size(ranking),
                completionHits,std::size(completions));
    CHECK(rankHits>=25);
    CHECK(completionHits>=20);
}
#if MORI_WITH_LLM
void preflight() {
    // Every known completion, including a raw word split off at the caret,
    // must still reach the worker. Ordinary text should need no job at all.
    Panel p;
    for (auto [prefix,raw,suffix]:completions) {
        p.raw=raw;
        CHECK(model::canSuggest(Text(prefix)+Text(raw),{},p));
    }
    // Re-enter a phrase after a caret move. Every intermediate stop
    // should give back exactly the rest of the same ranked expression.
    size_t resumed=0;
    for (auto [prefix,raw,suffix]:completions) {
        const auto left=Text(prefix)+Text(raw);
        const bool english=suffix.starts_with(L' ') || left.ends_with(L' ');
        for (size_t n=1;n<suffix.size();++n) {
            if (english && suffix[n]!=L' ') continue;
            if (suffix.substr(n).find_first_not_of(L" .?!、，。！？")==View::npos) continue;
            const auto text=left+Text(suffix.substr(0,n));
            const auto remaining=model::resumeEnding(text);
            if (remaining!=suffix.substr(n))
                std::printf("Checkpoint %zu, typed %zu suffix units\n",resumed+1,n);
            CHECK(model::canResume(text));
            CHECK(remaining==suffix.substr(n));
            if (suffix[n]==L' ') CHECK(model::resumeEnding(text+L" ")==suffix.substr(n+1));
            ++resumed;
        }
    }
    std::printf("Interrupted phrase checkpoints: %zu\n",resumed);
    CHECK(resumed>40);
    CHECK(model::resumeEnding(L"About our meeting, PLEASE SEND ME THE ")==L"agenda");
    CHECK(model::resumeEnding(L"I'll send it ")==L"to you");
    CHECK(model::resumeEnding(L"I'll send you the ").empty());
    CHECK(model::resumeEnding(L"The website. I'll send you the ")==L"link");
    CHECK(model::resumeEnding(L"Looking forward to ")==L"hearing from you");
    for (View negative:{L"displease send me",L"some_let me know if",L"1looking forward to",
            L"Let me know if you have any questions",L"I hope you",L"Please send me them",
            L"Please send me  the ",L"ありがとうございます",L"お世話になっております。",L"感谢您的帮助"})
        CHECK(!model::canResume(negative) && model::resumeEnding(negative).empty());
    p.raw=L"BEST";
    CHECK(model::canSuggest(p.raw,{},p));
    CHECK(model::canSuggest(L"PLEASE SEND ",L"\r",p));
    CHECK(!model::canSuggest(L"displease send",{},p));
    CHECK(!model::canSuggest(L"please send",L" another",p));
    p.raw=L"hashi";
    p.offer(L"橋",Language::japanese,Source::conversion,1);
    CHECK(model::canSuggest(L"hashi",L" across a river",p));
    CHECK(!model::canSuggest(L"hashi",{},p));

    const Lexicon empty(nullptr,0);
    Session session(empty);
    auto request=[&](View left) {
        Context c{left,{},{}};
        session.observe(c);
        return session.request(c);
    };
    CHECK(!request(L"After the rain, the sky "));
    Options o;
    o.assist.enabled=true;
    session.configure(o);
    CHECK(!request(L"After the rain, the sky "));
    o.assist.manual=false;
    session.configure(o);
    p.raw=L"LIFA";
    p.choices.clear();
    p.offer(L"理髮",Language::chinese,Source::conversion,1);
    CHECK(shouldRank(p,L"剪LIFA",{},o));
    p.raw=L"ㄌㄧˇㄈㄚˇ";
    CHECK(shouldRank(p,L"剪ㄌㄧˇㄈㄚˇ",{},o));
    p.raw=L"test";
    CHECK(!shouldRank(p,L"simple test",{},o));
    p.offer(L"例子",Language::chinese,Source::conversion,1);
    CHECK(shouldRank(p,L"simple test",{},o));
    auto idle=request(L"After the rain, the sky ");
    CHECK(idle && idle->allowContinuation);
    auto phrase=request(L"Let me know IF");
    CHECK(phrase && semanticRank(*phrase).ghost==L" you have any questions.");
    o.assist.completion=false;
    session.configure(o);
    CHECK(!request(L"After the rain, the sky "));
    CHECK(!request(L"The report is ready. Please send"));
    RankRequest local{1,L"The report is ready. Please ",{},{},L"send"};
    local.assist=o.assist;
    CHECK(!model::encode(local)[0] && semanticRank(local).ghost.empty());
    o.assist.completion=true;
    session.configure(o);
    auto active=request(L"The report is ready. Please send");
    CHECK(active && semanticRank(*active).ghost==L" me the file");
    CHECK(!session.request({L"a",{}, {}}));

    if (idle) {
        Ranker ranker;
        ranker.submit(*idle);
        ranker.setShared(true);
        CHECK(!ranker.pending() && !ranker.poll());
        ranker.submit(*idle);
        ranker.clear();
        CHECK(!ranker.pending() && !ranker.poll());
    }
}
#endif
void measure() {
    using Clock=std::chrono::steady_clock;
    std::vector<double> keys;
    keys.reserve(7200);
    int sum=0;
    for (int i=0;i<200;++i) for (auto [prefix,target,other]:ranking) {
        const RankRequest job{42,Text(prefix),L"",{Text(other),Text(target)}};
        auto start=Clock::now();
        sum+=semanticRank(job).bonus[1];
        keys.push_back(std::chrono::duration<double,std::micro>(Clock::now()-start).count());
    }
    std::sort(keys.begin(),keys.end());
    std::printf("Local INT8 ranker %zu bytes, %zu samples, us  p50 %.2f  p95 %.2f  p99 %.2f  checksum %d\n",
            model::parameterBytes(),keys.size(),keys[keys.size()/2],keys[keys.size()*95/100],
            keys[keys.size()*99/100],sum);
}
} // namespace

int wmain() {
    evaluate();
#if MORI_WITH_LLM
    preflight();
#endif
    RankRequest sushi{50,L"Please enjoy this sushi ",L"",{L"橋",L"箸",L"端"}};
    CHECK(semanticRank(sushi).bonus[1]==60);
    CHECK(semanticRank({53,L"",L" across a river",sushi.choices}).bonus[0]>0);
    CHECK(semanticRank({52,L"driver ",L"",sushi.choices}).bonus[0]==0);
    CHECK(semanticRank({53,L"inbox ",L"",sushi.choices}).bonus[0]==0);
    CHECK(semanticRank({54,L"https://host/please ",L"",{},L"send"}).ghost.empty());
    CHECK(semanticRank({55,L"please ",L" some more",{},L"send"}).ghost.empty());
    CHECK(semanticRank({56,L"For that website, please ",L"",{},L"send"}).ghost==L" me the link");
    CHECK(semanticRank({57,L"For this report please ",L"",{},L"send"}).ghost==L" me the file");
    CHECK(model::infer({1,65535}).confidence==0);
    CHECK(model::infer({65535}).confidence==0);
    CHECK(checkWorker(model::encode(sushi)));
    CHECK(model::rank(sushi,true).bonus==semanticRank(sushi).bonus);
    {
        Ranker ranker;
        ranker.submit(sushi);
        ranker.clear();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        CHECK(!ranker.poll());
        ranker.setShared(true);
        std::optional<Ranking> out;
        for (int n=0;n<250 && !out;++n) {
            if (n%60==0) ranker.submit(sushi);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            out=ranker.poll();
        }
        CHECK(out && out->bonus[1]>0);
    }
    measure();
    return errors ? 1 : 0;
}
