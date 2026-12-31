#include "voice_client.h"
#include "voice_wire.h"
#include <algorithm>

namespace mori::voice {
namespace {
using wire::Error;
struct Handle {
    HANDLE h{};
    Handle()=default;
    Handle(const Handle&)=delete;
    ~Handle() {if (h) CloseHandle(h);}
};
struct Attributes {
    LPPROC_THREAD_ATTRIBUTE_LIST list{};
    ~Attributes() {DeleteProcThreadAttributeList(list);}
};

Text packRoot(void* module) {
    wchar_t path[2048];
    auto count=GetModuleFileNameW(static_cast<HMODULE>(module),path,DWORD(std::size(path)));
    if (count<4 || count>=std::size(path) || path[1]!=L':' || path[2]!=L'\\') return {};
    wchar_t root[]{path[0],L':',L'\\',0};
    const auto drive=GetDriveTypeW(root);
    if (drive!=DRIVE_FIXED && drive!=DRIVE_REMOVABLE && drive!=DRIVE_RAMDISK) return {};
    Text dir(path,View(path,count).rfind(L'\\'));
    dir+=L"\\voice";
    for (size_t i=3;i<=dir.size();++i) {
        if (i!=dir.size() && dir[i]!=L'\\') continue;
        auto attr=GetFileAttributesW(dir.substr(0,i).c_str());
        if (attr==INVALID_FILE_ATTRIBUTES || !(attr&FILE_ATTRIBUTE_DIRECTORY) ||
            (attr&FILE_ATTRIBUTE_REPARSE_POINT)) return {};
    }
    return dir;
}
Text packDirectory(Text dir,View pack) {
    if (dir.empty()) return {};
    if (!pack.empty()) {
        if (pack.size()>64 || pack.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.")!=View::npos ||
            pack.find_first_of(L"-_.")==0 || pack.back()==L'.') return {};
        dir+=L'\\';dir+=pack;
        auto attr=GetFileAttributesW(dir.c_str());
        if (attr==INVALID_FILE_ATTRIBUTES || !(attr&FILE_ATTRIBUTE_DIRECTORY) || attr&FILE_ATTRIBUTE_REPARSE_POINT) return {};
    }
    for (auto file:{L"\\ShiftlessSpeech.exe",L"\\model.gguf",L"\\vad.gguf"}) {
        auto attr=GetFileAttributesW((dir+file).c_str());
        if (attr==INVALID_FILE_ATTRIBUTES || (attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))) return {};
    }
    return dir;
}

Result failure(Error e) {
    auto msg=L"Voice stopped. Try again or check your speech pack.";
    switch (e) {
    case Error::denied: msg=L"Check microphone access in Windows privacy settings.";break;
    case Error::pack: msg=L"Could not load the local speech model. Check the voice pack.";break;
    case Error::capture: msg=L"Microphone unavailable or disconnected. Check the default input device.";break;
    case Error::silence: msg=L"No speech detected.";break;
    default:break;
    }
    return {Kind::error,msg,{}};
}
Result read(const wire::Message& m,Kind kind) {
    if (m.error!=Error::none || !m.units || m.units>wire::maxUnits) return failure(m.error);
    Text text(m.text,m.units);
    if (text.find(L'\0')!=Text::npos || !WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,
            text.data(),int(text.size()),nullptr,0,nullptr,nullptr)) return failure(Error::inference);
    View lang(m.language,2);
    Result result{kind,std::move(text),lang==L"en" || lang==L"zh" || lang==L"ja" ? Text(lang) : Text{}};
    size_t end=0;
    if (kind==Kind::final && m.count<=wire::maxHints) for (DWORD i=0;i<m.count;++i) {
        const auto& h=m.hints[i];
        if (h.start<end || h.start>=result.text.size() || !h.length || h.length>result.text.size()-h.start ||
            h.units>wire::maxAlternative || !(h.score>=0 && h.score<=1) ||
            IS_LOW_SURROGATE(result.text[h.start]) || IS_HIGH_SURROGATE(result.text[h.start+h.length-1])) continue;
        Text alt(h.alternative,h.units);
        if (!alt.empty() && (!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,alt.data(),int(alt.size()),nullptr,0,nullptr,nullptr) ||
            std::any_of(alt.begin(),alt.end(),[](wchar_t c){return c<32 || c>=0xfffc ||
                (c>=0x7f && c<=0x9f) || (c>=0x2028 && c<=0x202e) || (c>=0x2066 && c<=0x2069); }))) continue;
        result.hints.push_back({h.start,h.length,std::move(alt),h.score});
        end=h.start+h.length;
    }
    return result;
}
} // namespace

struct Client::Request {
    Handle mapping,job,process;
    wire::Packet* packet{};
    ULONGLONG deadline{};
    ~Request() {
        if (job.h) TerminateJobObject(job.h,ERROR_CANCELLED);
        if (packet) UnmapViewOfFile(packet);
    }
    bool launch(const Text& dir) {
        auto exe=dir+L"\\ShiftlessSpeech.exe";
        mapping.h=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(*packet),nullptr);
        if (!mapping.h) return false;
        packet=static_cast<wire::Packet*>(MapViewOfFile(mapping.h,FILE_MAP_WRITE,0,0,sizeof(*packet)));
        if (!packet) return false;
        packet->protocol=wire::version;

        job.h=CreateJobObjectW(nullptr,nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!job.h || !SetInformationJobObject(job.h,JobObjectExtendedLimitInformation,&limits,sizeof(limits))) return false;

        // Assign the job atomically at creation. Even if the editor crashes
        // before CreateProcess returns, no orphan can keep recording.
        SIZE_T size=0;
        InitializeProcThreadAttributeList(nullptr,2,0,&size);
        if (!size) return false;
        std::vector<unsigned char> data(size);
        auto list=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(data.data());
        if (!InitializeProcThreadAttributeList(list,2,0,&size)) return false;
        Attributes cleanup{list};
        Handle child;
        const auto self=GetCurrentProcess();
        if (!DuplicateHandle(self,mapping.h,self,&child.h,0,TRUE,DUPLICATE_SAME_ACCESS) ||
            !UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_JOB_LIST,&job.h,sizeof(HANDLE),nullptr,nullptr) ||
            !UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&child.h,sizeof(HANDLE),nullptr,nullptr))
            return false;
        STARTUPINFOEXW startup{};
        startup.StartupInfo.cb=sizeof(startup);
        startup.lpAttributeList=list;
        PROCESS_INFORMATION pi{};
#ifdef SHIFTLESS_VOICE_FIXTURE
        constexpr auto verb=L"\" --fixture ";
#else
        constexpr auto verb=L"\" --capture ";
#endif
        Text args=L"\""+exe+verb+std::to_wstring(reinterpret_cast<uintptr_t>(child.h));
        constexpr DWORD flags=EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS;
        if (!CreateProcessW(exe.c_str(),args.data(),nullptr,nullptr,TRUE,flags,nullptr,dir.c_str(),
                            &startup.StartupInfo,&pi)) return false;
        process.h=pi.hProcess;
        CloseHandle(pi.hThread);
        deadline=GetTickCount64()+90000;
        return true;
    }
};

bool permitted() {return wire::permitted();}
std::vector<Text> packs(void* module) {
    std::vector<Text> out;
    const auto dir=packRoot(module);
    if (dir.empty()) return out;
    if (!packDirectory(dir,{}).empty()) out.emplace_back();
    WIN32_FIND_DATAW item{};
    auto search=FindFirstFileW((dir+L"\\*").c_str(),&item);
    if (search==INVALID_HANDLE_VALUE) return out;
    do {
        if (item.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY && !packDirectory(dir,item.cFileName).empty())
            out.emplace_back(item.cFileName);
    } while (out.size()<32 && FindNextFileW(search,&item));
    FindClose(search);
    std::sort(out.begin(),out.end());
    return out;
}
Client::Client()=default;
Client::~Client()=default;
bool Client::start(void* module,View pack) {
    cancel();
    if (!permitted()) return false;
    const auto dir=packDirectory(packRoot(module),pack);
    if (dir.empty()) return false;
    auto request=std::make_unique<Request>();
    if (!request->launch(dir)) return false;
    active=std::move(request);
    return true;
}
void Client::stop() {
    if (active) InterlockedExchange(&active->packet->stop,1);
}
void Client::cancel() {active.reset();}
std::optional<Result> Client::poll() {
    if (!active) return {};
    auto& packet=*active->packet;
    auto status=WaitForSingleObject(active->process.h,0);
    std::optional<Result> event;
    if (!permitted()) event=failure(Error::denied);
    else if (wire::signalled(packet.finalReady)) event=read(packet.final,Kind::final);
    else if (status!=WAIT_TIMEOUT || GetTickCount64()>=active->deadline) event=failure(Error::inference);
    else if (wire::signalled(packet.partialReady)) {
        if (!wire::signalled(packet.stop)) event=read(packet.partial,Kind::partial);
        InterlockedExchange(&packet.partialReady,0);
    }
    if (event && event->kind!=Kind::partial) cancel();
    return event;
}
// Retain only unchanged spans. Never search for a different occurrence of
// the same word if the writer edited through a marked token.
std::vector<Hint> remapHints(View source,View edited,const std::vector<Hint>& hints) {
    if (hints.empty() || source.size()>wire::maxUnits || edited.size()>wire::maxUnits) return {};
    size_t left=0,right=0;
    const auto common=std::min(source.size(),edited.size());
    while (left<common && source[left]==edited[left]) ++left;
    while (right<common-left && source[source.size()-1-right]==edited[edited.size()-1-right]) ++right;
    std::vector<Hint> out;
    for (auto h:hints) {
        if (!h.length || h.start>=source.size() || h.length>source.size()-h.start) continue;
        if (h.start>=source.size()-right) h.start=edited.size()-(source.size()-h.start);
        else if (h.start+h.length>left) continue;
        auto word=[](wchar_t c){return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z') ||
            (c>=L'0' && c<=L'9') || c==L'_' || c==L'\'';};
        if ((h.start && word(edited[h.start]) && word(edited[h.start-1])) ||
            (h.start+h.length<edited.size() && word(edited[h.start+h.length-1]) && word(edited[h.start+h.length]))) continue;
        out.push_back(std::move(h));
    }
    return out;
}
} // namespace mori::voice
