#include "resource.h"
#include "host.h"
#include "manage.h"
#include "ranker.h"
#include "settings.h"
#if MORI_WITH_LLM
#define MORI_DESK_RESOURCE
#include "desk.h"
#include "markers.h"
#include "models.h"
#include <commctrl.h>
#endif
#include <richedit.h>
#include <windowsx.h>
#include <algorithm>
#include <cstdio>
#include <utility>

using namespace mori;
using namespace mori::win;
namespace {
constexpr auto paper=RGB(247,248,246), ink=RGB(29,44,42), muted=RGB(88,107,103);
constexpr auto line=RGB(215,224,220), jade=RGB(14,107,86), mint=RGB(220,242,232);
constexpr auto white=RGB(255,255,255);
constexpr int Toggle=100, Reset=101, MenuButton=102, ToolsButton=103, First=110, Tick=1;
enum Command {Writing=200,Chat,Code,Private,Zhuyin,Simplified,Taiwan,HongKong,
              Spacing,Automatic,Remember,Shared,NewWord,Forget,ToolsSettings,
              Conversion,Spelling,Punctuation,Pairing,Adaptive,Dictionary,Shortcuts,ModelSettings,
              ToolFirst=250,ExampleFirst=300};
#if MORI_WITH_LLM
constexpr auto padTitle=L"Shiftless Pad · LLM   ·   English  /  日本語  /  中文";
using assist::Action;
struct Demo {View title,text; Action action; View following{};};
constexpr Demo demos[]={
    {L"Mixed-language rescue",L"The client said mingtiankeyima but I haven't confirmed yet.",Action::reconsider},
    {L"Adjust tone",L"金曜日までに資料を送ってください。",Action::rewrite},
    {L"Translate an idiom",L"break the ice",Action::translate},
    {L"Check grammar",L"The list of items that were delivered yesterday are incomplete.",Action::review},
    {L"Continue a phrase",L"The report is ready. Please send",Action::complete},
    {L"Fill a gap · English",L"I look forward to ",Action::complete,L"from you."},
    {L"Fill a gap · 日本語",L"いつもお世話になって",Action::complete,L"ます。"},
    {L"Fill a gap · 中文",L"期待您的",Action::complete,L"。"}
};
constexpr View toolNames[]={L"Reconsider phrase",L"Keep English",L"Japanese",L"Chinese",L"Replace in context",
    L"Translate",L"Explain usage",L"Proofread",L"Rewrite",L"Find symbol",L"Format as math",
    L"Normalize typography",L"Continue writing\tCtrl+Shift+Space",L"Draft a reply"};
bool modelAvailable(const Options& o) {
    return o.assist.enabled && ((o.models.qwen() && assist::available()) ||
                                (o.models.compact() && assist::typingAvailable()));
}
#else
constexpr auto padTitle=L"Shiftless Pad · Classic   ·   English  /  日本語  /  中文";
#endif
constexpr View titles[]={L"Mix languages",L"Undo a correction",L"Look up a word",L"Finish a phrase"};
constexpr View examples[]={L"Hello konnichiwa,nihao!",L"teh  +  Backspace",L"friend  +  ",L"thank you  +  Tab"};
constexpr View prompts[]={
    L"Space converts a reading. A comma or period works too.",
    L"Press Backspace to restore “teh”. Type a space to keep it this time.",
    L"Use ↑ and ↓ to choose a translation, then press Enter.",
    L"Press Tab to add the gray words, or keep typing to ignore them."
};

struct Fonts {
    HFONT logo{},body{},small{},strong{},editor{},candidate{};
    void clear() {for (auto f:{logo,body,small,strong,editor,candidate}) if (f) DeleteObject(f);}
    ~Fonts() {clear();}
    void create(int dpi) {
        clear();
        const auto make=[dpi](int height,int weight) {
            return CreateFontW(-MulDiv(height,dpi,96),0,0,0,weight,0,0,0,DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,
                               DEFAULT_PITCH,L"Segoe UI");
        };
        logo=make(27,650); body=make(15,400); small=make(13,400);
        strong=make(15,600); editor=make(24,400); candidate=make(19,500);
    }
};
void box(HDC dc, RECT r, COLORREF bg, COLORREF border, int radius) {
    auto brush=CreateSolidBrush(bg);
    auto pen=CreatePen(PS_SOLID,1,border);
    auto b=SelectObject(dc,brush),p=SelectObject(dc,pen);
    RoundRect(dc,r.left,r.top,r.right,r.bottom,radius*2,radius*2);
    SelectObject(dc,b);SelectObject(dc,p);DeleteObject(brush);DeleteObject(pen);
}
void draw(HDC dc, RECT rect, View text, HFONT font, COLORREF color, UINT align=DT_LEFT) {
    auto old=SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT); SetTextColor(dc,color);
    DrawTextW(dc,text.data(),int(text.size()),&rect,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|align);
    SelectObject(dc,old);
}

class Pad {
    Lexicon lex=embedded();
    Session session{lex};
    Ranker ranker;
    Settings settings;
#if MORI_WITH_LLM
    Desk desk;
    assist::BoundaryReview review;
    HWND toolsButton{};
    RECT completionArea{};
    uint64_t completionGeneration=0;
    bool hasModel=false;
    CHARRANGE openingRange{};
#endif
    Options regular;
    bool testing;
    Text notice;
    HWND window{},edit{},toggle{},reset{},menuButton{},samples[4]{};
    Fonts fonts;
    RECT writing{},strip{},bounds{},buttonArea[MaxChoices]{};
    uint64_t buttonGeneration=0;
    size_t buttonPage=0;
    bool buttonsExpanded=false;
    int dpi=96,example=-1,ticks=0;
    bool active=true,changing=false,foreground=true;
    uint64_t submitted=0;
    WNDPROC original{};
    int px(int value) const {return MulDiv(value,dpi,96);}
    Text sample(int id) const {
        if (id==2) return Text(examples[id])+commandName(Key::translate,session.options());
        return id==0 && session.options().zhuyin ? L"Hello konnichiwa,su3cl3!" : Text(examples[id]);
    }
    static LRESULT CALLBACK editProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
        auto* self=reinterpret_cast<Pad*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
#if MORI_WITH_LLM
        if (!self->changing && externalEdit(msg,w)) {
            self->review.clear();
            self->session.interruptContinuation();
        }
#endif
        if (msg==WM_CHAR && !shortcut() && !(w==L' ' && (GetKeyState(VK_SHIFT)&0x8000)) &&
            relevant(wchar_t(w)) &&
            self->handle({Key::character,wchar_t(w)})) return 0;
        auto result=CallWindowProcW(self->original,hwnd,msg,w,l);
        if (msg==WM_PAINT || msg==WM_PRINTCLIENT) {
            HDC dc=msg==WM_PAINT ? GetDC(hwnd) : reinterpret_cast<HDC>(w);
            self->overlay(dc);
            if (msg==WM_PAINT) ReleaseDC(hwnd,dc);
        }
        return result;
    }
    CHARRANGE selection() const {
        CHARRANGE sel{};
        SendMessageW(edit,EM_EXGETSEL,0,LPARAM(&sel));
        return sel;
    }
    void select(LONG start,LONG end) {
        CHARRANGE sel{start,end};
        SendMessageW(edit,EM_EXSETSEL,0,LPARAM(&sel));
    }
    Text read(LONG start, LONG end) const {
        if (end<=start) return {};
        Text value(size_t(end-start)+1,L'\0');
        TEXTRANGEW r{{start,end},value.data()};
        const auto n=SendMessageW(edit,EM_GETTEXTRANGE,0,LPARAM(&r));
        value.resize(size_t(std::max<LRESULT>(0,n)));
        return value;
    }
    WindowText nearby(CHARRANGE r) const {
        const LONG a=std::max<LONG>(0,r.cpMin-LONG(LeftLimit));
        return {read(a,r.cpMin),read(r.cpMin,r.cpMax),read(r.cpMax,r.cpMax+LONG(RightLimit)),
                uint64_t(r.cpMin)+1};
    }
    void overlay(HDC dc) {
        if (!active || !dc) return;
        const auto& menu=session.panel();
        RECT r{}; GetClientRect(edit,&r);
        if (!GetWindowTextLengthW(edit)) {
            draw(dc,{px(2),0,r.right,px(34)},session.options().zhuyin
                ? L"Type here in English, romaji or Zhuyin…" : L"Type here in English, romaji or Pinyin…",
                fonts.editor,RGB(143,156,151));
            return;
        }
#if MORI_WITH_LLM
        if (foreground && review.visible()) {
            const auto r=selection();
            if (r.cpMin==r.cpMax) {
                auto text=nearby(r);
                if (auto preview=review.preview(session,text.view())) underline(edit,dc,*preview,text.position);
            }
        }
#endif
        if (menu.dismissed || menu.expanded || menu.ghost.empty()) return;
        const auto sel=selection();
        const auto next=read(sel.cpMax,sel.cpMax+1);
        if (!next.empty() && next!=L"\r" && next!=L"\n") return;
        POINTL pt{};
        SendMessageW(edit,EM_POSFROMCHAR,WPARAM(&pt),sel.cpMax);
        if (pt.x<0 || pt.y<0 || pt.x>=r.right) return;
        draw(dc,{pt.x,pt.y,r.right,pt.y+px(33)},menu.ghost,fonts.editor,RGB(123,149,142));
    }
    void update() {
        if (changing || !edit) return;
        notice.clear();
        const auto r=selection();
        if (active && foreground && r.cpMax-r.cpMin<=LONG(SelectionLimit)) {
            auto text=nearby(r);
            const auto& p=session.observe(text.view());
#if MORI_WITH_LLM
            if (!desk.hwnd()) {
                review.observe(session,text.view());
                if (review.pending()) SetTimer(window,Tick,16,nullptr);
            }
#endif
            if (p.dismissed || p.expanded) {
                if (ranker.pending()) ranker.clear();
            } else if (submitted!=p.generation) {
                submitted=p.generation;
                if (auto req=session.request(text.view())) {
                    ranker.submit(std::move(*req));
                    ticks=5;
                    SetTimer(window,Tick,16,nullptr);
                } else if (ranker.pending()) ranker.clear();
            }
        } else {
#if MORI_WITH_LLM
            review.clear();
#endif
            session.blur();
            ranker.clear();
        }
        auto dirty=strip;
        dirty.bottom+=px(50);
        InvalidateRect(window,&dirty,FALSE);
        InvalidateRect(edit,nullptr,TRUE);
    }
    void closeDesk() {
#if MORI_WITH_LLM
        desk.close();
#endif
    }
    bool handle(Event event) {
        if (!active || !foreground || changing) return false;
        closeDesk();
        const auto r=selection();
        if (r.cpMax-r.cpMin>LONG(SelectionLimit)) return false;
        const auto text=nearby(r);
#if MORI_WITH_LLM
        if (event.key==Key::cancel && (review.visible() || review.pending())) {
            review.clear();
            ranker.clear();
            session.press(text.view(),event);
            update();
            return true;
        }
#endif
        if (stalePreview(event,session.panel(),text.view())) {
            update();
            return false;
        }
        const auto e=session.press(text.view(),event);
        if (event.key==Key::cancel) ranker.clear();
        if (!e.handled) return false;
        changing=true;
        if (e.write) {
            const LONG start=r.cpMin-LONG(e.before);
            SendMessageW(edit,EM_STOPGROUPTYPING,0,0);
            select(start,r.cpMax+LONG(e.after));
            SendMessageW(edit,EM_REPLACESEL,TRUE,LPARAM(e.text.c_str()));
            if (e.back) {
                const auto pos=start+LONG(e.text.size()-e.back);
                select(pos,pos);
            }
            SendMessageW(edit,EM_STOPGROUPTYPING,0,0);
        } else if (e.stepOver) {
            select(r.cpMax+1,r.cpMax+1);
        }
        changing=false;
        update();
        return true;
    }
    void tryExample(int id) {
        if (!active) toggleMode();
        SetFocus(edit);
        // Keep any selection intact. Examples append on a fresh line.
        if (GetWindowTextLengthW(edit)>0) {
            select(-1,-1);
            SendMessageW(edit,EM_REPLACESEL,TRUE,LPARAM(L"\r"));
        }
        example=id;
        const auto mixed=sample(0);
        const View words[]={mixed,L"teh ",L"friend",L"thank you"};
        for (auto c:words[id]) SendMessageW(edit,WM_CHAR,c,1);
        if (id==2) handle({Key::translate});
        update();
        InvalidateRect(window,nullptr,FALSE);
    }
    void toggleMode() {
        closeDesk();
        active=!active;example=-1;
        session.blur();
        ranker.clear();
        SetWindowTextW(toggle,active ? L"Assistance on" : L"Passthrough");
#if MORI_WITH_LLM
        EnableWindow(toolsButton,active);
        InvalidateRect(toolsButton,nullptr,FALSE);
#endif
        SetFocus(edit);update();InvalidateRect(window,nullptr,FALSE);
    }
    void inform(View message) {
        notice=message;
        InvalidateRect(window,&strip,FALSE);
    }
    bool save(bool explicitChange=false) {
        if (testing || settings.save(session,explicitChange)) return true;
        inform(L"Couldn’t save. Check the profile or reopen Shiftless Pad to load changes from another app.");
        return false;
    }
#if MORI_WITH_LLM
    void showDesk(Key key,std::optional<Action> action={}) {
        if (!active || !foreground) return;
        desk.close();
        SetFocus(edit);
        const bool options=key==Key::cancel;
        auto anchor=std::make_shared<WindowText>();
        if (!options && !Desk::snapshot(edit,*anchor)) {
            inform(L"Select up to 4,096 UTF-16 units to use the writing tools.");return;
        }
        openingRange=selection();
        auto marker=key==Key::review && !action ? review.preview(session,anchor->view()) : std::nullopt;
        review.clear();
        ranker.clear();KillTimer(window,Tick);
        if (!desk.open(window,session,*anchor,key,[this,anchor](const Edit& change) {
                if (!active || !foreground || !session.options().assist.enabled) return;
                changing=true;
                const bool applied=Desk::replace(edit,*anchor,change);
                changing=false;
                session.blur();update();
                inform(applied ? L"Applied once. Press Ctrl+Z to undo the group." :
                                 L"Nothing changed. Check the selection and document length, then retry.");
            },[this] {
                const auto& o=session.options();
                if (o.mode!=Mode::incognito) regular=o;
                hasModel=modelAvailable(o);
                ranker.clear();
                update();
                InvalidateRect(window,nullptr,FALSE);
                InvalidateRect(toolsButton,nullptr,FALSE);
                if (o.mode!=Mode::incognito) save(true);
            },[this,anchor](WindowText& out) {
                if (!active || !foreground || !Desk::expanded(edit,out)) return false;
                *anchor=out;
                return true;
            },action,std::move(marker)))
            inform(L"Writing tools unavailable. Hold Shift with the command key to use the dictionary.");
    }
    void tryTool(size_t index) {
        if (!active) return;
        desk.close();
        SetFocus(edit);
        const auto& demo=demos[index];
        const bool phonetic=demo.action==Action::reconsider && session.options().zhuyin;
        const View body=phonetic ? View(L"The client said ㄋㄧˇㄏㄠˇ to the team.") : demo.text;
        changing=true;
        select(-1,-1);
        if (GetWindowTextLengthW(edit)) SendMessageW(edit,EM_REPLACESEL,TRUE,LPARAM(L"\r"));
        const auto start=selection().cpMin;
        SendMessageW(edit,EM_REPLACESEL,TRUE,LPARAM(body.data()));
        if (!demo.following.empty()) {
            const auto caret=selection().cpMin;
            SendMessageW(edit,EM_REPLACESEL,TRUE,LPARAM(demo.following.data()));
            select(caret,caret);
        } else if (demo.action==Action::reconsider) {
            const View reading=phonetic ? L"ㄋㄧˇㄏㄠˇ" : L"mingtiankeyima";
            const auto first=start+LONG(body.find(reading));
            select(first,first+LONG(reading.size()));
        } else if (demo.action!=Action::complete) select(start,start+LONG(body.size()));
        changing=false;
        session.blur();update();
        if (session.options().assist.enabled)
            showDesk(demo.action==Action::translate ? Key::translate : Key::review,demo.action);
        else inform(L"Edit this example freely. Enable LLM assistance in Writing tools to compare a preview.");
    }
#endif
    void addSelected() {
        if (!active || session.options().mode==Mode::incognito) {
            inform(L"Enable assistance and leave incognito to add a word.");
            return;
        }
        auto r=selection();
        const auto text=r.cpMax-r.cpMin<=LONG(SelectionLimit) ? read(r.cpMin,r.cpMax) : Text{};
        auto trim=[](View word) {
            while (word.starts_with(L" ")) word.remove_prefix(1);
            while (word.ends_with(L" ")) word.remove_suffix(1);
            return word;
        };
        auto split=text.find(L'=');
        const View key=trim(View(text).substr(0,split));
        const View replacement=split==Text::npos ? key : trim(View(text).substr(split+1));
        if (!session.addWord(key,replacement,script(replacement))) {
            inform(L"Select a name or shortcut like  myname=山田  and press F2. Use letters for the key.");
            return;
        }
        ranker.clear();
        update();
        if (save()) inform(Text(regular.remember ? L"Saved  " : L"Added for this session   ")+Text(key)+L"   →   "+Text(replacement));
    }
    void command(int id) {
        if (!id) {SetFocus(edit);return;}
        closeDesk();
        SetFocus(edit);
        if (id==NewWord) {addSelected();return;}
#if MORI_WITH_LLM
        if (id==ToolsSettings) {showDesk(Key::cancel);return;}
        if (id==ToolsButton) {toolsMenu();return;}
        if (id>=ToolFirst && id<ToolFirst+int(std::size(toolNames))) {
            const auto action=Action(id-ToolFirst);
            showDesk(action==Action::translate ? Key::translate : Key::review,action);
            return;
        }
        if (id>=ExampleFirst && id<ExampleFirst+int(std::size(demos))) {tryTool(id-ExampleFirst);return;}
#endif
        const bool hidden=session.options().mode==Mode::incognito;
        auto next=hidden ? session.options() : regular;
        bool persist=false;
        if (id==Dictionary || id==Shortcuts || id==ModelSettings) {
            if (hidden || !active) return;
            ranker.clear();
#if MORI_WITH_LLM
            review.clear();
#endif
            session.blur();
            if (id==Dictionary) {
                const bool changed=manageWords(window,session);
                SetFocus(edit);update();
                if (changed && save()) inform(next.remember ? L"Saved your personal dictionary." :
                    L"Dictionary updated for this session.");
                return;
            }
            bool changed=false;
            if (id==Shortcuts) changed=chooseShortcuts(window,next);
#if MORI_WITH_LLM
            if (id==ModelSettings) changed=chooseModels(window,next);
#endif
            SetFocus(edit);
            if (!changed) {update();return;}
            persist=true;
        } else if (id>=Writing && id<=Private) {
            next=regular;
            next.mode=Mode(id-Writing);
        } else if (id==Forget) {
            if (hidden || (!testing && MessageBoxW(window,
                L"Remove all personal words and learned rankings from this pad and its saved profile?",
                L"Forget personal words",MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)!=IDYES)) return;
            session.forgetWords();
            persist=next.remember;
        } else {
            switch (id) {
            case Zhuyin:next.zhuyin=!next.zhuyin;break;
            case Simplified:case Taiwan:case HongKong:
                next.traditional=id!=Simplified;
                next.hongKong=id==HongKong;
                break;
            case Spacing:next.spacing=!next.spacing;break;
            case Automatic:next.automatic=!next.automatic;break;
            case Conversion:next.conversion=!next.conversion;break;
            case Spelling:next.spelling=!next.spelling;break;
            case Punctuation:next.punctuation=!next.punctuation;break;
            case Pairing:next.pairing=!next.pairing;break;
            case Adaptive:if (hidden) return;next.adaptive=!next.adaptive;break;
            case Remember:if (hidden) return;next.remember=!next.remember;break;
            case Shared:if (hidden) return;next.shared=!next.shared;break;
            default:return;
            }
            persist=!hidden;
        }
        if (next.mode!=Mode::incognito) regular=next;
        session.configure(next);
#if MORI_WITH_LLM
        hasModel=modelAvailable(next);
        InvalidateRect(toolsButton,nullptr,FALSE);
#endif
        ranker.clear();
        ranker.setShared(session.options().shared);
        example=-1;
        update();InvalidateRect(window,nullptr,FALSE);
        InvalidateRect(samples[0],nullptr,FALSE);
        InvalidateRect(samples[2],nullptr,FALSE);
        if (persist && !save(true)) return;
        if (id==Zhuyin) {
            const auto hint=next.zhuyin ? L"Zhuyin   ·   su3cl3   →   ㄋㄧˇㄏㄠˇ   →   你好" :
                                          L"Pinyin   ·   nihao   →   你好";
            inform(Text(hint)+(next.automatic && next.conversion && next.mode!=Mode::code ?
                Text(L"     Press Space to convert.") : L"     Press "+commandName(Key::reparse,next)+L" to choose."));
        }
        if (id==Forget) inform(L"Cleared personal words and learned rankings.");
        if (id==Remember) inform(next.remember ? L"Words and rankings will be saved for your Windows account."
                                                : L"Saved words and rankings removed. Changes now last for this session.");
        if (id==Shared && next.shared) inform(L"Start ShiftlessWorker.exe for shared ranking. Shiftless also works without it.");
    }
    void menu() {
        auto popup=CreatePopupMenu();
        if (!popup) return;
        const auto o=session.options();
        const bool normal=o.mode!=Mode::incognito;
        auto add=[&](UINT id,const wchar_t* name,bool checked=false,bool enabled=true) {
            AppendMenuW(popup,MF_STRING|(checked ? MF_CHECKED : 0)|(enabled ? 0 : MF_GRAYED),id,name);
        };
        auto divider=[&]{AppendMenuW(popup,MF_SEPARATOR,0,nullptr);};
        add(Writing,L"Writing",o.mode==Mode::writing);
        add(Chat,L"Chat",o.mode==Mode::chat);
        add(Code,L"Code  ·  manual commands only",o.mode==Mode::code);
        add(Private,L"Incognito",!normal);
        divider();
        add(Zhuyin,L"Zhuyin (Taiwan)  注音",o.zhuyin);
        add(Simplified,L"Simplified Chinese  简体");
        add(Taiwan,L"Traditional Chinese  ·  Taiwan  臺灣");
        add(HongKong,L"Traditional Chinese  ·  Hong Kong  香港");
        CheckMenuRadioItem(popup,Simplified,HongKong,!o.traditional ? Simplified : o.hongKong ? HongKong : Taiwan,
                           MF_BYCOMMAND);
        divider();
        add(Automatic,L"Automatic edits",o.automatic);
        if (auto edits=CreatePopupMenu()) {
            auto option=[&](UINT id,const wchar_t* name,bool checked) {
                AppendMenuW(edits,MF_STRING|(checked ? MF_CHECKED : 0),id,name);
            };
            option(Conversion,L"Convert readings",o.conversion);
            option(Spelling,L"Correct spelling",o.spelling);
            option(Punctuation,L"Localize punctuation",o.punctuation);
            option(Spacing,L"Space between English and CJK",o.spacing);
            option(Pairing,L"Pair brackets and quotes",o.pairing);
            AppendMenuW(popup,MF_POPUP,UINT_PTR(edits),L"Automatic edit options");
        }
        add(Adaptive,L"Learn phrase suggestions this session",normal && o.adaptive,normal);
        add(Shortcuts,L"Keyboard shortcuts…",false,normal && active);
        divider();
        add(NewWord,L"Add selected name or key=value\tF2",false,normal && active);
        add(Dictionary,L"Personal dictionary and snippets…",false,normal && active);
        add(Remember,L"Save words and rankings on this PC",o.remember,normal);
        add(Forget,L"Forget words and rankings…",false,normal);
        divider();
        add(Shared,L"Use local ShiftlessWorker when running",o.shared,normal);
#if MORI_WITH_LLM
        divider();
        add(ToolsSettings,L"LLM assistance and vocabulary…\tCtrl+Shift+F10",false,active);
        add(ModelSettings,L"Local models and resources…",false,normal && active);
        add(ToolsButton,L"Writing tools and examples…",false,active);
#endif
        RECT r{};GetWindowRect(menuButton,&r);
        int id=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTALIGN,
                              r.right,r.bottom,0,window,nullptr);
        DestroyMenu(popup);
        command(id);
    }
#if MORI_WITH_LLM
    void toolsMenu() {
        if (!active) return;
        auto popup=CreatePopupMenu();
        if (!popup) return;
        AppendMenuW(popup,MF_STRING,ToolsSettings,L"LLM assistance and vocabulary…\tCtrl+Shift+F10");
        auto choices=CreatePopupMenu();
        for (size_t i=0;i<std::size(demos);++i)
            AppendMenuW(choices,MF_STRING,ExampleFirst+i,demos[i].title.data());
        AppendMenuW(popup,MF_POPUP,UINT_PTR(choices),L"Append an editable example");
        AppendMenuW(popup,MF_SEPARATOR,0,nullptr);
        for (size_t i=0;i<std::size(toolNames);++i) {
            Text name(toolNames[i]);
            switch (Action(i)) {
            case Action::reconsider:name+=L"\t"+commandName(Key::reparse,session.options());break;
            case Action::replace:name+=L"\t"+commandName(Key::synonyms,session.options());break;
            case Action::translate:name+=L"\t"+commandName(Key::translate,session.options());break;
            case Action::review:name+=L"\t"+commandName(Key::review,session.options());break;
            default:break;
            }
            AppendMenuW(popup,MF_STRING|(assist::allowed(session.options(),Action(i)) ? 0 : MF_GRAYED),
                        ToolFirst+i,name.c_str());
        }
        RECT r{};GetWindowRect(toolsButton,&r);
        const auto id=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_NONOTIFY|TPM_BOTTOMALIGN,
                                     r.left,r.top,0,window,nullptr);
        DestroyMenu(popup);
        command(id);
    }
#endif
    void layout() {
        buttonGeneration=0;
#if MORI_WITH_LLM
        completionGeneration=0;
#endif
        GetClientRect(window,&bounds);
        const int pad=px(32),gap=px(10);
        const auto w=bounds.right,h=bounds.bottom;
        writing={pad,px(87),w-pad,h-px(204)};
        strip={pad,writing.bottom-px(67),w-pad,writing.bottom};
        MoveWindow(edit,pad+px(21),writing.top+px(18),w-pad*2-px(42),strip.top-writing.top-px(30),TRUE);
        MoveWindow(toggle,w-pad-px(149),px(24),px(149),px(38),TRUE);
        MoveWindow(reset,w-pad-px(245),px(24),px(84),px(38),TRUE);
        MoveWindow(menuButton,w-pad-px(351),px(24),px(106),px(38),TRUE);
#if MORI_WITH_LLM
        MoveWindow(toolsButton,pad+px(148),h-px(147),px(290),px(35),TRUE);
#endif
        int tile=(w-pad*2-3*gap)/4;
        for (int i=0;i<4;++i) MoveWindow(samples[i],pad+(tile+gap)*i,h-px(106),
            i==3 ? w-2*pad-3*(tile+gap) : tile,px(76),TRUE);
        InvalidateRect(window,nullptr,TRUE);
    }
    void init(HWND hwnd) {
        window=hwnd;
        if (!testing) settings.load(session,Mode::writing);
        regular=session.options();
        ranker.setShared(regular.shared);
        dpi=GetDpiForWindow(hwnd); fonts.create(dpi);
        edit=CreateWindowExW(0,MSFTEDIT_CLASS,L"",WS_VISIBLE|WS_CHILD|ES_MULTILINE|ES_WANTRETURN|
              ES_AUTOVSCROLL|ES_NOHIDESEL|WS_VSCROLL,0,0,1,1,hwnd,HMENU(10),nullptr,nullptr);
        SendMessageW(edit,EM_SETTEXTMODE,TM_PLAINTEXT,0);
        SendMessageW(edit,EM_SETBKGNDCOLOR,0,white);
        SendMessageW(edit,WM_SETFONT,WPARAM(fonts.editor),TRUE);
        SendMessageW(edit,EM_EXLIMITTEXT,0,1024*1024);
        SendMessageW(edit,EM_SETEVENTMASK,0,ENM_CHANGE|ENM_SELCHANGE);
        SetWindowLongPtrW(edit,GWLP_USERDATA,LONG_PTR(this));
        original=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(edit,GWLP_WNDPROC,LONG_PTR(editProc)));
        auto button=[&](int id, const wchar_t* title) {
            return CreateWindowExW(0,L"BUTTON",title,WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,
                                    0,0,1,1,hwnd,HMENU(INT_PTR(id)),nullptr,nullptr);
        };
        toggle=button(Toggle,L"Assistance on");
        reset=button(Reset,L"Clear");
        menuButton=button(MenuButton,L"Settings");
#if MORI_WITH_LLM
        hasModel=modelAvailable(regular);
        toolsButton=button(ToolsButton,L"Writing tools");
#endif
        for (int i=0;i<4;++i) samples[i]=button(First+i,titles[i].data());
        layout();SetFocus(edit);update();
        if (!testing && !settings.healthy()) inform(L"Profile unavailable. Using session defaults.");
    }
    void button(const DRAWITEMSTRUCT& item) {
        auto dc=item.hDC;
        const auto r=item.rcItem;
        const int id=int(item.CtlID);
        const bool down=(item.itemState&ODS_SELECTED)!=0;
        auto background=CreateSolidBrush(paper); FillRect(dc,&r,background);DeleteObject(background);
        if (id==Toggle) {
            box(dc,r,active ? mint : white,active ? mint : line,px(20));
            const int x=px(20),y=r.bottom/2;
            box(dc,{x-px(4),y-px(4),x+px(5),y+px(5)},active ? jade : muted,active ? jade : muted,px(5));
            draw(dc,{px(35),0,r.right,r.bottom},active ? L"Assistance on" : L"Passthrough",
                 fonts.strong,active ? jade : muted);
        } else if (id==Reset || id==MenuButton) {
            draw(dc,r,id==Reset ? L"Clear" : L"Settings  ▾",fonts.strong,down ? jade : muted,DT_CENTER);
#if MORI_WITH_LLM
        } else if (id==ToolsButton) {
            const auto& o=session.options();
            const auto status=!active ? L"paused" : !o.assist.enabled ? L"LLM off" :
                o.models.backend==Backend::rules ? L"Local rules" : !hasModel ? L"LLM unavailable" :
                o.assist.manual || o.mode==Mode::code ? L"LLM manual" : L"LLM active";
            box(dc,r,down ? mint : white,line,px(8));
            draw(dc,r,Text(L"Writing tools   ·   ")+status+L"   ▾",fonts.strong,active ? jade : muted,DT_CENTER);
#endif
        } else {
            const auto n=id-First;
            box(dc,r,down ? mint : white,down ? jade : line,px(11));
            draw(dc,{px(14),px(10),r.right-px(8),px(35)},titles[n],fonts.strong,ink);
            draw(dc,{px(14),px(36),r.right-px(6),px(62)},sample(n),fonts.small,muted);
        }
    }
    void suggestions(HDC dc) {
        const auto& p=session.panel();
        const auto y=strip.top, start=strip.left+px(20), end=strip.right-px(20);
        box(dc,{start,y,end,y+1},line,line,0);
        for (auto& r:buttonArea) r={};
        buttonGeneration=p.generation;
        buttonPage=p.pageStart();
        buttonsExpanded=p.expanded;
#if MORI_WITH_LLM
        completionGeneration=0;
#endif
        const RECT text{start,y,end,strip.bottom};
        if (!notice.empty()) {
            draw(dc,text,notice,fonts.body,jade);
        } else if (!active) {
            draw(dc,text,L"Passthrough is on. Keys go straight to the editor.",fonts.body,muted);
#if MORI_WITH_LLM
        } else if (review.visible() && !p.expanded && p.ghost.empty() && p.choices.empty()) {
            draw(dc,text,review.caption(),fonts.strong,jade);
#endif
        } else if (!p.visible()) {
            draw(dc,text,example<0 ? L"Press Space to convert a reading. Backspace restores the original." :
                 prompts[example],fonts.body,muted);
        } else if (!p.expanded && !p.ghost.empty()) {
            auto prompt=L"Tab   →   ";
#if MORI_WITH_LLM
            if (p.canTakeWord()) prompt=p.assisted ? L"Assisted  ·  → word  ·  Tab all     " : L"→ word  ·  Tab all     ";
            else if (p.midLine) prompt=L"Tab   ·   Insert     ";
            else if (p.assisted) prompt=L"Assisted   ·   Tab   →   ";
            const auto caption=prompt+completionText(p);
            auto font=fonts.candidate;
            auto width=[&] {
                auto prev=SelectObject(dc,font);
                SIZE size{};GetTextExtentPoint32W(dc,caption.data(),int(caption.size()),&size);
                SelectObject(dc,prev);
                return size.cx;
            };
            if (width()+px(28)>end-start) font=fonts.body;
            completionArea={start,y+px(10),std::min<LONG>(end,start+width()+px(28)),strip.bottom-px(10)};
            completionGeneration=p.generation;
            box(dc,completionArea,mint,mint,px(8));
            auto label=completionArea;label.left+=px(14);
            draw(dc,label,caption,font,jade);
#else
            draw(dc,text,prompt+p.ghost,fonts.candidate,jade);
#endif
        } else if (p.expanded && p.pageSize()) {
            // Keep numbers fixed as the cursor moves. Show every numbered
            // choice, even when a single horizontal row wouldn't fit.
            const int count=int(p.pageSize());
            const int columns=count>4 ? 3 : count>1 ? 2 : 1;
            const int rows=(count+columns-1)/columns;
            const int cellHeight=(strip.bottom-y-px(4))/rows;
            const int cellWidth=(end-start)/columns;
            for (int j=0;j<count;++j) {
                const auto i=p.pageStart()+j;
                const int x=start+(j%columns)*cellWidth;
                const int top=y+px(3)+(j/columns)*cellHeight;
                auto& r=buttonArea[i];
                r={x,top,x+cellWidth-px(4),top+cellHeight-px(1)};
                if (i==p.cursor) box(dc,r,mint,mint,px(5));
                draw(dc,{x+px(8),r.top,x+px(23),r.bottom},std::to_wstring(j+1),fonts.small,jade);
                draw(dc,{x+px(25),r.top,r.right-px(4),r.bottom},p.choices[i].text,
                     rows==3 ? fonts.body : fonts.candidate,i==p.cursor ? jade : ink);
            }
        } else {
            if (p.choices.empty()) {
                draw(dc,text,p.phonetic,fonts.candidate,muted);
                return;
            }
            const auto& best=p.choices[p.cursor];
            auto status=best.automatic ? L"Space" : L"↓  Choose";
            draw(dc,{end-px(90),y,end,strip.bottom},status,fonts.strong,jade,DT_RIGHT);
            View reading=p.phonetic.empty() ? label(best.source,best.language) : View(p.phonetic);
#if MORI_WITH_LLM
            if (p.phonetic.empty() && p.assisted) reading=L"Assisted";
#endif
            const int labelWidth=p.phonetic.empty() ? px(100) :
                std::clamp(px(16*int(reading.size())+18),px(100),px(210));
            draw(dc,{start,y,start+labelWidth-px(5),strip.bottom},reading,fonts.body,muted);
            int x=start+labelWidth;
            for (size_t j=0;j<p.pageSize();++j) {
                const auto i=p.pageStart()+(p.cursor-p.pageStart()+j)%p.pageSize();
                const auto& value=p.choices[i].text;
                auto old=SelectObject(dc,fonts.candidate);
                SIZE size{};GetTextExtentPoint32W(dc,value.c_str(),int(value.size()),&size);SelectObject(dc,old);
                const int limit=end-px(105);
                if (j && x+size.cx+px(30)>limit) break;
                auto& r=buttonArea[i];
                r={x,y+px(13),std::min<int>(limit,x+size.cx+px(30)),strip.bottom-px(13)};
                if (!j) box(dc,r,mint,mint,px(8));
                draw(dc,r,value,fonts.candidate,j ? ink : jade,DT_CENTER);
                x=r.right+px(4);
            }
        }
    }
    void paint(HDC dc) {
        const int w=bounds.right,h=bounds.bottom,pad=px(32);
        RECT dirty{};
        if (GetClipBox(dc,&dirty)==NULLREGION || IsRectEmpty(&dirty)) return;
        // The usual invalidation covers just the candidate row. A large
        // maximized window must not allocate a full-screen bitmap per key.
        const int dx=dirty.right-dirty.left,dy=dirty.bottom-dirty.top;
        auto surface=CreateCompatibleDC(dc);
        auto bitmap=CreateCompatibleBitmap(dc,dx,dy);
        auto old=SelectObject(surface,bitmap);
        SetViewportOrgEx(surface,-dirty.left,-dirty.top,nullptr);
        auto brush=CreateSolidBrush(paper); FillRect(surface,&bounds,brush);DeleteObject(brush);
        box(surface,{pad,px(24),pad+px(39),px(63)},jade,jade,px(11));
        for (int i=0;i<3;++i) {
            const auto x=pad+px(9+i*8);
            box(surface,{x,px(33+(i==1 ? 0 : 6)),x+px(5),px(54)},i==2 ? RGB(171,229,192) : white,
                i==2 ? RGB(171,229,192) : white,px(3));
        }
        constexpr View brand=L"Shiftless";
        auto previous=SelectObject(surface,fonts.logo);
        SIZE extent{};
        GetTextExtentPoint32W(surface,brand.data(),int(brand.size()),&extent);
        SelectObject(surface,previous);
        const int brandEnd=px(83)+extent.cx;
        draw(surface,{px(83),px(17),brandEnd+px(6),px(68)},brand,fonts.logo,ink);
        const auto o=session.options();
        constexpr View modes[]={L"Writing",L"Chat",L"Code",L"Incognito",L"Passthrough"};
        const auto separator=w<px(830) ? L" · " : L"   ·   ";
        Text status(modes[int(o.mode)]);
        if (o.zhuyin) status.append(separator).append(L"注音");
        status.append(separator).append(!o.traditional ? L"简体" : o.hongKong ? L"繁體 HK" : L"繁體 TW");
        draw(surface,{brandEnd+px(14),px(22),w-px(390),px(68)},status,fonts.body,muted);
        box(surface,writing,white,line,px(15));
        suggestions(surface);
        Text help=L"F2   Add word       "+commandName(Key::reparse,o)+L"   Reparse       "+
            commandName(Key::synonyms,o)+L"   Synonyms       "+commandName(Key::translate,o)+
            L"   Translate       "+commandName(Key::review,o)+L"   Review       Tab   Complete       Esc   Keep";
#if MORI_WITH_LLM
        if (session.predictionsPaused()) help=L"Predictions paused     ·     Ctrl+Shift+F11 to resume";
        else if (review.visible() && (!session.panel().ghost.empty() || !session.panel().choices.empty()))
            help=review.caption();
#endif
        const auto& panel=session.panel();
        if (panel.expanded && panel.pageSize()) {
            help=panel.pageSize()>1 ? L"1–"+std::to_wstring(panel.pageSize())+L"   Choose" : L"1   Choose";
            if (panel.choices.size()>PageChoices) help+=L"       PgUp / PgDn   Page "+
                std::to_wstring(panel.pageStart()/PageChoices+1)+L" / "+
                std::to_wstring((panel.choices.size()+PageChoices-1)/PageChoices);
            help+=L"       ↑ ↓   Move       Esc   Keep       ↵   "+panel.choices[panel.cursor].text;
        }
        draw(surface,{pad,h-px(199),w-pad,h-px(151)},help,fonts.small,muted);
        draw(surface,{pad,h-px(149),w-pad,h-px(110)},L"Try an example",fonts.strong,ink);
        draw(surface,{pad,h-px(149),w-pad,h-px(110)},o.mode==Mode::incognito ? L"Incognito   ·   Learning off" :
             o.remember ? L"On device   ·   Learning saved" : L"On device   ·   Session only",fonts.small,muted,DT_RIGHT);
        SetViewportOrgEx(surface,0,0,nullptr);
        BitBlt(dc,dirty.left,dirty.top,dx,dy,surface,0,0,SRCCOPY);
        SelectObject(surface,old);DeleteObject(bitmap);DeleteDC(surface);
    }
    LRESULT message(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
        switch(msg) {
        case WM_CREATE: init(hwnd); return edit ? 0 : -1;
        case WM_GETMINMAXINFO:
            reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize={px(780),px(520)};return 0;
        case WM_SIZE: if (edit && w!=SIZE_MINIMIZED) layout();return 0;
        case WM_ACTIVATEAPP:
            foreground=w!=0;
            if (!foreground) {
                closeDesk();
#if MORI_WITH_LLM
                review.clear();
#endif
                ranker.clear();
                KillTimer(hwnd,Tick);
                session.blur();
                InvalidateRect(window,&strip,FALSE);
                if (edit) InvalidateRect(edit,nullptr,TRUE);
            } else update();
            break;
        case WM_DPICHANGED: {
            dpi=HIWORD(w); fonts.create(dpi);
            SendMessageW(edit,WM_SETFONT,WPARAM(fonts.editor),TRUE);
            auto r=reinterpret_cast<RECT*>(l);
            SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER);
            return 0;
        }
        case WM_SETFOCUS: if (edit) SetFocus(edit);return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(hwnd,&ps);paint(dc);EndPaint(hwnd,&ps);return 0;}
        case WM_PRINTCLIENT:paint(HDC(w));return 0;
        case WM_DRAWITEM:button(*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
        case WM_COMMAND:
            if (LPARAM(edit)==l && HIWORD(w)==EN_CHANGE) {
                closeDesk();
                update();
            }
            else if (HIWORD(w)==BN_CLICKED) {
                int id=LOWORD(w);
                if (id==Toggle) toggleMode();
                if (id==MenuButton) menu();
#if MORI_WITH_LLM
                if (id==ToolsButton) toolsMenu();
#endif
                if (id==Reset) {
                    closeDesk();
                    example=-1;
                    select(0,-1);SendMessageW(edit,EM_REPLACESEL,TRUE,LPARAM(L""));
                    session.blur();ranker.clear();SetFocus(edit);update();
                }
                if (id>=First && id<First+4) tryExample(id-First);
            }
            return 0;
        case WM_NOTIFY:
            if (reinterpret_cast<NMHDR*>(l)->code==EN_SELCHANGE) {
#if MORI_WITH_LLM
                const auto& r=reinterpret_cast<SELCHANGE*>(l)->chrg;
                if (desk.hwnd() && (r.cpMin!=openingRange.cpMin || r.cpMax!=openingRange.cpMax)) desk.close();
#endif
                update();
            }
            return 0;
        case WM_TIMER:
            if (w==Tick) {
#if MORI_WITH_LLM
                if (review.pending() && active && foreground) {
                    const auto sel=selection();
                    if (sel.cpMin!=sel.cpMax) review.clear();
                    else if (review.poll(session,nearby(sel).view())) {
                        InvalidateRect(hwnd,nullptr,FALSE);
                        InvalidateRect(edit,nullptr,TRUE);
                    }
                }
#endif
                if (auto r=ranker.poll(); r && active && foreground && r->generation==session.panel().generation) {
                    const auto sel=selection();
                    if (sel.cpMin!=sel.cpMax || nearby(sel).view().stamp()!=session.panel().stamp) update();
                    else if (session.rerank(*r)) {
                        ticks=0; submitted=session.panel().generation;InvalidateRect(hwnd,&strip,FALSE);
                        InvalidateRect(edit,nullptr,TRUE);
                    }
                }
#if MORI_WITH_LLM
                if (review.pending()) return 0;
#endif
                if (--ticks<=0 && !ranker.pending()) KillTimer(hwnd,Tick);
            }
            return 0;
        case WM_LBUTTONDOWN:
#if MORI_WITH_LLM
            if (completionGeneration && completionGeneration==session.panel().generation &&
                PtInRect(&completionArea,{GET_X_LPARAM(l),GET_Y_LPARAM(l)})) {
                if (!session.panel().expanded && !session.panel().dismissed) handle({Key::tab});
                SetFocus(edit);return 0;
            }
#endif
            if (!buttonGeneration || buttonGeneration!=session.panel().generation ||
                buttonPage!=session.panel().pageStart() || buttonsExpanded!=session.panel().expanded ||
                session.panel().dismissed || !notice.empty())
                {SetFocus(edit);return 0;}
            for (size_t i=0;i<session.panel().choices.size();++i) {
                const POINT pos{GET_X_LPARAM(l),GET_Y_LPARAM(l)};
                if (!PtInRect(&buttonArea[i],pos)) continue;
                const auto r=selection();
                if (r.cpMax-r.cpMin>LONG(SelectionLimit) || nearby(r).view().stamp()!=session.panel().stamp) {
                    update();break;
                }
                if (!session.panel().expanded && !handle({Key::next})) break;
                const auto start=session.panel().pageStart();
                if (i>=start && i<start+session.panel().pageSize()) handle({Key::pick,wchar_t(L'1'+i-start)});
                break;
            }
            SetFocus(edit);return 0;
        case WM_DESTROY:
            closeDesk();
            if (!testing && session.options().remember) settings.save(session);
            PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(hwnd,msg,w,l);
    }
public:
    explicit Pad(bool test=false) : testing(test) {}
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
        if (msg==WM_NCCREATE) SetWindowLongPtrW(hwnd,GWLP_USERDATA,
            LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
        auto self=reinterpret_cast<Pad*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
        return self ? self->message(hwnd,msg,w,l) : DefWindowProcW(hwnd,msg,w,l);
    }
    int run() {
        MSG m{};
        while (GetMessageW(&m,nullptr,0,0)>0) {
#if MORI_WITH_LLM
            if (desk.dialogMessage(m)) continue;
#endif
            if (m.hwnd==edit && (m.message==WM_KEYDOWN || (m.message==WM_SYSKEYDOWN && m.wParam==VK_F10))) {
                const bool shift=GetKeyState(VK_SHIFT)<0;
                if (shift && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_MENU)>=0 &&
                    GetKeyState(VK_LWIN)>=0 && GetKeyState(VK_RWIN)>=0) {
                    if (m.wParam==VK_F12) {
                        if (!(m.lParam&(1L<<30))) toggleMode();
                        continue;
                    }
#if MORI_WITH_LLM
                    if (active && m.wParam==VK_F11 && session.options().assist.enabled) {
                        if (!(m.lParam&(1L<<30))) {
                            review.clear();ranker.clear();
                            session.pausePredictions(!session.predictionsPaused());
                            update();InvalidateRect(window,nullptr,FALSE);
                        }
                        continue;
                    }
                    if (active && (m.wParam==VK_F10 || (m.wParam==VK_SPACE && session.options().assist.enabled))) {
                        showDesk(m.wParam==VK_F10 ? Key::cancel : Key::tab);continue;
                    }
#endif
                }
                if (!shortcut()) {
                    example=-1;
                    if (m.wParam==VK_F2) {closeDesk();addSelected();continue;}
                    if (m.wParam==VK_F10 && !shift) {menu();continue;}
#if MORI_WITH_LLM
                    if (auto key=commandKey(m.wParam,session.options()); key && active && session.options().assist.enabled) {
                        if (!shift) {showDesk(*key);continue;}
                        if (handle({*key})) continue;
                    }
#endif
                    if (auto e=specialKey(m.wParam,session.panel(),session.options()); e && handle(*e)) continue;
                }
            }
            TranslateMessage(&m);DispatchMessageW(&m);
        }
        return int(m.wParam);
    }
    int test() {
        if (!testManagement(window,lex)) return 130;
#if MORI_WITH_LLM
        if (!testModels(window)) return 137;
#endif
        command(Conversion);command(Spelling);command(Punctuation);command(Spacing);command(Pairing);command(Adaptive);
        const auto& disabled=session.options();
        if (!disabled.automatic || disabled.conversion || disabled.spelling || disabled.punctuation ||
            disabled.spacing || disabled.pairing || disabled.adaptive) return 131;
        command(Conversion);command(Spelling);command(Punctuation);command(Spacing);command(Pairing);command(Adaptive);
        SetWindowTextW(edit,L"shi");select(3,3);
        if (!handle({Key::reparse}) || !handle({Key::nextPage}) || session.panel().pageStart()!=PageChoices)
            return 132;
        {
            const auto expected=session.panel().choices[PageChoices].text;
            auto dc=GetDC(window),offscreen=CreateCompatibleDC(dc);
            auto bitmap=CreateCompatibleBitmap(dc,bounds.right,bounds.bottom);
            auto old=SelectObject(offscreen,bitmap);suggestions(offscreen);
            SelectObject(offscreen,old);DeleteObject(bitmap);DeleteDC(offscreen);ReleaseDC(window,dc);
            if (IsRectEmpty(&buttonArea[PageChoices]) || !IsRectEmpty(&buttonArea[0])) return 133;
            auto item=buttonArea[PageChoices];
            if (!handle({Key::previousPage})) return 138;
            SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(item.left+1,item.top+1));
            if (read(0,80)!=L"shi" || !handle({Key::nextPage})) return 139;
            SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(item.left+1,item.top+1));
            if (read(0,80)!=expected) return 134;
        }
        if (!session.addWord(L"replynow",L"Hi {cursor}!")) return 135;
        SetWindowTextW(edit,L"replynow");select(8,8);
        if (!handle({Key::character,L' '}) || read(0,80)!=L"Hi ! " || selection().cpMin!=3) return 136;
        if (!handle({Key::backspace}) || read(0,80)!=L"replynow") return 140;
        if (!session.addWord(L"longtext",L"Hi {cursor}"+Text(100,L'x'))) return 145;
        SetWindowTextW(edit,L"");select(0,0);
        for (auto ch:View(L"longtext ")) SendMessageW(edit,WM_CHAR,ch,1);
        if (selection().cpMin!=3 || read(0,120)!=L"Hi "+Text(100,L'x')+L" ") return 146;
        if (!SendMessageW(edit,EM_UNDO,0,0) || read(0,120)!=L"longtext") return 147;
        select(8,8);SendMessageW(edit,WM_CHAR,L' ',1);
        if (read(0,120)!=L"longtext ") return 148;
        // Simulate RichEdit delaying its selection and content notifications.
        SetWindowTextW(edit,L"shi");select(3,3);
        if (!handle({Key::reparse}) || !session.panel().expanded) return 141;
        changing=true;SetWindowTextW(edit,L"nihao");select(5,5);changing=false;
        SendMessageW(edit,WM_CHAR,L' ',1);
        if (read(0,80)!=L"nihao ") return 142;
        changing=true;SetWindowTextW(edit,L"thank you");select(9,9);changing=false;
        if (handle({Key::tab}) || read(0,80)!=L"thank you" || session.panel().ghost.empty()) return 143;
        if (!handle({Key::tab}) || read(0,80)!=L"thank you for your time") return 144;
        command(Forget);
        SendMessageW(window,WM_COMMAND,Reset,0);
        tryExample(0);
        if (read(0,80)!=L"Hello こんにちは、你好！") return 11;
        tryExample(1);
        if (!handle({Key::backspace}) || !read(0,80).ends_with(L"teh")) return 12;
        tryExample(2);
        if (!handle({Key::accept}) || !read(0,80).ends_with(L"友達")) return 13;
        tryExample(3);
        if (!handle({Key::tab}) || !read(0,80).ends_with(L"thank you for your time")) return 14;
        toggleMode();
        for (wchar_t c:View(L" nihao ")) SendMessageW(edit,WM_CHAR,c,1);
        if (!read(0,80).ends_with(L" nihao ")) return 15;
        toggleMode();
        SetWindowTextW(edit,L"myname=山田");
        select(0,-1);command(NewWord);
        if (!session.vocabulary().lookup(L"myname")) return 16;
        command(Private);
        if (!session.vocabulary().words.empty()) return 17;
        command(Writing);
        SendMessageW(window,WM_COMMAND,Reset,0);
        for (wchar_t c:View(L"myname!")) SendMessageW(edit,WM_CHAR,c,1);
        if (read(0,80)!=L"山田！") return 18;
        command(Forget);
        if (!session.vocabulary().words.empty()) return 19;
        SendMessageW(window,WM_COMMAND,Reset,0);
        command(Zhuyin);
        if (!session.options().zhuyin || session.options().traditional) return 20;
        tryExample(0);
        if (read(0,80)!=L"Hello こんにちは、你好！") return 21;
        SendMessageW(window,WM_COMMAND,Reset,0);
        for (wchar_t c:View(L"su3cl3")) SendMessageW(edit,WM_CHAR,c,1);
        if (session.panel().phonetic.empty() || !handle({Key::character,L' '}) || read(0,80)!=L"你好") return 22;
        if (!handle({Key::backspace}) || read(0,80)!=L"su3cl3") return 23;
        command(Private);command(Zhuyin);
        if (session.options().zhuyin) return 24;
        command(Writing);
        if (!session.options().zhuyin) return 25;
        command(Zhuyin);
        if (session.options().zhuyin) return 26;
        command(HongKong);
        if (!session.options().traditional || !session.options().hongKong || session.options().zhuyin) return 27;
        command(Private);command(Taiwan);
        if (!session.options().traditional || session.options().hongKong) return 28;
        command(Writing);
        if (!session.options().traditional || !session.options().hongKong) return 29;
        command(Zhuyin);command(Simplified);
        if (session.options().traditional || session.options().hongKong || !session.options().zhuyin) return 30;
#if MORI_WITH_LLM
        // Exercise the actual modeless controls with a hidden owner. This
        // path never invokes a model or reads/writes a personal profile.
        showDesk(Key::cancel);
        if (!desk.hwnd() || IsDlgButtonChecked(desk.hwnd(),IDC_MASTER)) return 31;
        SendDlgItemMessageW(desk.hwnd(),IDC_MASTER,BM_CLICK,0,0);
        if (!session.options().assist.enabled) return 32;
        {
            const auto originalSettings=session.options().assist;
            auto toggle=[&](int id) {SendDlgItemMessageW(desk.hwnd(),id,BM_CLICK,0,0);};
            auto enabled=[&](int id) {return IsWindowEnabled(GetDlgItem(desk.hwnd(),id));};
            auto chooseLimit=[&](int id,const wchar_t* number) {
                auto row=SendDlgItemMessageW(desk.hwnd(),id,CB_FINDSTRINGEXACT,WPARAM(-1),LPARAM(number));
                SendDlgItemMessageW(desk.hwnd(),id,CB_SETCURSEL,row,0);
                SendMessageW(desk.hwnd(),WM_COMMAND,MAKEWPARAM(id,CBN_SELCHANGE),0);
            };
            if (enabled(IDC_CORRECTION) || originalSettings.trusted || originalSettings.paragraph) return 121;
            toggle(IDC_MANUAL);
            if (!enabled(IDC_CORRECTION) || !enabled(IDC_TRUSTED) || !enabled(IDC_PROOFREADING)) return 122;
            toggle(IDC_CORRECTION);toggle(IDC_REVIEW);
            if (enabled(IDC_TRUSTED) || enabled(IDC_CORRECTION) || enabled(IDC_PROOFREADING) || !enabled(IDC_LENGTH)) return 123;
            toggle(IDC_REVIEW);toggle(IDC_CORRECTION);
            toggle(IDC_TRUSTED);toggle(IDC_SPACE);toggle(IDC_PROOFREADING);toggle(IDC_PARAGRAPH);
            chooseLimit(IDC_LENGTH,L"32");chooseLimit(IDC_CONFIDENCE,L"85");
            const auto settingsNow=session.options().assist;
            if (!settingsNow.trusted || settingsNow.space || !settingsNow.punctuation ||
                settingsNow.proofreading || !settingsNow.paragraph ||
                settingsNow.maxLength!=32 || settingsNow.minConfidence!=85) return 124;
            chooseLimit(IDC_LENGTH,L"96");chooseLimit(IDC_CONFIDENCE,L"80");
            toggle(IDC_TRUSTED);toggle(IDC_SPACE);toggle(IDC_PROOFREADING);toggle(IDC_PARAGRAPH);
            toggle(IDC_MANUAL);
            if (session.options().assist!=originalSettings) return 125;
        }
        SetDlgItemTextW(desk.hwnd(),IDC_KEY,L"Mori");
        SetDlgItemTextW(desk.hwnd(),IDC_VALUE,L"もり");
        SendMessageW(desk.hwnd(),WM_COMMAND,IDC_SAVE,0);
        if (session.styles().size()!=1 || session.styles()[0].value!=L"もり") return 33;
        SendMessageW(desk.hwnd(),WM_COMMAND,IDOK,0);
        if (desk.hwnd()) return 34;
        auto awaitPreview=[&] {
            for (int i=0;i<500 && desk.hwnd();++i) {
                SendMessageW(desk.hwnd(),WM_TIMER,1,0);
                if (IsWindowEnabled(GetDlgItem(desk.hwnd(),IDC_APPLY))) return true;
                Sleep(2);
            }
            return false;
        };
        SetWindowTextW(edit,L"A 一张书 B");
        select(2,5);
        showDesk(Key::review);
        if (!awaitPreview() || read(0,80)!=L"A 一张书 B") return 35;
        SendMessageW(desk.hwnd(),WM_COMMAND,IDCANCEL,0);
        if (selection().cpMin!=2 || selection().cpMax!=5 || read(0,80)!=L"A 一张书 B") return 36;
        showDesk(Key::review);
        if (!awaitPreview()) return 37;
        SendMessageW(desk.hwnd(),WM_COMMAND,IDC_APPLY,0);
        if (desk.hwnd() || read(0,80)!=L"A 一本书 B") return 38;
        SendMessageW(edit,EM_UNDO,0,0);
        if (read(0,80)!=L"A 一张书 B") return 39;
        select(2,5);showDesk(Key::review);
        if (!desk.hwnd()) return 40;
        select(0,1);
        if (desk.hwnd() || read(0,80)!=L"A 一张书 B") return 41;
        WindowText anchor;
        if (!Desk::snapshot(edit,anchor)) return 42;
        SetWindowTextW(edit,L"A different passage");select(0,1);
        if (Desk::replace(edit,anchor,Edit::replace(0,L"stale"))) return 43;
        const Text huge(assist::PassageLimit+1,L'x');
        SetWindowTextW(edit,huge.c_str());select(0,-1);
        if (Desk::snapshot(edit,anchor)) return 44;
        command(Zhuyin);
        for (size_t i=0;i<std::size(demos);++i) {
            SetWindowTextW(edit,L"");
            tryTool(i);
            const auto originalText=Text(demos[i].text)+Text(demos[i].following);
            if (!awaitPreview() || read(0,120)!=originalText) return 80+int(i);
            if (demos[i].action==Action::complete && demos[i].following.empty()) {
                SendDlgItemMessageW(desk.hwnd(),IDC_PARTIAL,CB_SETCURSEL,1,0);
                SendMessageW(desk.hwnd(),WM_COMMAND,MAKEWPARAM(IDC_PARTIAL,CBN_SELCHANGE),0);
            }
            SendMessageW(desk.hwnd(),WM_COMMAND,IDC_APPLY,0);
            if (read(0,120)==originalText) return 90+int(i);
            if (i==0 && read(0,120)!=L"The client said 明天可以吗 but I haven't confirmed yet.") return 55;
            if (i==4 && read(0,120)!=L"The report is ready. Please send me") return 56;
            if (i==5 && read(0,120)!=L"I look forward to hearing from you.") return 73;
            if (i==6 && read(0,120)!=L"いつもお世話になっております。") return 74;
            if (i==7 && read(0,120)!=L"期待您的回复。") return 75;
        }
        SetWindowTextW(edit,L"一张书\r一张书");
        select(0,7);showDesk(Key::review);
        if (!awaitPreview() || SendDlgItemMessageW(desk.hwnd(),IDC_EDITS,LB_GETCOUNT,0,0)!=2) return 57;
        SendDlgItemMessageW(desk.hwnd(),IDC_EDITS,LB_SETSEL,FALSE,1);
        SendMessageW(desk.hwnd(),WM_COMMAND,MAKEWPARAM(IDC_EDITS,LBN_SELCHANGE),0);
        SendMessageW(desk.hwnd(),WM_COMMAND,IDC_APPLY,0);
        if (read(0,120)!=L"一本书\r一张书") return 58;
        SendMessageW(edit,EM_UNDO,0,0);
        if (read(0,120)!=L"一张书\r一张书") return 59;
        SetWindowTextW(edit,L"Please send the file.");
        select(11,11);
        auto options=session.options();
        options.zhuyin=false;
        options.assist.enabled=options.assist.completion=true;options.assist.manual=false;
        session.configure(options);update();
        for (int i=0;i<200 && session.panel().ghost.empty();++i) {
            Sleep(2);SendMessageW(window,WM_TIMER,Tick,0);
        }
        if (session.panel().ghost!=L" me" || handle({Key::word}) || read(0,120)!=L"Please send the file.") return 60;
        auto dc=GetDC(window),offscreen=CreateCompatibleDC(dc);
        auto bitmap=CreateCompatibleBitmap(dc,bounds.right,bounds.bottom);
        auto old=SelectObject(offscreen,bitmap);suggestions(offscreen);
        SelectObject(offscreen,old);DeleteObject(bitmap);DeleteDC(offscreen);ReleaseDC(window,dc);
        if (!completionGeneration || IsRectEmpty(&completionArea)) return 61;
        SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(completionArea.left+1,completionArea.top+1));
        if (read(0,120)!=L"Please send me the file." || selection().cpMin!=14 || handle({Key::tab})) return 62;
        SendMessageW(edit,EM_UNDO,0,0);
        if (read(0,120)!=L"Please send the file.") return 63;
        SetWindowTextW(edit,L"I look forward to from you.");
        select(18,18);showDesk(Key::tab);
        if (!awaitPreview()) return 64;
        SendDlgItemMessageW(desk.hwnd(),IDC_PARTIAL,CB_SETCURSEL,1,0);
        SendMessageW(desk.hwnd(),WM_COMMAND,MAKEWPARAM(IDC_PARTIAL,CBN_SELCHANGE),0);
        wchar_t hint[256]{},proposed[64]{};
        GetDlgItemTextW(desk.hwnd(),IDC_EDITS_HINT,hint,int(std::size(hint)));
        GetDlgItemTextW(desk.hwnd(),IDC_PROPOSED,proposed,int(std::size(proposed)));
        if (!View(hint).ends_with(L"I look forward to hearing from you.") || View(proposed)!=L"hearing ") return 76;
        SendMessageW(desk.hwnd(),WM_COMMAND,IDC_APPLY,0);
        if (read(0,120)!=L"I look forward to hearing from you." || selection().cpMin!=26) return 65;
        SendMessageW(edit,EM_UNDO,0,0);
        if (read(0,120)!=L"I look forward to from you.") return 66;
        // Switch only this hidden test control to rich text. An insertion
        // must not flatten the selected prefix's mixed character formats.
        SetWindowTextW(edit,L"");
        if (SendMessageW(edit,EM_SETTEXTMODE,TM_RICHTEXT,0)) return 67;
        SetWindowTextW(edit,L"Please send!");
        select(7,11);
        CHARFORMAT2W format{};
        format.cbSize=sizeof(format);format.dwMask=CFM_BOLD;format.dwEffects=CFE_BOLD;
        if (!SendMessageW(edit,EM_SETCHARFORMAT,SCF_SELECTION,LPARAM(&format))) return 68;
        select(0,11);showDesk(Key::tab);
        if (!awaitPreview()) return 69;
        SendMessageW(desk.hwnd(),WM_COMMAND,IDC_APPLY,0);
        if (read(0,120)!=L"Please send me the file!" || selection().cpMin!=23) return 70;
        auto bold=[&](int start,int end) {
            select(start,end);
            SendMessageW(edit,EM_GETCHARFORMAT,SCF_SELECTION,LPARAM(&format));
            return (format.dwMask&CFM_BOLD) && (format.dwEffects&CFE_BOLD);
        };
        if (bold(0,6) || !bold(7,11)) return 71;
        SendMessageW(edit,EM_UNDO,0,0);
        if (read(0,120)!=L"Please send!" || bold(0,6) || !bold(7,11)) return 72;
        // Review may finish while typing continues. Only the marked
        // changes are editable. Keep the following rich text and caret.
        SetWindowTextW(edit,L"Please meat me at the the station.");
        select(-1,-1);update();
        for (wchar_t ch:View(L" Next")) SendMessageW(edit,WM_CHAR,ch,1);
        for (int i=0;i<200 && !review.visible();++i) {
            Sleep(2);SendMessageW(window,WM_TIMER,Tick,0);
        }
        if (!review.visible()) return 101;
        showDesk(Key::review);
        if (!awaitPreview() || SendDlgItemMessageW(desk.hwnd(),IDC_EDITS,LB_GETCOUNT,0,0)!=2) return 102;
        SendMessageW(desk.hwnd(),WM_COMMAND,IDC_APPLY,0);
        const Text corrected=L"Please meet me at the station. Next";
        if (read(0,120)!=corrected || selection().cpMin!=LONG(corrected.size())) return 103;
        SendMessageW(edit,EM_UNDO,0,0);
        if (read(0,120)!=L"Please meat me at the the station. Next") return 104;
        SetWindowTextW(edit,L"Please meat me. Next");
        select(16,20);
        format.dwMask=CFM_BOLD;format.dwEffects=CFE_BOLD;
        SendMessageW(edit,EM_SETCHARFORMAT,SCF_SELECTION,LPARAM(&format));
        select(15,15);update();
        for (int i=0;i<200 && !review.visible();++i) {
            Sleep(2);SendMessageW(window,WM_TIMER,Tick,0);
        }
        if (!review.visible()) return 105;
        showDesk(Key::review);
        if (!awaitPreview()) return 106;
        SendMessageW(desk.hwnd(),WM_COMMAND,IDC_APPLY,0);
        if (read(0,120)!=L"Please meet me. Next" || selection().cpMin!=15 || !bold(16,20)) return 107;
#else
        if (GetDlgItem(window,ToolsButton)) return 31;
#endif
        return 0;
    }
};
} // namespace
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (!LoadLibraryW(L"Msftedit.dll")) return 2;
    WNDCLASSW wc{};
    wc.hInstance=instance;wc.lpfnWndProc=Pad::proc;wc.lpszClassName=L"Shiftless.TypingPad";
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    if (!RegisterClassW(&wc)) return 3;
    Pad pad(View(args)==L"--self-test");
    int dpi=GetDpiForSystem();
    HWND hwnd=CreateWindowExW(0,wc.lpszClassName,padTitle,
        WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,
        MulDiv(960,dpi,96),MulDiv(640,dpi,96),nullptr,nullptr,instance,&pad);
    if (!hwnd) return 4;
    if (View(args)==L"--self-test") {int result=pad.test(); DestroyWindow(hwnd);return result;}
    ShowWindow(hwnd,show);UpdateWindow(hwnd);
    return pad.run();
}
