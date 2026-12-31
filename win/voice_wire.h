#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <string_view>
#include <span>

// One anonymous page-file mapping per utterance. Only the editor and its
// child have a handle. The helper receives no field or document information.
namespace mori::voice::wire {
constexpr DWORD version=2;
constexpr size_t maxUnits=4096;
constexpr size_t maxHints=32, maxAlternative=48;
struct Candidate {
    DWORD start,length,units;
    float score;
    wchar_t alternative[maxAlternative];
};
enum class Error : LONG { none, pack, capture, silence, inference, denied, audio };
struct Message {
    DWORD units;
    Error error;
    wchar_t language[3];
    wchar_t text[maxUnits];
    DWORD count;
    Candidate hints[maxHints];
};
struct Packet {
    DWORD protocol;
    LONG stop, partialReady, finalReady;
    Message partial, final;
};
inline bool signalled(LONG& flag) {return InterlockedCompareExchange(&flag,0,0)!=0;}

// Single producer, single consumer. Drop intermediate hypotheses when the
// host is busy. A final has its own slot and never waits on a slow reader.
inline void publish(Packet& p,bool last,std::wstring_view text,std::wstring_view language,
                    Error error=Error::none,std::span<const Candidate> hints={}) {
    auto& ready=last ? p.finalReady : p.partialReady;
    if (signalled(ready) || (!last && signalled(p.stop))) return;
    auto& m=last ? p.final : p.partial;
    if (text.size()>maxUnits) {text={};error=Error::inference;}
    m.units=DWORD(text.size());
    m.error=error;
    m.language[0]=m.language[1]=m.language[2]=0;
    if (language.size()==2) language.copy(m.language,2);
    if (!text.empty()) text.copy(m.text,maxUnits);
    m.count=0;
    if (last && error==Error::none) {
        for (const auto& hint:hints) {
            if (m.count==maxHints) break;
            m.hints[m.count++]=hint;
        }
    }
    InterlockedExchange(&ready,1);
}

// Desktop microphone access can be revoked after the device was opened.
// Check both scopes in addition to the actual driver's capture permissions.
inline bool permitted() {
    constexpr auto path=L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\microphone";
    for (auto root:{HKEY_LOCAL_MACHINE,HKEY_CURRENT_USER}) {
        for (auto sub:{std::wstring(path),std::wstring(path)+L"\\NonPackaged"}) {
            wchar_t value[32]{};
            DWORD bytes=sizeof(value);
            auto r=RegGetValueW(root,sub.c_str(),L"Value",RRF_RT_REG_SZ,nullptr,value,&bytes);
            if (r==ERROR_FILE_NOT_FOUND || r==ERROR_PATH_NOT_FOUND) continue;
            if (r!=ERROR_SUCCESS || _wcsicmp(value,L"Allow")!=0) return false;
        }
    }
    return true;
}
} // namespace mori::voice::wire
