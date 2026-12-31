#pragma once
#include "voice.h"
#include "voice_client.h"
#include "host.h"
#include <commctrl.h>
#include <richedit.h>

namespace mori::tsf {
// One popup per request. Button handlers record intent only. The processor
// consumes it on the owning STA, outside of window procedures and TSF locks.
class VoiceWindow {
    enum { Label=8101, Draft=8102, Original=8103, Choices=8104 };
    static LRESULT CALLBACK input(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR ref) {
        auto& self=*reinterpret_cast<VoiceWindow*>(ref);
        if (m==WM_IME_STARTCOMPOSITION) {self.composing=true;self.accept=false;}
        if (m==WM_IME_ENDCOMPOSITION) self.composing=false;
        if (m==WM_KEYDOWN && !self.composing) {
            if (w==VK_ESCAPE) {self.cancel=true;return 0;}
            if (w==VK_RETURN) {if (!(l&(1L<<30))) self.approve();return 0;}
            if (w==VK_F4) {self.choose=true;return 0;}
        }
        if (m==WM_CHAR && !self.composing && (w==VK_RETURN || w==VK_ESCAPE)) return 0;
        return DefSubclassProc(h,m,w,l);
    }
    static INT_PTR CALLBACK dialog(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
        if (msg==WM_INITDIALOG) {
            SetWindowLongPtrW(hwnd,DWLP_USER,l);
            return FALSE; // Never move focus to the popup during capture.
        }
        auto* self=reinterpret_cast<VoiceWindow*>(GetWindowLongPtrW(hwnd,DWLP_USER));
        if (!self) return FALSE;
        if (msg==WM_NCDESTROY) {self->window=nullptr;self->cancel=true;return FALSE;}
        if (msg==WM_CLOSE) {self->cancel=true;return TRUE;}
        if (msg==WM_COMMAND && LOWORD(w)==Draft && HIWORD(w)==EN_CHANGE) self->accept=false;
        if (msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE && self->review && !self->transition)
            self->cancel=true;
        if (msg==WM_COMMAND && HIWORD(w)==BN_CLICKED) {
            if (LOWORD(w)==IDCANCEL) self->cancel=true;
            else if (LOWORD(w)==IDOK && self->review && !self->composing) self->approve();
            else if (LOWORD(w)==Original && self->review) {
                self->accept=false;
                SetDlgItemTextW(hwnd,Draft,self->raw.c_str());
            } else if (LOWORD(w)==Choices && self->review) {self->accept=false;self->choose=true;}
        }
        return FALSE;
    }
public:
    HWND window{},owner{},field{};
    win::WindowText target;
    voice::Client client;
    Text raw,formatted,approved;
    std::vector<voice::Hint> hints;
    bool stopped=false,review=false,cancel=false,accept=false,transition=false,composing=false,choose=false;
    ULONGLONG failedUntil=0;
    void close() {
        client.cancel();
        if (window && IsWindow(window)) {
            SetWindowLongPtrW(window,DWLP_USER,0);
            DestroyWindow(window);
        }
        window=nullptr;
        target={};raw.clear();formatted.clear();approved.clear();hints.clear();
    }
    ~VoiceWindow() {close();}
    bool owns(HWND h) const {return h && window && (h==window || IsChild(window,h));}
    void invalidText() {
        accept=false;
        SetDlgItemTextW(window,Label,L"Use one line of plain text · Enter inserts · Esc cancels");
    }
    bool open(const RECT& pos,bool toggle) {
        window=CreateDialogParamW(module,MAKEINTRESOURCEW(8100),owner,dialog,LPARAM(this));
        if (!window) return false;
        auto box=GetDlgItem(window,Draft);
        if (!box || !SetWindowSubclass(box,input,1,DWORD_PTR(this))) return false;
        SendMessageW(box,EM_SETLIMITTEXT,4096,0);
        for (int id:{int(Original),int(Choices),IDOK}) EnableWindow(GetDlgItem(window,id),FALSE);
        SetDlgItemTextW(window,Label,toggle ? L"Recording · Repeat the shortcut to stop · Esc cancels" :
                                           L"Recording · Release the shortcut to stop · Esc cancels");
        MONITORINFO mon{};mon.cbSize=sizeof(mon);
        RECT r{};
        if (!GetWindowRect(window,&r) || !GetMonitorInfoW(MonitorFromRect(&pos,MONITOR_DEFAULTTONEAREST),&mon)) return false;
        const auto& work=mon.rcWork;
        const auto x=std::max(work.left,std::min(pos.left,work.right-r.right+r.left));
        const auto y=std::max(work.top,std::min(pos.bottom+4,work.bottom-r.bottom+r.top));
        return SetWindowPos(window,HWND_TOP,x,y,0,0,SWP_NOSIZE|SWP_NOACTIVATE
#ifndef SHIFTLESS_VOICE_FIXTURE
            |SWP_SHOWWINDOW
#endif
            )!=FALSE;
    }
    void stop() {
        if (stopped || review || failedUntil) return;
        stopped=true;
        client.stop();
        SetDlgItemTextW(window,Label,L"Transcribing locally · Esc cancels");
    }
    void fail(const wchar_t* message) {
        client.cancel();
        SetDlgItemTextW(window,Label,L"Voice stopped");
        SetDlgItemTextW(window,Draft,message);
        failedUntil=GetTickCount64()+3000;
    }
    void partial(const Text& text) {
        if (!stopped && !review) SetDlgItemTextW(window,Draft,text.c_str());
    }
    void showPreview() {
        review=transition=true;
        SetDlgItemTextW(window,Label,hints.empty() ? L"Review · Enter inserts · Esc cancels" :
            L"Check the selected word · F4 for options · Enter inserts");
        SetDlgItemTextW(window,Draft,formatted.c_str());
        for (int id:{int(Original),int(Choices),IDOK}) EnableWindow(GetDlgItem(window,id),TRUE);
        auto box=GetDlgItem(window,Draft);
        SendMessageW(box,EM_SETREADONLY,FALSE,0);
#ifndef SHIFTLESS_VOICE_FIXTURE
        SetActiveWindow(window);
        SetFocus(box);
#endif
        if (!hints.empty()) SendMessageW(box,EM_SETSEL,hints.front().start,hints.front().start+hints.front().length);
        else SendMessageW(box,EM_SETSEL,-1,-1);
        transition=false;
    }
    Text value() const {
        wchar_t data[4098]{};
        auto n=GetDlgItemTextW(window,Draft,data,int(std::size(data)));
        return n<=4096 ? Text(data,n) : Text{};
    }
    void approve() noexcept {
        // Multiline edit controls can suppress EN_CHANGE on WM_SETTEXT.
        // Capture the actual approved revision even in that case.
        try {approved=value();accept=true;}
        catch (...) {cancel=true;accept=false;}
    }
    void choices(const voice::Profile& profile,Mode mode) {
        choose=false;
        auto box=GetDlgItem(window,Draft);
        auto all=value();
        DWORD from=0,to=0;
        SendMessageW(box,EM_GETSEL,WPARAM(&from),LPARAM(&to));
        if (to<from || to>all.size()) return;
        if (from==to) {from=0;to=DWORD(all.size());}
        auto word=View(all).substr(from,to-from);
        std::vector<Text> items;
        auto add=[&](const Text& item) {
            if (!item.empty() && item!=word && items.size()<9 &&
                std::find(items.begin(),items.end(),item)==items.end()) items.push_back(item);
        };
        for (const auto& h:voice::remapHints(formatted,all,hints))
            if (h.start==from && h.length==to-from) add(h.alternative);
        for (const auto& h:voice::ambiguities(all,target.view(),mode,&profile))
            if (h.start==from && h.length==to-from) for (const auto& s:h.choices) add(s);
        for (auto& s:profile.suggest(word,mode)) add(s);
        for (auto& s:voice::identifiers(word,target.view(),&profile)) add(s);
        for (auto& s:voice::spellings(word)) add(s);
        if (items.empty()) return;
        HMENU menu=CreatePopupMenu();
        if (!menu) return;
        for (size_t i=0;i<items.size();++i) {
            auto label=L"&"+std::to_wstring(i+1)+L"    ";
            for (auto c:items[i]) {if (c==L'&') label+=L'&';label+=c;}
            AppendMenuW(menu,MF_STRING,i+1,label.c_str());
        }
        RECT r{};
        GetWindowRect(box,&r);
        const auto id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,r.left,r.bottom,0,window,nullptr);
        DestroyMenu(menu);
        if (cancel || id<1 || size_t(id)>items.size() || !IsWindow(window) || all!=value() ||
            all.size()-(to-from)+items[id-1].size()>4096) return;
        SetFocus(box);
        SendMessageW(box,EM_SETSEL,from,to);
        SendMessageW(box,EM_REPLACESEL,TRUE,LPARAM(items[id-1].c_str()));
    }
};
} // namespace mori::tsf
