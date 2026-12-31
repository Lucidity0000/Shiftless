#include "tsf.h"
#include "resource.h"
#include "host.h"
#include "ranker.h"
#include "settings.h"
#include "app_profile.h"
#include "tsf_voice.h"
#include "writing.h"
#if MORI_WITH_LLM
#include "assist.h"
#include "desk.h"
#endif
#include <algorithm>
#include <memory>
#include <new>

namespace mori::tsf {
using namespace win;
namespace {
struct Variant : VARIANT {
    Variant() {VariantInit(this);}
    ~Variant() {VariantClear(this);}
};
bool compartmentAllows(IUnknown* owner,REFGUID id,bool requiredOn=false) {
    Ptr<ITfCompartmentMgr> manager;
    Ptr<ITfCompartment> value;
    if (!manager.query(owner) || FAILED(manager->GetCompartment(id,value.put())) || !value) return false;
    Variant v;
    if (FAILED(value->GetValue(&v))) return false;
    return v.vt==VT_EMPTY || (v.vt==VT_I4 && requiredOn==(v.lVal!=0));
}
bool nativeEdit(HWND hwnd) {
    wchar_t klass[64]{};
    if (!GetClassNameW(hwnd,klass,64)) return false;
    return !_wcsicmp(klass,L"Edit") || !_wcsnicmp(klass,L"RichEdit",8);
}
bool voiceField(HWND hwnd) {
    if (!hwnd || !IsWindowEnabled(hwnd)) return false;
    if (!nativeEdit(hwnd)) return true;
    if (GetWindowLongPtrW(hwnd,GWL_STYLE)&(ES_PASSWORD|ES_READONLY) ||
        SendMessageW(hwnd,EM_GETPASSWORDCHAR,0,0)) return false;
    wchar_t name[64]{};
    if (!GetClassNameW(hwnd,name,64)) return false;
    if (_wcsnicmp(name,L"RichEdit",8)) return true;
    CHARFORMAT2W fmt{};
    fmt.cbSize=sizeof(fmt);
    SendMessageW(hwnd,EM_GETCHARFORMAT,SCF_SELECTION,LPARAM(&fmt));
    return (fmt.dwMask&CFM_PROTECTED) && !(fmt.dwEffects&CFE_PROTECTED);
}
bool allowedField(ITfContext* ctx,TfEditCookie cookie,ITfRange* range,HWND hwnd) {
    const bool standard=nativeEdit(hwnd);
    if (standard && (GetWindowLongPtrW(hwnd,GWL_STYLE)&(ES_PASSWORD|ES_READONLY))) return false;
    Ptr<ITfReadOnlyProperty> property;
    if (FAILED(ctx->GetAppProperty(inputScope,property.put())) || !property) return false;
    Variant v;
    const auto status=property->GetValue(cookie,range,&v);
    if (FAILED(status)) return false;
    // Some native plain-text edit controls expose no scope. Do not infer
    // a normal scope from a missing value in a custom control.
    if (v.vt==VT_EMPTY) return standard;
    Ptr<ITfInputScope> scope;
    if (v.vt!=VT_UNKNOWN || !scope.query(v.punkVal)) return false;
    InputScope* values=nullptr;
    UINT count=0;
    bool ok=SUCCEEDED(scope->GetInputScopes(&values,&count)) && values && count;
    for (UINT i=0;ok && i<count;++i) {
        const auto value=values[i];
        ok=value==IS_DEFAULT || value==IS_TEXT || value==IS_CHAT || value==IS_CHAT_WITHOUT_EMOJI ||
           value==IS_HIRAGANA || value==IS_KATAKANA_FULLWIDTH || value==IS_CHINESE_FULLWIDTH;
    }
    CoTaskMemFree(values);
    return ok;
}
bool eligible(ITfThreadMgr* manager,ITfContext* ctx) {
    TF_STATUS status{};
    Ptr<ITfThreadMgrEx> ex;
    DWORD flags=0;
    return manager && ctx && ex.query(manager) && SUCCEEDED(ex->GetActiveFlags(&flags)) &&
        !(flags&blockedFlags) && SUCCEEDED(ctx->GetStatus(&status)) &&
        !(status.dwDynamicFlags&(TS_SD_READONLY|TS_SD_LOADING)) &&
        !(status.dwStaticFlags&(TS_SS_DISJOINTSEL|TS_SS_REGIONS|TS_SS_TRANSITORY)) &&
        compartmentAllows(ctx,GUID_COMPARTMENT_KEYBOARD_DISABLED) &&
        compartmentAllows(ctx,GUID_COMPARTMENT_EMPTYCONTEXT) &&
        compartmentAllows(manager,GUID_COMPARTMENT_KEYBOARD_OPENCLOSE,true);
}
bool extract(ITfRange* range,TfEditCookie cookie,size_t limit,Text& out) {
    ULONG count=0;
    wchar_t buf[SelectionLimit+1];
    const bool passage=limit>SelectionLimit;
    if (passage) out.resize(limit+1);
    if (FAILED(range->GetText(cookie,0,passage ? out.data() : buf,ULONG(limit+1),&count)) ||
        count>limit) return false;
    if (passage) out.resize(count);
    else out.assign(buf,count);
    return out.find(L'\ufffc')==View::npos;
}
enum class Read { ordinary, scopeOnly, passage, expanded };
struct Extent {
    uint64_t position;
    size_t left,selected,right;
    explicit Extent(const WindowText& t)
        :position(t.position),left(t.left.size()),selected(t.selected.size()),right(t.right.size()) {}
};
struct Frame {
    Ptr<ITfRange> selection;
    Ptr<ITfContextView> view;
    HWND owner=nullptr;
    WindowText text;
    bool tooLong=false,missingAnchor=false;
    bool read(ITfContext* ctx,TfEditCookie cookie,Read kind=Read::ordinary,
              const Extent* verifyScope=nullptr,HWND expectedOwner=nullptr) {
        DWORD pid=0;
        if (FAILED(ctx->GetActiveView(view.put())) || !view ||
            FAILED(view->GetWnd(&owner)) || !owner || !GetWindowThreadProcessId(owner,&pid) ||
            pid!=GetCurrentProcessId() || !IsWindowEnabled(owner) ||
            (expectedOwner && owner!=expectedOwner)) return false;
        TF_SELECTION sel{};
        ULONG count=0;
        if (FAILED(ctx->GetSelection(cookie,TF_DEFAULT_SELECTION,1,&sel,&count)) || count!=1 || !sel.range) return false;
        *selection.put()=sel.range;
        if (sel.style.fInterimChar || !allowedField(ctx,cookie,selection.get(),owner)) return false;
        if (kind==Read::scopeOnly) return true;
        LONG leftLimit=LeftLimit,rightLimit=RightLimit,selectionLimit=SelectionLimit;
        Ptr<ITfRangeACP> acp;
        LONG anchor=0,length=0;
        const bool anchored=acp.query(selection.get()) && SUCCEEDED(acp->GetExtent(&anchor,&length)) && anchor>=0;
#if MORI_WITH_LLM
        // Delayed passage edits require an absolute bookmark. Ordinary
        // synchronous conversions still work on non-ACP text stores.
        if (kind!=Read::ordinary) {
            if (!anchored) {missingAnchor=true;return false;}
            selectionLimit=assist::PassageLimit;
            if (kind==Read::expanded) leftLimit=rightLimit=assist::PassageLimit;
        }
#endif
        if (anchored) {
            if (length<0 || length>selectionLimit) {
                tooLong=length>0;
                return false;
            }
            text.position=uint64_t(anchor)+1;
        }
        Ptr<ITfRange> left,right;
        LONG before=0,after=0;
        // An editor can expose several input scopes in one context. Check
        // both neighboring spans before requesting any surrounding text.
        if (FAILED(selection->Clone(left.put())) || FAILED(left->Collapse(cookie,TF_ANCHOR_START)) ||
            FAILED(left->ShiftStart(cookie,-leftLimit,&before,nullptr)) || before>0 || before < -leftLimit ||
            (before && !allowedField(ctx,cookie,left.get(),owner)) ||
            FAILED(selection->Clone(right.put())) || FAILED(right->Collapse(cookie,TF_ANCHOR_END)) ||
            FAILED(right->ShiftEnd(cookie,rightLimit,&after,nullptr)) || after<0 || after>rightLimit ||
            (after && !allowedField(ctx,cookie,right.get(),owner))) return false;
        if (verifyScope) return text.position==verifyScope->position && size_t(length)==verifyScope->selected
            && size_t(-before)==verifyScope->left && size_t(after)==verifyScope->right;
        return ((anchored && !length) || extract(selection.get(),cookie,anchored ? size_t(length) : SelectionLimit,text.selected)) &&
            (!anchored || length==LONG(text.selected.size())) &&
            (!before || (extract(left.get(),cookie,size_t(-before),text.left) && -before==LONG(text.left.size()))) &&
            (!after || (extract(right.get(),cookie,size_t(after),text.right) && after==LONG(text.right.size())));
    }
    bool apply(ITfContext* ctx,TfEditCookie cookie,const Edit& e) {
        if (!e.write && !e.stepOver) return e.handled;
        if (e.before>text.left.size() || e.after>text.right.size() || e.back>e.text.size()) return false;
        const LONG after=e.stepOver ? 1 : LONG(e.after);
        LONG shifted=0;
        auto* r=selection.get();
#if MORI_WITH_LLM
        if (e.trailing && (e.trailing>e.before || e.appendToSelection || after || !text.selected.empty()))
            return false;
        if (e.appendToSelection && (e.before || after || FAILED(r->Collapse(cookie,TF_ANCHOR_END)) ||
                                    !allowedField(ctx,cookie,r,owner))) return false;
#endif
        if (e.before && (FAILED(r->ShiftStart(cookie,-LONG(e.before),&shifted,nullptr)) ||
                         shifted!=-LONG(e.before))) return false;
        if (after && (FAILED(r->ShiftEnd(cookie,after,&shifted,nullptr)) || shifted!=after)) return false;
#if MORI_WITH_LLM
        if (e.trailing && (FAILED(r->ShiftEnd(cookie,-LONG(e.trailing),&shifted,nullptr)) ||
                           shifted!=-LONG(e.trailing))) return false;
#endif
        if (e.write) {
            // SetText uses a temporary composition for one-shot edits and
            // the active composition for provisional text. Once it succeeds
            // the key stays consumed even if caret positioning then fails.
            if (FAILED(r->SetText(cookie,0,e.text.c_str(),LONG(e.text.size())))) return false;
#if MORI_WITH_LLM
            if (e.trailing && (FAILED(r->ShiftEnd(cookie,LONG(e.trailing),&shifted,nullptr)) ||
                               shifted!=LONG(e.trailing))) return true;
#endif
            if (e.back && (FAILED(r->ShiftEnd(cookie,-LONG(e.back),&shifted,nullptr)) ||
                           shifted!=-LONG(e.back))) return true;
        }
        if (FAILED(r->Collapse(cookie,TF_ANCHOR_END))) return e.write;
        TF_SELECTION sel{r,{TF_AE_NONE,FALSE}};
        return SUCCEEDED(ctx->SetSelection(cookie,1,&sel)) || e.write;
    }
};
bool letter(wchar_t c) {return c>=L'a' && c<=L'z';}
bool zhuyinExtra(wchar_t c) {
    return (c>=L'0' && c<=L'9') || View(L"-,.;/").find(c)!=View::npos;
}
std::optional<Event> eventFor(WPARAM vk, LPARAM scan,bool reading,const Options& options,const Panel& panel) {
    if (shortcut()) return {};
    if (auto key=specialKey(vk,panel,options)) return key;
    if (vk==VK_SPACE) return (GetKeyState(VK_SHIFT)&0x8000) ? std::nullopt :
                             std::optional<Event>{{Key::character,L' '}};
    if ((vk<VK_OEM_1 || vk>VK_OEM_8) && (vk<'0' || vk>'9') &&
        !(reading && vk>='A' && vk<='Z')) return {};
    BYTE state[256]{};
    WCHAR chars[4]{};
    if (!GetKeyboardState(state) ||
        ToUnicodeEx(UINT(vk),UINT((scan>>16)&255),state,chars,4,4,GetKeyboardLayout(0))!=1) return {};
    const bool append=reading && (letter(chars[0]) || (options.zhuyin && zhuyinExtra(chars[0])));
    if (!relevant(chars[0]) && !append) return {};
    return Event{Key::character,chars[0]};
}

// Closing a provisional range never changes its text. A detached context
// may grant a write lock later, so this task holds only that composition.
class Finish final : public ITfEditSession,public Counted {
    Ptr<ITfComposition> target_;
public:
    explicit Finish(ITfComposition* c) {target_.reset(c);}
    ULONG STDMETHODCALLTYPE AddRef() override {return retain();}
    ULONG STDMETHODCALLTYPE Release() override {return release();}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override {
        if (!out) return E_POINTER;
        *out=nullptr;
        if (iid!=IID_IUnknown && iid!=__uuidof(ITfEditSession)) return E_NOINTERFACE;
        *out=static_cast<ITfEditSession*>(this);AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec) override {
        return target_->EndComposition(ec);
    }
};

bool compositionMatches(ITfContext* ctx,ITfComposition* expected) {
    Ptr<ITfContextComposition> composition;
    Ptr<IEnumITfCompositionView> it;
    Ptr<ITfCompositionView> first;
    ULONG count=0;
    if (!composition.query(ctx) || FAILED(composition->EnumCompositions(it.put())) ||
        !it || FAILED(it->Next(1,first.put(),&count))) return false;
    if (!expected) return !count;
    GUID owner{};
    return count && first && SUCCEEDED(first->GetOwnerClsid(&owner)) && owner==service &&
        it->Next(1,first.put(),&count)==S_FALSE && !count;
}

bool controlShift() {
    return (GetKeyState(VK_CONTROL)&GetKeyState(VK_SHIFT)&0x8000) &&
        !((GetKeyState(VK_MENU)|GetKeyState(VK_LWIN)|GetKeyState(VK_RWIN))&0x8000);
}
} // namespace

class Processor final : public ITfTextInputProcessorEx,public ITfKeyEventSink,
    public ITfThreadMgrEventSink,public ITfTextEditSink,public ITfUIElement,
    public ITfCompositionSink,public Counted {
    Lexicon lex_{nullptr,0};
    Session session_{lex_};
    Settings settings_;
    Options normalOptions_{};
    std::unique_ptr<Ranker> ranker_;
    Ptr<ITfThreadMgr> manager_;
    Ptr<ITfContext> current_;
    Ptr<ITfUIElementMgr> uiMgr_;
    Ptr<ITfComposition> preedit_;
    Text reading_;
    uint64_t readingStamp_=0;
    DWORD threadCookie_=TF_INVALID_COOKIE,editCookie_=TF_INVALID_COOKIE,element_=TF_INVALID_COOKIE;
    TfClientId id_=0;
    HWND tip_=nullptr,notify_=nullptr;
    int ticks_=0;
    bool active_=false,foreground_=false,show_=false;
    uint64_t submitted_=0,dismissed_=0;
    voice::Profile voiceProfile_;
    std::shared_ptr<VoiceWindow> speech_;
    struct LearnedEdit {uint64_t before,after;};
    std::vector<LearnedEdit> learnedVoice_;
    bool pollingVoice_=false;

#if MORI_WITH_LLM
    Assistance savedAssistance_{};
    // Expanded snapshots exist only while an explicit action window is open.
    struct Passage {
        WindowText text;
        HWND owner,field;
        bool expanded=false,tooLong=false;
    };
    std::unique_ptr<Passage> passage_;
    Desk desk_;
    assist::BoundaryReview review_;
    bool opening_=false,externalEditPending_=false;
    uint64_t ticket_=0;
#endif
    enum class Purpose { test, key, testToggle, toggle, testPause, pause, rank, proof,
                         testDesk, capture, expand, apply, validate,
                         voiceTest, voiceBegin, voiceCheck, voiceWrite };
    class Task final : public ITfEditSession, public Counted {
        Processor& processor_;
        ITfContext* context_;
        Event event_;
        Purpose purpose_;
    public:
        bool handled=false;
        std::optional<Ranking> result;
        std::shared_ptr<VoiceWindow> voice;
        RECT caret{};
#if MORI_WITH_LLM
        std::unique_ptr<Passage> captured;
        const Edit* edit=nullptr; // borrowed only in a synchronous Apply session
#endif
        Task(Processor& p,ITfContext* ctx,Event e,Purpose purpose)
            :processor_(p),context_(ctx),event_(e),purpose_(purpose) {p.AddRef();ctx->AddRef();}
        ~Task() override {context_->Release();processor_.Release();}
        ULONG STDMETHODCALLTYPE AddRef() override {return retain();}
        ULONG STDMETHODCALLTYPE Release() override {return release();}
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override {
            if (!out) return E_POINTER;
            *out=nullptr;
            if (iid!=IID_IUnknown && iid!=__uuidof(ITfEditSession)) return E_NOINTERFACE;
            *out=static_cast<ITfEditSession*>(this);AddRef();return S_OK;
        }
        HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie cookie) override {
            try {
                if (purpose_==Purpose::rank) processor_.refreshRanking(context_,cookie,*result);
                else if (purpose_>=Purpose::voiceTest)
                    handled=processor_.voiceSession(context_,cookie,purpose_,voice,caret);
#if MORI_WITH_LLM
                else if (purpose_==Purpose::proof) processor_.refreshReview(context_,cookie);
                else if (purpose_==Purpose::capture || purpose_==Purpose::testDesk) {
                    handled=processor_.capture(context_,cookie,event_,purpose_,captured);
                } else if (purpose_==Purpose::expand || purpose_==Purpose::apply || purpose_==Purpose::validate)
                    handled=processor_.check(context_,cookie,purpose_,edit);
#endif
                else handled=processor_.key(context_,cookie,event_,purpose_);
            }
            catch (...) {processor_.detachPreedit(true);processor_.clear();return E_FAIL;}
            return S_OK;
        }
    };
    void forgetPreedit() {
        reading_.clear();readingStamp_=0;
        preedit_.reset();
    }
    void endPreedit(TfEditCookie ec) {
        if (!preedit_) return;
        Ptr<ITfComposition> old;
        old.reset(preedit_.get());
        forgetPreedit();
        old->EndComposition(ec);
    }
    void detachPreedit(bool fromRead=false) {
        if (!preedit_) return;
        auto* finish=new(std::nothrow) Finish(preedit_.get());
        forgetPreedit();
        if (!finish) return;
        HRESULT result{};
        if (current_) current_->RequestEditSession(id_,finish,
            TF_ES_READWRITE|(fromRead ? TF_ES_ASYNC : TF_ES_ASYNCDONTCARE),&result);
        finish->Release();
    }
    bool matches(const Frame& f,TfEditCookie ec) const {
        if (!preedit_ || !f.text.selected.empty() || readingStamp_!=f.text.view().stamp() ||
            !f.text.left.ends_with(reading_)) return false;
        Ptr<ITfRange> span,expected;
        LONG moved=0;
        BOOL start=FALSE,end=FALSE;
        return SUCCEEDED(preedit_->GetRange(span.put())) && span &&
               SUCCEEDED(f.selection->Clone(expected.put())) && expected &&
               SUCCEEDED(expected->ShiftStart(ec,-LONG(reading_.size()),&moved,nullptr)) &&
               moved==-LONG(reading_.size()) &&
               SUCCEEDED(span->IsEqualStart(ec,expected.get(),TF_ANCHOR_START,&start)) && start &&
               SUCCEEDED(span->IsEqualEnd(ec,expected.get(),TF_ANCHOR_END,&end)) && end;
    }
    bool beginPreedit(ITfContext* ctx,Frame& f,TfEditCookie ec,size_t length) {
        Ptr<ITfContextComposition> owner;
        Ptr<ITfRange> span;
        LONG moved=0;
        // Never adopt another service's composition. A rejected StartComposition
        // can return S_OK with a null result. In either case the host keeps
        // handling Latin input and the existing boundary converter stays usable.
        if (!owner.query(ctx) || FAILED(f.selection->Clone(span.put())) || !span ||
            FAILED(span->ShiftStart(ec,-LONG(length),&moved,nullptr)) || moved!=-LONG(length))
            return false;
        Ptr<ITfComposition> started;
        if (FAILED(owner->StartComposition(ec,span.get(),this,started.put())) || !started) return false;
        if (!active_ || !foreground_ || current_.get()!=ctx) {
            started->EndComposition(ec);
            return false;
        }
        preedit_.reset(started.get());
        return true;
    }
    bool editPreedit(ITfContext* ctx,Frame& frame,TfEditCookie ec,Event event,bool test) {
        const auto& input=frame.text;
        const bool erase=event.key==Key::backspace;
        const bool append=event.key==Key::character &&
            (letter(event.ch) || (session_.options().zhuyin && zhuyinExtra(event.ch)));
        if (!(append || (erase && preedit_)) || !input.selected.empty() ||
            session_.options().mode==Mode::code) return false;
        // Ownership, range and stamp were already checked under the lock.
        // Decode an in-progress reading only once, in the write session.
        if (test && preedit_) return !reading_.empty();
        WindowText next=input;
        if (erase) {
            if (reading_.empty() || next.left.empty()) return false;
            next.left.pop_back();
            if (next.position) --next.position;
        } else {
            next.left+=event.ch;
            if (next.position) ++next.position;
        }
        const auto block=next.view().bounded();
        Session trial=session_;
        const auto& panel=trial.observe(block);
        Text raw;
        if (preedit_) {
            raw=reading_;
            if (erase) raw.pop_back();
            else raw+=event.ch;
        } else {
            // The host enters the initial keys itself. Keep ordinary
            // English and technical tokens direct. Only claim a growing CJK
            // reading if it corresponds exactly to the pending caret span.
            if (session_.panel().stamp!=input.view().stamp() ||
                panel.raw.size()<3 || panel.raw.size()>=ReadingLimit || !block.left.ends_with(panel.raw) ||
                !std::all_of(panel.raw.begin(),panel.raw.end(),[&](wchar_t c) {
                    return letter(c) || (!panel.phonetic.empty() && zhuyinExtra(c));
                }) ||
                lex_.english(panel.raw) || panel.choices.empty() ||
                (panel.choices.front().source!=Source::conversion &&
                 panel.choices.front().source!=Source::kana)) return false;
            raw=panel.raw;
        }
        if (test) return true;
        Edit edit=erase ? Edit::replace(1,{}) : Edit::replace(0,Text(1,event.ch));
        // First let SetText obtain the host's permission for an ordinary
        // insertion. A host veto then leaves both the text and sink untouched.
        // If the host permits the character but declines a longer composition,
        // keep the inserted character and continue converting at boundaries.
        const bool begin=!preedit_;
        if (!frame.apply(ctx,ec,edit)) {endPreedit(ec);return false;}
        // Once written, never ask the host to replay the key.
        if (current_.get()!=ctx || !foreground_) {endPreedit(ec);return true;}
        if (begin) beginPreedit(ctx,frame,ec,raw.size());
        if (preedit_ && (raw.size()<2 || raw.size()>=ReadingLimit || lex_.english(raw) ||
                         (!begin && FAILED(preedit_->ShiftEnd(ec,frame.selection.get()))))) endPreedit(ec);
        if (preedit_) {
            reading_=std::move(raw);
            readingStamp_=block.stamp();
        }
        session_=std::move(trial);
        return true;
    }

    // The worker has no UI or COM references. A message-only window polls
    // briefly after a submission, then TSF supplies a fresh read lock. A
    // destroyed window leaves no callback pointing into an unloaded DLL.
    static LRESULT CALLBACK message(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
        if (msg==WM_TIMER && (w==1 || w==2 || w==3)) {
            auto* self=reinterpret_cast<Processor*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
            if (self) {
                self->AddRef();
                try {
                    if (w==1) self->poll();
                    else if (w==3) self->pollVoice();
#if MORI_WITH_LLM
                    else self->monitorDesk();
#endif
                } catch (...) {self->clear();}
                self->Release();
            }
            return 0;
        }
        return DefWindowProcW(hwnd,msg,w,l);
    }
    bool ensureWindow() {
        if (!notify_) {
            notify_=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,module,nullptr);
            if (!notify_) return false;
            if (!SetWindowLongPtrW(notify_,GWLP_WNDPROC,LONG_PTR(message))) {
                destroyTimer();return false;
            }
            SetWindowLongPtrW(notify_,GWLP_USERDATA,LONG_PTR(this));
        }
        return true;
    }
    void startTimer() {
        if (!ensureWindow()) return;
        ticks_=10;
        if (!SetTimer(notify_,1,16,nullptr)) destroyTimer();
    }
    void stopTimer() {
        if (notify_ && ticks_) KillTimer(notify_,1);
        ticks_=0;
    }
    void destroyTimer() {
        stopTimer();
        if (notify_) {
            SetWindowLongPtrW(notify_,GWLP_USERDATA,0);
            DestroyWindow(std::exchange(notify_,nullptr));
        }
    }
    void poll() {
#if MORI_WITH_LLM
        if (review_.pending() && ticks_ && current_ && foreground_ && active_) {
            auto* task=new(std::nothrow) Task(*this,current_.get(),{},Purpose::proof);
            if (!task) {review_.clear();return;}
            HRESULT hr=E_FAIL;
            auto rc=current_->RequestEditSession(id_,task,TF_ES_READ|TF_ES_SYNC,&hr);
            task->Release();
            if (FAILED(rc) || FAILED(hr)) review_.clear();
            if (review_.pending()) return;
        }
#endif
        if (!ranker_ || !ticks_ || !current_ || !foreground_ || !active_) {stopTimer();return;}
        auto result=ranker_->poll();
        if (!result || result->generation!=submitted_) {
            if (ticks_==1) {
                if (!ranker_->pending()) stopTimer();
            } else --ticks_;
            return;
        }
        stopTimer();
        if (session_.panel().generation!=submitted_ || session_.panel().expanded ||
            session_.panel().dismissed) return;
        auto* task=new(std::nothrow) Task(*this,current_.get(),{},Purpose::rank);
        if (!task) return;
        task->result=std::move(result);
        HRESULT hr{};
        current_->RequestEditSession(id_,task,TF_ES_READ|TF_ES_ASYNCDONTCARE,&hr);
        task->Release();
    }
    void refreshRanking(ITfContext* ctx,TfEditCookie ec,const Ranking& result) {
        if (!active_ || !foreground_ || ctx!=current_.get() ||
            session_.options().mode==Mode::literal || result.generation==dismissed_ ||
            result.generation!=session_.panel().generation)
            return;
        Frame f;
        if (!eligible(manager_.get(),ctx) || !compositionMatches(ctx,preedit_.get()) ||
            !f.read(ctx,ec) || (preedit_ && !matches(f,ec))) {detachPreedit(true);clear();return;}
        if (f.text.view().stamp()!=session_.panel().stamp) return;
        Session trial=session_;
        if (trial.rerank(result) && present(f,ec,trial.panel()) &&
            current_.get()==ctx && session_.panel().generation==result.generation) {
            session_=std::move(trial);
            submitted_=session_.panel().generation;
        }
    }
    bool beginUI() {
        if (!uiMgr_) return false;
        if (element_==TF_INVALID_COOKIE) {
            BOOL show=TRUE;
            if (FAILED(uiMgr_->BeginUIElement(this,&show,&element_))) return false;
            show_=show!=FALSE;
        } else uiMgr_->UpdateUIElement(element_);
        return show_;
    }
    void hide() {
        if (tip_) DestroyWindow(std::exchange(tip_,nullptr));
        if (uiMgr_ && element_!=TF_INVALID_COOKIE)
            uiMgr_->EndUIElement(std::exchange(element_,TF_INVALID_COOKIE));
        show_=false;
    }
    void stopSuggestions() {
        stopTimer();
        hide();
        if (ranker_) ranker_->clear();
    }
    void clear() {
        cancelVoice();
        closeDesk();
        stopSuggestions();
#if MORI_WITH_LLM
        externalEditPending_=false;
        review_.clear();
#endif
        session_.blur();
    }
#if MORI_WITH_LLM
    void refreshReview(ITfContext* ctx,TfEditCookie ec) {
        if (!active_ || !foreground_ || current_.get()!=ctx || passage_ || !review_.pending()) return;
        Frame frame;
        if (!eligible(manager_.get(),ctx) || !compositionMatches(ctx,preedit_.get()) ||
            !frame.read(ctx,ec) || (preedit_ && !matches(frame,ec))) {
            detachPreedit(true);clear();return;
        }
        if (review_.poll(session_,frame.text.view())) present(frame,ec,session_.panel());
    }
    bool deskFocused() const {return opening_ || (passage_ && desk_.owns(GetFocus()));}
    bool deskVisible() const {return desk_.hwnd() && IsWindowVisible(desk_.hwnd());}
    void closeDesk() {
        if (!passage_) return;
        ++ticket_;
        if (notify_) KillTimer(notify_,2);
        passage_.reset();
        desk_.close();
        hide();
    }
    bool capture(ITfContext* ctx,TfEditCookie ec,Event event,Purpose purpose,
                 std::unique_ptr<Passage>& snapshot) {
        if (!active_ || !foreground_ || current_.get()!=ctx || !uiMgr_ ||
            session_.options().mode==Mode::literal || !eligible(manager_.get(),ctx) ||
            !compositionMatches(ctx,preedit_.get())) return false;
        Frame f;
        const bool settings=event.key==Key::cancel;
        if (!f.read(ctx,ec,settings ? Read::scopeOnly : Read::passage) && !f.tooLong) {
            if (f.missingAnchor && event.key!=Key::tab)
                return key(ctx,ec,event,purpose==Purpose::testDesk ? Purpose::test : Purpose::key);
            return false;
        }
        if (!IsWindowVisible(f.owner) || !GetFocus() ||
            GetAncestor(GetFocus(),GA_ROOT)!=GetAncestor(f.owner,GA_ROOT)) return false;
        if (purpose==Purpose::testDesk) return true;
        endPreedit(ec);
        snapshot=std::make_unique<Passage>(Passage{std::move(f.text),f.owner,GetFocus(),false,f.tooLong});
        return true;
    }
    // Never hold a TSF lock while the user or a model considers a change.
    // Revalidate the field, exact source text and ACP anchor in the same
    // fresh write transaction that performs the one grouped replacement.
    bool check(ITfContext* ctx,TfEditCookie ec,Purpose purpose,const Edit* e) {
        const auto ticket=ticket_;
        if (!active_ || !foreground_ || current_.get()!=ctx || !passage_ ||
            session_.options().mode==Mode::literal || !eligible(manager_.get(),ctx) ||
            !compositionMatches(ctx,nullptr) || ticket!=ticket_) return false;
        Frame f;
        const bool validate=purpose==Purpose::validate;
        const bool expand=purpose==Purpose::expand;
        const Extent extent(passage_->text);
        const auto read=!extent.position ? Read::scopeOnly :
                        (expand || passage_->expanded ? Read::expanded : Read::passage);
        if (!f.read(ctx,ec,read,validate ? &extent : nullptr) || ticket!=ticket_ || f.owner!=passage_->owner ||
            !IsWindowVisible(f.owner) || current_.get()!=ctx) return false;
        if (validate) return true;
        if (!session_.options().assist.enabled) return false;
        const auto& old=passage_->text;
        const auto& now=f.text;
        if (!old.position || now.position!=old.position || old.selected!=now.selected) return false;
        if (expand && !passage_->expanded) {
            if (!now.left.ends_with(old.left) || !now.right.starts_with(old.right)) return false;
            passage_->text=std::move(f.text);
            passage_->expanded=true;
            return true;
        }
        if (old.left!=now.left || old.right!=now.right) return false;
        if (expand) return true;
        Ptr<ITfDocumentMgr> doc;
        Ptr<ITfContext> top;
        if (!e || !e->write || e->stepOver || FAILED(manager_->GetFocus(doc.put())) || !doc ||
            FAILED(doc->GetTop(top.put())) || top.get()!=ctx || ticket!=ticket_ || GetFocus()!=passage_->field)
            return false;
        session_.blur();
        return f.apply(ctx,ec,*e);
    }
    bool requestDesk(Purpose purpose,const Edit* edit=nullptr) {
        if (!passage_ || !current_ || !active_ || !foreground_) return false;
        auto* task=new(std::nothrow) Task(*this,current_.get(),{},purpose);
        if (!task) return false;
        task->edit=edit;
        HRESULT result=E_FAIL;
        const auto rc=current_->RequestEditSession(id_,task,
            TF_ES_SYNC|(edit ? TF_ES_READWRITE : TF_ES_READ),&result);
        task->edit=nullptr;
        const bool ok=SUCCEEDED(rc) && SUCCEEDED(result) && task->handled;
        task->Release();
        return ok;
    }
    void monitorDesk() {
        if (opening_ || !passage_) return;
        if (!desk_.hwnd() || (!desk_.owns(GetFocus()) && GetFocus()!=passage_->field) ||
            !requestDesk(Purpose::validate)) clear();
    }
    bool openDesk(std::unique_ptr<Passage> snapshot,Key key) {
        if (!snapshot || !active_ || !foreground_ || GetFocus()!=snapshot->field) return false;
        auto marker=key==Key::review ? review_.preview(session_,snapshot->text.view()) : std::nullopt;
        clear();
        if (!beginUI()) {hide();return false;}
        if (snapshot->tooLong) {
            const auto msg=L"Select at most "+std::to_wstring(assist::PassageLimit)+L" UTF-16 units for a passage.";
            MessageBoxW(snapshot->owner,msg.c_str(),L"Shiftless",MB_OK|MB_ICONINFORMATION);
            hide();
            return true;
        }
        if (!ensureWindow() || !SetTimer(notify_,2,150,nullptr)) {hide();return false;}
        passage_=std::move(snapshot);
        const auto ticket=++ticket_;
        opening_=true;
        try {
            const bool opened=desk_.open(passage_->owner,session_,passage_->text,key,
                [this,ticket](const Edit& edit) {
                    if (ticket!=ticket_) return;
                    requestDesk(Purpose::apply,&edit);
                    if (ticket==ticket_) closeDesk();
                },
                [this,ticket]() {
                    if (ticket==ticket_) normalOptions_=session_.options();
                },
                [this,ticket](WindowText& out) {
                    if (ticket!=ticket_ || !requestDesk(Purpose::expand) || ticket!=ticket_ || !passage_) return false;
                    out=passage_->text;
                    return true;
                },{},std::move(marker));
            opening_=false;
            if (!opened) closeDesk();
            return opened;
        } catch (...) {opening_=false;clear();return false;}
    }
#else
    static constexpr bool deskFocused() {return false;}
    static constexpr bool deskVisible() {return false;}
    static void closeDesk() {}
#endif
    void attach(ITfContext* next) {
        if (current_.get()==next) return;
        learnedVoice_.clear();
        voiceProfile_.resetUndo();
        Ptr<ITfSource> source;
        if (editCookie_!=TF_INVALID_COOKIE && source.query(current_.get()))
            source->UnadviseSink(editCookie_);
        editCookie_=TF_INVALID_COOKIE;
        detachPreedit();
        clear();current_.reset(next);
        if (source.query(next))
            source->AdviseSink(__uuidof(ITfTextEditSink),static_cast<ITfTextEditSink*>(this),&editCookie_);
    }
    void focus(ITfDocumentMgr* doc) {
        // The modeless window's own controls must never become input sources.
        if (deskFocused() || voiceFocused()) return;
        Ptr<ITfContext> top;
        if (doc) doc->GetTop(top.put());
        attach(top.get());
    }

    bool voiceFocused() const {
        return speech_ && (speech_->transition || (speech_->review && speech_->owns(GetFocus())));
    }
    void cancelVoice() {
        if (!speech_) return;
        if (notify_) KillTimer(notify_,3);
        auto old=std::move(speech_);
        old->cancel=true;
        old->close();
        if (!speech_) hide();
    }
    bool voiceSession(ITfContext* ctx,TfEditCookie ec,Purpose purpose,
                      std::shared_ptr<VoiceWindow>& request,RECT& caret) {
        const auto mode=session_.options().mode;
        const bool opening=purpose==Purpose::voiceTest || purpose==Purpose::voiceBegin;
        if (!active_ || !foreground_ || current_.get()!=ctx || !uiMgr_ ||
            editCookie_==TF_INVALID_COOKIE || !voiceProfile_.shortcutEnabled ||
            mode==Mode::literal || mode==Mode::incognito || preedit_ || session_.panel().expanded ||
            !eligible(manager_.get(),ctx) || !compositionMatches(ctx,nullptr)) return false;
        if (!opening && (!request || request!=speech_ || request->cancel || !show_)) return false;
        // Prove the view and the UI focus before requesting surrounding
        // text. Recurring validation needs only scopes and ACP extents.
        Ptr<ITfContextView> view;
        HWND owner{};
        if (FAILED(ctx->GetActiveView(view.put())) || !view || FAILED(view->GetWnd(&owner)) || !owner ||
            (!opening && (request!=speech_ || request->owner!=owner))) return false;
        const bool editing=!opening && request->review && purpose==Purpose::voiceCheck;
        HWND field=GetFocus();
#ifdef SHIFTLESS_VOICE_FIXTURE
        field=owner;
#else
        const auto root=GetAncestor(owner,GA_ROOT);
        if (!IsWindowVisible(owner) || IsIconic(root) || !field ||
            (editing ? (!request->owns(field) || GetForegroundWindow()!=request->window)
                     : (GetAncestor(field,GA_ROOT)!=root || GetForegroundWindow()!=root))) return false;
#endif
        if (!editing) {
            if (!opening && field!=request->field) return false;
            Ptr<ITfDocumentMgr> doc;
            Ptr<ITfContext> top;
            if (FAILED(manager_->GetFocus(doc.put())) || !doc || FAILED(doc->GetTop(top.put())) ||
                top.get()!=ctx || current_.get()!=ctx) return false;
        }
        if (!voiceField(owner) || (!opening && !voiceField(request->field)) ||
            (opening && owner!=field && !voiceField(field)) || current_.get()!=ctx ||
            !foreground_ || (!opening && request!=speech_)) return false;
        Frame frame;
        if (purpose==Purpose::voiceCheck) {
            const Extent extent(request->target);
            return frame.read(ctx,ec,Read::ordinary,&extent,owner) && request==speech_ &&
                   !request->cancel && active_ && foreground_ && current_.get()==ctx;
        }
        if (!frame.read(ctx,ec,Read::ordinary,nullptr,owner) || !frame.text.position ||
            current_.get()!=ctx || !foreground_ ||
            (!frame.text.left.empty() && IS_HIGH_SURROGATE(frame.text.left.back())) ||
            (!frame.text.right.empty() && IS_LOW_SURROGATE(frame.text.right.front()))) return false;
#ifndef SHIFTLESS_VOICE_FIXTURE
        if (field!=GetFocus() || GetForegroundWindow()!=root) return false;
#endif
        if (opening) {
            BOOL clipped=FALSE;
            if (speech_ || FAILED(frame.view->GetTextExt(ec,frame.selection.get(),&caret,&clipped)) || clipped)
                return false;
            if (purpose==Purpose::voiceTest) return true;
            request=std::make_shared<VoiceWindow>();
            request->owner=frame.owner;
            request->field=field;
            request->target=std::move(frame.text);
            return true;
        }
        const auto& old=request->target;
        const auto& now=frame.text;
        if (request!=speech_ || request->cancel || request->owner!=frame.owner ||
            (!editing && request->field!=field) || old.position!=now.position ||
            old.left!=now.left || old.selected!=now.selected || old.right!=now.right) return false;
        const auto value=request->value();
        if (request!=speech_ || !request->accept || request->approved!=value || request->composing || request->cancel ||
            value.find_first_not_of(L" 　")==View::npos ||
            !WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),int(value.size()),nullptr,0,nullptr,nullptr) ||
            std::any_of(value.begin(),value.end(),[](wchar_t ch){return ch<32 || (ch>=0x7f && ch<=0x9f) ||
                (ch>=0x2028 && ch<=0x202e) || (ch>=0x2066 && ch<=0x2069) || ch>=0xfffc;}) ||
            !voice::permitted()) return false;
        // Consume the capability before SetText can synchronously notify
        // our sink. Restore no new document if the host rejects the write.
        speech_.reset();
        KillTimer(notify_,3);
        session_.blur();
        const bool written=frame.apply(ctx,ec,Edit::replace(0,value));
        if (written && voiceProfile_.learning && session_.options().learning() &&
            request->formatted!=value && current_.get()==ctx) {
            // Learn only after confirming the accepted text and caret. Keep
            // bounded fingerprints to recognize a return to the prior state.
            Frame actual;
            const auto left=old.left+value;
            const Context after{left,{},old.right,{},old.position+value.size()};
            if (eligible(manager_.get(),ctx) && actual.read(ctx,ec) &&
                actual.text.view().stamp()==after.bounded().stamp() &&
                voiceProfile_.learnEdit(request->formatted,value,mode)) {
                if (learnedVoice_.size()>=32) learnedVoice_.erase(learnedVoice_.begin());
                learnedVoice_.push_back({old.view().stamp(),after.bounded().stamp()});
            }
        }
        return written;
    }
    bool requestVoice(Purpose purpose,std::shared_ptr<VoiceWindow>& window,RECT& caret) {
        if (!current_ || !foreground_ || !active_) return false;
        auto* task=new(std::nothrow) Task(*this,current_.get(),{},purpose);
        if (!task) return false;
        task->voice=window;
        HRESULT result=E_FAIL;
        const auto hr=current_->RequestEditSession(id_,task,TF_ES_SYNC|
            (purpose==Purpose::voiceWrite ? TF_ES_READWRITE : TF_ES_READ),&result);
        const bool ok=SUCCEEDED(hr) && SUCCEEDED(result) && task->handled;
        if (ok) {window=task->voice;caret=task->caret;}
        task->voice.reset();
        task->Release();
        return ok;
    }
    bool voiceKeys(ITfContext* ctx,WPARAM vk,LPARAM scan,bool test,BOOL& eaten) {
        const bool trigger=vk==voiceProfile_.shortcut && controlShift();
        if (speech_) {
            if (vk==VK_ESCAPE || trigger || (speech_->review && vk==VK_RETURN)) {
                eaten=TRUE;
                if (!test && !(scan&(1L<<30))) {
                    if (vk==VK_ESCAPE) cancelVoice();
                    else if (vk==VK_RETURN) speech_->approve();
                    else if (voiceProfile_.toggleShortcut) speech_->stop();
                }
                return true;
            }
            // An ordinary host edit invalidates via OnEndEdit, even for
            // unclaimed keys for which TSF never issues OnKeyDown.
            if (!test && vk!=VK_CONTROL && vk!=VK_SHIFT) cancelVoice();
            return true;
        }
        if (!trigger || (scan&(1L<<30))) return false;
        RECT caret{};
        std::shared_ptr<VoiceWindow> request;
        if (!requestVoice(test ? Purpose::voiceTest : Purpose::voiceBegin,request,caret)) return true;
        if (test) {eaten=TRUE;return true;}
        clear();
        if (!request || !active_ || !foreground_ || ctx!=current_.get() || !beginUI() ||
            !ensureWindow() || !SetTimer(notify_,3,45,nullptr)) {hide();return true;}
        speech_=request;
        if (!request->open(caret,voiceProfile_.toggleShortcut) || request!=speech_ ||
            !requestVoice(Purpose::voiceCheck,request,caret) || request!=speech_) {
            if (request==speech_) cancelVoice();
            return true;
        }
        if (!request->client.start(module,voiceProfile_.pack))
            request->fail(voice::permitted() ? L"Check the local voice pack beside Shiftless.dll." :
                                               L"Check Windows microphone privacy settings.");
        eaten=TRUE;
        return true;
    }
    void pollVoice() {
        if (!speech_ || pollingVoice_) return;
        pollingVoice_=true;
        struct Reset {bool& b;~Reset(){b=false;}} reset{pollingVoice_};
        auto request=speech_;
        RECT unused{};
        if (!IsWindow(request->window) || request->cancel ||
            !requestVoice(Purpose::voiceCheck,request,unused) || request!=speech_) {
            if (request==speech_) cancelVoice();
            return;
        }
        if (request->failedUntil) {
            if (GetTickCount64()>=request->failedUntil) cancelVoice();
            return;
        }
        if (!voice::permitted()) {cancelVoice();return;}
        if (!request->review) {
            auto event=request->client.poll();
            if (!event) return;
            if (event->kind==voice::Kind::error) {request->fail(event->text.c_str());return;}
            if (event->kind==voice::Kind::partial) {request->partial(event->text);return;}
            auto ctx=request->target.view();
            const auto& options=session_.options();
            request->raw=std::move(event->text);
            request->formatted=voice::format(request->raw,event->language,ctx,options,session_.vocabulary(),&voiceProfile_);
            if (request->formatted.empty()) {request->fail(L"No usable transcript.");return;}
            request->hints=voice::remapHints(request->raw,request->formatted,event->hints);
            if (voiceProfile_.insertOnRelease && request->stopped && !voiceProfile_.toggleShortcut &&
                ctx.selected.empty() && options.mode!=Mode::code && event->hints.empty() &&
                request->formatted.find_first_of(L"0123456789_/@\\:=#")==View::npos &&
                !technical(ctx) && !technical({request->formatted,{},{}}) &&
                voice::ambiguities(request->formatted,ctx,options.mode,&voiceProfile_).empty()) {
                SetDlgItemTextW(request->window,8102,request->formatted.c_str());
                request->approve();
            } else {request->showPreview();return;}
        }
        if (request->choose) {request->choices(voiceProfile_,session_.options().mode);return;}
        if (!request->accept || request->composing) return;
        if (request->review) {
            const auto draft=request->value();
            if (request->approved!=draft) {request->accept=false;return;}
            if (draft.find_first_not_of(L" 　")==View::npos || draft.find_first_of(L"\r\n\t")!=View::npos) {
                request->invalidText();return;
            }
        }
        request->transition=true;
#ifndef SHIFTLESS_VOICE_FIXTURE
        if (request->review) {
            SetActiveWindow(GetAncestor(request->field,GA_ROOT));
            SetFocus(request->field);
        }
#endif
        // TSF must have synchronously restored the original document. Never
        // redirect the write to whichever document currently has focus.
        if (request==speech_) requestVoice(Purpose::voiceWrite,request,unused);
        if (speech_==request) cancelVoice();
        else {
            request->close();
            if (!tip_ && !speech_) hide();
        }
    }
    bool present(Frame& frame,TfEditCookie cookie,const Panel& menu) {
        bool marker=false;
#if MORI_WITH_LLM
        marker=!menu.expanded && !menu.dismissed && review_.visible() &&
            review_.preview(session_,frame.text.view()).has_value();
#endif
        if ((!menu.visible() && !marker) || !uiMgr_) {hide();return false;}
        RECT r{};
        BOOL clipped=FALSE;
        if (FAILED(frame.view->GetTextExt(cookie,frame.selection.get(),&r,&clipped)) || clipped ||
            !IsWindowVisible(frame.owner)) {hide();return false;}
        if (!beginUI()) return false;
        Text caption;
        const bool ghost=!menu.expanded && !menu.ghost.empty();
        const bool numbered=menu.expanded && !menu.choices.empty();
        if (ghost) caption=L"Tab  "+completionText(menu);
        else if (!menu.choices.empty()) {
            const auto& c=menu.choices[menu.cursor];
            const auto detail=menu.phonetic.empty() ? Text(label(c.source,c.language)) : menu.phonetic;
            const auto candidate=c.text+L"    ·    "+detail;
            if (numbered) {
                caption=detail+L"     ↑ ↓   ↵";
                if (menu.choices.size()>PageChoices)
                    caption+=L"     PgUp / PgDn   "+std::to_wstring(menu.pageStart()/PageChoices+1)+
                        L"/"+std::to_wstring((menu.choices.size()+PageChoices-1)/PageChoices);
                for (size_t n=0;n<menu.pageSize();++n) {
                    const auto index=menu.pageStart()+n;
                    caption+=index==menu.cursor ? L"\r\n  ▸ " : L"\r\n     ";
                    caption+=std::to_wstring(n+1)+L"   "+menu.choices[index].text;
                }
            } else caption=candidate+(c.automatic ? L"    Space" : L"    ↓");
        } else if (!menu.phonetic.empty()) caption=menu.phonetic;
        else if (!marker) {hide();return false;}
#if MORI_WITH_LLM
        if (menu.canTakeWord()) caption=L"→ word  ·  "+caption;
        if (menu.assisted) caption=L"Assisted  ·  "+caption;
        if (marker) {
            if (!caption.empty()) caption+=L"    |    ";
            caption+=review_.caption();
        }
#endif
        if (!tip_) {
            tip_=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT,
                L"STATIC",L"",WS_POPUP|WS_BORDER|SS_CENTER|SS_CENTERIMAGE|SS_NOPREFIX,
                0,0,0,0,frame.owner,nullptr,module,nullptr);
            if (!tip_) {hide();return false;}
            SendMessageW(tip_,WM_SETFONT,WPARAM(GetStockObject(DEFAULT_GUI_FONT)),FALSE);
        }
        const int dpi=GetDpiForWindow(frame.owner);
        MONITORINFO info{};info.cbSize=sizeof(info);
        if (!GetMonitorInfoW(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),&info)) {hide();return false;}
        const auto& work=info.rcWork;
        int width=MulDiv(std::clamp<int>(int(caption.size())*11+20,120,420),dpi,96);
        int height=MulDiv(32,dpi,96);
        const auto style=GetWindowLongPtrW(tip_,GWL_STYLE);
        const auto format=numbered ? SS_LEFT : SS_CENTER|SS_CENTERIMAGE;
        SetWindowLongPtrW(tip_,GWL_STYLE,(style&~(SS_TYPEMASK|SS_CENTERIMAGE))|format);
        if (numbered) {
            width=std::min<int>(MulDiv(410,dpi,96),work.right-work.left);
            auto dc=GetDC(tip_);
            if (!dc) {hide();return false;}
            auto old=SelectObject(dc,GetStockObject(DEFAULT_GUI_FONT));
            RECT box{0,0,width-MulDiv(10,dpi,96),0};
            auto lines=DrawTextW(dc,caption.c_str(),int(caption.size()),&box,
                                 DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);
            SelectObject(dc,old);
            ReleaseDC(tip_,dc);
            height=box.bottom+MulDiv(10,dpi,96);
            if (!lines || height>work.bottom-work.top) {hide();return false;}
        }
        if (ghost) {
            // Tab must not insert an unseen tail into a third-party editor.
            auto dc=GetDC(tip_);
            if (!dc) {hide();return false;}
            auto old=SelectObject(dc,GetStockObject(DEFAULT_GUI_FONT));
            SIZE extent{};
            const auto ok=GetTextExtentPoint32W(dc,caption.data(),int(caption.size()),&extent);
            SelectObject(dc,old);
            ReleaseDC(tip_,dc);
            width=std::max(width,int(extent.cx)+MulDiv(20,dpi,96));
            if (!ok || width>work.right-work.left) {hide();return false;}
        }
        SetWindowTextW(tip_,caption.c_str());
        LONG x=std::max(work.left,std::min(r.right,work.right-width));
        LONG y=std::max(work.top,r.bottom+height+3>work.bottom ? r.top-height-3 : r.bottom+3);
        return SetWindowPos(tip_,HWND_TOP,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW)!=FALSE;
    }
    bool key(ITfContext* ctx,TfEditCookie ec,Event event,Purpose purpose) {
        const bool test=purpose==Purpose::test || purpose==Purpose::testToggle || purpose==Purpose::testPause;
        const bool toggle=purpose==Purpose::toggle || purpose==Purpose::testToggle ||
                          purpose==Purpose::pause || purpose==Purpose::testPause;
        if (!active_ || !foreground_ || current_.get()!=ctx ||
            (!toggle && session_.options().mode==Mode::literal)) return false;
        Frame frame;
        if (!eligible(manager_.get(),ctx) || !compositionMatches(ctx,preedit_.get()) ||
            !frame.read(ctx,ec,toggle ? Read::scopeOnly : Read::ordinary)) {
            // A denied preflight is usually the last notification we get.
            // Existing assistance must disappear even if no write follows.
            if (test) detachPreedit(true);
            else endPreedit(ec);
            clear();
            return false;
        }
        if (toggle) {
            if (!test) {
                endPreedit(ec);
                clear();
#if MORI_WITH_LLM
                if (purpose==Purpose::pause) {
                    session_.pausePredictions(!session_.predictionsPaused());
                    return true;
                }
#endif
                if (session_.options().mode==Mode::literal) session_.configure(normalOptions_);
                else session_.configure({Mode::literal});
            }
            return true;
        }
        if (preedit_ && !matches(frame,ec)) {
            if (!test) {endPreedit(ec);clear();}
            return false;
        }
        if ((event.key==Key::character && letter(event.ch)) ||
            (preedit_ && event.key==Key::backspace))
            return editPreedit(ctx,frame,ec,event,test);
        if (stalePreview(event,session_.panel(),frame.text.view())) return false;
        // Probe a copy. OnTestKeyDown cannot change learning, UI, text or undo.
        Session trial=session_;
        auto e=trial.press(frame.text.view(),event);
#if MORI_WITH_LLM
        if (event.key==Key::cancel && review_.visible()) e=Edit::consume();
#endif
        // Punctuation keys can finish a conversion or spell a Zhuyin final.
        // Let the session decide on boundaries before extending the reading.
        if (!e.handled && event.key==Key::character && session_.options().zhuyin && zhuyinExtra(event.ch))
            return editPreedit(ctx,frame,ec,event,test);
        if (preedit_ && !e.handled) {
            if (event.key==Key::cancel) e=Edit::consume();
            if (event.key==Key::character && event.ch==L' ') e=Edit::replace(0,L" ");
        }
        if (!e.handled) return false;
        if (test && !e.write && !e.stepOver && trial.panel().expanded &&
            (!uiMgr_ || !IsWindowVisible(frame.owner))) return false;
        if (test) return true;
        if (!e.write && !e.stepOver && trial.panel().expanded &&
            !present(frame,ec,trial.panel())) {endPreedit(ec);clear();return false;}
        if (preedit_ && (e.before>reading_.size() || e.after || e.stepOver)) endPreedit(ec);
        if (!frame.apply(ctx,ec,e)) {endPreedit(ec);clear();return false;}
        if (preedit_ && (e.write || event.key==Key::cancel)) endPreedit(ec);
        if (e.write || e.stepOver || !trial.panel().visible()) hide();
#if MORI_WITH_LLM
        if (trial.panel().dismissed || trial.panel().expanded || event.key==Key::cancel) review_.clear();
#endif
        if (ranker_ && (trial.panel().dismissed || trial.panel().expanded || event.key==Key::cancel)) {
            ranker_->clear();
            stopTimer();
        }
        if (current_.get()==ctx) session_=std::move(trial);
        return true;
    }
    HRESULT dispatch(ITfContext* ctx,WPARAM vk,LPARAM scan,BOOL* eaten,bool test) {
        if (!eaten) return E_POINTER;
        *eaten=FALSE;
        if (!active_ || !foreground_ || !ctx || ctx!=current_.get()) return S_OK;
        if (deskFocused()) return S_OK;
        if (voiceProfile_.shortcutEnabled && !voiceFocused()) {
            try {
                if (voiceKeys(ctx,vk,scan,test,*eaten)) return S_OK;
            } catch (...) {clear();return S_OK;}
        } else if (speech_) return S_OK;
        const bool toggle=vk==VK_F12 && controlShift();
        if (!toggle && session_.options().mode==Mode::literal) return S_OK;
        std::optional<Event> event;
        if (toggle) event=Event{Key::cancel};
#if MORI_WITH_LLM
        const bool enabled=session_.options().assist.enabled;
        const bool pause=enabled && vk==VK_F11 && controlShift();
        if (pause) event=Event{Key::cancel};
        // Leave Ctrl+V and Undo to the host. A preflight alone must not
        // change the visible suggestion if the editor declines the edit.
        externalEditPending_=enabled && !session_.options().assist.manual &&
            !session_.panel().ghost.empty() && editShortcut(vk);
        if (externalEditPending_) return S_OK;
        const bool settings=vk==VK_F10 && controlShift();
        const bool complete=enabled && vk==VK_SPACE && controlShift();
        const auto command=enabled && !shortcut() ? commandKey(vk,session_.options()) : std::nullopt;
        const bool desk=settings || complete || (command && !(GetKeyState(VK_SHIFT)&0x8000));
        if (settings) event=Event{Key::cancel};
        else if (complete) event=Event{Key::tab};
        else if (command) event=Event{*command};
#else
        constexpr bool desk=false,pause=false;
#endif
        if ((toggle || pause || desk) && (scan&(1L<<30))) return S_OK;
        if (!event) {
            const bool reading=preedit_ || (session_.options().mode!=Mode::code && session_.panel().raw.size()>=2);
            event=eventFor(vk,scan,reading,session_.options(),session_.panel());
        }
        if (!event) return S_OK;
        if (event->key==Key::cancel && !desk && !toggle && !pause && !preedit_ && !tip_ && ticks_) {
            // Esc before the first visible result still dismisses this
            // request. Leave the keystroke to the application.
            dismissed_=submitted_;
#if MORI_WITH_LLM
            review_.clear();
#endif
            stopTimer();
            if (ranker_) ranker_->clear();
            return S_OK;
        }
        // Known English stays on the app path. A stale cached reading can
        // only make us defer to the app here, never authorize a write.
        if (!preedit_ && event->key==Key::character && letter(event->ch)) {
            const auto& raw=session_.panel().raw;
            wchar_t word[32];
            if (raw.size()<std::size(word) && std::all_of(raw.begin(),raw.end(),letter)) {
                std::copy(raw.begin(),raw.end(),word);
                word[raw.size()]=event->ch;
                if (lex_.english(View(word,raw.size()+1))) return S_OK;
            }
        }
        // Never claim invisible navigation, or Tab with no displayed completion.
        if (!toggle && !pause && !desk && (event->key==Key::tab || event->key==Key::previous || event->key==Key::next ||
             event->key==Key::pick || event->key==Key::nextPage || event->key==Key::previousPage ||
#if MORI_WITH_LLM
             event->key==Key::word ||
#endif
             (event->key==Key::cancel && !preedit_) || event->key==Key::accept) &&
             (!tip_ || !show_ || !IsWindowVisible(tip_))) return S_OK;
        auto purpose=desk ? (test ? Purpose::testDesk : Purpose::capture)
                    : pause ? (test ? Purpose::testPause : Purpose::pause)
                    : toggle ? (test ? Purpose::testToggle : Purpose::toggle)
                             : (test ? Purpose::test : Purpose::key);
        auto* task=new(std::nothrow) Task(*this,ctx,*event,purpose);
        if (!task) return S_OK;
        HRESULT result=E_FAIL;
        const auto rc=ctx->RequestEditSession(id_,task,TF_ES_SYNC|(test ? TF_ES_READ : TF_ES_READWRITE),&result);
        if (SUCCEEDED(rc) && SUCCEEDED(result)) {
            *eaten=task->handled;
#if MORI_WITH_LLM
            if (task->captured && current_.get()==ctx) {
                try {*eaten=openDesk(std::move(task->captured),event->key);}
                catch (...) {clear();*eaten=FALSE;}
            }
            if (desk && !*eaten) clear();
#endif
        } else clear();
        task->Release();
        return S_OK;
    }
public:
    ~Processor() override {closeDesk();destroyTimer();hide();}
    ULONG STDMETHODCALLTYPE AddRef() override {return retain();}
    ULONG STDMETHODCALLTYPE Release() override {return release();}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override {
        if (!out) return E_POINTER;
        *out=nullptr;
        if (iid==IID_IUnknown || iid==__uuidof(ITfTextInputProcessor) || iid==extended)
            *out=static_cast<ITfTextInputProcessorEx*>(this);
        else if (iid==__uuidof(ITfKeyEventSink)) *out=static_cast<ITfKeyEventSink*>(this);
        else if (iid==__uuidof(ITfThreadMgrEventSink)) *out=static_cast<ITfThreadMgrEventSink*>(this);
        else if (iid==__uuidof(ITfTextEditSink)) *out=static_cast<ITfTextEditSink*>(this);
        else if (iid==__uuidof(ITfCompositionSink)) *out=static_cast<ITfCompositionSink*>(this);
        else if (iid==__uuidof(ITfUIElement)) *out=static_cast<ITfUIElement*>(this);
        else return E_NOINTERFACE;
        AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr* manager,TfClientId id) override {
        return ActivateEx(manager,id,0);
    }
    HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr* manager,TfClientId id,DWORD flags) override {
        if (active_) Deactivate();
        if (!manager) return E_INVALIDARG;
        if (flags&blockedFlags) return S_OK;
        Ptr<ITfThreadMgrEx> ex;
        Ptr<ITfKeystrokeMgr> keys;
        Ptr<ITfSource> source;
        DWORD actual=0;
        if (!ex.query(manager) || FAILED(ex->GetActiveFlags(&actual)) || (actual&blockedFlags) ||
            !keys.query(manager) || !source.query(manager)) return S_OK;
        try {
#if MORI_WITH_LLM
            std::optional<Assistance> app;
            const auto mode=hostMode(&app);
#else
            const auto mode=hostMode();
#endif
            if (mode==Mode::literal) return S_OK;
            if (!lex_.ready()) lex_=embedded(module);
            if (!lex_.ready()) return S_OK;
            voiceProfile_={};
            settings_.load(session_,mode,mode==Mode::incognito ? nullptr : &voiceProfile_);
            if (voiceProfile_.shortcutEnabled) {
                wchar_t path[1024]{};
                auto length=GetModuleFileNameW(nullptr,path,DWORD(std::size(path)));
                const View exe(path,length<std::size(path) ? length : 0);
                if (exe.empty() || !voiceProfile_.setApplication(exe.substr(exe.find_last_of(L'\\')+1)) ||
                    !voice::validShortcut(voiceProfile_.shortcut)) voiceProfile_.shortcutEnabled=false;
            }
            normalOptions_=session_.options();
#if MORI_WITH_LLM
            savedAssistance_=normalOptions_.assist;
            if (app) {
                normalOptions_.assist=*app;
                normalOptions_.assist.pauseLearning=savedAssistance_.pauseLearning;
                session_.configure(normalOptions_);
            }
#endif
        } catch (...) {return E_FAIL;}
        manager_.reset(manager); id_=id;
        uiMgr_.query(manager);
        auto hr=source->AdviseSink(__uuidof(ITfThreadMgrEventSink),
            static_cast<ITfThreadMgrEventSink*>(this),&threadCookie_);
        if (FAILED(hr)) {Deactivate();return hr;}
        foreground_=true;
        hr=keys->AdviseKeyEventSink(id_,this,TRUE);
        if (FAILED(hr)) {Deactivate();return hr;}
        active_=true;
        Ptr<ITfDocumentMgr> doc;
        if (SUCCEEDED(manager->GetFocus(doc.put()))) focus(doc.get());
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Deactivate() override {
        const bool wasActive=std::exchange(active_,false);
        foreground_=false;
        attach(nullptr);
        Ptr<ITfSource> source;
        if (threadCookie_!=TF_INVALID_COOKIE && source.query(manager_.get()))
            source->UnadviseSink(threadCookie_);
        threadCookie_=TF_INVALID_COOKIE;
        Ptr<ITfKeystrokeMgr> keys;
        if (wasActive && keys.query(manager_.get())) keys->UnadviseKeyEventSink(id_);
        clear();destroyTimer();ranker_.reset();
        if (wasActive && normalOptions_.mode!=Mode::incognito) {
#if MORI_WITH_LLM
            // Never let a per-app override leak into the shared profile
            // when saving a word or ranking from this activation.
            normalOptions_.assist=savedAssistance_;
#endif
            session_.configure(normalOptions_);
            settings_.save(session_,false,&voiceProfile_);
        }
        session_.reset();
        voiceProfile_={};
        uiMgr_.reset();manager_.reset();id_=0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnSetFocus(BOOL on) override {
        if (!on && (deskFocused() || voiceFocused())) return S_OK;
        foreground_=on!=FALSE;
        if (!foreground_) {detachPreedit();clear();}
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnTestKeyDown(ITfContext* c,WPARAM w,LPARAM l,BOOL* e) override {
        return dispatch(c,w,l,e,true);
    }
    HRESULT STDMETHODCALLTYPE OnKeyDown(ITfContext* c,WPARAM w,LPARAM l,BOOL* e) override {
        return dispatch(c,w,l,e,false);
    }
    HRESULT STDMETHODCALLTYPE OnTestKeyUp(ITfContext* ctx,WPARAM vk,LPARAM,BOOL* eaten) override {
        if (!eaten) return E_POINTER;
        *eaten=ctx && ctx==current_.get() && speech_ && !voiceProfile_.toggleShortcut &&
            vk==voiceProfile_.shortcut && !speech_->review;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnKeyUp(ITfContext* c,WPARAM w,LPARAM l,BOOL* e) override {
        auto hr=OnTestKeyUp(c,w,l,e);
        if (SUCCEEDED(hr) && *e) speech_->stop();
        return hr;
    }
    HRESULT STDMETHODCALLTYPE OnPreservedKey(ITfContext*,REFGUID,BOOL* e) override {
        return OnTestKeyUp(nullptr,0,0,e);
    }
    HRESULT STDMETHODCALLTYPE OnSetFocus(ITfDocumentMgr* doc,ITfDocumentMgr*) override {focus(doc);return S_OK;}
    HRESULT STDMETHODCALLTYPE OnInitDocumentMgr(ITfDocumentMgr*) override {return S_OK;}
    HRESULT STDMETHODCALLTYPE OnUninitDocumentMgr(ITfDocumentMgr*) override {return S_OK;}
    HRESULT STDMETHODCALLTYPE OnPushContext(ITfContext*) override {
        Ptr<ITfDocumentMgr> doc;
        if (manager_ && SUCCEEDED(manager_->GetFocus(doc.put()))) focus(doc.get());
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnPopContext(ITfContext* c) override {
        if (c==current_.get()) attach(nullptr);
        return OnPushContext(nullptr);
    }
    HRESULT STDMETHODCALLTYPE OnCompositionTerminated(TfEditCookie,ITfComposition* ended) override {
        if (ended && ended==preedit_.get()) {forgetPreedit();clear();}
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnEndEdit(ITfContext* ctx,TfEditCookie ec,[[maybe_unused]] ITfEditRecord* record) override {
        if (!active_ || !foreground_ || ctx!=current_.get() ||
            session_.options().mode==Mode::literal) return S_OK;
        try {
            if (speech_) {
                // Even a change followed by an immediate undo invalidates
                // an outstanding speech request, including outside its window.
                BOOL moved=TRUE;
                Ptr<IEnumTfRanges> changes;
                Ptr<ITfRange> range;
                ULONG count=0;
                const GUID* watched[]={&inputScope};
                auto request=speech_;
                RECT unused{};
                if (record && SUCCEEDED(record->GetSelectionStatus(&moved)) && !moved &&
                    SUCCEEDED(record->GetTextAndPropertyUpdates(TF_GTP_INCL_TEXT,watched,1,changes.put())) &&
                    changes && changes->Next(1,range.put(),&count)==S_FALSE &&
                    voiceSession(ctx,ec,Purpose::voiceCheck,request,unused)) return S_OK;
                if (request==speech_) cancelVoice();
                return S_OK;
            }
#if MORI_WITH_LLM
            if (passage_) {
                // Invalidate on edits even outside the displayed span and
                // on a selection that moves and later returns to its anchor.
                BOOL moved=TRUE;
                Ptr<IEnumTfRanges> changes;
                Ptr<ITfRange> range;
                ULONG count=0;
                if (record && SUCCEEDED(record->GetSelectionStatus(&moved)) && !moved &&
                    SUCCEEDED(record->GetTextAndPropertyUpdates(TF_GTP_INCL_TEXT,nullptr,0,changes.put())) &&
                    changes && changes->Next(1,range.put(),&count)==S_FALSE &&
                    check(ctx,ec,Purpose::validate,nullptr)) return S_OK;
                clear();
            }
#endif
            Frame f;
            if (!eligible(manager_.get(),ctx) || !compositionMatches(ctx,preedit_.get()) ||
                !f.read(ctx,ec) || (preedit_ && !matches(f,ec))) {
                detachPreedit(true);clear();return S_OK;
            }
            const auto context=f.text.view();
            if (!learnedVoice_.empty()) {
                const auto& last=learnedVoice_.back();
                if (last.before!=last.after && context.stamp()==last.before) {
                    voiceProfile_.undo();
                    learnedVoice_.pop_back();
                }
            }
#if MORI_WITH_LLM
            if (externalEditPending_ && session_.panel().stamp!=context.bounded().stamp()) {
                externalEditPending_=false;
                session_.interruptContinuation();
            }
#endif
            const auto& p=session_.observe(context);
#if MORI_WITH_LLM
            if (uiMgr_ && IsWindowVisible(f.owner)) {
                review_.observe(session_,context);
                if (review_.pending()) startTimer();
            } else review_.clear();
#endif
            if (p.generation!=submitted_) {
                if (ranker_ && ranker_->pending()) ranker_->clear();
                submitted_=p.generation;
                if (uiMgr_ && IsWindowVisible(f.owner)) {
                    if (auto job=session_.request(context)) {
                        const auto& options=session_.options();
                        if (!ranker_) ranker_=std::make_unique<Ranker>(
                            options.shared && options.mode!=Mode::incognito);
                        ranker_->submit(std::move(*job));
                        startTimer();
                    }
                }
            }
            present(f,ec,p);
        } catch (...) {detachPreedit(true);clear();}
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDescription(BSTR* out) override {
        if (!out) return E_POINTER;
        *out=SysAllocString(L"Shiftless suggestions");return *out ? S_OK : E_OUTOFMEMORY;
    }
    HRESULT STDMETHODCALLTYPE GetGUID(GUID* out) override {
        if (!out) return E_POINTER;
        *out=ui;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Show(BOOL show) override {
        show_=show!=FALSE;
        if (!show_) {cancelVoice();closeDesk();}
        if (tip_) ShowWindow(tip_,show_ ? SW_SHOWNOACTIVATE : SW_HIDE);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE IsShown(BOOL* show) override {
        if (!show) return E_POINTER;
        *show=(tip_ && IsWindowVisible(tip_)) || deskVisible() ||
            (speech_ && IsWindowVisible(speech_->window));return S_OK;
    }
};
HRESULT makeProcessor(REFIID iid,void** out) {
    auto* processor=new(std::nothrow) Processor;
    if (!processor) return E_OUTOFMEMORY;
    auto hr=processor->QueryInterface(iid,out);
    processor->Release();
    return hr;
}
} // namespace mori::tsf
