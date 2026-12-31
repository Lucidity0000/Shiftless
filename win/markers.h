#pragma once
#include "boundary.h"
#include <windows.h>
#include <richedit.h>
#include <algorithm>

namespace mori::win {
// Paint after RichEdit without changing formatting, selection or undo.
inline void underline(HWND editor,HDC dc,const assist::ReviewPreview& preview,uint64_t position) {
    const auto first=LONG(position-1-preview.trailing-preview.job.original.size());
    const int saved=SaveDC(dc);
    if (!saved) return;
    RECT clip{};
    SendMessageW(editor,EM_GETRECT,0,LPARAM(&clip));
    IntersectClipRect(dc,clip.left,clip.top,clip.right,clip.bottom);
    if (auto font=SendMessageW(editor,WM_GETFONT,0,0)) SelectObject(dc,HFONT(font));
    TEXTMETRICW tm{};
    GetTextMetricsW(dc,&tm);
    auto pen=CreatePen(PS_DOT,1,RGB(191,72,35));
    SelectObject(dc,pen);SetBkMode(dc,TRANSPARENT);
    auto locate=[&](LONG offset){
        POINTL pt{};
        SendMessageW(editor,EM_POSFROMCHAR,WPARAM(&pt),offset);
        return pt;
    };
    for (const auto& change:preview.proposal.changes) {
        const auto start=first+LONG(change.start);
        auto p=locate(start);
        const auto last=start+LONG(change.length);
        for (auto i=start;i<=last;++i) {
            if (i<last && locate(i+1).y==p.y) continue;
            auto end=locate(i);
            const auto y=p.y+tm.tmAscent+2;
            MoveToEx(dc,p.x,y,nullptr);
            LineTo(dc,std::max(p.x+6,end.x),y);
            if (i<last) p=locate(i+1);
        }
    }
    RestoreDC(dc,saved);
    DeleteObject(pen);
}
}
