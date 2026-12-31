#include "tsf.h"
#include <new>
#include <string>

namespace mori::tsf {
HMODULE module=nullptr;
std::atomic<long> locks{0};
class Factory final : public IClassFactory, public Counted {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override {
        if (!out) return E_POINTER;
        *out=nullptr;
        if (iid!=IID_IUnknown && iid!=IID_IClassFactory) return E_NOINTERFACE;
        *out=static_cast<IClassFactory*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return retain();}
    ULONG STDMETHODCALLTYPE Release() override {return release();}
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer,REFIID iid,void** out) override {
        if (!out) return E_POINTER;
        *out=nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        return makeProcessor(iid,out);
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override {
        if (lock) ++locks; else --locks;
        return S_OK;
    }
};

// COM registration is separate from Windows' language-profile settings.
// Only the explicit installer entry points below are allowed to change either.
constexpr wchar_t classKey[]=L"Software\\Classes\\CLSID\\{D1D489A1-99A4-4CC1-9A1C-2C187B205BC8}";
constexpr wchar_t name[]=L"Shiftless (English, Japanese, Chinese)";
constexpr LANGID lang=0x0409;
class Apartment {
    HRESULT result=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
public:
    ~Apartment() {if (SUCCEEDED(result)) CoUninitialize();}
};
HRESULT registration(bool install) {
    Apartment apt;
    Ptr<ITfInputProcessorProfileMgr> profiles;
    Ptr<ITfCategoryMgr> categories;
    auto hr=profiles.create(CLSID_TF_InputProcessorProfiles);
    if (FAILED(hr)) return hr;
    hr=categories.create(CLSID_TF_CategoryMgr);
    if (FAILED(hr)) return hr;
    if (!install) {
        const auto a=profiles->UnregisterProfile(service,lang,profile,0);
        const auto b=categories->UnregisterCategory(service,GUID_TFCAT_TIP_KEYBOARD,service);
        auto err=RegDeleteTreeW(HKEY_LOCAL_MACHINE,classKey);
        if (err && err!=ERROR_FILE_NOT_FOUND) return HRESULT_FROM_WIN32(err);
        return FAILED(a) ? a : b;
    }
    wchar_t path[MAX_PATH];
    const DWORD length=GetModuleFileNameW(module,path,MAX_PATH);
    if (!length || length>=MAX_PATH) return E_FAIL;
    HKEY key=nullptr;
    DWORD disposition=0;
    auto err=RegCreateKeyExW(HKEY_LOCAL_MACHINE,classKey,0,nullptr,0,KEY_WRITE,nullptr,&key,&disposition);
    if (err) return HRESULT_FROM_WIN32(err);
    // Don't overwrite another registered build or remove it on rollback.
    if (disposition!=REG_CREATED_NEW_KEY) {RegCloseKey(key);return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);}
    auto value=[key](LPCWSTR field,LPCWSTR data,DWORD bytes) {
        return RegSetKeyValueW(key,L"InprocServer32",field,REG_SZ,data,bytes);
    };
    err=value(nullptr,path,(length+1)*sizeof(wchar_t));
    if (!err) err=value(L"ThreadingModel",L"Apartment",sizeof(L"Apartment"));
    RegCloseKey(key);
    hr=HRESULT_FROM_WIN32(err);
    if (SUCCEEDED(hr)) {
        hr=categories->RegisterCategory(service,GUID_TFCAT_TIP_KEYBOARD,service);
        if (SUCCEEDED(hr)) {
            hr=profiles->RegisterProfile(service,lang,profile,name,ULONG(std::size(name)-1),
                path,length,0,nullptr,0,FALSE,0);
            if (FAILED(hr)) categories->UnregisterCategory(service,GUID_TFCAT_TIP_KEYBOARD,service);
        }
    }
    if (FAILED(hr)) RegDeleteTreeW(HKEY_LOCAL_MACHINE,classKey);
    return hr;
}
} // namespace mori::tsf

using namespace mori::tsf;
extern "C" BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID) {
    if (reason==DLL_PROCESS_ATTACH) module=instance;
    return TRUE;
}
STDAPI DllCanUnloadNow() {return locks.load()==0 ? S_OK : S_FALSE;}
STDAPI DllGetClassObject(REFCLSID clsid,REFIID iid,void** out) {
    if (!out) return E_POINTER;
    *out=nullptr;
    if (clsid!=service) return CLASS_E_CLASSNOTAVAILABLE;
    auto* factory=new(std::nothrow) Factory;
    if (!factory) return E_OUTOFMEMORY;
    auto hr=factory->QueryInterface(iid,out);
    factory->Release();
    return hr;
}
STDAPI DllRegisterServer() {return registration(true);}
STDAPI DllUnregisterServer() {return registration(false);}
