#pragma once
#include "rich_edit.h"
#include "voice.h"
#include "voice_client.h"
#include "writing.h"
#include <deque>

namespace mori::win {
// Pad owns the only editor this request may write. Every request uses a
// separate client stream. A dismissed preview never returns to recording.
class PadVoice {
    enum class Phase { idle, recording, processing, preview };
    Phase phase=Phase::idle;
    HWND owner{},editor{};
    bool testing=false,spell=false,held=false,release=false,fallback=false;
    WindowText target;
    CHARRANGE originalRange{};
    voice::Client client;
    Text original,partial,formattedBeforeEdit,annotated,notice;
    std::vector<voice::Hint> hints;
    struct Respell { CHARRANGE range; Text prior; };
    std::optional<Respell> respelling;
    Mode mode{};
    static constexpr LONG limit=4096;

    bool writable() const {
        if (!IsWindowEnabled(editor) || GetWindowLongPtrW(editor,GWL_STYLE)&(ES_PASSWORD|ES_READONLY) ||
            SendMessageW(editor,EM_GETPASSWORDCHAR,0,0)) return false;
        CHARFORMAT2W format{};
        format.cbSize=sizeof(format);
        SendMessageW(editor,EM_GETCHARFORMAT,SCF_SELECTION,LPARAM(&format));
        return (format.dwMask&CFM_PROTECTED) && !(format.dwEffects&CFE_PROTECTED);
    }
    static bool valid(View text) {
        if (text.size()>limit || text.find_first_not_of(L" \t\r\n　")==View::npos) return false;
        for (size_t i=0;i<text.size();++i) {
            const auto c=text[i];
            if ((c<32 && c!=L'\t' && c!=L'\r' && c!=L'\n') || (c>=0x7f && c<=0x9f) ||
                (c>=0x2028 && c<=0x202e) || (c>=0x2066 && c<=0x2069) || c>=0xfffc) return false;
            if (IS_HIGH_SURROGATE(c)) {
                ++i;
                if (i>=text.size() || !IS_LOW_SURROGATE(text[i])) return false;
            } else if (IS_LOW_SURROGATE(c)) return false;
        }
        return true;
    }
    void change(Phase next) {
        phase=next;
        SetWindowTextW(button,caption());
        InvalidateRect(button,nullptr,FALSE);
        InvalidateRect(owner,nullptr,FALSE);
    }
    Text draft() const {
        Text text(limit+2,0);
        TEXTRANGEW range{{0,limit+1},text.data()};
        const auto size=SendMessageW(preview,EM_GETTEXTRANGE,0,LPARAM(&range));
        if (size<=0 || size>limit) return {};
        text.resize(size_t(size));
        return text;
    }
    void mark(size_t start,size_t length) {
        SetFocus(preview);
        SendMessageW(preview,EM_SETSEL,start,start+length);
        SendMessageW(preview,EM_SCROLLCARET,0,0);
    }
    bool plain(View value) const {
        if (mode==Mode::code || spell || !target.selected.empty() || technical(target.view()) ||
            value.find_first_of(L"0123456789_@/\\#=\r\n")!=View::npos || technical({value,{},{}}) ||
            !voice::ambiguities(value,target.view(),mode,&profile).empty()) return false;
        for (size_t i=1;i<value.size();++i)
            if (value[i-1]>=L'a' && value[i-1]<=L'z' && value[i]>=L'A' && value[i]<=L'Z') return false;
        return true;
    }
    std::vector<voice::Ambiguity> spans(View text) const {
        std::vector<voice::Ambiguity> result;
        for (const auto& hint:hints) {
            if (!hint.length || hint.start>text.size() || hint.length>text.size()-hint.start) continue;
            result.push_back({hint.start,hint.length,{hint.alternative,Text(text.substr(hint.start,hint.length))}});
        }
        if (!spell) for (auto& span:voice::ambiguities(text,target.view(),mode,&profile)) {
            auto same=std::find_if(result.begin(),result.end(),[&](const auto& other){
                return other.start==span.start && other.length==span.length;
            });
            if (same==result.end()) result.push_back(std::move(span));
            else same->choices.insert(same->choices.end(),span.choices.begin(),span.choices.end());
        }
        std::stable_sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.start<b.start;});
        return result;
    }
    bool checkStamp(CHARRANGE r,uint64_t expected) const {
        if (!writable()) return false;
        const LONG first=std::max<LONG>(0,r.cpMin-LONG(LeftLimit));
        wchar_t buffer[LeftLimit+SelectionLimit+RightLimit+1]{};
        TEXTRANGEW region{{first,r.cpMax+LONG(RightLimit)},buffer};
        const auto n=SendMessageW(editor,EM_GETTEXTRANGE,0,LPARAM(&region));
        if (n<r.cpMax-first || n>=LONG(std::size(buffer))) return false;
        const View value(buffer,size_t(n));
        const Context actual{value.substr(0,r.cpMin-first),value.substr(r.cpMin-first,r.cpMax-r.cpMin),
                             value.substr(r.cpMax-first),{},uint64_t(r.cpMin)+1};
        return actual.stamp()==expected;
    }
public:
    voice::Profile profile;
    std::vector<Text> confirmed;
    // No transcript history. Match each native undo with two fingerprints.
    struct Undo {
        CHARRANGE before,after;
        uint64_t beforeStamp,afterStamp;
    };
    std::deque<Undo> contributions;
    void resetUndo() {contributions.clear();profile.resetUndo();}
    bool beforeUndo(UINT msg,WPARAM w) const {
        if (contributions.empty() || active()) return false;
        const auto& last=contributions.back();
        return (msg==EM_UNDO || msg==WM_UNDO || (msg==WM_CHAR && w==26) ||
                (msg==WM_KEYDOWN && w=='Z' && GetKeyState(VK_CONTROL)<0)) &&
               checkStamp(last.after,last.afterStamp);
    }
    void afterUndo() {
        if (contributions.empty()) return;
        const auto& last=contributions.back();
        if (checkStamp(last.before,last.beforeStamp)) {
            profile.undo();
            contributions.pop_back();
        }
    }
    enum : int { Button=104,Insert,Choices,Preview,Timer=2 };
    HWND button{},insert{},choices{},preview{};
    void init(HWND parent,HWND edit,bool test) {
        owner=parent;editor=edit;testing=test;
        auto create=[&](int id,const wchar_t* title) {
            return CreateWindowExW(0,L"BUTTON",title,WS_CHILD|BS_OWNERDRAW,
                                   0,0,1,1,owner,HMENU(INT_PTR(id)),nullptr,nullptr);
        };
        button=create(Button,caption());
        insert=create(Insert,L"Insert");
        choices=create(Choices,L"Choices");
        preview=CreateWindowExW(0,MSFTEDIT_CLASS,L"",WS_CHILD|ES_MULTILINE|ES_AUTOVSCROLL|
            ES_NOHIDESEL|WS_VSCROLL,0,0,1,1,owner,HMENU(Preview),nullptr,nullptr);
        SendMessageW(preview,EM_SETTEXTMODE,TM_PLAINTEXT,0);
        SendMessageW(preview,EM_EXLIMITTEXT,0,limit);
        if (preview && insert && choices) ShowWindow(button,SW_SHOWNA);
    }
    bool active() const {return phase!=Phase::idle;}
    bool instructionTarget() const {return !active() && writable();}
    bool recording() const {return phase==Phase::recording;}
    bool reviewing() const {return phase==Phase::preview;}
    bool holding() const {return recording() && held;}
    bool autoInsert() const {return reviewing() && release;}
    bool spelling() const {return spell || respelling.has_value();}
    bool contains(HWND hwnd) const {
        return hwnd && (hwnd==button || hwnd==preview || hwnd==choices || hwnd==insert);
    }
    const wchar_t* caption() const {return !active() ? L"Voice" : recording() ? L"Stop" : L"Cancel";}
    Text status() const {
        Text text=recording() ? (spelling() ? L"Listening for letters" : L"Recording") : L"Transcribing locally…";
        if (fallback) text+=L"    ·    Using default pack";
        if (!partial.empty()) text+=L"    ·    "+partial;
        return text;
    }
    Text help() const {
        if (reviewing()) {
            if (!notice.empty()) return notice;
            const auto value=draft();
            Text label=L"Enter   Insert      Esc   Cancel      Alt+↓   Choices";
            if (fallback) label=L"Default pack used      "+label;
            if (!hints.empty()) label+=L"      F4 / Shift+F4   Check "+std::to_wstring(hints.size())+L" uncertain";
            else if (!spell && mode!=Mode::code) label+=L"      F4 / Shift+F4   Homophones";
            if (value.starts_with(L" ")) label+=L"      ␣ Leading space";
            if (value.ends_with(L" ")) label+=L"      Trailing space ␣";
            return label;
        }
        if (respelling) return L"Spell the selection      Click Stop to review      Esc   Restore preview";
        if (!recording()) return L"Esc   Cancel      You can also resume typing to discard this request.";
        Text end=profile.insertOnRelease && !spelling() ? L" to finish" : L" to review";
        return (holding() ? L"Release "+Text(1,wchar_t(profile.shortcut)) : L"Click Stop")+end+L"      Esc   Cancel";
    }
    bool matches(CHARRANGE r) const {
        return r.cpMin==originalRange.cpMin && r.cpMax==originalRange.cpMax;
    }
    bool current(bool checkPermission=true,HWND dialog=nullptr) const {
        if (!active() || !writable()) return false;
        if (testing) return true;
        const auto focus=GetFocus();
        const auto front=GetForegroundWindow();
        const bool focused=(front==owner && (focus==editor || contains(focus))) ||
            (dialog && front==dialog && (focus==dialog || IsChild(dialog,focus)));
        return focused && !IsIconic(owner) && (!checkPermission || voice::permitted());
    }
    void cancel() {
        if (!active()) return;
        const bool visible=reviewing() || respelling.has_value();
        phase=Phase::idle;
        KillTimer(owner,Timer);
        client.cancel();
        target={};original={};partial={};formattedBeforeEdit={};annotated={};hints.clear();
        confirmed.clear();
        notice.clear();respelling.reset();release=false;fallback=false;
        if (visible) {
            for (auto hwnd:{preview,insert,choices}) ShowWindow(hwnd,SW_HIDE);
            SetWindowTextW(preview,L"");
            SendMessageW(preview,EM_EMPTYUNDOBUFFER,0,0);
        }
        change(Phase::idle);
    }
    // Caller checks the editor mode, pending composition and open choices.
    View start(bool hold,bool letters) {
        if (active() || !button || !preview || !insert || !choices || !writable() ||
            (!testing && (GetFocus()!=editor || GetForegroundWindow()!=owner || IsIconic(owner))))
            return L"Voice needs an editable selection.";
        if (!testing && !voice::permitted()) return L"Microphone access is off in Windows privacy settings.";
        WindowText anchor;
        if (!rich::snapshot(editor,anchor) ||
            (!anchor.left.empty() && IS_HIGH_SURROGATE(anchor.left.back())) ||
            (!anchor.right.empty() && IS_LOW_SURROGATE(anchor.right.front())))
            return L"Select up to 256 UTF-16 units without splitting a character.";
        if (!SetTimer(owner,Timer,30,nullptr)) return L"Voice is unavailable. Try again.";
        if (!testing && !client.start(nullptr,profile.pack)) {
            // Never silently switch to an arbitrary named model, or retry
            // after capture. An absent named pack can use an installed
            // default for this one request, always with visible review.
            const auto installed=voice::packs();
            if (profile.pack.empty() || !voice::validPack(profile.pack) ||
                std::find(installed.begin(),installed.end(),profile.pack)!=installed.end() ||
                std::find(installed.begin(),installed.end(),Text{})==installed.end() || !client.start()) {
                KillTimer(owner,Timer);
                return L"Voice unavailable. Choose an installed speech pack in Voice settings.";
            }
            fallback=true;
        }
        SendMessageW(editor,EM_EXGETSEL,0,LPARAM(&originalRange));
        target=std::move(anchor);held=hold;spell=letters;
        change(Phase::recording);
        return {};
    }
    void stop() {
        if (!recording()) return;
        if (!testing) client.stop();
        change(Phase::processing);
    }
    void edited() {
        if (respelling) {cancel();return;}
        if (!reviewing()) return;
        release=false;notice.clear();
        if (hints.empty()) return;
        const auto text=draft();
        hints=voice::remapHints(annotated,text,hints);
        annotated=hints.empty() ? Text{} : text;
    }
    // A spelling correction is a second capture targeting this revision
    // of the preview only. Keep the original control and its undo buffer.
    bool respell() {
        if (!reviewing() || !current()) return false;
        CHARRANGE r{};
        SendMessageW(preview,EM_EXGETSEL,0,LPARAM(&r));
        auto text=draft();
        if (r.cpMax==LONG(text.size())+1) --r.cpMax;
        if (r.cpMin<0 || r.cpMin>=r.cpMax || r.cpMax>LONG(text.size()) || r.cpMax-r.cpMin>LONG(ReadingLimit))
            return false;
        if (!testing && !client.start(nullptr,fallback ? View{} : View(profile.pack))) {
            notice=L"Check microphone access and the speech pack. Your preview is unchanged.";
            InvalidateRect(owner,nullptr,FALSE);return false;
        }
        respelling=Respell{r,std::move(text)};
        release=false;notice.clear();
        change(Phase::recording);
        SetFocus(button);
        for (auto hwnd:{preview,insert,choices}) ShowWindow(hwnd,SW_HIDE);
        SetFocus(editor);
        if (!SetTimer(owner,Timer,30,nullptr)) {back();return false;}
        return true;
    }
    bool back() {
        if (!respelling || !current()) return false;
        client.cancel();partial.clear();
        const auto r=respelling->range;
        respelling.reset();
        change(Phase::preview);
        if (!SetTimer(owner,Timer,250,nullptr)) {cancel();return false;}
        for (auto hwnd:{preview,insert,choices}) ShowWindow(hwnd,SW_SHOWNA);
        mark(r.cpMin,r.cpMax-r.cpMin);
        return true;
    }
    // Deterministic tests inject results here without starting the helper.
    Text receive(const Session& session,voice::Kind kind,View text,View language={},
                 const std::vector<voice::Hint>& reported={}) {
        if (!active() || reviewing()) return {};
        if (kind==voice::Kind::partial) {
            if (recording() && valid(text)) {
                partial=text;
                InvalidateRect(owner,nullptr,FALSE);
            }
            return {};
        }
        if (respelling) {
            const auto r=respelling->range;
            const auto all=draft();
            if (all!=respelling->prior || !back()) {cancel();return {};}
            auto letters=kind==voice::Kind::final ? voice::spellings(text) : std::vector<Text>{};
            if (letters.empty() || letters.front().size()+all.size()-(r.cpMax-r.cpMin)>limit) {
                notice=L"Could not spell this selection. Your previous preview is unchanged.";return {};
            }
            const auto& word=letters.front();
            SendMessageW(preview,EM_REPLACESEL,TRUE,LPARAM(word.c_str()));
            mark(r.cpMin,word.size());
            confirmed.push_back(word);
            return {};
        }
        if (kind==voice::Kind::error) {
            cancel();
            return Text(text);
        }
        Text formatted;
        if (valid(text)) {
            if (spell) formatted=voice::formatSpelling(text,target.view(),session.options());
            else {
                formatted=voice::format(text,language,target.view(),session.options(),session.vocabulary(),&profile);
            }
        }
        if (!valid(formatted)) {
            cancel();
            return L"No usable speech was recognized. Nothing changed.";
        }
        original=text;partial.clear();
        if (spell) confirmed.push_back(formatted);
        mode=session.options().mode;
        const bool direct=profile.insertOnRelease && !fallback && phase==Phase::processing &&
            reported.empty() && plain(formatted);
        if (profile.learning && session.options().learning() && !spell) formattedBeforeEdit=formatted;
        change(Phase::preview);
        if (!SetTimer(owner,Timer,250,nullptr)) {cancel();return L"Voice is unavailable. Try again.";}
        SetWindowTextW(preview,formatted.c_str());
        hints=voice::remapHints(original,formatted,reported);
        if (!hints.empty()) annotated=formatted;
        release=direct;
        for (auto hwnd:{preview,insert,choices}) ShowWindow(hwnd,SW_SHOWNA);
        if (!hints.empty()) mark(hints.front().start,hints.front().length);
        else mark(0,0);
        return {};
    }
    Text poll(const Session& session,CHARRANGE r) {
        if (!active()) return {};
        // The live client checks microphone access on every poll. Once the
        // helper is gone, the host keeps guarding the editable preview.
        if (!current(reviewing()) || !matches(r)) {cancel();return {};}
        if (!reviewing()) {
            if (auto result=client.poll()) return receive(session,result->kind,result->text,result->language,result->hints);
        }
        return {};
    }
    bool commit() {
        if (!reviewing() || !current()) {cancel();return false;}
        CHARRANGE range{};
        SendMessageW(editor,EM_EXGETSEL,0,LPARAM(&range));
        if (!matches(range)) {cancel();return false;}
        auto value=draft();
        auto anchor=std::move(target);
        auto before=std::move(formattedBeforeEdit);
        cancel();  // Consume the request before any selection or text notification.
        SetFocus(editor);
        if (!valid(value) || !writable() || (!testing && (GetFocus()!=editor || !voice::permitted()))) return false;
        const auto change=Edit::replace(0,std::move(value));
        if (!rich::replace(editor,anchor,change)) return false;
        if (!before.empty() && before!=change.text) {
            const auto start=LONG(anchor.position-1);
            const auto end=start+LONG(change.text.size());
            const auto left=anchor.left+change.text;
            const Context after{left,{},anchor.right,{},uint64_t(end)+1};
            WindowText actual;
            // A host that moves the caret after the write can make learning
            // unsafe. Never ask for a retry after inserting text.
            if (rich::snapshot(editor,actual) && actual.view().stamp()==after.bounded().stamp() &&
                profile.learnEdit(before,change.text,mode)) {
                if (contributions.size()==128) contributions.pop_front();
                contributions.push_back(Undo{{start,start+LONG(anchor.selected.size())},{end,end},
                                             anchor.view().stamp(),after.bounded().stamp()});
            }
        }
        return true;
    }
    void nextAmbiguity(bool previous) {
        if (!reviewing() || !current()) return;
        const auto words=spans(draft());
        if (words.empty()) return;
        CHARRANGE r{};
        SendMessageW(preview,EM_EXGETSEL,0,LPARAM(&r));
        const auto* pick=previous ? &words.back() : &words.front();
        for (const auto& span:words) {
            if (previous && LONG(span.start+span.length)<=r.cpMin) pick=&span;
            if (!previous && LONG(span.start)>=r.cpMax) {pick=&span;break;}
        }
        mark(pick->start,pick->length);
    }
    // Writing tools have a separate confirmation step. They can replace a
    // verified preview revision only and must never teach correction pairs.
    Text transcript() const {return reviewing() ? draft() : Text{};}
    void explain(View message) {
        notice=message;
        InvalidateRect(owner,nullptr,FALSE);
    }
    bool revise(View prior,CHARRANGE r,const Text& value) {
        if (!reviewing() || !current() || draft()!=prior || !valid(value) ||
            r.cpMin<0 || r.cpMin>=r.cpMax || r.cpMax>LONG(prior.size()) ||
            prior.size()-(r.cpMax-r.cpMin)+value.size()>limit) return false;
        formattedBeforeEdit.clear();
        mark(r.cpMin,r.cpMax-r.cpMin);
        SendMessageW(preview,EM_REPLACESEL,TRUE,LPARAM(value.c_str()));
        mark(r.cpMin,value.size());
        return true;
    }
    void menu(Key* tool=nullptr) {
        if (!reviewing()) return;
        const auto all=draft();
        CHARRANGE r{};
        SendMessageW(preview,EM_EXGETSEL,0,LPARAM(&r));
        const bool selected=r.cpMin!=r.cpMax;
        if (r.cpMin==r.cpMax) r={0,LONG(all.size())};
        if (r.cpMax==LONG(all.size())+1) --r.cpMax;
        if (r.cpMin<0 || r.cpMin>r.cpMax || r.cpMax>LONG(all.size())) return;
        const auto phrase=View(all).substr(r.cpMin,r.cpMax-r.cpMin);
        auto popup=CreatePopupMenu();
        if (!popup) return;
        std::vector<Text> replacements;
        auto group=[&](const wchar_t* name,const std::vector<Text>& values,bool keep=false) {
            const auto first=replacements.size();
            for (const auto& value:values) {
                if (replacements.size()>=9 || (!keep && value==phrase) || !valid(value) ||
                    std::find(replacements.begin(),replacements.end(),value)!=replacements.end()) continue;
                if (replacements.size()==first) AppendMenuW(popup,MF_STRING|MF_GRAYED,0,name);
                replacements.push_back(value);
                auto label=L"&"+std::to_wstring(replacements.size())+L"    ";
                for (auto ch:value) {
                    if (ch==L'&') label+=L'&';
                    label+=ch;
                }
                if (value==phrase) label+=L"   (current)";
                AppendMenuW(popup,MF_STRING,replacements.size(),label.c_str());
            }
            if (replacements.size()>first) AppendMenuW(popup,MF_SEPARATOR,0,nullptr);
        };
        for (const auto& span:spans(all))
            if (span.start==size_t(r.cpMin) && span.length==phrase.size())
                group(L"Alternatives",span.choices,true);
        group(L"Personal choices",profile.suggest(phrase,mode));
        const auto personal=replacements.size();
        group(L"Identifier",voice::identifiers(phrase,target.view(),&profile));
        group(L"Spelling",voice::spellings(phrase));
        if (selected && phrase.size()<=ReadingLimit) AppendMenuW(popup,MF_STRING,11,L"Spell selection by voice…");
        if (tool) {
            AppendMenuW(popup,MF_STRING,12,L"Proofread preview…");
            AppendMenuW(popup,MF_STRING,13,L"Rewrite preview…");
            AppendMenuW(popup,MF_STRING,14,L"Translate preview…");
        }
        AppendMenuW(popup,MF_STRING,10,L"Restore original transcript");
        RECT rect{};GetWindowRect(choices,&rect);
        const auto id=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTALIGN,
                                     rect.right,rect.bottom,0,owner,nullptr);
        DestroyMenu(popup);
        if (!reviewing() || !current() || draft()!=all) return;
        SetFocus(preview);
        if (id==11) {respell();return;}
        if (tool && id>=12 && id<=14) {
            *tool=id==12 ? Key::review : id==13 ? Key::synonyms : Key::translate;
            return;
        }
        if (!id || (id!=10 && size_t(id)>replacements.size())) return;
        if (id==10) r={0,LONG(all.size())};
        const auto& value=id==10 ? original : replacements[size_t(id-1)];
        if (id!=10 && value==phrase) return;
        if (all.size()-(r.cpMax-r.cpMin)+value.size()>limit) return;
        if (size_t(id)>personal) formattedBeforeEdit.clear();
        if (id==10) confirmed.clear();
        else if (size_t(id)>personal) confirmed.push_back(value);
        SendMessageW(preview,EM_EXSETSEL,0,LPARAM(&r));
        SendMessageW(preview,EM_REPLACESEL,TRUE,LPARAM(value.c_str()));
    }
};
} // namespace mori::win
