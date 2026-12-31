#pragma once
#include "mori.h"
namespace mori {
// Reference host for replay and tests. A real host keeps the document itself.
struct Buffer {
    Session session;
    Text before, selected, after;
    Policy policy;
    explicit Buffer(const Lexicon& lex) : session(lex) {}
    Context context() const { return Context{before,selected,after,policy,before.size()+1}.bounded(); }
    const Panel& panel() {return session.observe(context());}
    void insert(View value) {
        // RichEdit preserves the final selected paragraph mark for a
        // single typed character. Deleting the selection first joins lines.
        if (value.size()==1 && value!=L"\n" && selected.ends_with(L'\n')) after.insert(0,1,L'\n');
        before+=value;
        selected.clear();
    }
    void erasePrevious() {
        if (!selected.empty()) {selected.clear();return;}
        if (before.empty()) return;
        const auto ch=before.back();
        before.pop_back();
        if (ch>=0xdc00 && ch<=0xdfff && !before.empty() &&
            before.back()>=0xd800 && before.back()<=0xdbff) before.pop_back();
    }
    bool press(Event event) {
        const Edit e=session.press(context(),event);
        if (e.write) {
            before.resize(before.size()-e.before);
            before+=e.text.substr(0,e.text.size()-e.back);
            selected.clear();
            after=e.text.substr(e.text.size()-e.back)+after.substr(e.after);
        } else if (e.stepOver) {
            before+=after.at(0);
            after.erase(0,1);
        } else if (!e.handled && event.key==Key::character) {
            insert(View(&event.ch,1));
        } else if (!e.handled && event.key==Key::backspace) erasePrevious();
        return e.handled;
    }
    bool press(Key key) {return press({key,0});}
    void type(View text) {for (auto ch:text) press({Key::character,ch});}
    bool choose(View value) {
        if (!panel().expanded && !press(Key::next)) return false;
        for (size_t i=0;i<panel().choices.size();++i) {
            if (panel().choices[panel().cursor].text==value) return press(Key::accept);
            press(Key::next);
        }
        return false;
    }
};
}
