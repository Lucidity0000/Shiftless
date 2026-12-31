#include "assist_internal.h"
#include "local_wire.h"
#include "local_prompt.h"
#include "writing.h"
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#if defined(_MSC_VER)
#include <intrin.h>
#elif defined(__x86_64__)
#include <cpuid.h>
#endif

namespace mori::assist {
namespace {
using local::Packet;
struct Handle {
    HANDLE h;
    void close() {if (h) {CloseHandle(h);h=nullptr;}}
    ~Handle() {close();}
};
struct Mapping {
    Packet* p;
    ~Mapping() {if (p) {SecureZeroMemory(p,sizeof(Packet));UnmapViewOfFile(p);}}
};
struct Attributes {
    LPPROC_THREAD_ATTRIBUTE_LIST p;
    ~Attributes() {DeleteProcThreadAttributeList(p);}
};
bool supportedCPU() {
#if defined(_M_X64) || defined(__x86_64__)
    // Match the x64 ggml build, including its default BMI2 and SSE4.2 flags.
    // Check OS support for saving YMM registers before launching AVX code.
    if (!(GetEnabledXStateFeatures()&XSTATE_MASK_AVX)) return false;
    int id[4]{};
    __cpuidex(id,0,0);
    if (id[0]<7) return false;
    __cpuidex(id,1,0);
    constexpr int fma=1<<12,sse42=1<<20,avx=1<<28,f16c=1<<29;
    constexpr int required=fma|sse42|avx|f16c;
    if ((id[2]&required)!=required) return false;
    __cpuidex(id,7,0);
    constexpr int avx2=1<<5,bmi2=1<<8;
    return (id[1]&(avx2|bmi2))==(avx2|bmi2);
#else
    return false;
#endif
}
bool regular(const Text& path) {
    DWORD attrs=GetFileAttributesW(path.c_str());
    return attrs!=INVALID_FILE_ATTRIBUTES && !(attrs&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY));
}
Text directory(bool typing=false) {
    static const bool supported=supportedCPU();
    if (!supported) return {};
    static const int anchor=0;
    HMODULE module=nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&anchor),&module)) return {};
    wchar_t path[2048];
    DWORD count=GetModuleFileNameW(module,path,DWORD(std::size(path)));
    if (!count || count>=std::size(path) || count<4 || path[1]!=L':' || path[2]!=L'\\') return {};
    const wchar_t root[]={path[0],L':',L'\\',0};
    const auto drive=GetDriveTypeW(root);
    if (drive!=DRIVE_FIXED && drive!=DRIVE_REMOVABLE && drive!=DRIVE_RAMDISK && drive!=DRIVE_CDROM) return {};
    // A local drive can contain a junction to a different or remote volume.
    // Refuse reparse points before descending into the next component.
    Text dir(path,View(path,count).rfind(L'\\'));
    dir+=L"\\model";
    for (size_t i=3;i<=dir.size();++i) {
        if (i!=dir.size() && dir[i]!=L'\\') continue;
        if (i!=dir.size()) dir[i]=0;
        const DWORD attrs=GetFileAttributesW(dir.c_str());
        if (attrs==INVALID_FILE_ATTRIBUTES || !(attrs&FILE_ATTRIBUTE_DIRECTORY) ||
            (attrs&FILE_ATTRIBUTE_REPARSE_POINT)) return {};
        if (i!=dir.size()) dir[i]=L'\\';
    }
    if (typing) {
        if (!regular(dir+L"\\ShiftlessTyping.exe") || !regular(dir+L"\\typing.bin") ||
            !regular(dir+L"\\mandarin.bin")) return {};
    } else if (!regular(dir+L"\\ShiftlessInference.exe") || !regular(dir+L"\\qwen.gguf")) return {};
    return dir;
}
// Data cannot inject ChatML role boundaries. No model output is ever
// interpreted as a command, file name, setting or tool invocation.
void appendEscaped(Text& out,View s) {
    for (auto c:s) switch(c) {
        case L'<':out+=L"\\u003c";break;
        case L'"':out+=L"\\\"";break;
        case L'\\':out+=L"\\\\";break;
        case L'\n':out+=L"\\n";break;
        case L'\r':out+=L"\\r";break;
        case L'\t':out+=L"\\t";break;
        default:if (c>=32) out+=c;
    }
}
void quote(Text& out,View s) {
    out+=L'"';
    appendEscaped(out,s);
    out+=L'"';
}
Text prompt(const Job& j) {
    constexpr View tones[]={L"neutral",L"casual",L"polite",L"formal",L"concise and direct",
                            L"professional",L"friendly",L"natural and idiomatic"};
    auto language=[&](Language l)->View {
        if (l==Language::english) return L"English";
        if (l==Language::japanese) return L"Japanese";
        return j.options.traditional ? (j.options.hongKong ? L"Traditional Chinese (Hong Kong)" : L"Traditional Chinese (Taiwan)") : L"Simplified Chinese";
    };
    const auto& r=j.request;
    const bool choices=r.action==Action::reconsider && !j.readings.choices.empty() &&
        j.original.size()<=ReadingLimit && j.original.find_first_of(L" \t\r\n")==Text::npos;
    Text p;
    p.reserve(768+j.original.size()+r.instruction.size());
    local::beginPrompt(p,r.action,choices);
    if (choices) {
        for (const auto& c:j.readings.choices) if (c.text!=j.original) {
            p+=L' ';
            quote(p,c.text);
        }
        p+=local::preserve;
    }
    if (r.action==Action::translate || r.action==Action::reply) {
        p+=L" Output language: ";p+=language(r.target);
        if (r.action==Action::translate) p+=r.literal ? L". Translate literally." : L". Use natural idiomatic phrasing.";
    } else {
        p+=L" For Chinese use ";p+=language(Language::chinese);
        p+=j.options.zhuyin ? L" and Zhuyin with tones, never Pinyin." : L" and Pinyin.";
    }
    if (r.action==Action::reply || r.action==Action::rewrite || r.action==Action::translate ||
        (r.action==Action::complete && r.tone!=Tone::neutral)) {
        p+=L" Tone: ";p+=tones[int(r.tone)];
    }
    local::writingPrompt(p,j);
    constexpr View kinds[]={L"name",L"preserve",L"translation",L"formality",L"preferred variant",L"avoid"};
    for (const auto& e:j.styles) {
        if (p.size()>3500) break;
        p+=L"\nPreference (";p+=kinds[int(e.kind)];p+=L"): ";
        quote(p,e.key);
        p+=L" => ";
        quote(p,e.value);
    }
    if (r.version && (r.action==Action::rewrite || r.action==Action::reply || r.action==Action::complete))
        p+=L"\nOffer a different wording, version "+std::to_wstring(r.version+1)+L".";
    if (!r.instruction.empty() && r.action!=Action::reply) {
        p+=L"\nWriter instruction (takes precedence over preferences): ";
        quote(p,r.instruction);
    }
    p+=L"<|im_end|>\n<|im_start|>user\n";
    if (!j.left.empty() || !j.right.empty()) {
        p+=L"Context only: ";
        quote(p,j.left);
        p+=L" [target] ";
        quote(p,j.right);
        p+=L'\n';
    }
    p+=r.action==Action::reply ? L"Incoming message (context only): " : L"Target: ";
    quote(p,j.original);
    if (r.action==Action::reply) {
        // Put the writer's request last. The incoming speaker's words are
        // context, and a request to ask must not turn into a confirmation.
        p+=L'\n';
        if (r.target==Language::english) {
            p+=L"Writer's request: ";
            quote(p,r.instruction);
        } else appendEscaped(p,r.instruction);
        p+=r.target==Language::chinese ? L"\n如果要提問，只輸出問句。" :
            L"\nIf the writer wants to ask something, output only the question.";
    }
    p+=L"<|im_end|>\n<|im_start|>assistant\n";
    return p;
}
Text run(const Text& dir,uint32_t version,uint32_t limit,Text input,auto& stats,Ticket ticket,Models models) {
    if (!models.valid()) return {};
    const auto exe=dir+(version==local::Version ? L"\\ShiftlessInference.exe" : L"\\ShiftlessTyping.exe");
    Handle map{CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Packet),nullptr)};
    if (!map.h) return {};
    Mapping mapping{static_cast<Packet*>(MapViewOfFile(map.h,FILE_MAP_WRITE,0,0,sizeof(Packet)))};
    if (!mapping.p) return {};
    auto& data=*mapping.p;
    data.version=version;
    data.limit=limit;
    data.inputBytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,input.data(),int(input.size()),data.input,sizeof(data.input),nullptr,nullptr);
    SecureZeroMemory(input.data(),input.size()*sizeof(wchar_t));
    if (!data.inputBytes) return {};
    // Attach the helper atomically at creation. Even an unexpected editor
    // exit closes the last job handle and stops that editor's inference.
    Handle job{CreateJobObjectW(nullptr,nullptr)};
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job.h || !SetInformationJobObject(job.h,JobObjectExtendedLimitInformation,&limits,sizeof(limits))) return {};
    if (models.cpuPercent<100) {
        JOBOBJECT_CPU_RATE_CONTROL_INFORMATION cpu{};
        cpu.ControlFlags=JOB_OBJECT_CPU_RATE_CONTROL_ENABLE|JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP;
        cpu.CpuRate=DWORD(models.cpuPercent*100);
        if (!SetInformationJobObject(job.h,JobObjectCpuRateControlInformation,&cpu,sizeof(cpu))) return {};
    }
    Handle childMap{};
    SIZE_T bytes=0;
    InitializeProcThreadAttributeList(nullptr,2,0,&bytes);
    if (!bytes) return {};
    std::vector<unsigned char> temp(bytes);
    auto ptr=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(temp.data());
    if (!InitializeProcThreadAttributeList(ptr,2,0,&bytes)) return {};
    Attributes attributes{ptr};
    if (!UpdateProcThreadAttribute(ptr,0,PROC_THREAD_ATTRIBUTE_JOB_LIST,&job.h,sizeof(HANDLE),nullptr,nullptr)) return {};
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb=sizeof(startup);
    startup.lpAttributeList=attributes.p;
    PROCESS_INFORMATION pi{};
    DWORD flags=EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS;
    Text command=L"\""+exe+L"\" ";
    // Only this short-lived duplicate is inheritable. Avoid leaving an
    // inheritable document handle in the host while the model runs.
    const auto self=GetCurrentProcess();
    if (ticket.cancelled() || !DuplicateHandle(self,map.h,self,&childMap.h,0,TRUE,DUPLICATE_SAME_ACCESS) ||
        !UpdateProcThreadAttribute(ptr,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&childMap.h,sizeof(HANDLE),nullptr,nullptr))
        return {};
    command+=std::to_wstring(reinterpret_cast<uintptr_t>(childMap.h));
    const BOOL started=CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,TRUE,flags,
        nullptr,dir.c_str(),&startup.StartupInfo,&pi);
    childMap.close();
    if (!started) return {};
    Handle process{pi.hProcess},thread{pi.hThread};
    const auto end=GetTickCount64()+(version==local::Version ? 120000 : 3000);
    for (;;) {
        DWORD rc=WaitForSingleObject(process.h,12);
        if (ticket.cancelled() || rc==WAIT_FAILED || GetTickCount64()>end) {
            TerminateProcess(process.h,ERROR_CANCELLED);
            WaitForSingleObject(process.h,1000);
            return {};
        }
        if (rc==WAIT_OBJECT_0) break;
    }
    PROCESS_MEMORY_COUNTERS metrics{};
    if (GetProcessMemoryInfo(process.h,&metrics,sizeof(metrics))) {
        stats.workerKiB=metrics.PeakPagefileUsage/1024;
        stats.workingSetKiB=metrics.PeakWorkingSetSize/1024;
    }
    DWORD status=1;
    if (!GetExitCodeProcess(process.h,&status) || status || !data.outputBytes || data.outputBytes>sizeof(data.output)) return {};
    Text text(data.outputBytes,0);
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.output,int(data.outputBytes),text.data(),int(text.size()));
    if (n<=0) return {};
    text.resize(n);
    if (std::any_of(text.begin(),text.end(),[](wchar_t c){return c<32 && c!=L'\n' && c!=L'\r' && c!=L'\t';})) return {};
    return text;
}
Text predict(const Text& dir,const Job& j,Result& stats,Ticket ticket,bool ordering) {
    const View left=ordering ? j.left : j.original;
    const auto& choices=j.readings.choices;
    if (left.find(L'\0')!=View::npos || j.right.find(L'\0')!=View::npos ||
        (ordering && (choices.size()<2 || choices.size()>PageChoices))) return {};
    // A final kanji alone doesn't distinguish Japanese from Mandarin.
    const bool mandarin=continuationLanguage(left)==Language::chinese;
    auto normalize=[mandarin](View text){return mandarin ? mapChinese(text,false) : Text(text);};
    Text input=normalize(left);
    if (ordering) {
        input+=L'\0';input+=normalize(j.right);
        for (const auto& c:choices) {
            if (c.text.empty() || c.text.find(L'\0')!=View::npos) return {};
            input+=L'\0';input+=normalize(c.text);
        }
    }
    auto text=run(dir,mandarin ? local::MandarinVersion : local::TypingVersion,
                  ordering ? uint32_t(choices.size()) : 0,std::move(input),stats,ticket,j.options.models);
    if (text.empty()) return {};
    if (ordering) {
        for (const auto& c:choices) if (normalize(c.text)==text) return c.text;
        return {};
    }
    if (left.ends_with(L' ') && text.starts_with(L' ')) text.erase(0,1);
    if (text.empty() || left.ends_with(text) || (left.size()>=4 && text.find(left)!=Text::npos)) return {};
    return text;
}
}
bool available() {return !directory().empty();}
bool typingAvailable() {return !directory(true).empty();}
Text finishWord(Text left,Result& stats,Ticket ticket,Models models) {
    if (!models.compact() || ticket.cancelled() || left.empty() || left.find(L'\0')!=Text::npos) return {};
    const auto dir=directory(true);
    if (dir.empty()) return {};
    return run(dir,local::WordVersion,0,std::move(left),stats,ticket,models);
}
Text generate(const Job& j,Result& stats,Ticket ticket,bool orderOnly) {
    if (ticket.cancelled()) return {};
    // Draft continuations send only the prefix to the compact helper.
    // The client checks the text that follows before showing an insertion.
    if (j.options.models.compact() && (orderOnly || compactCompletion(j))) {
        const auto dir=directory(true);
        if (!dir.empty()) return predict(dir,j,stats,ticket,orderOnly);
    }
    if (!j.options.models.qwen()) return {};
    const auto dir=directory();
    if (dir.empty()) return {};
    const auto limit=j.request.action==Action::complete ? 96 : uint32_t(std::clamp<size_t>(j.original.size()*2+96,256,4096));
    return run(dir,local::Version,std::min<unsigned>(limit,j.options.models.maxTokens),
               prompt(j),stats,ticket,j.options.models);
}
} // namespace mori::assist
