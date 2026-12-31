#include "writing.h"
#include <windows.h>
#include <algorithm>
#include <cstring>

namespace mori {
namespace {
enum Table : uint8_t { toTraditional, toSimplified, taiwan, hongKong };
constexpr size_t buckets=16384, header=12+4*(buckets+1);

uint32_t read32(const uint8_t* p) {
    uint32_t n;
    std::memcpy(&n,p,sizeof n);
    return n;
}

struct Dictionary {
    const uint8_t* data=nullptr;
    size_t size=0;
    Dictionary() {
        // The keyboard's dictionary belongs to its DLL, not to the host app.
        static const wchar_t anchor=0;
        HMODULE module{};
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,&anchor,&module)) return;
        const auto id=FindResourceW(module,MAKEINTRESOURCEW(104),RT_RCDATA);
        if (!id) return;
        const auto length=SizeofResource(module,id);
        const auto* bytes=static_cast<const uint8_t*>(LockResource(LoadResource(module,id)));
        if (!bytes || length<header || std::memcmp(bytes,"MORICN01",8) ||
            read32(bytes+12)!=header || read32(bytes+header-4)!=length) return;
        for (size_t i=8;i<12;++i) if (!bytes[i] || bytes[i]>24) return;
        data=bytes;
        size=length;
    }
    Text convert(View text,Table table) const {
        static_assert(sizeof(wchar_t)==2);
        if (!data) return Text(text);
        Text result;
        result.reserve(text.size());
        while (!text.empty()) {
            // Retain the longest match, including protected identity words.
            // In 公里, 里 must stay unchanged even though standalone 里 can
            // become 裡 or 裏.
            const auto limit=std::min<size_t>(text.size(),data[8+table]);
            size_t matched=1, units=0;
            const uint8_t* value=nullptr;
            uint32_t hash=table+1;
            for (size_t n=1;n<=limit && text[n-1]>=0x3000;++n) {
                hash=(hash*40503u+text[n-1]) & (buckets-1);
                const auto* slot=data+12+4*hash;
                size_t pos=read32(slot), end=read32(slot+4);
                if (pos<header || end>size) continue;
                while (pos+3<=end) {
                    const auto* row=data+pos;
                    pos+=3+2*(row[1]+row[2]);
                    if (pos>end) break;
                    if (row[0]!=table || row[1]!=n || std::memcmp(row+3,text.data(),n*2)) continue;
                    matched=n;
                    units=row[2];
                    value=row+3+n*2;
                    break;
                }
            }
            if (units) {
                const auto start=result.size();
                result.resize(start+units);
                std::memcpy(result.data()+start,value,2*units);
            } else result+=text.substr(0,matched);
            text.remove_prefix(matched);
        }
        return result;
    }
};
const Dictionary& dictionary() {
    static const Dictionary dict;
    return dict;
}
bool han(wchar_t c) {
    return (c>=0x3400 && c<=0x9fff) || (c>=0xf900 && c<=0xfaff);
}
} // namespace

Text regionalChinese(View traditionalText,bool hk) {
    return dictionary().convert(traditionalText,hk ? hongKong : taiwan);
}

Text mapChinese(View text,bool traditional,bool hk,View left,View right) {
    if (text.empty()) return {};
    const auto& dict=dictionary();
    if (!dict.data) return Text(text);
    if (!traditional) return dict.convert(text,toSimplified);

    // Use only adjacent Han for context. Match across the selection boundary
    // without including either neighbor in the replacement.
    const size_t reach=dict.data[8+toTraditional]-1;
    size_t before=0, after=0;
    while (before<std::min(left.size(),reach) && han(left[left.size()-before-1])) ++before;
    while (after<std::min(right.size(),reach) && han(right[after])) ++after;
    Text window(left.substr(left.size()-before));
    window+=text;
    window+=right.substr(0,after);
    const Text simple=dict.convert(window,toSimplified);
    Text converted=dict.convert(simple,toTraditional);
    // Most mappings preserve UTF-16 length. For a rare non-BMP length change
    // convert just the target directly so offset arithmetic stays safe.
    if (window.size()!=simple.size() || simple.size()!=converted.size())
        return regionalChinese(dict.convert(text,toTraditional),hk);
    // The Simplified pass enables mixed phrases such as 頭发. Keep any
    // explicitly entered Traditional distinction, e.g. 髮 rather than 發.
    for (size_t i=0;i<window.size();++i)
        if (window[i]!=simple[i]) converted[i]=window[i];
    const auto regional=regionalChinese(converted,hk);
    if (regional.size()!=window.size())
        return regionalChinese(dict.convert(text,toTraditional),hk);
    return regional.substr(before,text.size());
}
} // namespace mori
