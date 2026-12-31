#include "app.h"
#include "pad_alias.h"
#include <commctrl.h>

namespace mori::play {
bool App::voiceAllowed() {
    return initialized && page==Editor && states[room].voiceReady && live().allowed() &&
           !live().changing_ && live().options().mode!=Mode::incognito && !live().panel().expanded;
}

void App::initVoice(int i) {
    auto& state=states[i];
    auto& voice=state.speech;
    auto edit=state.host->hwnd();
    voice.init(window,edit,testing);
    // The Playground draws its own buttons. Keep the shared controller's
    // controls as popup anchors and use its native editable preview directly.
    if (voice.button) ShowWindow(voice.button,SW_HIDE);
    if (!voice.button || !voice.choices || !voice.insert || !voice.preview) return;
    SendMessageW(voice.preview,EM_SETEVENTMASK,0,ENM_CHANGE);
    SendMessageW(voice.preview,EM_SETBKGNDCOLOR,0,rgb(white));
    state.voiceReady=SetWindowSubclass(edit,voiceProc,i,DWORD_PTR(this)) &&
                     SetWindowSubclass(voice.preview,voiceProc,i,DWORD_PTR(this));
}

void App::resetVoice(int i) {
    auto& voice=states[i].speech;
    voice.cancel();
    voice.resetUndo();
    voice.profile={};
    voice.profile.setApplication(L"shiftlessplayground.exe");
}

void App::voiceLayout() {
    if (!states[room].voiceReady) return;
    auto& voice=speech();
    const int top=editorBottom+10;
    auto move=[&](HWND hwnd,Box box) {
        const auto r=fonts.rect(box);
        SetWindowPos(hwnd,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
    };
    move(voice.choices,{mx+mw-189,top,93,32});
    move(voice.preview,{mx+12,top+48,mw-24,h-pad-top-93});
    SendMessageW(voice.preview,WM_SETFONT,WPARAM(fonts.get(18)),TRUE);
    ShowWindow(voice.choices,SW_HIDE);
    ShowWindow(voice.insert,SW_HIDE);
}

void App::drawVoice(Canvas& canvas,int top) {
    auto& voice=speech();
    const int right=mx+mw;
    const bool review=voice.reviewing();
    const auto color=voice.recording() ? red : teal;
    canvas.box({mx+1,top+12,9,9},5,color);
    canvas.label({mx+16,top,mw-289,32},review ? L"Edit preview" :
                 voice.recording() ? L"Recording" : L"Processing",15,color,600);
    if (review) {
        button(canvas,{right-277,top,83,32},VoiceDiscard,L"Cancel",Icon::close,false,true);
        button(canvas,{right-189,top,93,32},VoiceChoices,L"Choices",Icon::down);
        button(canvas,{right-90,top,90,32},VoiceInsert,L"Insert",Icon::check,true);
    } else {
        button(canvas,{right-179,top,83,32},VoiceDiscard,L"Cancel",Icon::close,false,true);
        if (voice.recording()) button(canvas,{right-90,top,90,32},VoiceStop,L"Stop",Icon::pause,true);
    }
    Box box{mx,top+37,mw,h-pad-top-37};
    canvas.box(box,10,white,fine);
    if (!review) canvas.label({mx+14,top+46,mw-28,box.h-51},voice.status(),17,ink,400,DT_WORDBREAK);
    canvas.label({mx+12,box.bottom()-40,mw-24,37},voice.help(),12,sub,500,DT_WORDBREAK);
}

void App::voiceCommand(int id,bool hold) {
    auto& voice=speech();
    auto& host=live();
    if (!voiceAllowed()) {voice.cancel();return;}
    if (id==VoiceDiscard) {
        if (voice.back()) voiceLayout();
        else {voice.cancel();focus();host.refresh();}
    } else if (id==VoiceStop) voice.stop();
    else if (id==VoiceChoices) {voice.menu();voiceLayout();}
    else if (id==VoiceInsert) {
        if (!voice.reviewing() || states[room].previewComposing) return;
        host.changing_=true;
        const bool applied=voice.commit();
        host.changing_=false;
        host.blur();host.refresh();
        if (!applied) message(L"Preview discarded. Check the selection and document length.");
    } else if (!voice.active()) {
        closeDesk();
        focus();
        if (id==VoiceSetup) {
            if (!voice.instructionTarget()) return;
            win::VoiceWords settings{voice.profile,host.snapshot().selected};
            if (settings.manage(window,voice.profile)) message(L"Updated voice settings for this environment.");
            return;
        }
        if (auto error=voice.start(hold,id==VoiceSpell); !error.empty()) {
            message(Text(error));
            return;
        }
        host.blur();
    }
    repaint();
}

void App::voiceTick() {
    auto& voice=speech();
    if (!voiceAllowed()) {voice.cancel();return;}
    CHARRANGE range{};
    SendMessageW(live().hwnd(),EM_EXGETSEL,0,LPARAM(&range));
    const bool review=voice.reviewing();
    if (auto error=voice.poll(live().session_,range);!error.empty()) message(std::move(error));
    if (voice.autoInsert()) voiceCommand(VoiceInsert);
    else if (voice.reviewing() && !review) voiceLayout();
}

bool App::voiceKey(const MSG& m) {
    if (m.message!=WM_KEYDOWN && m.message!=WM_SYSKEYDOWN && m.message!=WM_KEYUP) return false;
    // A long Enter can repeat in the original field after focus moves there.
    if (m.wParam==VK_RETURN) {
        if (m.message==WM_KEYUP || !(m.lParam&(1L<<30))) voiceEnter=false;
        if (voiceEnter) return true;
    }
    auto& voice=speech();
    const bool ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
    const bool inEditor=m.hwnd==live().hwnd();
    const bool shortcut=m.wParam==voice.profile.shortcut && voice.profile.shortcutEnabled;
    if (m.message==WM_KEYUP) {
        if (!voice.holding() || !shortcut) return false;
        voiceCommand(VoiceStop);return true;
    }
    if (inEditor && m.message==WM_KEYDOWN && shift && GetKeyState(VK_MENU)>=0 &&
        GetKeyState(VK_LWIN)>=0 && GetKeyState(VK_RWIN)>=0 && voiceAllowed()) {
        if (shortcut && ctrl) {
            if (!(m.lParam&(1L<<30))) {
                if (!voice.active()) voiceCommand(VoiceStart,!voice.profile.toggleShortcut);
                else if (voice.recording() && voice.profile.toggleShortcut) voiceCommand(VoiceStop);
            }
            return true;
        }
        if (!voice.active() && m.wParam==VK_F2) {
            if (!(m.lParam&(1L<<30))) voiceCommand(ctrl ? VoiceSpell : VoiceSetup);
            return true;
        }
    }
    if (!voice.active() || states[room].previewComposing || (!inEditor && !voice.contains(m.hwnd))) return false;
    if (m.wParam==VK_ESCAPE) {voiceCommand(VoiceDiscard);return true;}
    if (voice.reviewing()) {
        if (m.wParam==VK_RETURN) {voiceEnter=true;voiceCommand(VoiceInsert);return true;}
        if (m.message==WM_SYSKEYDOWN && m.wParam==VK_DOWN) {voiceCommand(VoiceChoices);return true;}
        if (m.message==WM_KEYDOWN && m.wParam==VK_F4 && !ctrl) {voice.nextAmbiguity(shift);return true;}
    }
    if (inEditor && m.wParam!=VK_SHIFT && m.wParam!=VK_CONTROL && m.wParam!=VK_MENU) {
        if (voice.holding() && shortcut) return true;
        voice.cancel();
    }
    return false;
}

// Invalidate at the original event, even if the user restores the previous
// position or text before another helper result reaches the message loop.
LRESULT CALLBACK App::voiceProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
    auto& app=*reinterpret_cast<App*>(data);
    auto& state=app.states[id];
    auto& voice=state.speech;
    const bool preview=hwnd==voice.preview;
    if (preview) {
        if (msg==WM_IME_STARTCOMPOSITION) state.previewComposing=true;
        if (msg==WM_IME_ENDCOMPOSITION || msg==WM_KILLFOCUS) state.previewComposing=false;
    }
    if (voice.active()) {
        if (msg==WM_KILLFOCUS && !voice.contains(HWND(w)) &&
            !(voice.recording() && HWND(w)==state.host->hwnd())) voice.cancel();
        if (!preview) switch (msg) {
        case WM_CHAR:case WM_IME_STARTCOMPOSITION:case WM_SETTEXT:case EM_SETTEXTEX:
        case WM_PASTE:case WM_CUT:case WM_CLEAR:case WM_UNDO:case EM_UNDO:case EM_REDO:
        case EM_REPLACESEL:case EM_SETREADONLY:case EM_SETPASSWORDCHAR:case EM_SETOPTIONS:
        case EM_SETCHARFORMAT:case WM_STYLECHANGED:case WM_ENABLE:voice.cancel();break;
        }
    }
    if (msg==WM_NCDESTROY) RemoveWindowSubclass(hwnd,voiceProc,id);
    if (!preview && (msg==EM_EMPTYUNDOBUFFER || msg==WM_SETTEXT)) voice.resetUndo();
    const bool undo=!preview && id==UINT_PTR(app.room) && !voice.contributions.empty() &&
        app.voiceAllowed() && voice.beforeUndo(msg,w);
    const auto result=DefSubclassProc(hwnd,msg,w,l);
    if (undo && app.voiceAllowed()) voice.afterUndo();
    return result;
}
} // namespace mori::play
