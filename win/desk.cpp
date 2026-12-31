#define MORI_DESK_RESOURCE
#include "desk.h"
#include "rich_edit.h"
#include "pad_review.h"
#include "assist.h"
#include <commctrl.h>
#include <richedit.h>
#include <algorithm>
#include <utility>

namespace mori::win {
using namespace assist;
namespace {
constexpr View languages[]={L"English",L"Japanese",L"Chinese"};
constexpr View tasks[]={
    L"Reconsider phrase",L"Keep English",L"Japanese",L"Chinese",
    L"Replace in context",L"Translate",L"Explain usage",L"Proofread",
    L"Rewrite",L"Find symbol or emoji",L"Format as math",L"Normalize typography",
    L"Continue writing",L"Draft a reply"
};
constexpr View kinds[]={
    L"Name / reading",L"Leave unchanged",L"Translation",L"Formality",
    L"Preferred variant",L"Phrase to avoid",L"F2 shortcut"
};
constexpr int shortcutKind=int(std::size(kinds))-1;
constexpr struct {
    int id;
    bool Assistance::*value;
} switches[]={
    {IDC_MASTER,&Assistance::enabled},{IDC_MANUAL,&Assistance::manual},
    {IDC_ORDER,&Assistance::ordering},{IDC_COMPLETE,&Assistance::completion},
    {IDC_REVIEW,&Assistance::review},{IDC_REWRITE,&Assistance::rewrite},
    {IDC_TRANSLATE,&Assistance::translation},{IDC_PAUSE,&Assistance::pauseLearning},
    {IDC_CORRECTION,&Assistance::correction},{IDC_PROOFREADING,&Assistance::proofreading},
    {IDC_PARAGRAPH,&Assistance::paragraph},{IDC_SPACE,&Assistance::space},
    {IDC_PUNCTUATION,&Assistance::punctuation},{IDC_TRUSTED,&Assistance::trusted}
};
constexpr unsigned pollTimer=1,speechTimer=2;
constexpr size_t instructionLimit=512;
Action initialAction(Key key) {
    switch (key) {
    case Key::reparse:return Action::reconsider;
    case Key::synonyms:return Action::replace;
    case Key::translate:return Action::translate;
    case Key::tab:return Action::complete;
    default:return Action::review;
    }
}
Text singleLine(View text) {
    Text output(text);
    for (auto& c:output) if (c<32) c=L' ';
    return output;
}
Text insertionHint(const Job& job,View value) {
    if (value.empty()) return L"This shorter ending would not fit here. Choose another length.";
    // Use only the scope the writer chose. The proposed-text control
    // always contains the exact insertion, including boundary spaces.
    if (value.size()>64) return L"Choose a word, a phrase or the full completion. Insert adds only the proposed text.";
    View left=job.original,right=job.right;
    if (left.size()>30) {
        left.remove_prefix(left.size()-30);
        if (left.front()>=0xdc00 && left.front()<=0xdfff) left.remove_prefix(1);
    }
    if (right.size()>24) {
        right=right.substr(0,24);
        if (right.back()>=0xd800 && right.back()<=0xdbff) right.remove_suffix(1);
    }
    Text line=left.size()<job.original.size() ? L"…" : L"";
    line.append(left).append(value).append(right);
    if (right.size()<job.right.size()) line+=L"…";
    const auto label=job.request.scope==Scope::selection ?
        L"Selection and ending   ·   Choose Nearby to check following text" : L"After insertion";
    return Text(label)+L"\r\n"+singleLine(line);
}
Text lines(View text) {
    // Standard edit controls need CRLF. RichEdit positions use CR only.
    Text value;
    for (size_t i=0;i<text.size();++i) {
        if (text[i]==L'\r' || text[i]==L'\n') {
            if (text[i]==L'\r' && i+1<text.size() && text[i+1]==L'\n') ++i;
            value+=L"\r\n";
        } else value+=text[i];
    }
    return value;
}
}

bool Desk::snapshot(HWND edit,WindowText& out) {return rich::snapshot(edit,out,PassageLimit);}
bool Desk::expanded(HWND edit,WindowText& out) {return rich::snapshot(edit,out,PassageLimit,true);}
bool Desk::replace(HWND edit,const WindowText& expected,const Edit& change) {
    return rich::replace(edit,expected,change,PassageLimit);
}

struct Desk::State : std::enable_shared_from_this<State> {
    Desk& desk;
    Session& session;
    WindowText text;
    Key key;
    Writer writer;
    Changed changed;
    Expand expand;
    HWND window{},editor{};
    std::optional<Action> initial;
    std::optional<ReviewPreview> marker;
    Dictation dictation;
    struct Instruction {
        Text before;
        DWORD start{},end{};
        Action action{};
        bool stopping=false;
    };
    std::optional<Instruction> spoken;
    int fullWidth=0;
    bool loading=true,pending=false,model=false,compact=false,toneChosen=false,closing=false;
    Job job;
    Result result;
    ULONGLONG started{};
    State(Desk& parent,Session& s,WindowText t,Key k,Writer w,Changed c,Expand x)
        :desk(parent),session(s),text(std::move(t)),key(k),writer(std::move(w)),
         changed(std::move(c)),expand(std::move(x)) {}
    bool settings() const {return key==Key::cancel;}
    bool privateMode() const {return session.options().mode==Mode::incognito;}
    HWND field(int id) const {return GetDlgItem(window,id);}
    LRESULT send(int id,UINT msg,WPARAM w=0,LPARAM l=0) const {
        return SendDlgItemMessageW(window,id,msg,w,l);
    }
    void put(int id,const Text& value) const {SetDlgItemTextW(window,id,value.c_str());}
    Text get(int id) const {
        Text value(GetWindowTextLengthW(field(id))+1,0);
        value.resize(GetWindowTextW(field(id),value.data(),int(value.size())));
        return value;
    }
    void enable(int id,bool on) const {EnableWindow(field(id),on);}
    void show(int id,bool on) const {ShowWindow(field(id),on ? SW_SHOWNA : SW_HIDE);}
    bool checked(int id) const {return IsDlgButtonChecked(window,id)==BST_CHECKED;}
    void check(int id,bool on) const {CheckDlgButton(window,id,on ? BST_CHECKED : BST_UNCHECKED);}
    int index(int id) const {return int(send(id,CB_GETCURSEL));}
    template<size_t N>
    void combo(int id,const View (&labels)[N],int selected=0) const {
        for (auto label:labels) send(id,CB_ADDSTRING,0,LPARAM(label.data()));
        send(id,CB_SETCURSEL,selected);
    }
    void entry(int id,const Text& row) const {
        send(id,LB_ADDSTRING,0,LPARAM(row.c_str()));
        auto dc=GetDC(field(id));
        auto font=SelectObject(dc,HFONT(send(id,WM_GETFONT)));
        SIZE extent{};
        GetTextExtentPoint32W(dc,row.data(),int(row.size()),&extent);
        SelectObject(dc,font);
        ReleaseDC(field(id),dc);
        if (send(id,LB_GETHORIZONTALEXTENT)<extent.cx+12) send(id,LB_SETHORIZONTALEXTENT,extent.cx+12);
    }
    void cancel() {
        if (!pending) return;
        pending=false;
        KillTimer(window,pollTimer);
        desk.engine_.cancel();
        put(IDOK,L"&Preview");
    }
    void finish(Edit change={}) {
        closing=true;
        stopInstruction();
        cancel();
        // TSF hosts can observe focus changes synchronously and invalidate
        // this request. Keep the window identifiable until focus returns.
        if (IsWindow(editor)) {
            SetActiveWindow(GetAncestor(editor,GA_ROOT));
            SetFocus(editor);
        }
        if (!window) return;
        auto apply=std::move(writer);
        DestroyWindow(window);
        if (change.write && apply) apply(change);
    }

    void allEntries() {
        send(IDC_ENTRIES,LB_RESETCONTENT);
        if (privateMode()) return;
        for (const auto& style:session.styles()) {
            Text row=style.pinned ? L"★  " : L"";
            row+=kinds[int(style.kind)];
            row+=L"   ·   "+style.key;
            if (!style.value.empty()) row+=L"   →   "+style.value;
            if (!style.app.empty()) row+=L"   ["+style.app+L"]";
            entry(IDC_ENTRIES,row);
        }
        for (const auto& word:session.vocabulary().words)
            entry(IDC_ENTRIES,L"F2   ·   "+word.key+L"   →   "+word.value);
    }
    void entryKind() {
        const bool shortcut=index(IDC_KIND)==shortcutKind;
        for (int id:{IDC_PIN_TERM,IDC_APP}) enable(id,!shortcut);
        put(IDC_STATUS,shortcut ? L"Use up to 48 Latin letters with optional internal apostrophes. Shortcuts apply everywhere." :
            L"Enter a term and its preferred wording. For one application only, enter its exact filename, such as notepad.exe.");
    }
    void selectEntry(int i) {
        const int count=int(session.styles().size());
        Style value;
        int type=0;
        if (i<0) send(IDC_ENTRIES,LB_SETCURSEL,WPARAM(-1));
        else if (i<count) {value=session.styles()[i];type=int(value.kind);}
        else {
            const auto& word=session.vocabulary().words[i-count];
            value.key=word.key;value.value=word.value;value.language=word.language;
            type=shortcutKind;
        }
        send(IDC_KIND,CB_SETCURSEL,type);
        put(IDC_KEY,value.key);put(IDC_VALUE,value.value);put(IDC_APP,value.app);
        send(IDC_LANGUAGE,CB_SETCURSEL,int(value.language));check(IDC_PIN_TERM,value.pinned);
        enable(IDC_REMOVE,i>=0);
        // Shortcut and style records have different indexing and semantics.
        enable(IDC_KIND,i<0 || type!=shortcutKind);
        entryKind();
    }
    void limits(int id,unsigned current,std::vector<unsigned> choices) {
        // Retain exact per-application values between the standard presets.
        auto pos=std::lower_bound(choices.begin(),choices.end(),current);
        if (pos==choices.end() || *pos!=current) choices.insert(pos,current);
        for (auto value:choices) {
            auto label=std::to_wstring(value);
            const auto row=send(id,CB_ADDSTRING,0,LPARAM(label.c_str()));
            send(id,CB_SETITEMDATA,row,value);
            if (current==value) send(id,CB_SETCURSEL,row);
        }
    }
    void inlineControls() {
        const auto& options=session.options();
        const auto& a=options.assist;
        const bool live=a.enabled && !a.manual && options.mode!=Mode::code;
        for (int id:{IDC_PARAGRAPH,IDC_SPACE,IDC_PUNCTUATION,IDC_CONFIDENCE})
            enable(id,live);
        enable(IDC_LENGTH,live && a.completion);
        enable(IDC_CORRECTION,live && a.review);
        enable(IDC_PROOFREADING,live && a.review);
        enable(IDC_TRUSTED,live && a.review && a.correction && options.automatic && (a.space || a.punctuation));
        Text note=model ? L"Local model available. " : compact ? L"Compact predictions only. " : L"Built-in tools only. ";
        if (options.mode==Mode::code) note+=L"Code mode allows only explicit requests.";
        else if (!live) note+=L"Enable assistance and clear Only when requested for help while typing.";
        else if (!a.review) note+=L"Enable Review for word corrections and sentence proofreading.";
        else if (!options.automatic) note+=L"Automatic edits are off. Word fixes require confirmation.";
        else note+=L"Backspace undoes an automatic word fix. Sentence edits always use a preview.";
        put(IDC_HELPER,note+L" Ctrl+Shift+Space requests a completion.");
    }
    void configure() {
        auto options=session.options();
        auto& a=options.assist;
        for (auto [id,value]:switches) a.*value=checked(id);
        a.minConfidence=unsigned(send(IDC_CONFIDENCE,CB_GETITEMDATA,index(IDC_CONFIDENCE)));
        a.maxLength=unsigned(send(IDC_LENGTH,CB_GETITEMDATA,index(IDC_LENGTH)));
        session.configure(options);
        inlineControls();
        if (changed) changed();
    }
    void manage(int id,int notification) {
        if (id==IDOK || id==IDCANCEL) {finish();return;}
        if ((notification==BN_CLICKED && std::any_of(std::begin(switches),std::end(switches),
                [id](auto item){return id==item.id;})) ||
            (notification==CBN_SELCHANGE && (id==IDC_CONFIDENCE || id==IDC_LENGTH))) {
            configure();
            return;
        }
        if (privateMode()) return;
        const int i=int(send(IDC_ENTRIES,LB_GETCURSEL));
        const int count=int(session.styles().size());
        const bool shortcut=i>=count;
        if (id==IDC_ENTRIES && notification==LBN_SELCHANGE) {selectEntry(i);return;}
        if (id==IDC_KIND && notification==CBN_SELCHANGE) {entryKind();return;}
        if (id==IDC_ADD) {selectEntry(-1);SetFocus(field(IDC_KIND));return;}
        if (notification!=BN_CLICKED) return;
        if (id==IDC_SAVE) {
            const auto term=get(IDC_KEY),value=get(IDC_VALUE);
            const int type=index(IDC_KIND);
            const auto language=Language(index(IDC_LANGUAGE));
            bool saved=false;
            if (type==shortcutKind) {
                if (i>=0 && !shortcut) {put(IDC_STATUS,L"Choose New to create an F2 shortcut.");return;}
                const Text old=shortcut ? session.vocabulary().words[i-count].key : Text{};
                if (!old.empty() && old!=lower(term) && session.vocabulary().lookup(lower(term))) {
                    put(IDC_STATUS,L"That shortcut exists. Choose its row to edit it.");return;
                }
                saved=session.addWord(term,value,language);
                if (saved && !old.empty() && old!=lower(term)) session.removeWord(old);
            } else {
                saved=session.setStyle({StyleKind(type),term,value,get(IDC_APP),language,checked(IDC_PIN_TERM)},
                    i<0 ? View::npos : size_t(i));
            }
            if (!saved) {
                put(IDC_STATUS,L"Check the term, wording and application filename. If the list is full, remove an unused entry first.");
                return;
            }
        } else if (id==IDC_REMOVE && i>=0) {
            if (shortcut) {
                const auto old=session.vocabulary().words[i-count].key;
                session.removeWord(old);
            } else session.removeStyle(size_t(i));
        } else if (id==IDC_WIPE) {
            if (MessageBoxW(window,L"Remove all personal words, style choices and learned rankings?",
                           L"Forget personal preferences",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES || !window) return;
            session.forgetWords();
        } else return;
        allEntries();selectEntry(-1);
        put(IDC_STATUS,id==IDC_SAVE ? L"Entry updated." : L"Removed.");
        if (changed) changed();
    }
    void initSettings() {
        const auto a=session.options().assist;
        for (auto [id,value]:switches) check(id,a.*value);
        limits(IDC_CONFIDENCE,a.minConfidence,{0,60,70,75,80,85,90,95,99,100});
        limits(IDC_LENGTH,a.maxLength,{4,8,16,24,32,48,64,96});
        inlineControls();
        combo(IDC_KIND,kinds);combo(IDC_LANGUAGE,languages);
        for (int id:{IDC_KEY,IDC_VALUE,IDC_APP}) send(id,EM_SETLIMITTEXT,120);
        if (privateMode()) {
            for (int id=IDC_PAUSE;id<=IDC_REMOVE;++id) enable(id,false);
            enable(IDC_WIPE,false);
            put(IDC_STATUS,L"Incognito keeps changes temporary and disables personal preferences.");
            return;
        }
        allEntries();selectEntry(-1);
        put(IDC_STATUS,session.options().remember ? L"Changes take effect immediately. Words and rankings use your local profile." :
            L"Changes take effect immediately. Vocabulary and style entries last for this session.");
    }

    bool insertion() const {
        return job.request.action==Action::complete || job.request.action==Action::reply;
    }
    const Alternative* chosen() const {
        const auto i=size_t(index(IDC_ALTERNATIVE));
        return i<result.alternatives.size() ? &result.alternatives[i] : nullptr;
    }
    Text proposed(const Alternative& alt) const {
        if (job.request.action==Action::complete)
            return portion(job,alt.text,Portion(index(IDC_PARTIAL)));
        if (alt.changes.empty()) return alt.text;
        std::vector<bool> selected;
        selected.reserve(alt.changes.size());
        for (size_t i=0;i<alt.changes.size();++i)
            selected.push_back(send(IDC_EDITS,LB_GETSEL,i)>0);
        auto value=combine(job,alt,selected);
        if (dictation.preview && !draft::preserves(job,value)) return job.original;
        return value;
    }
    void updatePreview() {
        const auto* alt=chosen();
        const auto value=alt ? proposed(*alt) : Text{};
        const bool editable=alt && job.request.action!=Action::explain &&
            (insertion() ? !value.empty() : value!=job.original);
        put(IDC_PROPOSED,lines(value));
        if (alt && job.request.action==Action::complete)
            put(IDC_EDITS_HINT,insertionHint(job,value));
        enable(IDC_APPLY,editable);
        enable(IDC_REMEMBER,!dictation.preview && editable && !insertion() && !privateMode() && !job.original.empty() &&
               !value.empty() && job.original.size()<=120 && value.size()<=120 &&
               job.original.find_first_of(L"\r\n\t")==Text::npos && value.find_first_of(L"\r\n\t")==Text::npos);
    }
    void choose() {
        const auto* alt=chosen();
        Text note=result.message;
        send(IDC_EDITS,LB_RESETCONTENT);
        if (alt) {
            if (!alt->note.empty()) note=alt->note+(note.empty() ? Text{} : L"   ·   "+note);
            for (const auto& change:alt->changes) {
                const auto from=View(job.original).substr(change.start,change.length);
                auto row=Text(change.style ? L"Style" : L"Correction")+L"   ·   “"+singleLine(from)+
                    L"”   →   “"+singleLine(change.text)+L"”";
                if (!change.note.empty()) row+=L"   ·   "+singleLine(change.note);
                entry(IDC_EDITS,row);
            }
            send(IDC_EDITS,LB_SETSEL,TRUE,-1);
        }
        put(IDC_INFO,lines(note));
        const bool partial=job.request.action==Action::complete;
        const bool separate=alt && !alt->changes.empty();
        show(IDC_EDITS,separate);show(IDC_EDITS_LABEL,separate);show(IDC_EDITS_HINT,!separate);
        if (!separate) {
            const auto hint=job.request.action==Action::explain ?
                L"Usage notes are for reference. Nothing will be inserted." :
                job.request.action==Action::reply ?
                L"Select a message and enter your intended response. Insert adds the draft after the selection. It never sends a message." :
                partial ? L"Choose the full completion, first word or first phrase. Insert adds only the text in the preview." :
                L"Compare alternatives above. Apply replaces only the original target. Cancel leaves the document and selection unchanged.";
            put(IDC_EDITS_HINT,dictation.preview ?
                L"Apply changes the voice preview only. Check names, terms and meaning before inserting." : hint);
        }
        show(IDC_PARTIAL,partial);
        show(IDC_ALL,separate);
        enable(IDC_PARTIAL,alt!=nullptr);
        enable(IDC_ALL,separate);
        enable(IDC_KEEP,alt!=nullptr);
        enable(IDC_ALTERNATIVE,result.alternatives.size()>1);
        updatePreview();
    }
    void clearPreview() {
        cancel();
        result={};
        send(IDC_ALTERNATIVE,CB_RESETCONTENT);
        enable(IDC_ANOTHER,false);
        choose();
    }
    bool canDictate() const {
        if (!dictation.eligible || privateMode()) return false;
        const auto action=Action(index(IDC_TASK));
        return (action==Action::reply || action==Action::rewrite) && allowed(session.options(),action) &&
            IsWindowEnabled(field(IDC_INSTRUCTION)) &&
            !(GetWindowLongPtrW(field(IDC_INSTRUCTION),GWL_STYLE)&(ES_READONLY|ES_PASSWORD)) &&
            dictation.eligible();
    }
    void voiceButton() {
        if (!dictation.eligible) return;
        RECT edit{},button{};
        GetWindowRect(field(IDC_INSTRUCTION),&edit);
        GetWindowRect(field(IDC_DICTATE),&button);
        if (!fullWidth) fullWidth=edit.right-edit.left;
        const bool showVoice=canDictate();
        SetWindowPos(field(IDC_INSTRUCTION),nullptr,0,0,showVoice ? button.left-edit.left-6 : fullWidth,
                     edit.bottom-edit.top,SWP_NOZORDER|SWP_NOMOVE|SWP_NOACTIVATE);
        show(IDC_DICTATE,showVoice);
    }
    void stopInstruction() {
        if (!spoken) return;
        spoken.reset();
        KillTimer(window,speechTimer);
        dictation.cancel();
        put(IDC_DICTATE,L"Voice");
        put(IDC_PROGRESS,L"Dictation stopped. The instruction is unchanged.");
    }
    void toggleInstruction() {
        if (spoken) {
            if (spoken->stopping || !canDictate()) {stopInstruction();return;}
            spoken->stopping=true;
            dictation.stop();
            put(IDC_DICTATE,L"Cancel");
            put(IDC_PROGRESS,L"Transcribing locally…");
            return;
        }
        if (!canDictate()) return;
        SetFocus(field(IDC_DICTATE));
        Instruction request;
        request.action=Action(index(IDC_TASK));
        request.before=get(IDC_INSTRUCTION);
        send(IDC_INSTRUCTION,EM_GETSEL,WPARAM(&request.start),LPARAM(&request.end));
        if (request.end<request.start || request.end>request.before.size() ||
            request.end-request.start>SelectionLimit) {
            put(IDC_PROGRESS,L"Select up to 256 units of the instruction to replace.");
            return;
        }
        if (!dictation.start()) {
            put(IDC_PROGRESS,L"Voice unavailable. Check microphone access and the local speech pack.");
            return;
        }
        spoken=std::move(request);
        clearPreview();
        put(IDC_DICTATE,L"Stop");
        put(IDC_PROGRESS,L"Recording the instruction only. Click Stop to review or press Esc to cancel.");
        if (!SetTimer(window,speechTimer,30,nullptr)) stopInstruction();
    }
    void pollInstruction() {
        if (!spoken) return;
        if (!canDictate() || spoken->action!=Action(index(IDC_TASK))) {stopInstruction();return;}
        DWORD start{},end{};
        send(IDC_INSTRUCTION,EM_GETSEL,WPARAM(&start),LPARAM(&end));
        if (start!=spoken->start || end!=spoken->end || get(IDC_INSTRUCTION)!=spoken->before) {
            stopInstruction();return;
        }
        auto event=dictation.poll();
        if (!event) return;
        if (event->kind==voice::Kind::partial) {
            if (!spoken->stopping) put(IDC_PROGRESS,L"Recording   ·   "+singleLine(event->text));
            return;
        }
        if (event->kind==voice::Kind::error) {
            stopInstruction();put(IDC_PROGRESS,event->text);return;
        }
        const View before=spoken->before;
        const auto value=dictation.format(*event,{before.substr(0,start),before.substr(start,end-start),
                                                   before.substr(end),{},uint64_t(start)+1});
        const bool fits=!value.empty() && before.size()-(end-start)+value.size()<=instructionLimit;
        stopInstruction();
        if (!fits) {
            put(IDC_PROGRESS,L"No usable instruction within 512 units. Try a shorter phrase.");
            return;
        }
        // A normal editable instruction. Only the user's subsequent Preview
        // and Apply actions can request generation and change the document.
        send(IDC_INSTRUCTION,EM_REPLACESEL,TRUE,LPARAM(value.c_str()));
        SetFocus(field(IDC_INSTRUCTION));
        put(IDC_PROGRESS,L"Review the instruction, then choose Preview.");
    }
    void submit(bool another=false) {
        marker.reset();
        const auto version=another ? job.request.version+1 : 0;
        clearPreview();
        Request req;
        req.action=Action(index(IDC_TASK));
        req.scope=Scope(index(IDC_SCOPE));
        if (dictation.preview && (!dictation.preview() || initial!=req.action ||
                                  req.scope!=Scope::selection)) return;
        req.target=Language(index(IDC_TARGET));
        req.tone=Tone(index(IDC_TONE));
        req.literal=checked(IDC_LITERAL);
        req.useModel=(model || (compact && req.action==Action::complete)) && checked(IDC_MODEL);
        req.instruction=get(IDC_INSTRUCTION);
        req.version=version;
        WindowText wide;
        const bool expanded=req.scope==Scope::sentence || req.scope==Scope::paragraph;
        if (expanded && expand && (!expand(wide) || !window || !rich::matches(wide,text))) {
            if (window) put(IDC_PROGRESS,L"The field changed or can’t be read. Close and request a new preview.");
            return;
        }
        const auto context=(expanded && expand ? wide : text).view();
        auto options=session.options();
        const bool traditional=index(IDC_SCRIPT)!=0,hongKong=index(IDC_SCRIPT)==2;
        if (traditional==options.traditional && hongKong==options.hongKong) job=prepare(session,context,std::move(req));
        else {
            // Apply a one-shot regional spelling preference before looking
            // up readings, without changing the writer's typing profile.
            options.traditional=traditional;options.hongKong=hongKong;
            Session trial=session;
            trial.configure(options);
            job=prepare(trial,context,std::move(req));
        }
        put(IDC_APPLY,insertion() ? L"&Insert" : L"Appl&y");
        put(IDC_ORIGINAL,lines(job.original));
        put(IDC_CONTEXT,job.left.empty() && job.right.empty() ? L"Only the target below" :
            singleLine(job.left)+L"  [target]  "+singleLine(job.right));
        if (!job) {put(IDC_INFO,lines(job.error));put(IDC_PROGRESS,L"Nothing changed.");return;}
        if (dictation.preview) draft::protect(job,dictation.preserve);
        started=GetTickCount64();
        desk.engine_.submit(job,0,true);
        pending=true;
        put(IDOK,L"&Stop");
        put(IDC_PROGRESS,job.request.useModel ? L"Preparing a local LLM preview…" : L"Checking with built-in tools…");
        if (!SetTimer(window,pollTimer,16,nullptr)) {
            cancel();put(IDC_PROGRESS,L"Unable to start. Choose Preview to retry.");
        }
    }
    void ready() {
        if (!pending) return;
        auto output=desk.engine_.poll();
        if (!output) return;
        if (dictation.preview) {
            if (!dictation.preview()) {DestroyWindow(window);return;}
            std::erase_if(output->alternatives,[&](const auto& choice){return !draft::preserves(job,choice.text);});
            if (job.request.action==Action::review && result.alternatives.empty()) {
                auto day=draft::correctedDay(job.original);
                if (!day.empty()) output->alternatives.insert(output->alternatives.begin(),
                    Alternative{std::move(day),L"Spoken correction · keep the second day",{}});
            }
            if (output->alternatives.empty() && !output->interim && result.alternatives.empty())
                output->message=L"No safe change suggested. Keep the transcript or edit it directly.";
        }
        pending=output->interim;
        if (!pending) {
            KillTimer(window,pollTimer);
            put(IDOK,L"&Preview");
        }
        const auto elapsed=GetTickCount64()-started;
        const auto label=output->generated ? L"Local LLM" : L"Built-in tools";
        put(IDC_PROGRESS,Text(label)+L"   ·   "+std::to_wstring(elapsed)+(pending ?
            L" ms   ·   Checking for additional local LLM suggestions…" :
            L" ms   ·   Hold Shift with a writing tool shortcut to open direct lookup."));
        // Once visible, the chosen alternative and the writer's selected
        // corrections stay fixed. A later response may only append rows.
        const auto start=result.alternatives.size();
        if (start) {
            for (auto& a:output->alternatives) {
                auto& list=result.alternatives;
                if (list.size()==MaxChoices) break;
                if (std::none_of(list.begin(),list.end(),[&](const auto& v){return v.text==a.text;}))
                    list.push_back(std::move(a));
            }
            result.interim=false;
            result.message=std::move(output->message);
        } else result=std::move(*output);
        for (size_t i=start;i<result.alternatives.size();++i) {
            const auto& alt=result.alternatives[i];
            auto row=std::to_wstring(i+1)+L"   ";
            if (job.request.action==Action::rewrite && alt.tone>=Tone::concise)
                row+=alt.note+L"   ·   ";
            if (alt.confidence) row+=std::to_wstring(alt.confidence)+L"/100   ";
            row+=singleLine(alt.text.substr(0,80));
            send(IDC_ALTERNATIVE,CB_ADDSTRING,0,LPARAM(row.c_str()));
        }
        enable(IDC_ANOTHER,!pending);
        if (start) {enable(IDC_ALTERNATIVE,result.alternatives.size()>1);return;}
        send(IDC_ALTERNATIVE,CB_SETCURSEL,0);
        choose();
    }
    void remember() {
        if (dictation.preview) return;
        const auto* alt=chosen();
        if (!alt || privateMode()) return;
        const auto value=proposed(*alt);
        if (value.empty() || value==job.original || insertion() || job.request.action==Action::explain) return;
        const auto question=L"Remember “"+job.original+L"” → “"+value+
            L"” in personal vocabulary? You can change or remove this preference in settings.";
        if (MessageBoxW(window,question.c_str(),L"Remember choice",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES || !window) return;
        const auto kind=job.request.action==Action::translate ? StyleKind::translate : StyleKind::variant;
        if (!session.setStyle({kind,job.original,value,{},job.request.target,true})) {
            put(IDC_PROGRESS,L"Couldn’t add this term. Check your personal vocabulary.");return;
        }
        put(IDC_PROGRESS,L"Added to personal vocabulary.");
        if (changed) changed();
    }
    void accept(bool keep) {
        const auto* alt=chosen();
        if (!alt || !allowed(session.options(),job.request.action)) return;
        if (dictation.preview) {
            if (keep || !dictation.preview()) {finish();return;}
            auto value=proposed(*alt);
            if (!value.empty() && value!=job.original && draft::preserves(job,value))
                finish(Edit::replace(0,std::move(value)));
            return;
        }
        if (keep) session.reject(job.original);
        for (size_t i=0;i<alt->changes.size();++i) {
            const auto& c=alt->changes[i];
            if (keep || send(IDC_EDITS,LB_GETSEL,i)==0) session.reject(View(job.original).substr(c.start,c.length));
        }
        if (keep) {session.blur();finish();return;}
        auto value=proposed(*alt);
        if (job.request.action==Action::explain || (insertion() ? value.empty() : value==job.original)) return;
        if (job.request.action==Action::rewrite && value==alt->text)
            learnTone(session,alt->tone);
        if (insertion()) finish(Edit::insertAfterSelection(std::move(value)));
        else if (marker) finish(marker->replacement(value));
        else {
            auto edit=Edit::replace(job.before,std::move(value));
            edit.after=job.after;
            finish(std::move(edit));
        }
    }
    Tone defaultTone() const {
        return initialTone(session,Action(index(IDC_TASK)),script(text.selected.empty() ? text.left : text.selected));
    }
    void action(int id,int code) {
        if (id==IDC_DICTATE) {
            if (code==BN_CLICKED) toggleInstruction();
            else if (code==BN_KILLFOCUS) stopInstruction();
            return;
        }
        if (spoken) {
            stopInstruction();
            if (id==IDCANCEL || id==IDOK) return;
        }
        if (id==IDCANCEL) {finish();return;}
        if (id==IDC_ALTERNATIVE && code==CBN_SELCHANGE) {choose();return;}
        if ((id==IDC_EDITS && code==LBN_SELCHANGE) || (id==IDC_PARTIAL && code==CBN_SELCHANGE)) {
            updatePreview();return;
        }
        if ((id>=IDC_TASK && id<=IDC_SCRIPT && code==CBN_SELCHANGE) ||
            (id==IDC_INSTRUCTION && code==EN_CHANGE) ||
            ((id==IDC_LITERAL || id==IDC_MODEL) && code==BN_CLICKED)) {
            if (id==IDC_TONE) toneChosen=true;
            if (id==IDC_TASK) {
                voiceButton();
                enable(IDC_MODEL,model || (compact && Action(index(IDC_TASK))==Action::complete));
                if (!toneChosen) send(IDC_TONE,CB_SETCURSEL,int(defaultTone()));
            }
            clearPreview();
            put(IDC_ORIGINAL,{});put(IDC_CONTEXT,{});
            put(IDC_PROGRESS,L"Choose Preview to check the new scope and options.");
            return;
        }
        if (code!=BN_CLICKED) return;
        switch (id) {
        case IDOK:
            if (pending) {cancel();put(IDC_PROGRESS,L"Stopped. Choose Preview to retry.");}
            else submit();
            break;
        case IDC_ANOTHER:submit(true);break;
        case IDC_REMEMBER:remember();break;
        case IDC_ALL:send(IDC_EDITS,LB_SETSEL,TRUE,-1);updatePreview();break;
        case IDC_KEEP:case IDC_APPLY:accept(id==IDC_KEEP);break;
        }
    }
    void initTask() {
        constexpr View scopes[]={L"Nearby",L"Selection only",L"Sentence",L"Paragraph"};
        constexpr View tones[]={L"Neutral",L"Casual",L"Polite",L"Formal",L"Concise",L"Professional",L"Friendly",L"Natural"};
        constexpr View scripts[]={L"Simplified",L"Taiwan",L"Hong Kong"};
        constexpr View partial[]={L"Full completion",L"First word",L"First phrase"};
        const auto& options=session.options();
        constexpr size_t shortcutIndex[]={0,0,0,0,1,2,2,3,3};
        for (size_t i=0;i<std::size(tasks);++i) {
            Text row;
            if (i<std::size(shortcutIndex)) row=L"F"+std::to_wstring(options.shortcuts[shortcutIndex[i]]-VK_F1+1)+L"   ";
            row+=tasks[i];
            send(IDC_TASK,CB_ADDSTRING,0,LPARAM(row.c_str()));
        }
        send(IDC_TASK,CB_SETCURSEL,int(initial.value_or(initialAction(key))));
        combo(IDC_SCOPE,scopes,text.selected.empty() ? 0 : 1);
        const auto source=script(text.selected.empty() ? text.left : text.selected);
        const auto translation=source==Language::english ? Language::japanese : Language::english;
        combo(IDC_TARGET,languages,int(key==Key::translate ? translation : source));
        combo(IDC_TONE,tones,int(defaultTone()));
        combo(IDC_SCRIPT,scripts,!options.traditional ? 0 : options.hongKong ? 2 : 1);
        combo(IDC_PARTIAL,partial);
        send(IDC_INSTRUCTION,EM_SETLIMITTEXT,instructionLimit);
        if (dictation.preview) {
            SetWindowTextW(window,L"Shiftless Voice   /   Review the transcript");
            enable(IDC_TASK,false);
            enable(IDC_SCOPE,false);
            show(IDC_REMEMBER,false);
        }
        voiceButton();
        check(IDC_MODEL,model || compact);
        enable(IDC_MODEL,model || (compact && Action(index(IDC_TASK))==Action::complete));
        if (marker) {
            job=marker->job;
            result.alternatives.push_back(marker->proposal);
            send(IDC_ALTERNATIVE,CB_ADDSTRING,0,LPARAM(L"1   Background review"));
            send(IDC_ALTERNATIVE,CB_SETCURSEL,0);
            put(IDC_CONTEXT,L"Completed text before the caret. Following text stays in place.");
            put(IDC_ORIGINAL,lines(job.original));
            put(IDC_PROGRESS,L"Local review   ·   Apply selected changes or choose Preview to check the current scope.");
            enable(IDC_ANOTHER,false);
            choose();
            return;
        }
        submit();
    }

    // Third-party applications own their message loops. Supply dialog
    // navigation there too, without installing a thread or keyboard hook.
    static LRESULT CALLBACK child(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR parent) {
        if (msg==WM_KEYDOWN && !shortcut()) {
            const auto dialog=HWND(parent);
            if (w==VK_TAB) {
                SendMessageW(dialog,WM_NEXTDLGCTL,GetKeyState(VK_SHIFT)<0,0);
                return 0;
            }
            if (w==VK_RETURN || w==VK_ESCAPE) {
                const auto code=SendMessageW(h,WM_GETDLGCODE,0,0);
                const int id=GetDlgCtrlID(h);
                const bool comboBox=(id>=IDC_TASK && id<=IDC_SCRIPT) || id==IDC_ALTERNATIVE ||
                                    id==IDC_PARTIAL || id==IDC_LANGUAGE || id==IDC_KIND ||
                                    id==IDC_CONFIDENCE || id==IDC_LENGTH;
                if (comboBox && SendMessageW(h,CB_GETDROPPEDSTATE,0,0)) return DefSubclassProc(h,msg,w,l);
                if (w==VK_ESCAPE) SendMessageW(dialog,WM_COMMAND,IDCANCEL,0);
                else if (code&DLGC_BUTTON) SendMessageW(h,BM_CLICK,0,0);
                else SendMessageW(dialog,WM_COMMAND,IDOK,0);
                return 0;
            }
        }
        if (msg==WM_NCDESTROY) RemoveWindowSubclass(h,child,1);
        return DefSubclassProc(h,msg,w,l);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto* ptr=reinterpret_cast<State*>(GetWindowLongPtrW(h,DWLP_USER));
        if (msg==WM_INITDIALOG) {
            ptr=reinterpret_cast<State*>(l);
            ptr->window=h;
            SetWindowLongPtrW(h,DWLP_USER,l);
        }
        if (!ptr) return FALSE;
        // Sending a message to a TSF host can synchronously end this
        // session. Keep the callback's storage alive across nested messages.
        auto self=ptr->shared_from_this();
        try {
            switch (msg) {
            case WM_INITDIALOG:
                if (IsWindowVisible(GetWindow(h,GW_OWNER)) || self->dictation.modelTrial) {
                    const auto& models=self->session.options().models;
                    self->model=models.qwen() && available();
                    self->compact=models.compact() && typingAvailable();
                }
                if (self->settings()) self->initSettings();
                else self->initTask();
                for (auto control=GetWindow(h,GW_CHILD);control;control=GetWindow(control,GW_HWNDNEXT))
                    if (GetWindowLongPtrW(control,GWL_STYLE)&WS_TABSTOP)
                        SetWindowSubclass(control,child,1,DWORD_PTR(h));
                self->loading=false;
                return TRUE;
            case WM_COMMAND:
                if (!self->loading) {
                    if (self->settings()) self->manage(LOWORD(w),HIWORD(w));
                    else self->action(LOWORD(w),HIWORD(w));
                }
                return TRUE;
            case WM_TIMER:
                if (w==pollTimer) self->ready();
                if (w==speechTimer) self->pollInstruction();
                return TRUE;
            case WM_ACTIVATE:
                if (LOWORD(w)==WA_INACTIVE) {
                    self->stopInstruction();
                    if (self->dictation.preview && !self->closing) {DestroyWindow(h);return TRUE;}
                }
                break;
            case WM_CLOSE:self->finish();return TRUE;
            case WM_ACTIVATEAPP:
                if (!w) {DestroyWindow(h);return TRUE;}
                break;
            case WM_NCDESTROY:
                self->stopInstruction();
                self->cancel();
                SetWindowLongPtrW(h,DWLP_USER,0);
                self->window=nullptr;
                if (self->desk.state_==self) self->desk.state_.reset();
                break;
            }
        } catch (...) {
            self->stopInstruction();
            self->cancel();
            if (self->window) self->put(self->settings() ? IDC_STATUS : IDC_PROGRESS,
                L"Local assistance unavailable. Close this window or try again.");
        }
        return FALSE;
    }
};
Desk::Desk()=default;
Desk::~Desk() {close();}
bool Desk::open(HWND owner,Session& session,WindowText snapshot,Key key,Writer writer,Changed changed,Expand expand,
                std::optional<Action> initial,std::optional<ReviewPreview> marker,Dictation dictation) {
    close();
    if (!IsWindow(owner) || session.options().mode==Mode::literal ||
        (key!=Key::cancel && !session.options().assist.enabled)) return false;
    HMODULE module{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(tasks),&module)) return false;
    auto state=std::make_shared<State>(*this,session,std::move(snapshot),key,
            std::move(writer),std::move(changed),std::move(expand));
    state->initial=initial;
    state->dictation=std::move(dictation);
    if (key==Key::review && !initial && state->text.selected.empty()) state->marker=std::move(marker);
    state->editor=GetFocus();
    state_=state;
    auto dialog=CreateDialogParamW(module,MAKEINTRESOURCEW(key==Key::cancel ? IDD_STYLE : IDD_ACTIONS),
                                   owner,State::proc,LPARAM(state.get()));
    if (!dialog || !state->window) {
        if (state_==state) state_.reset();
        return false;
    }
    if (IsWindowVisible(owner)) ShowWindow(dialog,SW_SHOW);
    return true;
}
void Desk::close() {
    if (auto h=hwnd()) DestroyWindow(h);
}
HWND Desk::hwnd() const {return state_ ? state_->window : nullptr;}
bool Desk::owns(HWND h) const {
    const auto root=hwnd();
    return root && h && (h==root || IsChild(root,h) || GetWindow(GetAncestor(h,GA_ROOT),GW_OWNER)==root);
}
bool Desk::dialogMessage(MSG& msg) {
    return owns(msg.hwnd) && IsDialogMessageW(hwnd(),&msg);
}
} // namespace mori::win
