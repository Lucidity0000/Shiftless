#include "../playground/export.h"
#include "resource.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>

using namespace mori;
using namespace mori::play;
int wmain() {
    int errors=0;
    auto check=[&](bool pass,const char* message) {
        if (!pass) {std::printf("FAIL %s\n",message);++errors;}
    };
    const auto lex=embedded();
    check(lex.ready() && lex.indexSize(),"embedded dictionaries");
    std::atomic_bool stop=true;
    std::atomic_int percent=100;
    auto empty=benchmark(lex,stop,percent);
    check(empty.cancelled && empty.rows.empty() && percent==0,"pre-cancelled run");

    stop=false;
    Report partial;
    std::thread worker([&] {partial=benchmark(lex,stop,percent);});
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    while (percent==0 && std::chrono::steady_clock::now()<deadline) std::this_thread::yield();
    stop=true;
    worker.join();
    // A machine may finish before the test thread gets another timeslice.
    check((partial.cancelled && percent>0 && percent<100 && partial.rows.size()<9) ||
          (!partial.cancelled && percent==100 && partial.rows.size()==9),"progress during cancellation");
    for (const auto& row:partial.rows) check(row.trend.size()==32,"no partial rows");

    stop=false;
    const auto report=benchmark(lex,stop,percent);
    check(!report.cancelled && percent==100 && report.rows.size()==9,"completed run");
    check(report.packBytes==lex.size()+lex.indexSize() && report.sessionBytes==sizeof(Session),
          "dictionary and session sizes");
    check(report.privateKiB>0 && report.workingKiB>0,"process memory snapshot");
    for (const auto& row:report.rows) {
        check(!row.name.empty() && !row.description.empty(),"workload metadata");
        check(row.trend.size()==32 && row.samples>=1024 && row.samples%32==0,"block size");
        check(row.p50>0 && row.p50<=row.p95 && row.p95<=row.p99 && row.p99<=row.worst &&
              std::isfinite(row.worst),"percentiles");
        check(std::all_of(row.trend.begin(),row.trend.end(),[&](double x) {
            return x>=0 && x<=row.worst;
        }),"trend bounds");
        std::printf("%ls  %zu samples  p50 %.2f  p95 %.2f  p99 %.2f us\n",
                    row.name.c_str(),row.samples,row.p50,row.p95,row.p99);
    }
    auto stats=exportMetrics(report);
    check(stats.find("\"latency_unit\": \"us\"")!=std::string::npos &&
          stats.find("\"trend_metric\": \"p95\"")!=std::string::npos &&
          stats.find("\"name\": \"Zhuyin\"")!=std::string::npos &&
          stats.find("\"name\": \"Local INT8\"")!=std::string::npos,"report units and rows");
    check(exportMetrics(empty).find("\"status\": \"cancelled\"")!=std::string::npos,
          "cancelled JSON export");
    Case normal;
    normal.group=L"English";
    normal.title=L"Quoted \"path\"\\\n";
    normal.keys=L"teh ";
    normal.left=L"Start";normal.selected=L"friend";normal.right=L"!";
    normal.options={Mode::chat,true,false};
    normal.expected=L"the こんにちは你好";
    normal.expected+=wchar_t(0xd800);
    normal.expected+=wchar_t(0);
    Case secret;
    secret.left=secret.selected=secret.right=secret.group=secret.title=secret.expected=secret.keys=L"secret";
    std::vector<Case> examples{normal};
    std::vector<std::optional<Result>> results;
    results.push_back(Result{false,L"teh ",L"secret detail",{{L"k",L"secret action",L"text",1.0,Span{2,0},L"secret preview"}},3});
    for (Policy p:{Policy{true},Policy{false,true},Policy{false,false,true},
                  Policy{false,false,false,true},Policy{false,false,false,false,true}}) {
        secret.policy=p;
        examples.push_back(secret);
        results.push_back(Result{true,L"secret output",{},{}});
    }
    secret.policy={};
    for (auto mode:{Mode::incognito,Mode::literal}) {
        secret.options.mode=mode;
        examples.push_back(secret);
        results.push_back(Result{true,L"secret output",{},{}});
    }
    secret.options.mode=Mode::writing;
    secret.selected=Text(SelectionLimit+1,L'x');
    examples.push_back(secret);
    results.push_back(Result{true,L"secret output",{},{}});
    secret.selected.clear();
    secret.keys=L"{sElEcT:0:257}{Expect:secret}";
    examples.push_back(secret);
    results.push_back(Result{false,L"secret output",L"secret mismatch",{},777});
    examples.push_back(secret); // The same redaction applies before a run.
    results.emplace_back();
    normal.options.zhuyin=true;
    normal.options.hongKong=true;
    examples.push_back(normal); // Missing result at the end of a partial run.
    auto output=exportCases(examples,results);
    check(output.find("\"selection\": \"friend\"")!=std::string::npos &&
          output.find("\"mode\": \"chat\"")!=std::string::npos &&
          output.find("\"zhuyin\": true")!=std::string::npos &&
          output.find("\"zhuyin\": false")!=std::string::npos &&
          output.find("\"hongKong\": true")!=std::string::npos &&
          output.find("\"hongKong\": false")!=std::string::npos &&
          output.find("\"spacing\": false")!=std::string::npos,"case context and options");
    check(output.find("secret")==std::string::npos && output.find("\"redacted\": 10")!=std::string::npos &&
          output.find("\"failed_step\": 777")==std::string::npos,
          "redaction and trace exclusion");
    check(output.find("こんにちは你好\xef\xbf\xbd\\u0000")!=std::string::npos &&
          output.find("Quoted \\\"path\\\"\\\\\\u000a")!=std::string::npos,"UTF-8 and JSON escaping");
    check(output.find("\"actual\": \"teh \"")!=std::string::npos &&
          output.find("\"failed_step\": 3")!=std::string::npos &&
          output.find("\"status\": \"failed\"")!=std::string::npos &&
          output.find("\"status\": \"not_run\"")!=std::string::npos &&
          output.find("\"actual\": null")!=std::string::npos,"partial and failed case results");
    return errors ? 1 : 0;
}
