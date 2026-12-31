// Optional Windows desktop inference endpoint. Send vocabulary IDs only. The
// worker never sees raw strings, application names, candidates, or document IDs.
#include "model.h"
#include <windows.h>
#include <sddl.h>
#include <array>

namespace mori::model {
namespace {
struct Handle {
    HANDLE v;
    Handle(HANDLE value=nullptr) : v(value) {}
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    explicit operator bool() const {return v && v!=INVALID_HANDLE_VALUE;}
    ~Handle() {if (*this) CloseHandle(v);}
};

Text logonId(HANDLE process) {
    Handle token;
    if (!OpenProcessToken(process,TOKEN_QUERY,&token.v)) return {};
    DWORD size=0;
    alignas(TOKEN_GROUPS) std::array<unsigned char,sizeof(TOKEN_GROUPS)+SECURITY_MAX_SID_SIZE> raw{};
    if (!GetTokenInformation(token.v,TokenLogonSid,raw.data(),DWORD(raw.size()),&size)) return {};
    auto* groups=reinterpret_cast<const TOKEN_GROUPS*>(raw.data());
    if (groups->GroupCount!=1) return {};
    LPWSTR sid=nullptr;
    if (!ConvertSidToStringSidW(groups->Groups[0].Sid,&sid)) return {};
    Text value(sid);
    LocalFree(sid);
    return value;
}
Text pipeName(const Text& login,uint32_t test) {
#if MORI_WITH_LLM
    auto name=Text(L"\\\\.\\pipe\\Shiftless.Rank.v1.")+login;
#else
    auto name=Text(L"\\\\.\\pipe\\Shiftless.Classic.Rank.v1.")+login;
#endif
    if (test) name+=L".test."+std::to_wstring(test);
    return name;
}
bool sameInstallation(HANDLE pipe,const Text& logon) {
    ULONG pid=0;
    if (!GetNamedPipeServerProcessId(pipe,&pid)) return false;
    Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
    if (!process || logonId(process.v)!=logon) return false;
    HMODULE module=nullptr;
    static constexpr wchar_t marker[]=L"Shiftless rank client";
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            marker,&module)) return false;
    wchar_t local[MAX_PATH],worker[MAX_PATH];
    const auto n=GetModuleFileNameW(module,local,MAX_PATH);
    DWORD m=MAX_PATH;
    if (!n || n>=MAX_PATH || !QueryFullProcessImageNameW(process.v,0,worker,&m)) return false;
    const auto slash=View(local,n).find_last_of(L'\\');
    if (slash==View::npos) return false;
    const auto expected=Text(local,slash+1)+L"ShiftlessWorker.exe";
    return CompareStringOrdinal(worker,int(m),expected.c_str(),int(expected.size()),TRUE)==CSTR_EQUAL;
}
// Source buffers and OVERLAPPED must outlive canceled I/O as well as success.
bool finish(HANDLE pipe,OVERLAPPED& op,DWORD& transferred,DWORD ms) {
    if (GetLastError()!=ERROR_IO_PENDING) return false;
    if (WaitForSingleObject(op.hEvent,ms)==WAIT_OBJECT_0)
        return GetOverlappedResult(pipe,&op,&transferred,FALSE)!=FALSE;
    CancelIoEx(pipe,&op);
    GetOverlappedResult(pipe,&op,&transferred,TRUE);
    return false;
}
template<class Message>
bool transfer(HANDLE pipe,HANDLE event, Message& data,bool send,DWORD timeout) {
    OVERLAPPED op{};
    ResetEvent(event);
    op.hEvent=event;
    DWORD n=0;
    const bool done=send ? WriteFile(pipe,&data,sizeof(data),&n,&op) :
                           ReadFile(pipe,&data,sizeof(data),&n,&op);
    return (done || finish(pipe,op,n,timeout)) && n==sizeof(data);
}
struct Request {
    uint32_t model;
    Tokens input;
    uint16_t reserved;
};
struct Response {
    uint32_t model;
    Prediction prediction;
};
static_assert(sizeof(Request)==24 && sizeof(Response)==8);
} // namespace

std::optional<Prediction> remote(const Tokens& tokens,uint32_t testId) {
    const auto login=logonId(GetCurrentProcess());
    if (login.empty()) return {};
    Handle pipe(CreateFileW(pipeName(login,testId).c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,
                            OPEN_EXISTING,FILE_FLAG_OVERLAPPED|SECURITY_SQOS_PRESENT|SECURITY_ANONYMOUS,nullptr));
    if (!pipe || !sameInstallation(pipe.v,login)) return {};
    Handle event(CreateEventW(nullptr,TRUE,FALSE,nullptr));
    if (!event) return {};
    Request request{revision(),tokens,0};
    Response response{};
    if (!transfer(pipe.v,event.v,request,true,10) || !transfer(pipe.v,event.v,response,false,20) ||
        response.model!=revision()) return {};
    return response.prediction;
}

int serve(uint32_t testId) {
    const auto login=logonId(GetCurrentProcess());
    if (login.empty()) return 2;
    // Restrict access to this logon session, including run-as separation.
    const Text rule=L"D:P(A;;GA;;;"+login+L")";
    PSECURITY_DESCRIPTOR acl=nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(rule.c_str(),SDDL_REVISION_1,&acl,nullptr)) return 3;
    SECURITY_ATTRIBUTES attr{sizeof(SECURITY_ATTRIBUTES),acl,FALSE};
    Handle pipe(CreateNamedPipeW(pipeName(login,testId).c_str(),
            PIPE_ACCESS_DUPLEX|FILE_FLAG_OVERLAPPED|FILE_FLAG_FIRST_PIPE_INSTANCE,
            PIPE_TYPE_MESSAGE|PIPE_READMODE_MESSAGE|PIPE_WAIT|PIPE_REJECT_REMOTE_CLIENTS,
            1,sizeof(Response),sizeof(Request),100,&attr));
    LocalFree(acl);
    if (!pipe) return 4;
    Handle event(CreateEventW(nullptr,TRUE,FALSE,nullptr));
    if (!event) return 5;
    for (;;) {
        OVERLAPPED op{};
        op.hEvent=event.v;
        ResetEvent(op.hEvent);
        DWORD n=0;
        if (!ConnectNamedPipe(pipe.v,&op) && GetLastError()!=ERROR_PIPE_CONNECTED &&
            !finish(pipe.v,op,n,testId ? 3000 : INFINITE)) return 6;
        Request request{};
        bool ok=false;
        if (transfer(pipe.v,event.v,request,false,100) && request.model==revision() && !request.reserved) {
            Response response{revision(),infer(request.input)};
            ok=transfer(pipe.v,event.v,response,true,100);
            // Wait for peer close with a timeout. Immediate disconnect can
            // discard queued data; FlushFileBuffers has no finite deadline.
            if (ok) {
                uint8_t unused=0;
                transfer(pipe.v,event.v,unused,false,100);
            }
        }
        DisconnectNamedPipe(pipe.v);
        if (testId) return ok ? 0 : 7;
    }
}
} // namespace mori::model
