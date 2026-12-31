#pragma once
#include "host.h"
#include <richedit.h>
#include <algorithm>

namespace mori::win::rich {
// Both preview types commit through the same verified RichEdit selection.
// A wider selection/context must be requested explicitly by the writing tools.
inline bool snapshot(HWND edit,WindowText& out,size_t limit=SelectionLimit,bool expand=false) {
    out={};
    if (!IsWindowEnabled(edit) || (GetWindowLongPtrW(edit,GWL_STYLE)&(ES_PASSWORD|ES_READONLY))) return false;
    CHARRANGE r{};
    SendMessageW(edit,EM_EXGETSEL,0,LPARAM(&r));
    if (r.cpMin<0 || r.cpMax<r.cpMin || r.cpMax-r.cpMin>LONG(limit)+1) return false;
    // Select All can include a virtual final paragraph mark. Verify the
    // physical end before excluding it. Never clamp arbitrary invalid ranges.
    if (r.cpMax>r.cpMin) {
        GETTEXTLENGTHEX query{GTL_NUMCHARS|GTL_PRECISE,1200};
        const auto size=SendMessageW(edit,EM_GETTEXTLENGTHEX,WPARAM(&query),0);
        if (size<r.cpMin || r.cpMax>size+1) return false;
        if (r.cpMax==size+1) --r.cpMax;
    }
    if (r.cpMax-r.cpMin>LONG(limit)) return false;
    auto read=[&](LONG first,LONG last) {
        if (first==last) return Text{};
        Text value(size_t(last-first)+1,0);
        TEXTRANGEW range{{first,last},value.data()};
        const auto n=SendMessageW(edit,EM_GETTEXTRANGE,0,LPARAM(&range));
        value.resize(size_t(std::clamp<LRESULT>(n,0,last-first)));
        return value;
    };
    out.left=read(std::max<LONG>(0,r.cpMin-LONG(expand ? limit : LeftLimit)),r.cpMin);
    out.selected=read(r.cpMin,r.cpMax);
    out.right=read(r.cpMax,r.cpMax+LONG(expand ? limit : RightLimit));
    out.position=uint64_t(r.cpMin)+1;
    return out.selected.size()==size_t(r.cpMax-r.cpMin);
}
inline bool matches(const WindowText& actual,const WindowText& expected) {
    const bool left=expected.left.size()==LeftLimit ? actual.left.ends_with(expected.left) : actual.left==expected.left;
    const bool right=expected.right.size()==RightLimit ? actual.right.starts_with(expected.right) : actual.right==expected.right;
    return actual.position==expected.position && actual.selected==expected.selected && left && right;
}
inline bool replace(HWND edit,const WindowText& expected,const Edit& change,size_t selectionLimit=SelectionLimit) {
    WindowText now;
    const bool wide=change.before>LeftLimit || change.after>RightLimit ||
        expected.left.size()>LeftLimit || expected.right.size()>RightLimit;
    if (!change.write || !snapshot(edit,now,selectionLimit,wide) || !matches(now,expected) ||
        now.left.size()<change.before || now.right.size()<change.after) return false;
    const LONG caret=LONG(now.position-1);
    CHARRANGE target{caret-LONG(change.before),caret+LONG(now.selected.size()+change.after)};
#if MORI_WITH_LLM
    if (change.trailing) {
        if (change.appendToSelection || change.trailing>change.before || change.after || !now.selected.empty()) return false;
        target.cpMax-=LONG(change.trailing);
    }
    if (change.appendToSelection) {
        if (change.before || change.after) return false;
        target.cpMin=target.cpMax;
    }
#endif
    GETTEXTLENGTHEX query{GTL_NUMCHARS|GTL_PRECISE,1200};
    const auto size=SendMessageW(edit,EM_GETTEXTLENGTHEX,WPARAM(&query),0);
    const auto limit=SendMessageW(edit,EM_GETLIMITTEXT,0,0);
    if (size<target.cpMax || limit<=0 || size-(target.cpMax-target.cpMin)+LRESULT(change.text.size())>limit) return false;
    // A single undoable replacement, separated from adjacent typing groups.
    SendMessageW(edit,EM_STOPGROUPTYPING,0,0);
    SendMessageW(edit,EM_EXSETSEL,0,LPARAM(&target));
    CHARRANGE actual{};
    SendMessageW(edit,EM_EXGETSEL,0,LPARAM(&actual));
    if (actual.cpMin!=target.cpMin || actual.cpMax!=target.cpMax) return false;
    SendMessageW(edit,EM_REPLACESEL,TRUE,LPARAM(change.text.c_str()));
#if MORI_WITH_LLM
    if (change.trailing) {
        auto pos=target.cpMin+LONG(change.text.size()+change.trailing);
        CHARRANGE restored{pos,pos};
        SendMessageW(edit,EM_EXSETSEL,0,LPARAM(&restored));
    }
#endif
    SendMessageW(edit,EM_STOPGROUPTYPING,0,0);
    return true;
}
} // namespace mori::win::rich
