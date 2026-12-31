#pragma once
#include "settings.h"
#include <windows.h>
#include <algorithm>

namespace mori::win {

namespace profiles {
inline View trim(View s) {
    const auto i=s.find_first_not_of(L" \t\r");
    if (i==View::npos) return {};
    return s.substr(i,s.find_last_not_of(L" \t\r")-i+1);
}
inline bool same(View a,View b) {
    return a.size()==b.size() && CompareStringOrdinal(a.data(),int(a.size()),b.data(),int(b.size()),TRUE)==CSTR_EQUAL;
}
inline bool limit(View digits,unsigned min,unsigned max,unsigned& value) {
    if (digits.empty() || digits.size()>3) return false;
    unsigned n=0;
    for (auto c:digits) {
        if (c<L'0' || c>L'9') return false;
        n=n*10+unsigned(c-L'0');
    }
    if (n<min || n>max) return false;
    value=n;
    return true;
}

// An explicit list replaces the global feature choices for this activation.
// Never infer permission to do work in the background from a missing flag.
inline bool assistance(View value,Assistance& out) {
    value=trim(value);
    if (same(value,L"no-llm")) {out={};return true;}
    const auto split=value.find(L',');
    if (split==View::npos) return false;
    const auto policy=trim(value.substr(0,split));
    Assistance a;
    if (same(policy,L"llm-auto")) a.manual=false;
    else if (!same(policy,L"llm-manual")) return false;
    a.enabled=true;
    a.ordering=a.completion=a.review=a.rewrite=a.translation=a.correction=a.proofreading=false;
    bool noSpace=false,noPunctuation=false,confidence=false,length=false;
    value.remove_prefix(split+1);
    for (;;) {
        const auto end=value.find(L',');
        const auto feature=trim(value.substr(0,end));
        const auto equals=feature.find(L'=');
        bool* flag=nullptr;
        if (same(feature,L"order")) flag=&a.ordering;
        else if (same(feature,L"completion")) flag=&a.completion;
        else if (same(feature,L"review")) flag=&a.review;
        else if (same(feature,L"rewrite")) flag=&a.rewrite;
        else if (same(feature,L"translation")) flag=&a.translation;
        else if (a.manual) return false;
        else if (same(feature,L"correction")) flag=&a.correction;
        else if (same(feature,L"proofreading")) flag=&a.proofreading;
        else if (same(feature,L"trusted")) flag=&a.trusted;
        else if (same(feature,L"paragraph")) flag=&a.paragraph;
        else if (same(feature,L"no-space")) flag=&noSpace;
        else if (same(feature,L"no-punctuation")) flag=&noPunctuation;
        else if (equals!=View::npos) {
            const auto name=trim(feature.substr(0,equals)),digits=trim(feature.substr(equals+1));
            if (same(name,L"confidence") && limit(digits,0,100,a.minConfidence)) flag=&confidence;
            else if (same(name,L"length") && limit(digits,1,96,a.maxLength)) flag=&length;
        }
        if (!flag || *flag) return false;
        *flag=true;
        if (end==View::npos) break;
        value.remove_prefix(end+1);
    }
    if (!(a.ordering || a.completion || a.review || a.rewrite || a.translation) ||
        ((a.correction || a.proofreading) && !a.review) ||
        (a.trusted && (!a.correction || (noSpace && noPunctuation))))
        return false;
    a.space=!noSpace;
    a.punctuation=!noPunctuation;
    out=a;
    return true;
}

// A configured profile file replaces the defaults. Treat malformed files,
// unrecognized modes and duplicate names as passthrough.
inline Mode parse(View lines,View exe,std::optional<Assistance>* overrideSettings=nullptr) {
    if (overrideSettings) overrideSettings->reset();
    std::optional<Assistance> selectedSettings;
    Mode selected=Mode::literal;
    std::vector<View> names;
    bool section=false;
    while (!lines.empty()) {
        const auto end=lines.find(L'\n');
        auto line=trim(lines.substr(0,end));
        lines=end==View::npos ? View{} : lines.substr(end+1);
        if (line.empty() || line.front()==L'#' || line.front()==L';') continue;
        if (!section && same(line,L"[applications]")) {section=true;continue;}
        if (!section) return Mode::literal;
        auto sep=line.find(L'=');
        if (sep==View::npos) return Mode::literal;
        auto name=trim(line.substr(0,sep)), value=trim(line.substr(sep+1));
        if (name.size()<5 || name.size()>255 || !same(name.substr(name.size()-4),L".exe") ||
            name.find_first_of(L"/\\:*?\"<>|")!=View::npos ||
            std::any_of(name.begin(),name.end(),[](auto c){return c<32;})) return Mode::literal;
        names.push_back(name);
        const auto comma=value.find(L',');
        std::optional<Assistance> settings;
        if (comma!=View::npos) {
            if (!assistance(value.substr(comma+1),settings.emplace())) return Mode::literal;
            value=trim(value.substr(0,comma));
        }
        Mode mode;
        if (same(value,L"writing")) mode=Mode::writing;
        else if (same(value,L"chat")) mode=Mode::chat;
        else if (same(value,L"code")) mode=Mode::code;
        else if (same(value,L"private")) mode=Mode::incognito;
        else if (same(value,L"off") && !settings) mode=Mode::literal;
        else return Mode::literal;
        if (same(name,exe)) {selected=mode;selectedSettings=settings;}
    }
    std::sort(names.begin(),names.end(),[](View a,View b) {
        return CompareStringOrdinal(a.data(),int(a.size()),b.data(),int(b.size()),TRUE)==CSTR_LESS_THAN;
    });
    if (std::adjacent_find(names.begin(),names.end(),same)!=names.end()) return Mode::literal;
    // Both editions validate the entire shared allowlist. Only the LLM
    // edition can apply feature overrides, including an explicit llm-auto.
    if (MORI_WITH_LLM && overrideSettings) *overrideSettings=selectedSettings;
    return selected;
}
inline Mode defaults(View exe) {
    for (auto target:{L"notepad.exe",L"wordpad.exe",L"winword.exe"})
        if (same(exe,target)) return Mode::writing;
    return Mode::literal;
}
} // namespace profiles

// Read once at activation, never per key. Only local absolute paths are
// considered. No search in the host's current working directory.
inline Mode hostMode(std::optional<Assistance>* overrideSettings=nullptr) {
    if (overrideSettings) overrideSettings->reset();
    wchar_t path[1024];
    const DWORD size=GetModuleFileNameW(nullptr,path,DWORD(std::size(path)));
    if (!size || size>=std::size(path)) return Mode::literal;
    const View full(path,size), exe=full.substr(full.find_last_of(L'\\')+1);
    const auto file=settingsPath(L"apps.ini");
    if (file.empty()) return Mode::literal;
    constexpr DWORD limit=16*1024;
    std::string bytes(limit+1,0);
    HANDLE handle=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                              nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if (handle==INVALID_HANDLE_VALUE) {
        const DWORD error=GetLastError();
        return error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND
               ? profiles::defaults(exe) : Mode::literal;
    }
    DWORD count=0;
    BY_HANDLE_FILE_INFORMATION info{};
    bool ok=GetFileType(handle)==FILE_TYPE_DISK && GetFileInformationByHandle(handle,&info) &&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
        !info.nFileSizeHigh && info.nFileSizeLow<=limit &&
        ReadFile(handle,bytes.data(),limit+1,&count,nullptr) && count==info.nFileSizeLow;
    CloseHandle(handle);
    if (!ok || !count || count>limit) return Mode::literal;
    Text text(count,0);
    int chars=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),int(count),text.data(),int(count));
    if (chars<=0) return Mode::literal;
    text.resize(size_t(chars));
    if (text.find(L'\0')!=Text::npos) return Mode::literal;
    return profiles::parse(View(text).substr(text.front()==0xfeff ? 1 : 0),exe,overrideSettings);
}
} // namespace mori::win
