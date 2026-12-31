#include "metrics.h"
#include "../tools/buffer.h"
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <chrono>
#include <span>

namespace mori::play {
namespace {
using Clock = std::chrono::steady_clock;
constexpr size_t blocks = 32;

struct Stream {
    View name, description;
    std::span<const View> keys;
    bool longContext = false;
    bool zhuyin = false;
};
constexpr View mix[] = {
    L"Hello konnichiwa,nihao!", L"I think women keyi.", L"women in technology ",
    L"nihongo shijie hello ", L"wo xihuan Python."
};
constexpr View english[] = {
    L"The women in Tokyo have a plan.", L"Could you send the report? ",
    L"my_name=example@company.org ", L"She has two books."
};
constexpr View japanese[] = {
    L"watashi wa nihongo wo benkyou shiteimasu.", L"konnichiwa,",
    L"watashiwasushiwotabemasu ", L"gakkouniitta "
};
constexpr View mandarin[] = {
    L"women jintian qu beijing.", L"jintiantianqihenhao ", L"ni hao,shi jie!",
    L"womende shijian buduo.", L"wo yao yi bei shui."
};
constexpr View zhuyin[] = {
    L"su3cl3 ", L"2u04sl3 ", L"ㄋㄧˇㄏㄠˇ!", L"Hello konnichiwa,su3cl3!"
};
constexpr Stream streams[] = {
    {L"Mixed typing",L"English, romaji and Pinyin per key",mix},
    {L"English",L"Prose, names and addresses per key",english},
    {L"Japanese",L"Romaji and inflections per key",japanese},
    {L"Mandarin",L"Spaced and continuous Pinyin per key",mandarin},
    {L"Zhuyin",L"Taiwan Standard keys and Bopomofo symbols per key",zhuyin,false,true},
    {L"Long context",L"Mixed typing after 65,536 UTF-16 units per key",mix,true}
};

struct Command {
    View name, description;
    Key key;
    std::span<const View> inputs;
};
constexpr View typos[] = {
    L"computr", L"compyter", L"comupter", L"compuuter", L"hlelo", L"руддщ", L"くいりりら"
};
constexpr View reviews[] = {
    L"she go to a office in order to work", L"i should of studied at an university",
    L"they was happy to make a decision", L"他们跑的很快", L"こんにちわ"
};
constexpr Command commands[] = {
    {L"Typo rescue",L"F6 spelling and layout lookup per request",Key::reparse,typos},
    {L"Proofreading",L"F9 sentence review per request",Key::review,reviews}
};
constexpr size_t workloads = std::size(streams)+std::size(commands)+1;

// Nearest-rank percentiles, including the worst sample with no outlier removal.
double percentile(std::span<const double> sorted,size_t percent) {
    return sorted[(sorted.size()*percent+99)/100-1];
}

class Recorder {
    const std::atomic_bool& cancel;
    std::atomic_int& progress;
    std::vector<double> times;
public:
    Recorder(const std::atomic_bool& stop,std::atomic_int& percent)
        : cancel(stop),progress(percent) {}

    template<class F> bool sample(F&& evaluate) {
        if (cancel.load(std::memory_order_relaxed)) return false;
        const auto start=Clock::now();
        evaluate();
        const auto elapsed=Clock::now()-start;
        times.push_back(std::chrono::duration<double,std::micro>(elapsed).count());
        return true;
    }

    template<class F> bool row(Report& report,View name,View description,size_t repeat,F&& cycle) {
        if (cancel.load(std::memory_order_relaxed)) return false;
        Metric metric;
        metric.name=name;
        metric.description=description;
        metric.trend.reserve(blocks);
        // Warm the actual code and dictionary pages used by this workload.
        times.clear();
        if (!cycle()) return false;
        const size_t perBlock=times.size()*repeat;
        times.clear();
        times.reserve(perBlock*blocks);
        for (size_t i=0;i<blocks;++i) {
            for (size_t r=0;r<repeat;++r) if (!cycle()) return false;
            auto chunk=std::span<double>(times).last(perBlock);
            std::sort(chunk.begin(),chunk.end());
            metric.trend.push_back(percentile(chunk,95));
            // Reserve 100 for publication of the completed report.
            progress.store(int((report.rows.size()*blocks+i+1)*99/(workloads*blocks)),
                           std::memory_order_relaxed);
        }
        if (cancel.load(std::memory_order_relaxed)) return false;
        std::sort(times.begin(),times.end());
        metric.samples=times.size();
        metric.p50=percentile(times,50);
        metric.p95=percentile(times,95);
        metric.p99=percentile(times,99);
        metric.worst=times.back();
        report.rows.push_back(std::move(metric));
        return true;
    }
};

bool measure(const Lexicon& lex,Report& report,Recorder& recorder) {
    // Each string starts in a fresh session. Measure edits and observation
    // together, leaving document creation and all GUI work outside the timer.
    for (const auto& stream:streams) {
        auto type=[&] {
            for (View line:stream.keys) {
                Buffer b(lex);
                if (stream.zhuyin) b.session.configure(Options{.zhuyin=true});
                if (stream.longContext) {
                    b.before.reserve(65536+line.size()*2);
                    b.before.assign(65536,L'文');
                    b.before.back()=L' ';
                    b.after=L" This sentence follows the caret.";
                }
                for (auto c:line) {
                    if (!recorder.sample([&] {
                        b.press({Key::character,c});
                        b.panel();
                    })) return false;
                }
            }
            return true;
        };
        if (!recorder.row(report,stream.name,stream.description,2,type)) return false;
    }
    for (const auto& cmd:commands) {
        auto invoke=[&] {
            for (View input:cmd.inputs) {
                Buffer b(lex);
                b.before=input;
                b.panel(); // Model an already observed editor before F6/F9.
                if (!recorder.sample([&] {b.press(cmd.key);b.panel();})) return false;
            }
            return true;
        };
        if (!recorder.row(report,cmd.name,cmd.description,8,invoke)) return false;
    }
    const RankRequest requests[] = {
        {1,L"river ",L"",{L"箸",L"橋"},L"hashi"},
        {2,L"お寿司を食べるときには",L"",{L"橋",L"箸"},L"hashi"},
        {3,L"我在读唐代诗人杜甫的",L"",{L"时",L"诗"},L"shi"},
        {4,L"The report is ready. Please ",L"",{},L"send"},
        {5,L"网站打不开，请发给我",L"",{},L""},
        {6,L"お忙しいところご確認",L"",{},L""}
    };
    return recorder.row(report,L"Local INT8",L"Ranking and completion per request",16,[&] {
        for (const auto& job:requests)
            if (!recorder.sample([&] {semanticRank(job);})) return false;
        return true;
    });
}
} // namespace

Report benchmark(const Lexicon& lex,const std::atomic_bool& cancel,std::atomic_int& progress) {
    progress.store(0,std::memory_order_relaxed);
    Report report;
    report.packBytes=lex.size()+lex.indexSize();
    report.sessionBytes=sizeof(Session);
    {
        Recorder recorder(cancel,progress);
        report.cancelled=!measure(lex,report,recorder);
    }
    PROCESS_MEMORY_COUNTERS_EX mem{};
    if (GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof mem)) {
        report.privateKiB=mem.PrivateUsage/1024;
        report.workingKiB=mem.WorkingSetSize/1024;
    }
    if (!report.cancelled) progress.store(100,std::memory_order_relaxed);
    return report;
}
} // namespace mori::play
