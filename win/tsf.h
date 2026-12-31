#pragma once
#include <windows.h>
#include <msctf.h>
#include <inputscope.h>
#include <atomic>
#include <utility>

#ifndef __ITfTextInputProcessorEx_INTERFACE_DEFINED__
// MinGW-w64 12 does not include this interface. Same ABI as the Windows SDK.
struct ITfTextInputProcessorEx : ITfTextInputProcessor {
    virtual HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr*,TfClientId,DWORD)=0;
};
#endif

namespace mori::tsf {
inline constexpr GUID extended={0x6e4e2102,0xf9cd,0x433d,{0xb4,0x96,0x30,0x3c,0xe0,0x3a,0x65,0x07}};
inline constexpr GUID service={0xd1d489a1,0x99a4,0x4cc1,{0x9a,0x1c,0x2c,0x18,0x7b,0x20,0x5b,0xc8}};
inline constexpr GUID profile={0x563cf020,0x086a,0x4e39,{0x83,0x12,0xfa,0x17,0x32,0xbe,0xbb,0x54}};
inline constexpr GUID ui={0x7414013f,0x09e6,0x41e5,{0xae,0x23,0x89,0x7f,0xf9,0x36,0x45,0x6e}};
inline constexpr GUID inputScope={0x1713dd5a,0x68e7,0x4a5b,{0x9a,0xf6,0x59,0x2a,0x59,0x5c,0x77,0x8d}};
constexpr DWORD blockedFlags=TF_TMF_SECUREMODE|TF_TMF_UIELEMENTENABLEDONLY|TF_TMF_CONSOLE|
                             TF_TMF_COMLESS|TF_TMF_WOW16|0x40000000u; // Immersive
extern HMODULE module;
extern std::atomic<long> locks;
class Counted {
    std::atomic<ULONG> refs{1};
protected:
    Counted() {++locks;}
    virtual ~Counted() {--locks;}
    ULONG retain() {return ++refs;}
    ULONG release() {auto n=--refs; if(!n) delete this; return n;}
};

template<class T>
class Ptr {
    T* obj=nullptr;
public:
    Ptr()=default;
    Ptr(const Ptr&)=delete;
    Ptr& operator=(const Ptr&)=delete;
    ~Ptr() {reset();}
    void reset(T* held=nullptr) {
        if (held) held->AddRef();
        if (auto old=std::exchange(obj,held)) old->Release();
    }
    T* get() const {return obj;}
    T* operator->() const {return obj;}
    explicit operator bool() const {return obj!=nullptr;}
    T** put() {reset();return &obj;}
    bool query(IUnknown* p) {
        return p && SUCCEEDED(p->QueryInterface(__uuidof(T),reinterpret_cast<void**>(put()))) && obj;
    }
    HRESULT create(REFCLSID clsid) {
        return CoCreateInstance(clsid,nullptr,CLSCTX_INPROC_SERVER,__uuidof(T),reinterpret_cast<void**>(put()));
    }
};
HRESULT makeProcessor(REFIID,void**);
} // namespace mori::tsf
