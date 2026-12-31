#include "live.h"
#include "cases.h"
#include "rich_edit.h"
#if MORI_WITH_LLM
#include "markers.h"
#endif
#include <ole2.h>
#include <richedit.h>
#include <algorithm>
#include <chrono>

namespace mori::play {
namespace {
using Clock=std::chrono::steady_clock;
constexpr LONG documentLimit=1024*1024;
double elapsed(Clock::time_point start) {
    return std::chrono::duration<double,std::micro>(Clock::now()-start).count();
}
void select(HWND edit,LONG first,LONG end) {
    CHARRANGE range{first,end};
    SendMessageW(edit,EM_EXSETSEL,0,LPARAM(&range));
}
Text read(HWND edit,LONG first,LONG end) {
    if (end<=first) return {};
    Text value(size_t(end-first)+1,L'\0');
    TEXTRANGEW range{{first,end},value.data()};
    const auto n=SendMessageW(edit,EM_GETTEXTRANGE,0,LPARAM(&range));
    value.resize(size_t(std::clamp<LRESULT>(n,0,end-first)));
    return value;
}
// RichEdit offsets count a paragraph break as a single CR.
void appendText(Text& target,View text) {
    for (size_t i=0;i<text.size() && target.size()<documentLimit;++i) {
        if (text[i]==L'\r' && i+1<text.size() && text[i+1]==L'\n') ++i;
        target+=text[i]==L'\n' ? L'\r' : text[i];
    }
}
Text policyAction(Policy p) {
    if (p.sensitive) return L"Protected field";
    if (p.readOnly) return L"Read only";
    if (p.game) return L"Game bypass";
    if (p.uiLess) return L"UI-less bypass";
    return L"Passthrough";
}
Text describe(const Panel& p,Mode mode) {
    if (!p.ghost.empty() && !p.expanded && !p.dismissed) return L"Completion ready";
    if (p.visible() && p.cursor<p.choices.size()) {
        const auto& c=p.choices[p.cursor];
        return Text(label(c.source,c.language))+(c.automatic ? L" on boundary" : L" suggested");
    }
    if (mode==Mode::code) return L"Manual commands only";
    return p.raw.empty() ? L"Ready" : L"Literal input";
}
Text acted(Event e,const Panel& before,const Edit& change,const WindowText& context) {
    if (change.stepOver) return L"Skipped closer";
    switch(e.key) {
    case Key::backspace:return change.after ? L"Removed pair" : L"Restored original";
    case Key::cancel:return L"Dismissed";
    case Key::next:case Key::previous:case Key::nextPage:case Key::previousPage:return L"Browsing choices";
    case Key::pick:return L"Chose candidate "+Text(1,e.ch);
    case Key::reparse:return L"Reparsed";
    case Key::synonyms:return L"Synonyms ready";
    case Key::translate:return L"Lookup ready";
    case Key::review:return L"Review ready";
    case Key::tab:if (!before.expanded) return L"Completed phrase";break;
#if MORI_WITH_LLM
    case Key::word:return L"Accepted first word";
#endif
    default:break;
    }
    if (change.back) return L"Paired delimiters";
    if (before.visible() && before.cursor<before.choices.size() &&
        (before.expanded || (before.choices[before.cursor].automatic && change.before))) {
        const auto& c=before.choices[before.cursor];
        return Text(label(c.source,c.language))+(before.expanded ? L" chosen" : L" applied");
    }
    if (!context.selected.empty()) return L"Surrounded selection";
    return change.before ? L"Adjusted spacing" : L"Adjusted punctuation";
}
} // namespace

Live::Live(const Lexicon& lex):session_(lex) {}
Live::~Live() {
    if (edit_) DestroyWindow(edit_);
    if (ole_) OleUninitialize();
    if (richEdit_) FreeLibrary(richEdit_);
}
bool Live::create(HWND parent,int id) {
    if (edit_ || !parent) return false;
    // RichEdit uses OLE services even in plain text mode. Keep the UI
    // apartment alive through teardown, including for a never-focused host.
    if (!ole_) {
        if (FAILED(OleInitialize(nullptr))) return false;
        ole_=true;
    }
    if (!richEdit_) richEdit_=LoadLibraryExW(L"Msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!richEdit_) return false;
    id_=id;parent_=parent;
    // Give hidden editors a valid text layout before any scripted events.
    edit_=CreateWindowExW(0,MSFTEDIT_CLASS,L"",WS_CHILD|WS_TABSTOP|ES_MULTILINE|
        ES_AUTOVSCROLL|ES_WANTRETURN|ES_NOHIDESEL|WS_VSCROLL,0,0,400,150,parent,
        HMENU(INT_PTR(id)),nullptr,nullptr);
    if (!edit_) return false;
    SendMessageW(edit_,EM_SETTEXTMODE,TM_PLAINTEXT,0);
    SendMessageW(edit_,EM_EXLIMITTEXT,0,documentLimit);
    if (!SetPropW(edit_,L"Shiftless.Live.Editor",HANDLE(this))) {
        DestroyWindow(edit_);edit_=nullptr;return false;
    }
    original_=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(edit_,GWLP_WNDPROC,LONG_PTR(proc)));
    if (!original_) {
        RemovePropW(edit_,L"Shiftless.Live.Editor");
        DestroyWindow(edit_);edit_=nullptr;return false;
    }
    SendMessageW(edit_,EM_SETEVENTMASK,0,ENM_CHANGE|ENM_SELCHANGE);
    return true;
}
bool Live::allowed() const {
    return edit_ && policy_.allows() && !composing_ && options().mode!=Mode::literal;
}
WindowText Live::snapshot() const {
    // Inspect no text or even selection offsets when the host denies access.
    if (!allowed()) return {};
    CHARRANGE r{};
    SendMessageW(edit_,EM_EXGETSEL,0,LPARAM(&r));
    if (r.cpMin<0 || r.cpMax<r.cpMin || r.cpMax-r.cpMin>LONG(SelectionLimit)) return {};
    const LONG start=std::max<LONG>(0,r.cpMin-LONG(LeftLimit));
    auto left=read(edit_,start,r.cpMin);
    if (start && left.size()==LeftLimit && IS_HIGH_SURROGATE(left.front())) {
        // RichEdit rounds a start inside a surrogate pair down, returning
        // the requested length but dropping the unit just before the caret.
        // Starting one unit later yields the same prefix for an intact pair,
        // or the correct tail for a split pair. Keep the window full so F9
        // still knows that the start of this line may be missing.
        const auto tail=read(edit_,start+1,r.cpMin);
        if (tail.size()==LeftLimit-1 && !left.starts_with(tail)) left=L'\ufffd'+tail;
    }
    return {std::move(left),
            read(edit_,r.cpMin,r.cpMax),read(edit_,r.cpMax,r.cpMax+LONG(RightLimit)),
            uint64_t(r.cpMin)+1};
}
void Live::notify() {
    if (!edit_) return;
    InvalidateRect(edit_,nullptr,TRUE);
    PostMessageW(parent_,WM_APP+55,WPARAM(id_),LPARAM(edit_));
}
void Live::clearPending() {
#if MORI_WITH_LLM
    review_.clear();
#endif
    submitted_=0;
    if (ranker_) ranker_->clear();
}
void Live::reset(Options o,Policy policy,View left,View selection,View right) {
    if (!edit_) return;
    replay_={};
    Text text;
    appendText(text,left);
    const auto start=LONG(text.size());
    appendText(text,selection);
    const auto end=LONG(text.size());
    appendText(text,right);
    changing_=true;
    session_.reset();
    composing_=false;
    SendMessageW(edit_,EM_SETREADONLY,FALSE,0);
    SetWindowTextW(edit_,text.c_str());
    select(edit_,start,end);
    SendMessageW(edit_,EM_EMPTYUNDOBUFFER,0,0);
    SendMessageW(edit_,EM_SCROLLCARET,0,0);
    changing_=false;
    configure(o,policy,semantic_);
}
void Live::configure(Options o,Policy policy,bool semantic) {
    replay_.cancel();
    clearPending();
    policy_=policy;
    semantic_=semantic;
    // The playground never opens the persistent profile or shared worker.
    o.shared=o.remember=false;
    session_.configure(o);
    if (!edit_) return;
    changing_=true;
    SendMessageW(edit_,EM_SETREADONLY,policy.readOnly,0);
    changing_=false;
    action_.clear();
    refresh();
}
void Live::interest(const WindowText& doc) {
#if MORI_WITH_LLM
    if (semantic_ && allowed()) review_.observe(session_,doc.view());
#endif
    if (ranker_ && (panel().expanded || panel().dismissed)) ranker_->clear();
    if (!semantic_ || !allowed() || !doc.position || submitted_==panel().generation) return;
    submitted_=panel().generation;
    if (auto job=session_.request(doc.view())) {
        if (!ranker_) ranker_=std::make_unique<Ranker>();
        ranker_->submit(std::move(*job));
    } else if (ranker_ && ranker_->pending()) ranker_->clear();
}
void Live::refresh() {
    if (changing_ || !edit_) return;
    replay_.cancel();
    const auto start=Clock::now();
    const auto doc=snapshot();
    if (!doc.position) {
        auto status=composing_ ? Text(L"System composition") :
                    allowed() ? Text(L"Selection too long") : policyAction(policy_);
        if (!panel().generation && action_==status) return;
        session_.blur();clearPending();
        action_=std::move(status);micros_=0;
        notify();return;
    }
    const auto generation=panel().generation;
    const auto& next=session_.observe(doc.view());
    if (generation==next.generation) return;
    action_=doc.selected.empty() ? describe(next,options().mode) : Text(L"Selection ready");
    micros_=elapsed(start);
    interest(doc);
    notify();
}
bool Live::apply(const WindowText& doc,const Edit& e) {
    if (!e.write && !e.stepOver) return e.handled;
    if (e.before>doc.left.size() || e.after>doc.right.size() || e.back>e.text.size() ||
        (e.stepOver && doc.right.empty())) return false;
    const auto first=LONG(doc.position-1)-LONG(e.before);
    const auto end=LONG(doc.position-1+doc.selected.size());
    changing_=true;
    if (e.write) {
        SendMessageW(edit_,EM_STOPGROUPTYPING,0,0);
        select(edit_,first,end+LONG(e.after));
        SendMessageW(edit_,EM_REPLACESEL,TRUE,LPARAM(e.text.c_str()));
        if (e.back) {
            auto pos=first+LONG(e.text.size()-e.back);
            select(edit_,pos,pos);
        }
        SendMessageW(edit_,EM_STOPGROUPTYPING,0,0);
    } else select(edit_,end+1,end+1);
    SendMessageW(edit_,EM_SCROLLCARET,0,0);
    changing_=false;
    return true;
}
bool Live::key(Event event) {
    if (changing_ || !allowed()) return false;
    const auto start=Clock::now();
    auto doc=snapshot();
    if (!doc.position) return false;
    if (win::stalePreview(event,panel(),doc.view())) {
        refresh();
        return false;
    }
    const auto before=session_.observe(doc.view());
#if MORI_WITH_LLM
    const bool dismiss=event.key==Key::cancel && (review_.visible() || review_.pending());
    if (dismiss) review_.clear();
#endif
    const auto e=session_.press(doc.view(),event);
    if (event.key==Key::cancel && ranker_) ranker_->clear();
    if (!e.handled) {
#if MORI_WITH_LLM
        if (dismiss) {action_=L"Dismissed";notify();return true;}
#endif
        if (event.key>=Key::reparse) {
            action_=L"No match";micros_=elapsed(start);
            interest(doc);notify();
        }
        return false;
    }
    if (!apply(doc,e)) {blur();return false;}
    action_=acted(event,before,e,doc);
    if (e.write || e.stepOver) doc=snapshot();
    session_.observe(doc.view());
    micros_=elapsed(start);
    interest(doc);notify();
    return true;
}
bool Live::handleKey(WPARAM vk) {
    if (win::shortcut()) return false;
    if (auto event=win::specialKey(vk,panel(),session_.options())) return key(*event);
    return false;
}
bool Live::play(const Action& action) {
    if (!edit_) return false;
    const View arg=action.argument;
    if (action.op!=Op::key && action.op!=Op::insert && !allowed()) return false;
    if (!action.voiceEvent() && !action.checkpoint()) replay_.cancel();
    switch (action.op) {
    case Op::blur:blur();return true;
    case Op::rank:return rank();
    case Op::word: {
        const auto split=arg.find(L'=');
        return split!=View::npos && addWord(arg.substr(0,split),arg.substr(split+1));
    }
    case Op::pick: {
        const auto& choices=panel().choices;
        for (size_t i=0;i<choices.size();++i)
            if (choices[i].text==arg) return pick(i);
        return false;
    }
    case Op::choice:case Op::ghost:case Op::noPanel:
        return action.matches(panel());
    case Op::insert:
        // Use only the script's text, never the Windows clipboard.
        if (!policy_.readOnly) {
            SendMessageW(edit_,EM_REPLACESEL,TRUE,LPARAM(action.argument.c_str()));
            refresh();
        }
        return true;
    case Op::listen:case Op::partial:case Op::final:case Op::voicePreview:
    case Op::cancelVoice:case Op::acceptVoice:case Op::dictate: {
        // The script supplies a synthetic result. No helper or audio device.
        if (changing_ || options().mode==Mode::incognito ||
            ((action.op==Op::dictate || action.op==Op::listen) && panel().expanded)) return false;
        WindowText target;
        if (!win::rich::snapshot(edit_,target)) return false;
        Edit change;
        if (action.op==Op::dictate) change=action.dictation(session_,target.view());
        else {
            if (!replay_.step(action,session_,target.view(),change)) return false;
            if (action.op==Op::listen) clearPending();
            if (!change.write) return true;
        }
        if (!change.write) return false;
        changing_=true;
        const bool written=win::rich::replace(edit_,target,change);
        changing_=false;
        if (!written) return false;
        clearPending();
        session_.blur();
        refresh();
        action_=L"Accepted fixed transcript";
        return true;
    }
    case Op::caret:case Op::select:case Op::at:case Op::expect: {
        // Only explicit replay operations inspect the synthetic document.
        // RichEdit ranges use CR, while scenario strings use LF.
        auto document=read(edit_,0,GetWindowTextLengthW(edit_));
        std::replace(document.begin(),document.end(),L'\r',L'\n');
        if (action.op==Op::expect) return document==arg;
        auto span=action.range();
        if (!span || !span->valid(document)) return false;
        const auto first=LONG(span->start),end=LONG(span->start+span->length);
        if (action.op!=Op::at) {
            select(edit_,first,end);
            refresh();
        }
        CHARRANGE actual{};
        SendMessageW(edit_,EM_EXGETSEL,0,LPARAM(&actual));
        return actual.cpMin==first && actual.cpMax==end;
    }
    case Op::key:
        if (action.event.key==Key::character) type(action.event.ch);
        else if (action.event.key==Key::backspace) erase();
        else key(action.event);
        return true;
    }
    return false;
}
void Live::type(wchar_t ch) {
    if (!edit_ || policy_.readOnly || !ch) return;
    if (win::relevant(ch) && key({Key::character,ch})) return;
    // RichEdit normally handles Return and Tab during keydown. A script has
    // no preceding keydown, so insert these separators directly.
    if (ch==L'\n' || ch==L'\r' || ch==L'\t') {
        SendMessageW(edit_,EM_REPLACESEL,TRUE,LPARAM(ch==L'\t' ? L"\t" : L"\r"));
        refresh();return;
    }
    replaying_=true;
    SendMessageW(edit_,WM_CHAR,ch,1);
    replaying_=false;
    refresh();
}
void Live::erase() {
    if (!edit_ || policy_.readOnly || key({Key::backspace})) return;
    SendMessageW(edit_,WM_KEYDOWN,VK_BACK,1);
    refresh();
}
bool Live::pick(size_t index) {
    if (!allowed() || !panel().visible() || index>=panel().choices.size()) return false;
    const auto doc=snapshot();
    if (!doc.position || doc.view().stamp()!=panel().stamp) {refresh();return false;}
    if (!panel().expanded && !key({Key::next})) return false;
    for (size_t i=0;i<MaxChoices && panel().cursor!=index;++i)
        if (!key({Key::next})) return false;
    return panel().cursor==index && key({Key::accept});
}
bool Live::addWord(View key,View value) {
    if (!allowed() || !session_.addWord(key,value,script(value))) return false;
    clearPending();refresh();
    action_=L"Added word";
    return true;
}
void Live::forget() {
    if (!allowed() || options().mode==Mode::incognito) return;
    session_.forgetWords();clearPending();refresh();
    action_=L"Personalization cleared";
}
void Live::blur() {
    replay_.cancel();
    clearPending();session_.blur();
    action_=allowed() ? L"Context cleared" : policyAction(policy_);
    micros_=0;notify();
}
bool Live::acceptRank(const Ranking& result) {
    if (!allowed() || result.generation!=panel().generation) return false;
    auto doc=snapshot();
    if (!doc.position || panel().stamp!=doc.view().stamp()) {refresh();return false;}
    if (result.ghost.empty() && std::all_of(result.bonus.begin(),result.bonus.end(),[](int i){return !i;}))
        return false;
    const bool completion=panel().ghost.empty() && !result.ghost.empty();
    if (!session_.rerank(result)) return false;
    submitted_=panel().generation;
    ranked_=submitted_;
    action_=completion ? L"Completion ready" : L"Context ranked";
    notify();
    return true;
}
bool Live::poll() {
    if (!allowed() || !semantic_) return false;
    // Check before consuming the result in case the worker finishes
    // during this tick.
    bool pending=ranker_ && ranker_->pending();
#if MORI_WITH_LLM
    if (review_.pending() && review_.poll(session_,snapshot().view())) {
        action_=L"Review ready";notify();
    }
    pending=pending || review_.pending();
#endif
    if (ranker_) {
        if (auto result=ranker_->poll()) acceptRank(*result);
    }
    return pending;
}
bool Live::rank() {
    if (!allowed()) return false;
    const auto doc=snapshot();
    if (!doc.position) return false;
    session_.observe(doc.view());
    if (ranked_==panel().generation) return false;
    auto request=session_.request(doc.view());
    if (!request) return false;
    clearPending();
    const auto start=Clock::now();
    auto result=semanticRank(*request);
    micros_=elapsed(start);
    return acceptRank(result);
}
void Live::paintGhost(HDC dc) const {
    const auto& p=panel();
#if MORI_WITH_LLM
    if (dc && allowed() && review_.visible()) {
        const auto doc=snapshot();
        if (auto marker=review_.preview(session_,doc.view())) win::underline(edit_,dc,*marker,doc.position);
    }
#endif
    if (!dc || !allowed() || p.dismissed || p.expanded || p.ghost.empty()) return;
    const auto doc=snapshot();
    if (!doc.position || p.stamp!=doc.view().stamp() || !doc.selected.empty() ||
        (!doc.right.empty() && doc.right[0]!=L'\r' && doc.right[0]!=L'\n')) return;
    POINTL pos{};
    SendMessageW(edit_,EM_POSFROMCHAR,WPARAM(&pos),LPARAM(doc.position-1));
    RECT r{};SendMessageW(edit_,EM_GETRECT,0,LPARAM(&r));
    if (pos.x<0 || pos.y<0 || pos.x>=r.right || pos.y>=r.bottom) return;
    const int old=SaveDC(dc);
    if (auto font=SendMessageW(edit_,WM_GETFONT,0,0)) SelectObject(dc,HFONT(font));
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,RGB(124,146,146));
    r.left=pos.x;r.top=pos.y;
    DrawTextW(dc,p.ghost.c_str(),int(p.ghost.size()),&r,DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
    RestoreDC(dc,old);
}
LRESULT CALLBACK Live::proc(HWND hwnd,UINT message,WPARAM w,LPARAM l) {
    auto* self=static_cast<Live*>(GetPropW(hwnd,L"Shiftless.Live.Editor"));
    if (!self) return DefWindowProcW(hwnd,message,w,l);
    auto native=self->original_;
    if (message==WM_NCDESTROY) {
        SetWindowLongPtrW(hwnd,GWLP_WNDPROC,LONG_PTR(native));
        RemovePropW(hwnd,L"Shiftless.Live.Editor");
        self->edit_=nullptr;
        return CallWindowProcW(native,hwnd,message,w,l);
    }
    if (message==WM_IME_STARTCOMPOSITION) {
        self->composing_=true;
        self->refresh();
    }
#if MORI_WITH_LLM
    if (!self->changing_ && win::externalEdit(message,w)) {
        self->session_.interruptContinuation();
        self->review_.clear();
    }
#endif
    if (message==WM_CHAR && !self->replaying_ && !win::shortcut() &&
        !(w==L' ' && (GetKeyState(VK_SHIFT)&0x8000)) && win::relevant(wchar_t(w)) &&
        self->key({Key::character,wchar_t(w)})) return 0;
    const auto result=CallWindowProcW(native,hwnd,message,w,l);
    if (message==WM_IME_ENDCOMPOSITION) {
        self->composing_=false;
        self->refresh();
    }
    if (message==WM_PAINT || message==WM_PRINTCLIENT) {
        auto dc=message==WM_PAINT ? GetDC(hwnd) : HDC(w);
        self->paintGhost(dc);
        if (message==WM_PAINT) ReleaseDC(hwnd,dc);
    }
    return result;
}
} // namespace mori::play
