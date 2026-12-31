#pragma once
#include "mori.h"
#include <windows.h>
#if MORI_WITH_LLM
#include <richedit.h>
#endif

namespace mori::win {
// Selection notifications may arrive after a click or keystroke. Check
// the displayed snapshot before the host refreshes the session.
inline bool stalePreview(Event event,const Panel& panel,Context ctx) {
    const bool accepting=event.key==Key::tab || event.key==Key::accept || event.key==Key::pick ||
#if MORI_WITH_LLM
        event.key==Key::word ||
#endif
        (panel.expanded && event.key==Key::character && event.ch==L' ');
    return accepting && panel.stamp!=ctx.bounded().stamp();
}
// A separate preview cannot show a leading/trailing space against the
// surrounding text. Mark those spaces only in the UI, never in the edit.
inline Text completionText(const Panel& panel) {
    Text text=panel.ghost;
#if MORI_WITH_LLM
    if (panel.midLine && !text.empty()) {
        if (text.front()==L' ') text.front()=L'␣';
        if (text.back()==L' ') text.back()=L'␣';
    }
#endif
    return text;
}
#if MORI_WITH_LLM
inline bool editShortcut(WPARAM vk) {
    if (vk==VK_INSERT || vk==VK_DELETE) return GetKeyState(VK_SHIFT)<0;
    return (vk=='V' || vk=='X' || vk=='Y' || vk=='Z') &&
        GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_MENU)>=0;
}
inline bool externalEdit(UINT message,WPARAM key) {
    switch (message) {
    case WM_PASTE:case EM_PASTESPECIAL:case WM_CUT:case WM_CLEAR:
    case WM_UNDO:case EM_UNDO:case EM_REDO:case EM_REPLACESEL:case WM_SETTEXT:return true;
    case WM_KEYDOWN:return editShortcut(key);
    default:return false;
    }
}
#endif
// Only the host calls this after the policy gate. Avoid interfering with
// shortcuts, AltGr, Shift+Tab and navigation with a selection modifier.
inline std::optional<Key> commandKey(WPARAM vk,const Options& options) {
    constexpr Key commands[]={Key::reparse,Key::synonyms,Key::translate,Key::review};
    for (size_t i=0;i<options.shortcuts.size();++i)
        if (vk==options.shortcuts[i]) return commands[i];
    return {};
}
inline std::optional<Event> specialKey(WPARAM vk,const Panel& panel,const Options& options) {
    if (GetKeyState(VK_SHIFT)&0x8000) return {};
    if (panel.expanded && !panel.dismissed) {
        if (vk>='1' && vk<='9' && vk-'1'<panel.pageSize()) return Event{Key::pick,wchar_t(vk)};
        if (vk==VK_NEXT) return Event{Key::nextPage};
        if (vk==VK_PRIOR) return Event{Key::previousPage};
    }
    if (auto key=commandKey(vk,options)) return Event{*key};
    switch (vk) {
        case VK_BACK: return Event{Key::backspace};
        case VK_ESCAPE: return Event{Key::cancel};
        case VK_TAB: return Event{Key::tab};
#if MORI_WITH_LLM
        case VK_RIGHT: if (panel.canTakeWord()) return Event{Key::word};return {};
#endif
        case VK_RETURN: return Event{Key::accept};
        case VK_DOWN: return Event{Key::next};
        case VK_UP: return Event{Key::previous};
        default: return {};
    }
}
inline bool shortcut() {
    return (GetKeyState(VK_CONTROL) | GetKeyState(VK_MENU) | GetKeyState(VK_LWIN) |
            GetKeyState(VK_RWIN)) & 0x8000;
}
inline bool relevant(wchar_t c) {
    return c && View(L" .,!?;:，、；：。！？()[]{}\"'<>").find(c)!=View::npos;
}
struct WindowText {
    Text left, selected, right;
    uint64_t position = 0;
    Context view() const { return {left,selected,right,{},position}; }
};
} // namespace mori::win
