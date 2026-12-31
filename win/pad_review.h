#pragma once
#include "assist.h"
#include <algorithm>

namespace mori::win::draft {
// Apply in addition to the standard writing-tool safeguards. A rewrite
// cannot translate a mixed utterance or silently change its polarity.
inline unsigned scripts(View value) {
    unsigned mask=0;
    for (auto c:value) {
        if ((c>=L'A' && c<=L'Z') || (c>=L'a' && c<=L'z')) mask|=1;
        if ((c>=0x3040 && c<=0x30ff) || (c>=0xff66 && c<=0xff9f)) mask|=2;
        if ((c>=0x3400 && c<=0x9fff) || (c>=0xf900 && c<=0xfaff)) mask|=4;
    }
    return mask;
}
inline bool negative(View value) {
    const auto folded=lower(value);
    for (auto term:{L"n't",L"n’t",L"不",L"沒",L"没",L"ません",L"ない",L"なく",L"なかった"})
        if (folded.find(term)!=Text::npos) return true;
    for (size_t i=0;i<folded.size();) {
        const auto begin=i;
        while (i<folded.size() && folded[i]>=L'a' && folded[i]<=L'z') ++i;
        auto word=View(folded).substr(begin,i-begin);
        if (word==L"no" || word==L"not" || word==L"never" || word==L"cannot" || word==L"without") return true;
        ++i;
    }
    return false;
}
inline bool preserves(const assist::Job& job,View value) {
    if (job.request.action!=assist::Action::translate && scripts(job.original)!=scripts(value)) return false;
    return negative(job.original)==negative(value);
}
inline void protect(assist::Job& job,const std::vector<Text>& terms) {
    const View source=job.original;
    auto keep=[&](View word) {
        if (!word.empty() && source.find(word)!=View::npos &&
            std::find(job.keep.begin(),job.keep.end(),word)==job.keep.end()) job.keep.emplace_back(word);
    };
    for (const auto& term:terms) keep(term);
    // Preserve names like Maya and Ravi in the middle of a sentence, and
    // names used as an address. Initial common words can still be translated.
    for (size_t i=0;i<source.size();) {
        auto c=source[i];
        if (c<L'A' || c>L'Z') {++i;continue;}
        const auto start=i++;
        while (i<source.size() && source[i]>=L'a' && source[i]<=L'z') ++i;
        if (i==start+1) continue;
        const auto prev=source.substr(0,start).find_last_not_of(L" \t");
        const bool initial=prev==View::npos || View(L"\r\n.!?。！？").find(source[prev])!=View::npos;
        if (!initial || (i<source.size() && source[i]==L',')) keep(source.substr(start,i-start));
    }
}
// A deliberate, fully specified correction is offered independently of
// generated rewrites. Only the complete day-pair pattern qualifies. Other
// dates and times still go through the usual numeric and weekday checks.
inline Text correctedDay(View value) {
    if (value.empty()) return {};
    const auto stop=View(L".。").find(value.back())==View::npos ? View{} : value.substr(value.size()-1);
    value.remove_suffix(stop.size());
    constexpr View days[][7]={
        {L"Monday",L"Tuesday",L"Wednesday",L"Thursday",L"Friday",L"Saturday",L"Sunday"},
        {L"星期一",L"星期二",L"星期三",L"星期四",L"星期五",L"星期六",L"星期日"},
        {L"月曜日",L"火曜日",L"水曜日",L"木曜日",L"金曜日",L"土曜日",L"日曜日"}
    };
    constexpr View markers[]={L", actually ",L"，其實是",L"，其实是",L"、訂正、"};
    for (size_t i=0;i<std::size(markers);++i) {
        const auto split=value.find(markers[i]);
        if (split==View::npos) continue;
        const auto old=value.substr(0,split),next=value.substr(split+markers[i].size());
        const auto& group=days[i==3 ? 2 : i==0 ? 0 : 1];
        auto known=[&](View day){return std::find(std::begin(group),std::end(group),day)!=std::end(group);};
        if (old!=next && known(old) && known(next)) return Text(next).append(stop);
    }
    return {};
}
} // namespace mori::win::draft
