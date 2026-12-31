#include "../playground/live.h"
#include "../playground/cases.h"
#include "resource.h"
#include <richedit.h>
#include <algorithm>
#include <cstdio>

using namespace mori;
using namespace mori::play;
namespace {
int failures=0,checks=0;
#define CHECK(x) do { ++checks; if (!(x)) {++failures; std::printf("FAIL %d %s\n",__LINE__,#x);} } while(false)
struct Hosts {
    Live a,b;
    explicit Hosts(const Lexicon& lex):a(lex),b(lex) {}
};
LRESULT CALLBACK hostProc(HWND window,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_NCCREATE)
        SetWindowLongPtrW(window,GWLP_USERDATA,LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
    auto* host=reinterpret_cast<Hosts*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    if (host && ((msg==WM_COMMAND && HIWORD(w)==EN_CHANGE) ||
        (msg==WM_NOTIFY && reinterpret_cast<NMHDR*>(l)->code==EN_SELCHANGE))) {
        auto child=msg==WM_COMMAND ? HWND(l) : reinterpret_cast<NMHDR*>(l)->hwndFrom;
        if (child==host->a.hwnd()) host->a.refresh();
        if (child==host->b.hwnd()) host->b.refresh();
    }
    return DefWindowProcW(window,msg,w,l);
}
// Instrument only the isolated RichEdit child to count attempted reads.
WNDPROC original{};
unsigned reads=0;
LRESULT CALLBACK monitor(HWND window,UINT msg,WPARAM w,LPARAM l) {
    if (msg==EM_GETTEXTRANGE || msg==EM_GETSELTEXT || msg==WM_GETTEXT || msg==WM_GETTEXTLENGTH ||
        msg==EM_EXGETSEL || msg==EM_GETTEXTEX) ++reads;
    return CallWindowProcW(original,window,msg,w,l);
}
void enter(Live& editor,View text) {
    for (auto c:text) editor.type(c);
}
#if MORI_WITH_LLM
void personalDrafts(Live& chat,Live& mail,Options assist) {
    auto waitFor=[&](Live& editor) {
        for (int i=0;i<200 && editor.panel().ghost.empty();++i) {
            Sleep(2);
            chat.poll();mail.poll();
        }
    };
    // Leave Rina's chat before polling its pending singular ending. Jules's
    // email has the identical prefix at the caret but needs the plural.
    auto conversation=assist;
    conversation.mode=Mode::chat;
    chat.reset(conversation,{},L"Rina 👋 Can I ask you a ",{},L"?");
    enter(chat,L"ques");
    chat.blur();
    mail.reset(assist,{},L"Hi Jules, if you have any ques",{},L", ask Ren.");
    waitFor(mail);
    CHECK(chat.panel().ghost.empty() && chat.snapshot().left==L"Rina 👋 Can I ask you a ques" &&
          chat.snapshot().right==L"?");
    CHECK(mail.panel().ghost==L"tions" && mail.handleKey(VK_TAB));
    CHECK(mail.snapshot().left==L"Hi Jules, if you have any questions" && mail.snapshot().right==L", ask Ren.");
    CHECK(SendMessageW(mail.hwnd(),EM_UNDO,0,0));
    chat.refresh();waitFor(chat);
    CHECK(chat.panel().ghost==L"tion" && chat.handleKey(VK_TAB));
    CHECK(chat.snapshot().left==L"Rina 👋 Can I ask you a question" && chat.snapshot().right==L"?");
    CHECK(mail.snapshot().left==L"Hi Jules, if you have any ques" && mail.snapshot().right==L", ask Ren." &&
          mail.panel().ghost.empty());

    // Change the recipient while a missing-word suggestion is pending.
    // Undoing the later insertion must keep the newly chosen recipient.
    mail.reset(assist,{},L"Mei, please send",{},L" the file to Sam 🌿.");
    CHARRANGE recipient{0,3};
    SendMessageW(mail.hwnd(),EM_EXSETSEL,0,LPARAM(&recipient));
    mail.refresh();mail.poll();
    CHECK(mail.snapshot().selected==L"Mei" && mail.panel().ghost.empty() && !mail.handleKey(VK_TAB));
    SendMessageW(mail.hwnd(),EM_REPLACESEL,TRUE,LPARAM(L"Vera"));
    constexpr View prefix=L"Vera, please send";
    CHARRANGE gap{LONG(prefix.size()),LONG(prefix.size())};
    SendMessageW(mail.hwnd(),EM_EXSETSEL,0,LPARAM(&gap));
    mail.refresh();waitFor(mail);
    CHECK(mail.panel().ghost==L" me" && mail.handleKey(VK_TAB));
    CHECK(mail.snapshot().left==L"Vera, please send me" && mail.snapshot().right==L" the file to Sam 🌿.");
    CHECK(SendMessageW(mail.hwnd(),EM_UNDO,0,0));
    CHECK(mail.snapshot().left==prefix && mail.snapshot().right==L" the file to Sam 🌿." &&
          mail.snapshot().position==prefix.size()+1);
    CHECK(chat.snapshot().left==L"Rina 👋 Can I ask you a question" && chat.snapshot().right==L"?");

    // Two colleagues write in different languages. Dismissing Misaki's
    // polite Japanese preview must leave Ziqing's Traditional reply active.
    assist.traditional=true;
    chat.reset(conversation,{},L"美咲さん、お手数ですが、");
    mail.reset(assist,{},L"子晴，如有任何問題，");
    waitFor(chat);waitFor(mail);
    CHECK(chat.panel().ghost==L"ご確認をお願いいたします。" && chat.handleKey(VK_ESCAPE));
    CHECK(mail.panel().ghost==L"請隨時告訴我。" && mail.handleKey(VK_TAB));
    CHECK(mail.snapshot().left==L"子晴，如有任何問題，請隨時告訴我。");
    CHECK(chat.snapshot().left==L"美咲さん、お手数ですが、" && !chat.handleKey(VK_TAB));
}
#endif
void replayErrors(Live& editor) {
    editor.configure({},{},false);
    editor.reset({},{},L"A🌱",L"friend",L"!");
    const auto start=editor.snapshot();
    CHECK(start.position==4 && start.selected==L"friend");
    for (const auto& a:actions(L"{Caret:2}{Select:1:1}{Select:3:8}{Select:foo:1}{At:3:0}"
                              L"{Expect:A🌱friend}{Ghost:missing}{Choice:missing}")) {
        CHECK(!editor.play(a));
        auto now=editor.snapshot();
        CHECK(now.position==start.position && now.left==start.left &&
              now.selected==start.selected && now.right==start.right);
    }
    for (const auto& a:actions(L"{At:3:6}{F8}{Choice:友達}{Esc}{NoPanel}{At:3:6}{Paste:Sam}{Expect:A🌱Sam!}"))
        CHECK(editor.play(a));
    CHECK(!editor.play(actions(L"{Choice:友達}").front()));
    editor.reset({},{},L"sushi hashi");
    CHECK(editor.play(actions(L"{Rank}").front()));
    auto ranked=preview(editor.panel());
    for (const auto& a:actions(L"{Rank}{Pick:missing}")) {
        CHECK(!editor.play(a) && preview(editor.panel())==ranked);
    }
    editor.blur();
    CHECK(!editor.play(actions(L"{Pick:橋}").front()) && !editor.panel().visible());

    const auto dictate=actions(L"{Dictate:en:updated report.}").front();
    editor.reset({},{},L"Send the ",L"file",L".");
    CHECK(editor.play(dictate) && editor.snapshot().left==L"Send the updated report" && editor.snapshot().right==L".");
    CHECK(SendMessageW(editor.hwnd(),EM_UNDO,0,0));
    CHECK(GetWindowTextLengthW(editor.hwnd())==14 && editor.play(actions(L"{Expect:Send the file.}").front()));
    editor.reset({},{},L"shi");
    CHECK(editor.key({Key::reparse}) && editor.panel().expanded);
    CHECK(!editor.play(dictate) && editor.panel().expanded && editor.snapshot().left==L"shi");
    editor.reset({},{},L"Text",Text(SelectionLimit+1,L'x'));
    CHECK(!editor.play(dictate) && !SendMessageW(editor.hwnd(),EM_CANUNDO,0,0));
}
void replay(HWND parent,Live& editor,const Lexicon& lex) {
    editor.configure({},{},false);
    auto document=[&] {
        Text text(GetWindowTextLengthW(editor.hwnd())+1,L'\0');
        text.resize(GetWindowTextW(editor.hwnd(),text.data(),int(text.size())));
        std::erase(text,L'\r');
        return text;
    };
    size_t index=0,steps=0,blocked=0;
    for (const auto& scenario:cases()) {
        ++index;
        const bool restricted=!scenario.policy.allows() || scenario.options.mode==Mode::literal;
        const auto reference=run(lex,scenario,true);
        const auto script=actions(scenario.keys);
        reads=0;
        editor.reset(scenario.options,scenario.policy,scenario.left,scenario.selected,scenario.right);
        bool ok=reference.passed && reference.steps.size()==script.size();
        size_t step=0;
        for (;ok && step<script.size();++step) {
            ++steps;
            ok=editor.play(script[step]);
            if (restricted) {
                // Observe only the host's read counter until playback ends.
                ok=ok && !reads && !editor.panel().visible();
            } else {
                const auto& expected=reference.steps[step];
                CHARRANGE range{};
                SendMessageW(editor.hwnd(),EM_EXGETSEL,0,LPARAM(&range));
                const Span actual{size_t(range.cpMin),size_t(range.cpMax-range.cpMin)};
                const auto text=document();
                const bool sameText=text==expected.text;
                const bool samePanel=editor.replayPreview()==expected.preview;
                if (!ok || !sameText || !samePanel || expected.selection!=actual) {
                    std::printf("Case %zu step %zu: action=%d text=%d panel=%d selection=%zu:%zu (expected %zu:%zu)\n",
                        index,step+1,ok,sameText,samePanel,actual.start,actual.length,
                        expected.selection.value_or(Span{}).start,expected.selection.value_or(Span{}).length);
                    if (!sameText && scenario.options.mode!=Mode::incognito) {
                        auto [got,want]=std::mismatch(text.begin(),text.end(),expected.text.begin(),expected.text.end());
                        std::printf("First differing UTF-16 unit at %zu: %04X vs %04X, lengths %zu vs %zu\n",
                            size_t(got-text.begin()),got==text.end()?0u:unsigned(*got),
                            want==expected.text.end()?0u:unsigned(*want),text.size(),expected.text.size());
                    }
                    ok=false;
                }
            }
        }
        if (restricted) ++blocked;
        // Only the test host reads the final synthetic document for denied fields.
        ok=ok && document()==scenario.expected;
        if (!ok)
            std::printf("Case %zu did not match in RichEdit at step %zu\n",index,step);
        CHECK(ok);
        MSG msg{};
        while (PeekMessageW(&msg,parent,WM_APP+55,WM_APP+55,PM_REMOVE)) {}
    }
    std::printf("%zu synthetic RichEdit replays, %zu steps, %zu restricted fields\n",index,steps,blocked);
}
}
int wmain() {
    std::setvbuf(stdout,nullptr,_IONBF,0);
    const auto lex=embedded();
    Hosts host(lex);
    WNDCLASSW klass{};
    klass.hInstance=GetModuleHandleW(nullptr);klass.lpfnWndProc=hostProc;
    klass.lpszClassName=L"Shiftless.LiveTest";
    if (!RegisterClassW(&klass)) return 1;
    auto parent=CreateWindowExW(0,klass.lpszClassName,L"",WS_OVERLAPPEDWINDOW,
        0,0,640,400,nullptr,nullptr,klass.hInstance,&host);
    auto& a=host.a;
    auto& b=host.b;
    if (!parent || !a.create(parent,101) || !b.create(parent,102)) return 2;
    MoveWindow(a.hwnd(),0,0,600,300,FALSE);
    a.reset({},{});
    enter(a,L"Hello konnichiwa,nihao!");
    CHECK(a.snapshot().left==L"Hello こんにちは、你好！");
    a.reset(Options{.zhuyin=true},{});
    for (auto c:View(L"su3cl3")) SendMessageW(a.hwnd(),WM_CHAR,c,1);
    CHECK(a.panel().phonetic==L"ㄋㄧˇㄏㄠˇ" && !a.panel().choices.empty());
    SendMessageW(a.hwnd(),WM_CHAR,L' ',1);
    CHECK(a.snapshot().left==L"你好");
    a.configure({},{},true);
    CHECK(!a.options().zhuyin && a.panel().phonetic.empty());
    a.reset(Options{.traditional=true},{});
    enter(a,L"limian ");
    CHECK(a.snapshot().left==L"裡面");
    a.configure(Options{.traditional=true,.hongKong=true},{},false);
    enter(a,L"limian ");
    CHECK(a.snapshot().left==L"裡面裏面");
    a.reset({},{});
    for (auto c:View(L"teh ")) SendMessageW(a.hwnd(),WM_CHAR,c,1);
    CHECK(a.snapshot().left==L"the ");
    CHECK(a.key({Key::backspace}));
    CHECK(a.snapshot().left==L"teh");
    a.type(L' ');CHECK(a.snapshot().left==L"teh ");
    // Undo through RichEdit, including hosts that select the restored key.
    for (const auto& expansion:{Text(L"Hi {cursor}!"), Text(L"Hi there"), Text(100,L'x')}) {
        a.reset({},{},L"test ");
        CHECK(a.addWord(L"salute",expansion));
        enter(a,L"salute ");
        CHECK(a.snapshot().left!=L"test salute ");
        CHECK(SendMessageW(a.hwnd(),EM_UNDO,0,0));
        auto restored=a.snapshot();
        CHECK(restored.left+restored.selected==L"test salute" && restored.right.empty());
        CHARRANGE end{11,11};
        SendMessageW(a.hwnd(),EM_EXSETSEL,0,LPARAM(&end));
        a.refresh();
        a.type(L' ');CHECK(a.snapshot().left==L"test salute " && a.snapshot().right.empty());
    }
    b.reset({},{});
    enter(b,L"teh ");
    CHECK(b.snapshot().left==L"the ");
    a.reset({},{},L"before ",L"friend",L" after");
    CHECK(a.key({Key::translate}) && a.panel().expanded);
    CHECK(!a.pick(MaxChoices));
    CHECK(a.pick(0) && a.snapshot().left==L"before 友達" && a.snapshot().right==L" after");
    {
        Options remap;
        remap.shortcuts={VK_F3,VK_F4,VK_F5,VK_F11};
        a.reset(remap,{},L"shi");
        CHECK(!a.handleKey(VK_F6) && !a.handleKey('1') && !a.handleKey(VK_NEXT));
        CHECK(a.handleKey(VK_F3) && a.panel().expanded && a.panel().choices.size()>PageChoices);
        if (a.panel().choices.size()>PageChoices) {
            const auto tenth=a.panel().choices[PageChoices].text;
            CHECK(a.handleKey(VK_NEXT) && a.panel().pageStart()==PageChoices);
            CHECK(a.handleKey(VK_PRIOR) && a.panel().pageStart()==0);
            CHECK(a.handleKey(VK_NEXT) && a.handleKey('1') && a.snapshot().left==tenth);
            a.reset({}, {}, L"shi");
            for (const auto& action:actions(L"{F6}{PageDown}{PageUp}{PageDown}{Number:1}")) CHECK(a.play(action));
            CHECK(a.snapshot().left==tenth);
        }
    }
    a.reset({},{},L"she go to a office");
    CHECK(a.key({Key::review}) && a.pick(0) && a.snapshot().left==L"she goes to an office");
    a.reset({},{},L"prefix ",L"中文",L" suffix");
    a.type(L'(');
    CHECK(a.snapshot().left==L"prefix （中文）" && a.snapshot().right==L" suffix");
    a.reset({},{},L"line\r\nsecond");
    CHECK(a.snapshot().left==L"line\rsecond");
    a.type(L'\r');enter(a,L"nihao!");
    CHECK(a.snapshot().left==L"line\rsecond\r你好！");
    a.reset({},{},L"line\nsecond");
    a.type(L'(');CHECK(a.snapshot().right==L")");
    a.erase(); CHECK(a.snapshot().left==L"line\rsecond" && a.snapshot().right.empty());
    a.erase(); CHECK(a.snapshot().left==L"line\rsecon");
    a.reset({},{},L"thank you");
    CHECK(a.panel().ghost==L" for your time");
    CHECK(a.key({Key::tab}) && a.snapshot().left==L"thank you for your time");
    a.configure({},{},false);
    a.reset({},{},L"sushi hashi");
    CHECK(a.rank() && !a.panel().choices.empty() && a.panel().choices[0].text==L"箸");
    const int firstScore=a.panel().choices.empty()?0:a.panel().choices[0].score;
    CHECK(!a.rank() && !a.panel().choices.empty() && a.panel().choices[0].score==firstScore);
    a.configure({},{},true);
    a.reset({},{},L"The report is ready. Please send");
    for (int i=0;i<200 && a.panel().ghost.empty();++i) {Sleep(2);a.poll();}
    CHECK(a.panel().ghost==L" me the file");
    a.reset({},{},L"Another report. Please send");
    a.type(L'X');Sleep(5);a.poll();
    CHECK(a.panel().ghost.empty() && a.snapshot().left.ends_with(L"sendX"));
#if MORI_WITH_LLM
    Options assist;
    assist.assist.enabled=true;assist.assist.manual=false;
    a.reset(assist,{},L"Please let me know if");
    for (int i=0;i<200 && a.panel().ghost.empty();++i) {Sleep(2);a.poll();}
    CHECK(a.panel().canTakeWord() && a.panel().ghost==L" you have any questions.");
    CHECK(a.handleKey(VK_RIGHT) && a.snapshot().left==L"Please let me know if you");
    CHECK(a.panel().ghost==L" have any questions.");
    enter(a,L" ha");
    CHECK(a.panel().ghost==L"ve any questions.");
    CHECK(a.handleKey(VK_TAB) && a.snapshot().left==L"Please let me know if you have any questions.");
    CHECK(!a.handleKey(VK_RIGHT) && !a.handleKey(VK_TAB));
    a.reset(assist,{},L"Please let me know if",{},L"\nOther text");
    for (int i=0;i<200 && a.panel().ghost.empty();++i) {Sleep(2);a.poll();}
    CHECK(!a.panel().ghost.empty() && !a.handleKey(VK_RIGHT));
    CHECK(a.handleKey(VK_ESCAPE) && !a.handleKey(VK_TAB) && a.snapshot().right==L"\rOther text");
    a.reset(assist,{},L"Please send",{},L" the file.");
    for (int i=0;i<200 && a.panel().ghost.empty();++i) {Sleep(2);a.poll();}
    CHECK(a.panel().ghost==L" me" && win::completionText(a.panel())==L"␣me");
    CHECK(!a.handleKey(VK_RIGHT) && a.snapshot().right==L" the file.");
    CHECK(a.handleKey(VK_TAB) && a.snapshot().left==L"Please send me" && a.snapshot().right==L" the file.");
    CHECK(!a.handleKey(VK_TAB));
    CHECK(SendMessageW(a.hwnd(),EM_UNDO,0,0));
    CHECK(a.snapshot().left==L"Please send" && a.snapshot().right==L" the file.");
    a.rank();a.poll();
    CHECK(a.panel().ghost.empty() && !a.handleKey(VK_TAB));
    a.reset(assist,{},L"I look forward to ",{},L"from you.");
    for (int i=0;i<200 && a.panel().ghost.empty();++i) {Sleep(2);a.poll();}
    CHECK(a.panel().ghost==L"hearing " && win::completionText(a.panel())==L"hearing␣");
    enter(a,L"hea");
    CHECK(a.panel().ghost==L"ring " && a.handleKey(VK_TAB));
    CHECK(a.snapshot().left==L"I look forward to hearing " && a.snapshot().right==L"from you.");
    // Simulate an external single-letter insertion, then RichEdit Undo
    // and Redo. The test never needs to read or write the system clipboard.
    CHECK(win::externalEdit(WM_PASTE,0) && win::externalEdit(EM_PASTESPECIAL,0));
    CHECK(!win::externalEdit(WM_CHAR,L'y'));
    a.reset(assist,{},L"Please let me know if ");
    for (int i=0;i<200 && a.panel().ghost.empty();++i) {Sleep(2);a.poll();}
    CHECK(a.panel().ghost==L"you have any questions.");
    SendMessageW(a.hwnd(),EM_REPLACESEL,TRUE,LPARAM(L"y"));
    CHECK(a.snapshot().left==L"Please let me know if y" && a.panel().ghost.empty());
    CHECK(SendMessageW(a.hwnd(),EM_UNDO,0,0));
    for (int i=0;i<200 && a.panel().ghost.empty();++i) {Sleep(2);a.poll();}
    CHECK(a.panel().ghost==L"you have any questions.");
    CHECK(SendMessageW(a.hwnd(),EM_REDO,0,0));
    CHECK(a.snapshot().left==L"Please let me know if y" && a.panel().ghost.empty() && !a.handleKey(VK_TAB));
    a.reset(assist,{},L"ques",{},L"ons");
    CHECK(a.panel().ghost==L"ti" && a.handleKey(VK_TAB));
    CHECK(a.snapshot().left==L"questi" && a.snapshot().right==L"ons");
    CHECK(SendMessageW(a.hwnd(),EM_UNDO,0,0));
    CHECK(a.snapshot().left==L"ques" && a.snapshot().right==L"ons" && a.panel().ghost.empty());
    a.reset(assist,{});
    enter(a,L"nihao，konnichiwa、");
    CHECK(a.snapshot().left==L"你好，こんにちは、");
    CHECK(a.key({Key::backspace}) && a.snapshot().left==L"你好，konnichiwa");
    a.reset(assist,{},L"Please meat me");
    a.type(L'.');
    enter(a,L" More");
    for (int i=0;i<100 && a.lastAction()!=L"Review ready";++i) {Sleep(2);a.poll();}
    CHECK(a.lastAction()==L"Review ready" && a.snapshot().left==L"Please meat me. More");
    CHECK(a.handleKey(VK_ESCAPE) && a.snapshot().left==L"Please meat me. More");
    personalDrafts(a,b,assist);
#endif
    a.reset({Mode::writing,false,true,true,true},{});
    CHECK(!a.options().remember && !a.options().shared);
    CHECK(a.addWord(L"mori",L"森"));
    enter(a,L"mori!"); CHECK(a.snapshot().left==L"森！");
    a.configure({Mode::incognito},{},true);
    CHECK(!a.addWord(L"teh",L"Teh"));
    a.configure({},{},true);a.forget();
    a.reset({},{},Text(300,L'a'),{},Text(100,L'b'));
    CHECK(a.snapshot().left.size()==LeftLimit && a.snapshot().right.size()==RightLimit);
    const Text intact=L"📚📚"+Text(LeftLimit-9,L'x')+L" helo";
    a.reset({},{},L"start"+intact);
    CHECK(a.snapshot().left==intact);
    a.type(L'!');
    CHECK(a.snapshot().left.size()==LeftLimit && a.snapshot().left.ends_with(L"hello!"));
    CHECK(a.key({Key::backspace}) && a.snapshot().left==intact);
    a.reset({},{},L"start"+intact+L"!");
    CHECK(a.snapshot().left.size()==LeftLimit && a.snapshot().left.ends_with(L"📚"+intact.substr(4)+L"!"));
    a.reset({},{},{},Text(300,L'z'),{});
    CHECK(!a.snapshot().position && !a.key({Key::review}) && !a.panel().visible());
    replayErrors(a);
    original=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(a.hwnd(),GWLP_WNDPROC,LONG_PTR(monitor)));
    const auto dictate=actions(L"{Dictate:auto:sample}").front();
    const auto events=actions(L"{Listen:1}{Partial:1:part}{Final:1:zh:您好}{Preview:}{CancelVoice}{AcceptVoice}");
    a.reset({.mode=Mode::incognito},{},L"private");
    reads=0;
    CHECK(!a.play(dictate) && !reads && !SendMessageW(a.hwnd(),EM_CANUNDO,0,0));
    for (const auto& action:events) CHECK(!a.play(action) && !reads);
    a.reset({},{},L"composing");
    SendMessageW(a.hwnd(),WM_IME_STARTCOMPOSITION,0,0);
    reads=0;
    CHECK(!a.play(dictate) && !reads);
    for (const auto& action:events) CHECK(!a.play(action) && !reads);
    SendMessageW(a.hwnd(),WM_IME_ENDCOMPOSITION,0,0);
    for (auto p:{Policy{true},Policy{false,true},Policy{false,false,true},
        Policy{false,false,false,true},Policy{false,false,false,false,true},Policy{}}) {
        Options o{p.allows()?Mode::literal:Mode::writing};
        reads=0;
        a.reset(o,p,L"test");
        enter(a,L" nihao ");a.poll();a.refresh();
        CHECK(!a.snapshot().position && !a.key({Key::reparse}) && !a.rank());
        CHECK(!a.panel().visible() && !a.addWord(L"mori",L"森"));
        for (const auto& action:actions(L"{Caret:0}{Select:0:1}{At:0:0}{Expect:test}{Ghost:secret}{Choice:x}{NoPanel}{Dictate:zh:您好}"))
            CHECK(!a.play(action));
        for (const auto& action:events) CHECK(!a.play(action));
        CHECK(reads==0);
        wchar_t buf[24]{};
        GetWindowTextW(a.hwnd(),buf,24);
        CHECK(View(buf)==(p.readOnly ? L"test" : L"test nihao "));
    }
    MSG msg{};
    int countA=0,countB=0;
    while (PeekMessageW(&msg,parent,WM_APP+55,WM_APP+55,PM_REMOVE)) {
        if (msg.wParam==101 && HWND(msg.lParam)==a.hwnd()) ++countA;
        if (msg.wParam==102 && HWND(msg.lParam)==b.hwnd()) ++countB;
    }
    CHECK(countA && countB);
    a.refresh();b.refresh();
    CHECK(!PeekMessageW(&msg,parent,WM_APP+55,WM_APP+55,PM_REMOVE));
    replay(parent,a,lex);
    SetWindowLongPtrW(a.hwnd(),GWLP_WNDPROC,LONG_PTR(original));
    DestroyWindow(parent);
    CHECK(!a.hwnd() && !b.hwnd());
    std::printf("%d live checks, %d failures\n",checks,failures);
    return failures ? 1 : 0;
}
