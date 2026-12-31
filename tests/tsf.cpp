#include "tsf.h"
#include "app_profile.h"
#include "settings.h"
#include "voice.h"
#if MORI_WITH_LLM
#include "assist.h"
#endif
#include <psapi.h>
#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>
using namespace mori::tsf;

namespace {
// The synthetic store is an STA. Dispatch queued TSF notifications like
// a real editor between inputs, outside the synchronous key timer.
void dispatchPending() {
    MSG msg;
    while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}
size_t privateKiB() {
    PROCESS_MEMORY_COUNTERS_EX counters{};
    return K32GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                                   sizeof(counters)) ? counters.PrivateUsage/1024 : 0;
}
// This unregistered DLL has no OS keyboard profile. The harness supplies
// only key routing. All document and property calls use the real TSF manager.
struct Router final : ITfThreadMgr,ITfKeystrokeMgr {
    ITfThreadMgr* real;
    Ptr<ITfKeyEventSink> routed;
    ULONG refs=1;
    explicit Router(ITfThreadMgr* manager) : real(manager) {}
    ULONG STDMETHODCALLTYPE AddRef() override {return ++refs;}
    ULONG STDMETHODCALLTYPE Release() override {return --refs;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if (id==__uuidof(ITfKeystrokeMgr)) *out=static_cast<ITfKeystrokeMgr*>(this);
        else if (id==IID_IUnknown || id==__uuidof(ITfThreadMgr)) *out=static_cast<ITfThreadMgr*>(this);
        else return real->QueryInterface(id,out);
        AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetFocus(ITfDocumentMgr** doc) override {return real->GetFocus(doc);}
    HRESULT STDMETHODCALLTYPE AdviseKeyEventSink(TfClientId,ITfKeyEventSink* sink,BOOL) override {
        routed.reset(sink);return S_OK;
    }
    HRESULT STDMETHODCALLTYPE UnadviseKeyEventSink(TfClientId) override {routed.reset();return S_OK;}
    HRESULT STDMETHODCALLTYPE Activate(TfClientId*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE Deactivate() override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE CreateDocumentMgr(ITfDocumentMgr**) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE EnumDocumentMgrs(IEnumTfDocumentMgrs**) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SetFocus(ITfDocumentMgr*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE AssociateFocus(HWND,ITfDocumentMgr*,ITfDocumentMgr**) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE IsThreadFocus(BOOL*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetFunctionProvider(REFCLSID,ITfFunctionProvider**) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE EnumFunctionProviders(IEnumTfFunctionProviders**) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetGlobalCompartment(ITfCompartmentMgr**) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetForeground(CLSID*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE TestKeyDown(WPARAM,LPARAM,BOOL*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE TestKeyUp(WPARAM,LPARAM,BOOL*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE KeyDown(WPARAM,LPARAM,BOOL*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE KeyUp(WPARAM,LPARAM,BOOL*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetPreservedKey(ITfContext*,const TF_PRESERVEDKEY*,GUID*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE IsPreservedKey(REFGUID,const TF_PRESERVEDKEY*,BOOL*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE PreserveKey(TfClientId,REFGUID,const TF_PRESERVEDKEY*,const WCHAR*,ULONG) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE UnpreserveKey(REFGUID,const TF_PRESERVEDKEY*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SetPreservedKeyDescription(REFGUID,const WCHAR*,ULONG) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetPreservedKeyDescription(REFGUID,BSTR*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SimulatePreservedKey(ITfContext*,REFGUID,BOOL*) override {return E_NOTIMPL;}
};
// A tiny test-only text store. TSF itself supplies all ranges, edit sessions,
// properties, document management and composition handling.
struct Store final : ITextStoreACP,ITfInputScope,ITfContextOwnerCompositionSink {
    InputScope scope=IS_TEXT;
    bool wantScope=false;
    bool protectPrefix=false;
    LONG scopeOffset=0;
    ULONG refs=1;
    Ptr<ITextStoreACPSink> sink;
    std::wstring text=L"Hello nihao";
    TS_SELECTION_ACP sel{11,11,{TS_AE_NONE,FALSE}};
    HWND hwnd=CreateWindowExW(0,L"EDIT",L"",WS_POPUP,0,0,80,20,nullptr,nullptr,nullptr,nullptr);
    int locks=0,reads=0,writes=0;
    bool deny=false,rejectComposition=false;
    int compositions=0,started=0;
    ~Store() {DestroyWindow(hwnd);}
    ULONG STDMETHODCALLTYPE AddRef() override {return ++refs;}
    ULONG STDMETHODCALLTYPE Release() override {return --refs;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid,void** v) override {
        *v=nullptr;
        if (riid==__uuidof(ITfInputScope)) *v=static_cast<ITfInputScope*>(this);
        else if (riid==__uuidof(ITfContextOwnerCompositionSink)) *v=static_cast<ITfContextOwnerCompositionSink*>(this);
        else if (riid==IID_IUnknown || riid==__uuidof(ITextStoreACP)) *v=static_cast<ITextStoreACP*>(this);
        else return E_NOINTERFACE;
        AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnStartComposition(ITfCompositionView*,BOOL* ok) override {
        *ok=!rejectComposition;
        if (*ok) {++compositions;++started;}
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnUpdateComposition(ITfCompositionView*,ITfRange*) override {return S_OK;}
    HRESULT STDMETHODCALLTYPE OnEndComposition(ITfCompositionView*) override {--compositions;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetInputScopes(InputScope** list,UINT* n) override {
        *list=static_cast<InputScope*>(CoTaskMemAlloc(sizeof(InputScope)));
        if (!*list) return E_OUTOFMEMORY;
        **list=protectPrefix && scopeOffset==0 ? IS_PRIVATE : scope;
        *n=1;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPhrase(BSTR**,UINT*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetRegularExpression(BSTR*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetSRGS(BSTR*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetXML(BSTR*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE AdviseSink(REFIID,IUnknown* obj,DWORD) override {
        return sink.query(obj) ? S_OK : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE UnadviseSink(IUnknown*) override {sink.reset();return S_OK;}
    HRESULT STDMETHODCALLTYPE RequestLock(DWORD flags,HRESULT* hr) override {
        ++locks;
        if (deny || !sink) return E_FAIL;
        *hr=sink->OnLockGranted(flags);return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetStatus(TS_STATUS* s) override {*s={0,TS_SS_NOHIDDENTEXT};return S_OK;}
    HRESULT STDMETHODCALLTYPE QueryInsert(LONG a,LONG b,ULONG,LONG* start,LONG* end) override {
        *start=a;*end=b;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetSelection(ULONG,ULONG,TS_SELECTION_ACP* out,ULONG* n) override {
        *n=1;*out=sel;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetSelection(ULONG,const TS_SELECTION_ACP* value) override {sel=*value;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetText(LONG a,LONG b,WCHAR* buf,ULONG len,ULONG* written,
        TS_RUNINFO* run,ULONG runs,ULONG* count,LONG* next) override {
        ++reads;
        if (b==-1) b=LONG(text.size());
        if (a<0 || b<a || b>LONG(text.size())) return TS_E_INVALIDPOS;
        ULONG n=ULONG(b-a);
        if (buf && len) {n=std::min(n,len);std::copy_n(text.data()+a,n,buf);}
        if (written) *written=buf ? n : 0;
        if (run && runs) *run={n,TS_RT_PLAIN};
        if (count) *count=(run && runs && n) ? 1 : 0;
        if (next) *next=a+LONG(n);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetText(DWORD,LONG start,LONG end,const WCHAR* value,ULONG n,TS_TEXTCHANGE* change) override {
        if (start<0 || end<start || end>LONG(text.size())) return TS_E_INVALIDPOS;
        ++writes;
        text.replace(size_t(start),size_t(end-start),value,n);
        if (change) *change={start,end,start+LONG(n)};
        sel={start+LONG(n),start+LONG(n),{TS_AE_NONE,FALSE}};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetFormattedText(LONG,LONG,IDataObject**) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetEmbedded(LONG,REFGUID,REFIID,IUnknown**) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE QueryInsertEmbedded(const GUID*,const FORMATETC*,BOOL* b) override {*b=FALSE;return S_OK;}
    HRESULT STDMETHODCALLTYPE InsertEmbedded(DWORD,LONG,LONG,IDataObject*,TS_TEXTCHANGE*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE InsertTextAtSelection(DWORD flags,const WCHAR* value,ULONG n,LONG* a,LONG* b,
                                                     TS_TEXTCHANGE* change) override {
        if (a) *a=sel.acpStart;
        if (b) *b=sel.acpStart+LONG(n);
        return (flags&TS_IAS_QUERYONLY) ? S_OK : SetText(0,sel.acpStart,sel.acpEnd,value,n,change);
    }
    HRESULT STDMETHODCALLTYPE InsertEmbeddedAtSelection(DWORD,IDataObject*,LONG*,LONG*,TS_TEXTCHANGE*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE RequestSupportedAttrs(DWORD,ULONG n,const TS_ATTRID* ids) override {
        wantScope=!n || std::find(ids,ids+n,inputScope)!=ids+n;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE RequestAttrsAtPosition(LONG pos,ULONG n,const TS_ATTRID* ids,DWORD flags) override {
        scopeOffset=pos;
        return RequestSupportedAttrs(flags,n,ids);
    }
    HRESULT STDMETHODCALLTYPE RequestAttrsTransitioningAtPosition(LONG,ULONG,const TS_ATTRID*,DWORD) override {return S_OK;}
    HRESULT STDMETHODCALLTYPE FindNextAttrTransition(LONG,LONG end,ULONG,const TS_ATTRID*,DWORD,
                                                      LONG* next,BOOL* found,LONG* offset) override {
        *next=end;*found=FALSE;*offset=0;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE RetrieveRequestedAttrs(ULONG capacity,TS_ATTRVAL* out,ULONG* n) override {
        *n=0;
        if (capacity && wantScope) {
            wantScope=false;
            *out={};out->idAttr=inputScope;
            out->varValue.vt=VT_UNKNOWN;out->varValue.punkVal=static_cast<ITfInputScope*>(this);
            AddRef();*n=1;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetEndACP(LONG* end) override {*end=LONG(text.size());return S_OK;}
    HRESULT STDMETHODCALLTYPE GetActiveView(TsViewCookie* cookie) override {*cookie=1;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetACPFromPoint(TsViewCookie,const POINT*,DWORD,LONG*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetTextExt(TsViewCookie,LONG,LONG,RECT* r,BOOL* clipped) override {
        *r={0,0,1,18};*clipped=FALSE;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetScreenExt(TsViewCookie,RECT* r) override {*r={0,0,80,20};return S_OK;}
    HRESULT STDMETHODCALLTYPE GetWnd(TsViewCookie,HWND* out) override {*out=hwnd;return S_OK;}
};

// Model the app's regular insertion path. Real TSF issues OnEndEdit after
// the write session, priming the service without activating a system IME.
struct Type final : ITfEditSession {
    ULONG refs=1;
    ITfContext* context;
    std::wstring text;
    bool insert=false;
    Type(ITfContext* ctx,const wchar_t* s) : context(ctx),text(s) {}
    Type(ITfContext* ctx,wchar_t ch) : context(ctx),text(1,ch),insert(true) {}
    ULONG STDMETHODCALLTYPE AddRef() override {return ++refs;}
    ULONG STDMETHODCALLTYPE Release() override {return --refs;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if (id==IID_IUnknown || id==__uuidof(ITfEditSession)) *out=static_cast<ITfEditSession*>(this);
        else {*out=nullptr;return E_NOINTERFACE;}
        AddRef();return S_OK;
    }
    HRESULT run(TfClientId id) {
        HRESULT result=E_FAIL;
        HRESULT hr=context->RequestEditSession(id,this,TF_ES_SYNC|TF_ES_READWRITE,&result);
        return FAILED(hr) ? hr : result;
    }
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec) override {
        Ptr<ITfRange> range,last;
        if (insert) {
            TF_SELECTION sel{};
            ULONG count=0;
            if (FAILED(context->GetSelection(ec,TF_DEFAULT_SELECTION,1,&sel,&count)) ||
                count!=1 || !sel.range) return E_FAIL;
            *range.put()=sel.range;
        } else if (FAILED(context->GetStart(ec,range.put())) || FAILED(context->GetEnd(ec,last.put())) ||
                   FAILED(range->ShiftEndToRange(ec,last.get(),TF_ANCHOR_END))) return E_FAIL;
        if (FAILED(range->SetText(ec,0,text.c_str(),LONG(text.size()))) ||
            FAILED(range->Collapse(ec,TF_ANCHOR_END))) return E_FAIL;
        TF_SELECTION sel{range.get(),{TF_AE_NONE,FALSE}};
        return context->SetSelection(ec,1,&sel);
    }
};
struct Sandbox {
    std::wstring root,folder,ini;
    bool initialize() {
        wchar_t path[MAX_PATH];
        auto n=GetModuleFileNameW(nullptr,path,MAX_PATH);
        if (!n || n>=MAX_PATH) return false;
        root=std::wstring(path,n);
        root.resize(root.find_last_of(L'\\')+1);
        root+=L"tsf-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
        if (!CreateDirectoryW(root.c_str(),nullptr)) {root.clear();return false;}
        if (!SetEnvironmentVariableW(L"LOCALAPPDATA",root.c_str())) return false;
        folder=root+L"\\Shiftless";
        if (!CreateDirectoryW(folder.c_str(),nullptr)) {folder.clear();return false;}
        ini=folder+L"\\apps.ini";
        return true;
    }
    bool write(std::string_view contents) {
        auto h=CreateFileW(ini.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if (h==INVALID_HANDLE_VALUE) return false;
        DWORD n=0;
        bool ok=WriteFile(h,contents.data(),DWORD(contents.size()),&n,nullptr) && n==contents.size();
        CloseHandle(h);return ok;
    }
    ~Sandbox() {
        if (!ini.empty()) DeleteFileW(ini.c_str());
        if (!folder.empty()) DeleteFileW((folder+L"\\"+mori::win::profileName).c_str());
        if (!folder.empty()) RemoveDirectoryW(folder.c_str());
        if (!root.empty()) RemoveDirectoryW(root.c_str());
    }
};
// Only change the key-state table for this test thread's message queue.
// No keys are sent, and no foreground application is activated.
struct Modifiers {
    BYTE original[256]{};
    bool captured=GetKeyboardState(original)!=FALSE;
    bool set(bool control=false,bool shift=false) {
        BYTE state[256]{};
        if (control) state[VK_CONTROL]=0x80;
        if (shift) state[VK_SHIFT]=0x80;
        return captured && SetKeyboardState(state);
    }
    ~Modifiers() {if (captured) SetKeyboardState(original);}
};
#define HR(call) do {const HRESULT h=(call); if (FAILED(h)) {std::printf("line %d %s failed 0x%08lx\n",__LINE__,#call,h);return 1;}}while(false)
#define ASSERT(test) do {if (!(test)) {std::printf("line %d %s failed (%d locks, %d reads, %d writes)\n",__LINE__,#test,store.locks,store.reads,store.writes);return 1;}}while(false)

int exercise(HMODULE dll,bool benchmark,bool modelbench,size_t baseline,size_t loaded,bool voiceTest) {
    const auto delta=[](size_t current,size_t start) {
        return static_cast<long long>(current)-static_cast<long long>(start);
    };
    Store store;
    Sandbox config;
    ASSERT(config.initialize());
    using mori::Mode;
    using mori::win::profiles::parse;
    using mori::win::profiles::defaults;
    ASSERT(defaults(L"game.exe")==Mode::literal);
    ASSERT(defaults(L"notepad.exe")==Mode::writing);
    constexpr auto profiles=L"[applications]\r\nCHAT.exe = chat\r\n code.exe=code\n journal.exe=private\n";
    ASSERT(parse(profiles,L"chat.exe")==Mode::chat);
    ASSERT(parse(profiles,L"code.exe")==Mode::code);
    ASSERT(parse(profiles,L"journal.exe")==Mode::incognito);
    ASSERT(parse(profiles,L"notepad.exe")==Mode::literal);
    ASSERT(parse(L"[applications]\n*.exe=writing",L"notepad.exe")==Mode::literal);
    ASSERT(parse(L"[applications]\na.exe=chat\na.exe=writing",L"a.exe")==Mode::literal);
    ASSERT(parse(L"[applications]\na.exe=chat\nB.exe=chat\nb.exe=code",L"a.exe")==Mode::literal);
    std::optional<mori::Assistance> local;
    constexpr auto scoped=L"[applications]\n"
        L"a.exe = writing, llm-manual, review, translation\n"
        L"b.exe = chat,llm-auto,order,completion,rewrite\n"
        L"c.exe = writing,no-llm\nd.exe=writing\n";
#if MORI_WITH_LLM
    ASSERT(parse(scoped,L"A.exe",&local)==Mode::writing && local && local->enabled &&
           local->manual && !local->ordering && !local->completion && local->review &&
           !local->rewrite && local->translation);
    ASSERT(parse(scoped,L"B.exe",&local)==Mode::chat && local && local->enabled &&
           !local->manual && local->ordering && local->completion && !local->review &&
           local->rewrite && !local->translation);
    ASSERT(parse(scoped,L"C.exe",&local)==Mode::writing && local && !local->enabled);
#else
    local.emplace();
    ASSERT(parse(scoped,L"A.exe",&local)==Mode::writing && !local);
    ASSERT(parse(scoped,L"B.exe",&local)==Mode::chat && !local);
    ASSERT(parse(scoped,L"C.exe",&local)==Mode::writing && !local);
#endif
    ASSERT(parse(scoped,L"D.exe",&local)==Mode::writing && !local);
    for (const auto invalid:{L"llm-manual",L"llm-auto,",L"llm-auto,review,REVIEW",
                             L"no-llm,review",L"llm-manual,other",L"completion",L""}) {
        ASSERT(parse(scoped+std::wstring(L"z.exe=chat,")+invalid,L"a.exe",&local)==Mode::literal && !local);
    }
    ASSERT(mori::win::hostMode()==Mode::literal);
    const auto legacyFolder=config.root+L"\\Mori",legacyIni=legacyFolder+L"\\apps.ini";
    ASSERT(CreateDirectoryW(legacyFolder.c_str(),nullptr));
    ASSERT(config.write("[applications]\nShiftlessTsfTests.exe=private\n"));
    ASSERT(MoveFileW(config.ini.c_str(),legacyIni.c_str()));
    ASSERT(mori::win::hostMode()==Mode::incognito);
    ASSERT(config.write("[applications]\nShiftlessTsfTests.exe=writing\n\xff"));
    ASSERT(mori::win::hostMode()==Mode::literal);
    ASSERT(config.write("\xef\xbb\xbf[applications]\nShiftlessTsfTests.exe=writing\n"));
    ASSERT(mori::win::hostMode()==Mode::writing);
    ASSERT(DeleteFileW(legacyIni.c_str()));
    ASSERT(RemoveDirectoryW(legacyFolder.c_str()));
    ASSERT(store.hwnd);
    const auto factoryFn=std::bit_cast<decltype(&DllGetClassObject)>(GetProcAddress(dll,"DllGetClassObject"));
    ASSERT(factoryFn);
    Ptr<IClassFactory> factory;
    HR(factoryFn(service,IID_IClassFactory,reinterpret_cast<void**>(factory.put())));
    Ptr<ITfTextInputProcessorEx> processor;
    HR(factory->CreateInstance(nullptr,extended,reinterpret_cast<void**>(processor.put())));
    Ptr<ITfKeyEventSink> keys;
    ASSERT(keys.query(processor.get()));
    Ptr<ITfThreadMgrEx> mgr;
    HR(mgr.create(CLSID_TF_ThreadMgr));
    TfClientId owner=0,id=0;
    HR(mgr->ActivateEx(&owner,TF_TMAE_NOACTIVATETIP));
    Ptr<ITfClientId> ids;
    ASSERT(ids.query(mgr.get()));
    HR(ids->GetClientId(service,&id));
    Ptr<ITfDocumentMgr> doc;
    Ptr<ITfContext> ctx;
    TfEditCookie cookie=0;
    HR(mgr->CreateDocumentMgr(doc.put()));
    HR(doc->CreateContext(owner,0,static_cast<ITextStoreACP*>(&store),ctx.put(),&cookie));
    HR(doc->Push(ctx.get()));
    HR(mgr->SetFocus(doc.get()));
    Router router(mgr.get());
    Modifiers mods;
    ASSERT(mods.set());
    BOOL eaten=TRUE;
    if (voiceTest) {
        // Use the hidden, non-registerable fixture DLL alone. This exercises
        // the real TSF locks and synthetic store, without foreground changes.
        ASSERT(!GetProcAddress(dll,"DllRegisterServer"));
        mori::Lexicon empty(nullptr,0);
        mori::Session session(empty);
        mori::win::Settings settings;
        mori::voice::Profile profile;
        settings.load(session,Mode::writing,&profile);
        profile.shortcutEnabled=true;
        ASSERT(settings.save(session,true,&profile));
        HR(processor->Activate(&router,id));ASSERT(router.routed);
        HR(keys->OnSetFocus(TRUE));
        auto popup=[&]() {
            HWND h=nullptr;
            while ((h=FindWindowExW(nullptr,h,L"#32770",nullptr))!=nullptr)
                if (GetWindow(h,GW_OWNER)==store.hwnd && GetDlgItem(h,8102)) break;
            return h;
        };
        auto wait=[&](auto done) {
            const auto until=GetTickCount64()+3500;
            while (!done() && GetTickCount64()<until) {dispatchPending();Sleep(4);}
            return bool(done());
        };
        auto draft=[&] {
            wchar_t text[240]{};
            if (auto h=popup()) GetDlgItemTextW(h,8102,text,int(std::size(text)));
            return std::wstring(text);
        };
        auto start=[&]() {
            BOOL handled=FALSE;
            if (!mods.set(true,true) || FAILED(keys->OnTestKeyDown(ctx.get(),'D',0,&handled)) ||
                !handled || popup() || FAILED(keys->OnKeyDown(ctx.get(),'D',0,&handled)) || !handled ||
                !mods.set()) return false;
            return wait([&]{return draft()==L"first";});
        };
        auto stop=[&] {
            BOOL handled=FALSE;
            return SUCCEEDED(keys->OnTestKeyUp(ctx.get(),'D',0,&handled)) && handled &&
                SUCCEEDED(keys->OnKeyUp(ctx.get(),'D',0,&handled)) && handled;
        };
        ASSERT(mods.set(true,true));
        const int beforeReads=store.reads;
        store.scope=IS_PASSWORD;
        HR(keys->OnTestKeyDown(ctx.get(),'D',0,&eaten));ASSERT(!eaten);
        HR(keys->OnKeyDown(ctx.get(),'D',0,&eaten));ASSERT(!eaten && !popup() && store.reads==beforeReads);
        store.scope=IS_TEXT;
        ASSERT(mods.set());
        HR(Type(ctx.get(),L"").run(owner));
        const auto initial=store.writes;
        ASSERT(start() && store.text.empty() && store.writes==initial);
        ASSERT(stop());
        HR(keys->OnSetFocus(FALSE));HR(keys->OnSetFocus(TRUE));
        dispatchPending();
        ASSERT(!popup() && store.writes==initial);
        ASSERT(start());
        HR(Type(ctx.get(),L"changed").run(owner));
        HR(Type(ctx.get(),L"").run(owner));
        ASSERT(!popup() && store.text.empty());
        ASSERT(start());
        store.scope=IS_PASSWORD;
        ASSERT(wait([&]{return !popup();}));
        store.scope=IS_TEXT;
        ASSERT(start());
        HR(keys->OnKeyDown(ctx.get(),VK_ESCAPE,0,&eaten));ASSERT(eaten && !popup());
        ASSERT(start() && stop());
        ASSERT(wait([&]{return draft().starts_with(L"この function");}));
        ASSERT(store.text.empty());
        SendMessageW(popup(),WM_COMMAND,IDOK,0);
        SetDlgItemTextW(popup(),8102,L"An unapproved revision.");
        const auto waitUntil=GetTickCount64()+120;
        while (GetTickCount64()<waitUntil) {dispatchPending();Sleep(3);}
        ASSERT(store.text.empty() && popup());
        SetDlgItemTextW(popup(),8102,L"The report is ready.");
        const auto writes=store.writes;
        SendMessageW(popup(),WM_COMMAND,IDOK,0);
        SendMessageW(popup(),WM_COMMAND,IDOK,0);
        ASSERT(store.writes==writes);
        ASSERT(wait([&]{return !popup();}));
        ASSERT(store.text==L"The report is ready." && store.writes==writes+1 &&
               store.sel.acpStart==20 && store.sel.acpEnd==20);
        HR(keys->OnKeyDown(ctx.get(),VK_RETURN,0,&eaten));ASSERT(store.writes==writes+1);
        store.sel={4,10,{TS_AE_NONE,FALSE}};
        ASSERT(start() && stop());
        ASSERT(wait([&]{return draft().find(L"function")!=std::wstring::npos;}));
        SetDlgItemTextW(popup(),8102,L"draft");
        SendMessageW(popup(),WM_COMMAND,IDOK,0);
        ASSERT(wait([&]{return !popup();}));
        ASSERT(store.text==L"The draft is ready." && store.sel.acpStart==9 && store.sel.acpEnd==9);
        ASSERT(start() && stop());
        store.sel={0,0,{TS_AE_NONE,FALSE}};
        ASSERT(wait([&]{return !popup();}));
        ASSERT(store.text==L"The draft is ready.");
        const auto protectedReads=store.reads;
        SendMessageW(store.hwnd,EM_SETPASSWORDCHAR,'*',0);
        ASSERT(mods.set(true,true));
        HR(keys->OnTestKeyDown(ctx.get(),'D',0,&eaten));
        ASSERT(!eaten && store.reads==protectedReads);
        SendMessageW(store.hwnd,EM_SETPASSWORDCHAR,0,0);
        ASSERT(mods.set());
        HR(processor->Deactivate());
        ASSERT(config.write("[applications]\nShiftlessTsfTests.exe=private\n"));
        HR(processor->Activate(&router,id));
        HR(keys->OnSetFocus(TRUE));
        ASSERT(mods.set(true,true));
        HR(keys->OnTestKeyDown(ctx.get(),'D',0,&eaten));
        ASSERT(!eaten && !popup());
        ASSERT(mods.set());
        HR(processor->Deactivate());
        HR(mgr->SetFocus(nullptr));
        HR(doc->Pop(TF_POPF_ALL));
        HR(mgr->Deactivate());
        std::puts("TSF voice: policy, partial, cancellation, focus, stale session, exact-once edit and caret passed.");
        return 0;
    }
    for (DWORD mode : {TF_TMAE_UIELEMENTENABLEDONLY,TF_TMAE_SECUREMODE,TF_TMAE_CONSOLE}) {
        HR(processor->ActivateEx(&router,id,mode));ASSERT(!router.routed);
        const auto reads=store.reads;
        HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten);
        HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten && store.reads==reads);
        HR(processor->Deactivate());
    }
    const auto before=privateKiB();
    HR(processor->Activate(&router,id));ASSERT(router.routed.get()==keys.get());
    HR(keys->OnSetFocus(TRUE));
    if (benchmark) {
        const auto idle=privateKiB();
        std::printf("TSF private commit (KiB), before LoadLibrary %zu, loaded %zu (%+lld), "
                    "before activation %zu, eligible idle %zu (%+lld activation, %+lld from baseline)\n",
                    baseline,loaded,delta(loaded,baseline),before,idle,delta(idle,before),delta(idle,baseline));
    }
    HR(keys->OnTestKeyDown(ctx.get(),'W',0,&eaten));ASSERT(!eaten);
    HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(eaten && !store.writes);
    if (benchmark) {
        // Only the read-only preflight for the same word. Rendering and
        // the write session are deliberately outside this measurement.
        using Clock=std::chrono::steady_clock;
        std::vector<double> times(10000);
        for (auto& t:times) {
            dispatchPending();
            const auto start=Clock::now();
            HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));
            t=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            ASSERT(eaten && !store.writes);
        }
        std::sort(times.begin(),times.end());
        std::printf("TSF Space preflight, 10000 samples, us  p50 %.2f  p95 %.2f  p99 %.2f  max %.2f\n",
                    times[4999],times[9499],times[9899],times.back());
    }
    HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(eaten && store.text==L"Hello 你好");
    ASSERT(store.sel.acpStart==8 && store.sel.acpEnd==8);
    HR(keys->OnTestKeyDown(ctx.get(),VK_BACK,0,&eaten));ASSERT(eaten && store.writes==1);
    HR(keys->OnKeyDown(ctx.get(),VK_BACK,0,&eaten));ASSERT(eaten && store.text==L"Hello nihao");
    HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten);
    HR(keys->OnTestKeyUp(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten);
    const auto reads=store.reads;
    for (InputScope s:{IS_PASSWORD,IS_NUMERIC_PIN,IS_PRIVATE,IS_URL,IS_LOGINNAME}) {
        store.scope=s;
        HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten && store.reads==reads);
    }
    store.scope=IS_TEXT;
    EnableWindow(store.hwnd,FALSE);
    HR(keys->OnTestKeyDown(ctx.get(),VK_F6,0,&eaten));ASSERT(!eaten && store.reads==reads);
    ASSERT(mods.set(true,true));
    HR(keys->OnTestKeyDown(ctx.get(),VK_F10,0,&eaten));ASSERT(!eaten && store.reads==reads);
    ASSERT(mods.set());
    EnableWindow(store.hwnd,TRUE);
    store.protectPrefix=true;
    HR(keys->OnTestKeyDown(ctx.get(),VK_F6,0,&eaten));ASSERT(!eaten && store.reads==reads);
    store.protectPrefix=false;
    SetWindowLongPtrW(store.hwnd,GWL_STYLE,GetWindowLongPtrW(store.hwnd,GWL_STYLE)|ES_PASSWORD);
    HR(keys->OnTestKeyDown(ctx.get(),VK_F6,0,&eaten));ASSERT(!eaten && store.reads==reads);
    store.deny=true;
    HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten && store.writes==2);
    store.deny=false;
    SetWindowLongPtrW(store.hwnd,GWL_STYLE,GetWindowLongPtrW(store.hwnd,GWL_STYLE)&~ES_PASSWORD);
    HR(Type(ctx.get(),L"Hello niha").run(owner));
    const auto starts=store.started,writes=store.writes;
    HR(keys->OnTestKeyDown(ctx.get(),'O',0,&eaten));ASSERT(eaten && store.started==starts && store.writes==writes);
    HR(keys->OnKeyDown(ctx.get(),'O',0,&eaten));ASSERT(eaten && store.text==L"Hello nihao" && store.compositions==1);
    HR(keys->OnKeyDown(ctx.get(),'M',0,&eaten));ASSERT(eaten && store.text==L"Hello nihaom" && store.compositions==1);
    HR(keys->OnKeyDown(ctx.get(),VK_BACK,0,&eaten));ASSERT(eaten && store.text==L"Hello nihao" && store.compositions==1);
    HR(keys->OnKeyDown(ctx.get(),'M',0,&eaten));ASSERT(eaten);
    HR(keys->OnKeyDown(ctx.get(),'A',0,&eaten));ASSERT(eaten && store.text==L"Hello nihaoma");
    HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(eaten && store.text==L"Hello 你好吗" && !store.compositions);
    HR(Type(ctx.get(),L"Hello niha").run(owner));
    store.rejectComposition=true;
    HR(keys->OnKeyDown(ctx.get(),'O',0,&eaten));ASSERT(!eaten && store.text==L"Hello niha" && !store.compositions);
    store.rejectComposition=false;
    HR(keys->OnKeyDown(ctx.get(),'O',0,&eaten));ASSERT(eaten && store.compositions==1);
    HR(keys->OnKeyDown(ctx.get(),VK_ESCAPE,0,&eaten));ASSERT(eaten && store.text==L"Hello nihao" && !store.compositions);
    HR(Type(ctx.get(),L"Hello niha").run(owner));
    HR(keys->OnKeyDown(ctx.get(),'O',0,&eaten));ASSERT(eaten && store.compositions==1);
    HR(keys->OnSetFocus(FALSE));ASSERT(!store.compositions && store.text==L"Hello nihao");
    HR(keys->OnSetFocus(TRUE));
    HR(Type(ctx.get(),L"Hello niha").run(owner));
    HR(keys->OnKeyDown(ctx.get(),'O',0,&eaten));ASSERT(eaten && store.compositions==1);
    Ptr<ITfContextOwnerCompositionServices> ownerCompositions;
    ASSERT(ownerCompositions.query(ctx.get()));
    HR(ownerCompositions->TerminateComposition(nullptr));
    ASSERT(!store.compositions && store.text==L"Hello nihao");
    HR(keys->OnKeyDown(ctx.get(),VK_ESCAPE,0,&eaten));ASSERT(!eaten);
    HR(Type(ctx.get(),L"Hello niha").run(owner));
    HR(keys->OnKeyDown(ctx.get(),'O',0,&eaten));ASSERT(eaten && store.compositions==1);
    store.sel.acpStart=store.sel.acpEnd=2;
    HR(keys->OnKeyDown(ctx.get(),'M',0,&eaten));
    ASSERT(!eaten && !store.compositions && store.text==L"Hello nihao");
    store.sel.acpStart=store.sel.acpEnd=LONG(store.text.size());
    ASSERT(mods.set(false,true));
    HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten);
    ASSERT(mods.set(true,true));
    HR(keys->OnTestKeyDown(ctx.get(),VK_F12,0,&eaten));ASSERT(eaten);
    HR(keys->OnKeyDown(ctx.get(),VK_F12,0,&eaten));ASSERT(eaten);
    HR(keys->OnKeyDown(ctx.get(),VK_F12,1L<<30,&eaten));ASSERT(!eaten);
    ASSERT(mods.set());
    const auto bypassReads=store.reads;
    HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten && store.reads==bypassReads);
    ASSERT(mods.set(true,true));
    HR(keys->OnKeyDown(ctx.get(),VK_F12,0,&eaten));ASSERT(eaten);
    ASSERT(mods.set());
    // Undo rejection survives a round trip through literal mode.
    HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten && store.reads>bypassReads);
    HR(Type(ctx.get(),L"hell").run(owner));
    HR(keys->OnTestKeyDown(ctx.get(),'O',0,&eaten));ASSERT(!eaten && !store.compositions);
    HR(Type(ctx.get(),L"Hello nihong").run(owner));
    HR(keys->OnKeyDown(ctx.get(),'O',0,&eaten));ASSERT(eaten && store.compositions==1);
    HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(eaten && store.text==L"Hello 日本語" && !store.compositions);
    HR(Type(ctx.get(),L"Hello nihao").run(owner));
    HR(processor->Deactivate());
    ASSERT(config.write("[applications]\nShiftlessTsfTests.exe=off\n"));
    HR(processor->Activate(&router,id));ASSERT(!router.routed);
    HR(processor->Deactivate());
    ASSERT(config.write("[applications]\nShiftlessTsfTests.exe=code\n"));
    HR(processor->Activate(&router,id));ASSERT(router.routed);
    HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten);
    HR(processor->Deactivate());
    ASSERT(config.write("[applications]\nShiftlessTsfTests.exe=private\n"));
    HR(processor->Activate(&router,id));ASSERT(router.routed);
    HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(eaten && store.text==L"Hello 你好");
    HR(processor->Deactivate());
    ASSERT(GetFileAttributesW((config.folder+L"\\"+mori::win::profileName).c_str())==INVALID_FILE_ATTRIBUTES);
#if MORI_WITH_LLM
    // The real key sink uses a disposable per-app profile. Preflight
    // never commits and Ctrl+Shift+F11 pauses only predictive actions.
    ASSERT(config.write("[applications]\nShiftlessTsfTests.exe=writing,llm-auto,completion,review,correction,trusted\n"));
    HR(processor->Activate(&router,id));ASSERT(router.routed);
    HR(keys->OnSetFocus(TRUE));
    HR(Type(ctx.get(),L"If you have any ques").run(owner));
    HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(eaten && store.text==L"If you have any ques");
    ASSERT(mods.set(true,true));
    HR(keys->OnTestKeyDown(ctx.get(),VK_F11,0,&eaten));ASSERT(eaten);
    HR(keys->OnKeyDown(ctx.get(),VK_F11,0,&eaten));ASSERT(eaten);
    ASSERT(mods.set());
    HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten);
    HR(keys->OnTestKeyDown(ctx.get(),VK_RETURN,0,&eaten));ASSERT(!eaten);
    ASSERT(mods.set(true,true));
    HR(keys->OnKeyDown(ctx.get(),VK_F11,0,&eaten));ASSERT(eaten);
    ASSERT(mods.set());
    HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(eaten && store.text==L"If you have any questions ");
    HR(keys->OnKeyDown(ctx.get(),VK_BACK,0,&eaten));ASSERT(eaten && store.text==L"If you have any ques");
    HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten);
    HR(processor->Deactivate());
#else
    // A profile used by the other edition must neither disable ordinary
    // conversion nor cause the TIP to request a lock for the LLM shortcuts.
    ASSERT(config.write("[applications]\nShiftlessTsfTests.exe=writing,llm-auto,order,completion,review\n"));
    HR(processor->Activate(&router,id));ASSERT(router.routed);
    HR(keys->OnSetFocus(TRUE));
    HR(Type(ctx.get(),L"nihao").run(owner));
    ASSERT(mods.set(true,true));
    const auto locks=store.locks;
    for (const WPARAM vk:{VK_SPACE,VK_F10}) {
        HR(keys->OnTestKeyDown(ctx.get(),vk,0,&eaten));ASSERT(!eaten && store.locks==locks);
        HR(keys->OnKeyDown(ctx.get(),vk,0,&eaten));ASSERT(!eaten && store.locks==locks);
    }
    ASSERT(mods.set());
    HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(eaten && store.text==L"你好");
    HR(processor->Deactivate());
#endif
    for (int pass=0;pass<=MORI_WITH_LLM;++pass) {
        // Simulate the app's normal key routing. Include the host edit when
        // the TIP leaves a key alone. Exclude setup, verification and resets.
        // No real keyboard events, system-wide activation or visible UI.
        const bool pending=pass!=0;
        ASSERT(config.write(pending ? "[applications]\nShiftlessTsfTests.exe=writing,llm-manual,review\n" :
                                      "[applications]\nShiftlessTsfTests.exe=writing\n"));
        HR(processor->Activate(&router,id));ASSERT(router.routed);
        HR(keys->OnSetFocus(TRUE));
        const bool infer=pending && modelbench;
#if MORI_WITH_LLM
        std::optional<mori::assist::Engine> worker;
        std::optional<mori::assist::Result> result;
        ULONGLONG started=0;
        if (pending) {
            // No foreground UI. Exercise the same process with a delayed
            // request, or run actual generation for the optional modelbench.
            const auto initialReads=store.reads;
            store.scope=IS_PRIVATE;
            HR(keys->OnTestKeyDown(ctx.get(),VK_F9,0,&eaten));ASSERT(!eaten && store.reads==initialReads);
            HR(keys->OnKeyDown(ctx.get(),VK_F9,0,&eaten));ASSERT(!eaten && store.reads==initialReads);
            store.scope=IS_TEXT;
            mori::Lexicon empty(nullptr,0);
            mori::Session session(empty);
            auto options=session.options();options.assist.enabled=true;session.configure(options);
            mori::assist::Request request;
            request.useModel=infer;
            constexpr auto sample=L"The list of items that were delivered yesterday are incomplete. "
                L"Please check the details and send an update before Friday. We may change the date.";
            auto job=mori::assist::prepare(session,{L"",sample,L""},request);
            ASSERT(job);
            started=GetTickCount64();
            worker.emplace().submit(std::move(job),infer ? 0 : 30000);
        }
#endif
        using Clock=std::chrono::steady_clock;
        constexpr std::wstring_view sequence=L"hello nihao nihongo world ";
        constexpr std::wstring_view expected=L"hello 你好日本語 world ";
        const size_t cycles=benchmark ? 500 : 0;
        std::vector<double> times;
        times.reserve(cycles*sequence.size());
        size_t claimed=0;
        for (size_t round=0;round<=cycles;++round) {
            HR(Type(ctx.get(),L"").run(owner));
            for (const auto ch:sequence) {
                if (benchmark) dispatchPending();
                const WPARAM vk=ch==L' ' ? VK_SPACE : ch-L'a'+'A';
                const auto start=Clock::now();
                HR(keys->OnTestKeyDown(ctx.get(),vk,0,&eaten));
                if (eaten) {HR(keys->OnKeyDown(ctx.get(),vk,0,&eaten));}
                if (!eaten) {HR(Type(ctx.get(),ch).run(owner));}
                const auto stop=Clock::now();
                if (round) {
                    claimed+=bool(eaten);
                    times.push_back(std::chrono::duration<double,std::micro>(stop-start).count());
                }
            }
            ASSERT(!store.compositions && store.text==expected);
            ASSERT(store.sel.acpStart==LONG(expected.size()) && store.sel.acpEnd==LONG(expected.size()));
#if MORI_WITH_LLM
            // Avoid counting a long tail of idle keystrokes on fast machines.
            if (infer && round && (result=worker->poll())) break;
#endif
        }
#if MORI_WITH_LLM
        if (infer) {
            while (!result && GetTickCount64()-started<125000) {Sleep(2);result=worker->poll();}
            ASSERT(result && result->generated);
            std::printf("Local model review completed in %llu ms, helper peak private %llu KiB, "
                        "peak working set %llu KiB\n",GetTickCount64()-started,
                        static_cast<unsigned long long>(result->workerKiB),
                        static_cast<unsigned long long>(result->workingSetKiB));
        } else if (worker) {
            ASSERT(!worker->poll());
            worker->cancel();
        }
        worker.reset();
#endif
        if (benchmark) {
            dispatchPending();
            const auto warm=privateKiB();
            std::printf("TSF private commit (KiB), warm idle after %zu cycles (%s) %zu (%+lld from baseline, "
                        "includes store and timing buffers)\n",times.size()/sequence.size()+1,
                        infer ? "generated" : pending ? "cancelled" : "off",
                        warm,delta(warm,baseline));
        }
        HR(processor->Deactivate());
        if (benchmark) {
            ASSERT(claimed && claimed<times.size());
            std::sort(times.begin(),times.end());
            const auto n=times.size();
            std::printf("TSF mixed typing (test + TIP or host write, %s), %zu keys (%zu TIP, %zu host), "
                        "us/key  p50 %.2f  p95 %.2f  p99 %.2f  max %.2f\n",
                        infer ? "model review" : pending ? "delayed local review" : "assistance off",n,claimed,n-claimed,
                        times[n/2-1],times[n*95/100-1],times[n*99/100-1],times.back());
        }
    }
    {
        // Load the same setting the pad writes, using only this test's profile.
        ASSERT(config.write("[applications]\nShiftlessTsfTests.exe=writing\n"));
        mori::Lexicon empty(nullptr,0);
        mori::Session session(empty);
        mori::win::Settings settings;
        settings.load(session,Mode::writing);
        auto options=session.options();
        options.zhuyin=true;
        options.traditional=true;
        session.configure(options);
        ASSERT(settings.save(session,true));
        HR(processor->Activate(&router,id));ASSERT(router.routed);
        HR(keys->OnSetFocus(TRUE));
        HR(Type(ctx.get(),L"").run(owner));
        for (auto ch:std::wstring_view(L"su3cl3 ")) {
            const WPARAM vk=ch>=L'a' && ch<=L'z' ? ch-L'a'+'A' : ch;
            HR(keys->OnTestKeyDown(ctx.get(),vk,0,&eaten));
            if (eaten) {HR(keys->OnKeyDown(ctx.get(),vk,0,&eaten));}
            if (!eaten) {HR(Type(ctx.get(),ch).run(owner));}
        }
        ASSERT(store.text==L"你好" && !store.compositions);
        HR(keys->OnKeyDown(ctx.get(),VK_BACK,0,&eaten));ASSERT(eaten && store.text==L"su3cl3");
        HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten);
        HR(Type(ctx.get(),L"5j/eji6").run(owner));
        HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(eaten && store.text==L"中國");
        HR(processor->Deactivate());
        // The same Pinyin reading should follow the saved Traditional region
        // on each activation, independently of the phonetic keyboard.
        options.zhuyin=false;
        for (bool hk:{false,true}) {
            options.hongKong=hk;
            session.configure(options);
            ASSERT(settings.save(session,true));
            HR(processor->Activate(&router,id));ASSERT(router.routed);
            HR(keys->OnSetFocus(TRUE));
            HR(Type(ctx.get(),L"limian").run(owner));
            HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(eaten);
            HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));
            ASSERT(eaten && store.text==(hk ? L"裏面" : L"裡面"));
            HR(processor->Deactivate());
        }
        // Exercise the actual DLL with persisted options and a cursor in
        // the middle of a template. Preflight must not mutate the store.
        options.remember=true;
        options.conversion=options.spelling=options.spacing=options.punctuation=options.pairing=false;
        options.shortcuts={VK_F3,VK_F4,VK_F5,VK_F11};
        session.configure(options);
        ASSERT(session.addWord(L"greet",L"Hello {cursor}🌱!"));
        ASSERT(settings.save(session,true));
        HR(processor->Activate(&router,id));ASSERT(router.routed);
        HR(keys->OnSetFocus(TRUE));
        HR(Type(ctx.get(),L"Hi greet").run(owner));
        const auto beforeTemplate=store.writes;
        HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));
        ASSERT(eaten && store.writes==beforeTemplate && store.text==L"Hi greet");
        HR(keys->OnKeyDown(ctx.get(),VK_SPACE,0,&eaten));
        ASSERT(eaten && store.text==L"Hi Hello 🌱! " && store.sel.acpStart==9 && store.sel.acpEnd==9);
        HR(keys->OnTestKeyDown(ctx.get(),VK_BACK,0,&eaten));ASSERT(eaten);
        HR(keys->OnKeyDown(ctx.get(),VK_BACK,0,&eaten));
        ASSERT(eaten && store.text==L"Hi greet" && store.sel.acpStart==8 && store.sel.acpEnd==8);
        HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));ASSERT(!eaten);
        for (const auto* literal:{L"teh",L"中文hello",L"nihao"}) {
            HR(Type(ctx.get(),literal).run(owner));
            HR(keys->OnTestKeyDown(ctx.get(),VK_SPACE,0,&eaten));
            ASSERT(!eaten && store.text==literal);
        }
        const auto commandReads=store.reads;
        HR(keys->OnTestKeyDown(ctx.get(),VK_F6,0,&eaten));ASSERT(!eaten && store.reads==commandReads);
        HR(keys->OnTestKeyDown(ctx.get(),VK_F3,0,&eaten));
        ASSERT(store.reads>commandReads && store.text==L"nihao");
        HR(processor->Deactivate());
    }
    HR(mgr->SetFocus(nullptr));
    HR(doc->Pop(TF_POPF_ALL));
    HR(mgr->Deactivate());
    std::printf("TSF exercised %d store locks, %d reads, %d writes\n",store.locks,store.reads,store.writes);
    return 0;
}
} // namespace
int wmain(int argc,wchar_t** argv) {
    if (argc!=2 && argc!=3) return 2;
    const bool modelbench=argc==3 && std::wstring_view(argv[2])==L"modelbench";
    const bool voiceTest=argc==3 && std::wstring_view(argv[2])==L"voice";
    if (argc==3 && !voiceTest && !modelbench && std::wstring_view(argv[2])!=L"bench") return 2;
#if MORI_WITH_LLM
    if (modelbench && !mori::assist::available()) {
        std::puts("modelbench needs the optional local model beside ShiftlessTsfTests.exe. See tools/setup-model.ps1.");
        return 5;
    }
#else
    if (modelbench) {
        std::puts("Shiftless Classic supports bench. Use the LLM edition for modelbench.");
        return 2;
    }
#endif
    if (FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 2;
    const auto before=privateKiB();
    auto dll=LoadLibraryExW(argv[1],nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll) return 3;
    const auto loaded=privateKiB();
    auto status=exercise(dll,argc==3 && !voiceTest,modelbench,before,loaded,voiceTest);
    if (status==0) {
        auto check=std::bit_cast<decltype(&DllCanUnloadNow)>(GetProcAddress(dll,"DllCanUnloadNow"));
        if (!check || check()!=S_OK) {status=4;std::printf("DLL still in use after TSF deactivation\n");}
        else FreeLibrary(dll);
    }
    CoUninitialize();
    return status;
}
