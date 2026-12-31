#pragma once
#define IDD_VOICE_WORDS 4500
#define IDC_ALIASES 4501
#define IDC_SPOKEN 4502
#define IDC_SPELLING 4503
#define IDC_VOICE_MODE 4504
#define IDC_ALIAS_SAVE 4505
#define IDC_ALIAS_REMOVE 4506
#define IDC_ALIAS_CLEAR 4507
#define IDC_VOICE_LEARN 4508
#define IDC_CORRECTIONS 4509
#define IDC_CORRECTION_REMOVE 4510
#define IDC_CORRECTION_CLEAR 4511
#define IDC_VOICE_STATUS 4512
#define IDC_ALIAS_APP 4513
#define IDC_VOICE_PACK 4514
#define IDC_VOICE_SHORTCUT 4515
#define IDC_VOICE_CONTEXT 4516
#define IDC_VOICE_NUMBERS 4517
#define IDC_VOICE_FILLERS 4518
#define IDC_VOICE_RELEASE 4519

#ifndef RC_INVOKED
#include "voice.h"
#include "voice_client.h"
#include <windows.h>

namespace mori::win {
// Work on a draft. Closing with Cancel discards list edits and opt-in changes.
struct VoiceWords {
    voice::Profile draft;
    Text selected;
    HWND window{};
    std::vector<Text> packs{};
    static constexpr const wchar_t* modes[]={L"All modes",L"Writing",L"Chat",L"Code (choices only)"};
    LRESULT send(int id,UINT msg,WPARAM w=0,LPARAM l=0) {
        return SendDlgItemMessageW(window,id,msg,w,l);
    }
    Text get(int id) {
        wchar_t text[257]{};
        GetDlgItemTextW(window,id,text,int(std::size(text)));
        return text;
    }
    void refresh() {
        send(IDC_ALIASES,LB_RESETCONTENT);
        for (const auto& alias:draft.aliases()) {
            auto row=alias.spoken+L"   →   "+alias.literal+L"     ·     "+modes[alias.mode ? int(*alias.mode)+1 : 0]+
                L"     ·     "+(alias.app.empty() ? L"All applications" : alias.app);
            send(IDC_ALIASES,LB_ADDSTRING,0,LPARAM(row.c_str()));
        }
        send(IDC_CORRECTIONS,LB_RESETCONTENT);
        for (const auto& p:draft.preferences()) {
            auto row=p.original+L"   →   "+p.correction+L"     ·     "+modes[int(p.mode)+1]+L"     × "+
                std::to_wstring(p.count)+L"     ·     "+p.app;
            send(IDC_CORRECTIONS,LB_ADDSTRING,0,LPARAM(row.c_str()));
        }
        SetDlgItemTextW(window,IDC_VOICE_STATUS,draft.application()==L"shiftlessplayground.exe" ?
            L"Changes stay in this Playground environment." :
            L"Saving aliases and corrections also requires Save words and rankings on this PC.");
    }
    void init() {
        packs=voice::packs();
        int active=-1;
        for (size_t i=0;i<packs.size();++i) {
            send(IDC_VOICE_PACK,CB_ADDSTRING,0,LPARAM(packs[i].empty() ? L"Default pack" : packs[i].c_str()));
            if (packs[i]==draft.pack) active=int(i);
        }
        if (active<0) {
            active=int(packs.size());
            const auto label=(draft.pack.empty() ? Text(L"Default pack") : draft.pack)+L" (not installed)";
            send(IDC_VOICE_PACK,CB_ADDSTRING,0,LPARAM(label.c_str()));
            packs.push_back(draft.pack);
        }
        send(IDC_VOICE_PACK,CB_SETCURSEL,active);
        send(IDC_VOICE_SHORTCUT,CB_ADDSTRING,0,LPARAM(L"Off"));
        int selectedKey=0;
        for (unsigned key='A';key<='Z';++key) if (voice::validShortcut(key)) {
            for (bool toggle:{false,true}) {
                Text label=toggle ? L"Toggle   Ctrl+Shift+" : L"Hold   Ctrl+Shift+";
                label+=wchar_t(key);
                auto index=send(IDC_VOICE_SHORTCUT,CB_ADDSTRING,0,LPARAM(label.c_str()));
                send(IDC_VOICE_SHORTCUT,CB_SETITEMDATA,index,key|(toggle ? 256 : 0));
                if (draft.shortcutEnabled && draft.shortcut==key && draft.toggleShortcut==toggle) selectedKey=int(index);
            }
        }
        send(IDC_VOICE_SHORTCUT,CB_SETCURSEL,selectedKey);
        CheckDlgButton(window,IDC_VOICE_CONTEXT,draft.context);
        CheckDlgButton(window,IDC_VOICE_NUMBERS,draft.numbers);
        CheckDlgButton(window,IDC_VOICE_FILLERS,draft.removeFillers);
        CheckDlgButton(window,IDC_VOICE_RELEASE,draft.insertOnRelease);
        for (auto mode:modes) send(IDC_VOICE_MODE,CB_ADDSTRING,0,LPARAM(mode));
        send(IDC_VOICE_MODE,CB_SETCURSEL,0);
        send(IDC_SPOKEN,EM_SETLIMITTEXT,256);
        send(IDC_SPELLING,EM_SETLIMITTEXT,256);
        send(IDC_ALIAS_APP,EM_SETLIMITTEXT,120);
        const auto split=selected.find(L'=');
        SetDlgItemTextW(window,IDC_SPOKEN,selected.substr(0,split).c_str());
        if (split!=Text::npos) SetDlgItemTextW(window,IDC_SPELLING,selected.substr(split+1).c_str());
        CheckDlgButton(window,IDC_VOICE_LEARN,draft.learning ? BST_CHECKED : BST_UNCHECKED);
        refresh();
    }
    void command(int id,int code) {
        if (id==IDOK || id==IDCANCEL) {
            const auto pack=size_t(send(IDC_VOICE_PACK,CB_GETCURSEL));
            if (pack<packs.size()) draft.pack=packs[pack];
            const auto shortcut=send(IDC_VOICE_SHORTCUT,CB_GETCURSEL);
            draft.shortcutEnabled=shortcut>0;
            if (draft.shortcutEnabled) {
                const auto data=send(IDC_VOICE_SHORTCUT,CB_GETITEMDATA,shortcut);
                draft.toggleShortcut=(data&256)!=0;
                draft.shortcut=unsigned(data&255);
            }
            draft.context=IsDlgButtonChecked(window,IDC_VOICE_CONTEXT)==BST_CHECKED;
            draft.numbers=IsDlgButtonChecked(window,IDC_VOICE_NUMBERS)==BST_CHECKED;
            draft.removeFillers=IsDlgButtonChecked(window,IDC_VOICE_FILLERS)==BST_CHECKED;
            draft.insertOnRelease=IsDlgButtonChecked(window,IDC_VOICE_RELEASE)==BST_CHECKED;
            draft.learning=IsDlgButtonChecked(window,IDC_VOICE_LEARN)==BST_CHECKED;
            EndDialog(window,id);
            return;
        }
        if (id==IDC_ALIASES && code==LBN_SELCHANGE) {
            const auto index=size_t(send(IDC_ALIASES,LB_GETCURSEL));
            if (index>=draft.aliases().size()) return;
            const auto& alias=draft.aliases()[index];
            SetDlgItemTextW(window,IDC_SPOKEN,alias.spoken.c_str());
            SetDlgItemTextW(window,IDC_SPELLING,alias.literal.c_str());
            SetDlgItemTextW(window,IDC_ALIAS_APP,alias.app.c_str());
            send(IDC_VOICE_MODE,CB_SETCURSEL,alias.mode ? int(*alias.mode)+1 : 0);
            return;
        }
        if (code!=BN_CLICKED) return;
        if (id==IDC_ALIAS_SAVE) {
            const auto index=send(IDC_VOICE_MODE,CB_GETCURSEL);
            std::optional<Mode> mode;
            if (index>0) mode=Mode(index-1);
            if (!draft.setAlias(get(IDC_SPOKEN),get(IDC_SPELLING),mode,get(IDC_ALIAS_APP))) {
                SetDlgItemTextW(window,IDC_VOICE_STATUS,L"Check both terms and the .exe name. Use up to 48 units per term and 128 entries.");
                return;
            }
        } else if (id==IDC_ALIAS_REMOVE) {
            const auto index=size_t(send(IDC_ALIASES,LB_GETCURSEL));
            if (index>=draft.aliases().size()) return;
            auto alias=draft.aliases()[index];
            draft.removeAlias(alias.spoken,alias.mode,alias.app);
        } else if (id==IDC_ALIAS_CLEAR) draft.clearAliases();
        else if (id==IDC_CORRECTION_REMOVE) draft.removeCorrection(size_t(send(IDC_CORRECTIONS,LB_GETCURSEL)));
        else if (id==IDC_CORRECTION_CLEAR) draft.clearCorrections();
        else return;
        refresh();
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        if (msg==WM_INITDIALOG) {
            auto self=reinterpret_cast<VoiceWords*>(l);
            SetWindowLongPtrW(h,DWLP_USER,l);
            self->window=h;
            self->init();
            return TRUE;
        }
        if (msg==WM_COMMAND) {
            if (auto self=reinterpret_cast<VoiceWords*>(GetWindowLongPtrW(h,DWLP_USER)))
                self->command(LOWORD(w),HIWORD(w));
            return TRUE;
        }
        if (msg==WM_CLOSE) {EndDialog(h,IDCANCEL);return TRUE;}
        return FALSE;
    }
    bool manage(HWND owner,voice::Profile& destination) {
        if (DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(IDD_VOICE_WORDS),owner,proc,
                            LPARAM(this))!=IDOK) return false;
        destination=std::move(draft);
        return true;
    }
};
} // namespace mori::win
#endif
