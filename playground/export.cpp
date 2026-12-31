#include "export.h"
#if MORI_WITH_LLM
#include "trials.h"
#endif
#include <windows.h>
#include <charconv>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace mori::play {
namespace {
// Escape after UTF-8 conversion. Supplying explicit lengths preserves NUL
// characters. CP_UTF8 with flags 0 replaces unpaired UTF-16 units with U+FFFD.
std::string quotedText(View value) {
    if (value.empty()) return "\"\"";
    if (value.size()>size_t(std::numeric_limits<int>::max()))
        throw std::length_error("Text is too large for UTF-8 conversion");
    const auto n=WideCharToMultiByte(CP_UTF8,0,value.data(),int(value.size()),nullptr,0,nullptr,nullptr);
    if (!n) throw std::runtime_error("UTF-8 conversion failed");
    std::string utf8(size_t(n),'\0');
    if (WideCharToMultiByte(CP_UTF8,0,value.data(),int(value.size()),utf8.data(),n,nullptr,nullptr)!=n)
        throw std::runtime_error("UTF-8 conversion failed");
    constexpr char hex[]="0123456789abcdef";
    std::string out;
    out.reserve(utf8.size()+2);
    out+='"';
    for (unsigned char c:utf8) {
        if (c<32) {
            out+="\\u00";
            out+=hex[c>>4];
            out+=hex[c&15];
        } else {
            if (c=='"' || c=='\\') out+='\\';
            out+=char(c);
        }
    }
    out+='"';
    return out;
}

std::string number(double value) {
    if (!std::isfinite(value)) return "null";
    char buf[48];
    auto [end,error]=std::to_chars(buf,buf+sizeof(buf),value);
    if (error!=std::errc{}) throw std::runtime_error("Invalid timing");
    return std::string(buf,end);
}

}

std::string exportMetrics(const Report& report) {
    std::string json="{\n  \"schema\": \"mori.metrics.v1\",\n  \"status\": ";
    json+=report.cancelled ? "\"cancelled\"" : "\"completed\"";
    json+=",\n  \"latency_unit\": \"us\",\n  \"trend_metric\": \"p95\",";
    json+="\n  \"process_private_kib\": "+std::to_string(report.privateKiB);
    json+=",\n  \"process_working_set_kib\": "+std::to_string(report.workingKiB);
    json+=",\n  \"dictionary_bytes\": "+std::to_string(report.packBytes);
    json+=",\n  \"session_bytes\": "+std::to_string(report.sessionBytes);
    json+=",\n  \"rows\": [";
    for (size_t i=0;i<report.rows.size();++i) {
        const auto& row=report.rows[i];
        if (i) json+=',';
        json+="\n    {\"name\": "+quotedText(row.name)+", \"description\": "+quotedText(row.description);
        json+=", \"samples\": "+std::to_string(row.samples);
        json+=", \"p50\": "+number(row.p50)+", \"p95\": "+number(row.p95);
        json+=", \"p99\": "+number(row.p99)+", \"worst\": "+number(row.worst);
        json+=", \"trend\": [";
        for (size_t j=0;j<row.trend.size();++j) {
            if (j) json+=", ";
            json+=number(row.trend[j]);
        }
        json+="]}";
    }
    return json+"\n  ]\n}\n";
}

std::string exportCases(const std::vector<Case>& cases,const std::vector<std::optional<Result>>& results) {
    size_t passed=0,failed=0,hidden=0;
    std::string rows;
    for (size_t i=0;i<cases.size();++i) {
        const auto& sample=cases[i];
        const Result* result=i<results.size() && results[i] ? &*results[i] : nullptr;
        if (result && result->passed) ++passed;
        else if (result) ++failed;
        if (i) rows+=',';
        rows+="\n    {\"id\": "+std::to_string(i+1)+", \"status\": ";
        rows+=!result ? "\"not_run\"" : result->passed ? "\"passed\"" : "\"failed\"";
        // Omit even the case title for restricted rows. A title could contain
        // an excerpt of the input. Traces and editor snapshots stay in memory.
        if (sample.redacted()) {
            ++hidden;
            rows+=", \"redacted\": true}";
            continue;
        }
        rows+=", \"redacted\": false, \"group\": "+quotedText(sample.group);
        rows+=", \"title\": "+quotedText(sample.title)+", \"keys\": "+quotedText(sample.keys);
        rows+=", \"left\": "+quotedText(sample.left)+", \"selection\": "+quotedText(sample.selected);
        rows+=", \"right\": "+quotedText(sample.right);
        auto mode=sample.options.mode==Mode::code ? "code" : sample.options.mode==Mode::chat ? "chat" : "writing";
        rows+=", \"mode\": \""+std::string(mode)+"\"";
        rows+=sample.options.automatic?", \"automatic\": true":", \"automatic\": false";
        rows+=sample.options.traditional?", \"traditional\": true":", \"traditional\": false";
        rows+=sample.options.hongKong?", \"hongKong\": true":", \"hongKong\": false";
        rows+=sample.options.zhuyin?", \"zhuyin\": true":", \"zhuyin\": false";
        rows+=sample.options.spacing?", \"spacing\": true":", \"spacing\": false";
        rows+=", \"expected\": "+quotedText(sample.expected)+", \"actual\": ";
        rows+=result ? quotedText(result->actual) : "null";
        if (result && result->failedStep) rows+=", \"failed_step\": "+std::to_string(result->failedStep);
        rows+='}';
    }
    std::string json="{\n  \"schema\": \"mori.cases.v1\",\n  \"total\": "+std::to_string(cases.size());
    json+=",\n  \"passed\": "+std::to_string(passed)+",\n  \"failed\": "+std::to_string(failed);
    json+=",\n  \"not_run\": "+std::to_string(cases.size()-passed-failed);
    json+=",\n  \"redacted\": "+std::to_string(hidden);
    json+=",\n  \"cases\": [";
    json+=rows;
    return json+"\n  ]\n}\n";
}

#if MORI_WITH_LLM
std::string exportTrials(std::span<const std::optional<TrialResult>> results) {
    std::string json="{\n  \"schema\": \"mori.assistance.v1\",\n  \"latency_unit\": \"us\",\n  \"memory_unit\": \"KiB\",\n  \"cases\": [";
    const auto catalog=trialCases();
    for (size_t i=0;i<catalog.size();++i) {
        const auto& test=catalog[i];
        const TrialResult* result=i<results.size() && results[i] ? &*results[i] : nullptr;
        if (i) json+=',';
        json+="\n    {\"id\": "+std::to_string(i+1)+", \"status\": ";
        json+=!result ? "\"not_run\"" : result->passed ? "\"passed\"" : "\"failed\"";
        if (test.redacted()) {
            json+=", \"redacted\": true}";
            continue;
        }
        json+=", \"redacted\": false, \"title\": "+quotedText(test.title);
        json+=", \"action\": "+quotedText(taskName(test.action))+", \"instruction\": "+quotedText(test.instruction);
        if (test.action==assist::Action::translate || test.action==assist::Action::reply)
            json+=", \"language\": "+quotedText(test.language==Language::english?L"English":test.language==Language::japanese?L"Japanese":L"Chinese");
        json+=test.language==Language::chinese?", \"traditional\": true":", \"traditional\": false";
        json+=", \"left\": "+quotedText(test.left)+", \"selection\": "+quotedText(test.selection);
        json+=", \"right\": "+quotedText(test.right)+", \"expected\": "+quotedText(test.expected);
        json+=", \"also_accepted\": "+quotedText(test.alternative)+", \"required\": "+quotedText(test.required);
        json+=test.human?", \"human_review\": true":", \"human_review\": false";
        if (result) {
            const auto& r=*result;
            json+=r.modelRequested?", \"model_requested\": true":", \"model_requested\": false";
            json+=r.generated?", \"generated\": true":", \"generated\": false";
            json+=", \"scope\": "+quotedText(r.context)+", \"target\": "+quotedText(r.target);
            json+=", \"off\": "+quotedText(r.baseline)+", \"proposal\": "+quotedText(r.proposal);
            json+=", \"accepted\": "+quotedText(r.accepted)+", \"alternatives\": [";
            for (size_t k=0;k<r.alternatives.size();++k) {
                if (k) json+=',';
                json+=quotedText(r.alternatives[k]);
            }
            auto time=[](double us){return us>0 ? number(us) : std::string("null");};
            json+="], \"delay_ms\": "+std::to_string(r.delayMs)+", \"off_us\": "+time(r.offUs);
            json+=", \"first_result_us\": "+time(r.firstUs)+", \"first_paint_us\": "+time(r.paintUs);
            if (test.action==assist::Action::review) json+=", \"review_us\": "+time(r.firstUs);
            json+=", \"repeat_us\": "+time(r.repeatUs)+", \"cancel_us\": "+time(r.cancelUs);
            json+=", \"typing_p99_us\": "+time(r.typingP99);
            json+=", \"process_before_kib\": "+std::to_string(r.beforeKiB);
            json+=", \"process_active_kib\": "+std::to_string(r.activeKiB);
            json+=", \"process_idle_kib\": "+std::to_string(r.idleKiB);
            json+=", \"model_private_peak_kib\": "+std::to_string(r.workerKiB);
            json+=", \"model_working_set_peak_kib\": "+std::to_string(r.workingSetKiB);
        }
        json+='}';
    }
    return json+"\n  ]\n}\n";
}
#endif
}
