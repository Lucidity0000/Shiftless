#include "app.h"
#include "forms.h"
#include <commdlg.h>
#include <cstdio>

namespace mori::play {
Text num(double v,int digits) {
    wchar_t b[64]{};
    std::swprintf(b,std::size(b),L"%.*f",digits,v);
    return b;
}
Text visible(View s) {
    if (s.empty()) return L"∅";
    Text value;
    for (size_t i=0;i<s.size();++i) {
        auto c=s[i];
        if (c==L'\r' && i+1<s.size() && s[i+1]==L'\n') continue;
        if (c==L'\r' || c==L'\n') value+=L'↵';
        else if (c==L'\t') value+=L'⇥';
        else if (c==L' ' && (i==0 || i==s.size()-1 || s[i-1]==L' ')) value+=L'␣';
        else value+=c;
    }
    return value;
}
Text getText(HWND field) {
    Text s(GetWindowTextLengthW(field)+1,L'\0');
    s.resize(GetWindowTextW(field,s.data(),int(s.size())));
    return s;
}
int guardIndex(Policy p) {
    if (p.game) return 1;
    if (p.uiLess) return 2;
    if (p.sensitive) return 3;
    if (p.readOnly) return 4;
    return p.disabled ? 5 : 0;
}
namespace {
Text field(HWND window,int id) {
    auto s=getText(GetDlgItem(window,id));
    std::erase(s,L'\r');return s;
}
void value(HWND d,int id,View v,size_t limit) {
    SendDlgItemMessageW(d,id,EM_SETLIMITTEXT,limit,0);
    // Standard multiline EDIT controls display CRLF. The case itself uses
    // a single LF so its offsets agree with the RichEdit replay.
    Text text;
    for (auto ch:v) {
        if (ch==L'\n' && !text.ends_with(L'\r')) text+=L'\r';
        text+=ch;
    }
    SetDlgItemTextW(d,id,text.c_str());
}
constexpr struct { View name,token; } shortcuts[]={
    {L"Move caret",L"{Caret:0}"},{L"Select by start and length",L"{Select:0:4}"},
    {L"Fixed transcript",L"{Dictate:auto:text}"},{L"Spelled letters",L"{Dictate:spell:M A E}"},
    {L"Paste sample text",L"{Paste:text}"},{L"Line break",L"{Newline}"},
    {L"Literal space",L"{ShiftSpace}"},{L"Literal tab",L"{LiteralTab}"},{},
    {L"Start fixed request",L"{Listen:1}"},{L"Deliver partial",L"{Partial:1:text}"},
    {L"Deliver final",L"{Final:1:auto:text}"},{L"Check voice preview",L"{Preview:text}"},
    {L"Insert voice preview",L"{AcceptVoice}"},{L"Cancel voice preview",L"{CancelVoice}"},{},
    {L"Check full text",L"{Expect:text}"},{L"Check start and length",L"{At:0:0}"},
    {L"Check active choice",L"{Choice:橋}"},{L"Check completion",L"{Ghost: for your time}"},
    {L"Check no suggestions",L"{NoPanel}"},{},
    {L"Rank by context",L"{Rank}"},{L"Pick candidate",L"{Pick:箸}"},
    {L"Add shortcut",L"{Word:myname=山田}"},{L"Leave field",L"{Blur}"},{},
    {L"Previous choice",L"{Up}"},{L"Next choice",L"{Down}"},{L"Dismiss",L"{Esc}"}
};
void insertAction(HWND input,View token) {
    DWORD start=0;
    SendMessageW(input,EM_GETSEL,WPARAM(&start),0);
    SendMessageW(input,EM_REPLACESEL,TRUE,LPARAM(token.data()));
    const bool transcript=token.starts_with(L"{Dictate:") || token.starts_with(L"{Partial:") ||
                          token.starts_with(L"{Final:");
    auto colon=transcript ? token.rfind(L':') : token.find(L':');
    if (colon!=View::npos)
        SendMessageW(input,EM_SETSEL,start+colon+1,start+token.size()-1);
    SetFocus(input);
}
void actionMenu(HWND d) {
    auto menu=CreatePopupMenu();
    if (!menu) return;
    for (size_t i=0;i<std::size(shortcuts);++i) {
        auto [name,token]=shortcuts[i];
        if (token.empty()) AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        else AppendMenuW(menu,MF_STRING,i+1,(Text(name)+L"\t"+Text(token)).c_str());
    }
    RECT r{};
    GetWindowRect(GetDlgItem(d,FIELD_ACTION),&r);
    int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTALIGN,r.right,r.bottom,0,d,nullptr);
    DestroyMenu(menu);
    if (id>0) insertAction(GetDlgItem(d,FIELD_KEYS),shortcuts[id-1].token);
}
INT_PTR CALLBACK caseProc(HWND d,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_INITDIALOG) {
        SetWindowLongPtrW(d,DWLP_USER,l);
        const auto& c=*reinterpret_cast<Case*>(l);
        for (auto name:modeNames) SendDlgItemMessageW(d,FIELD_MODE,CB_ADDSTRING,0,LPARAM(name.data()));
        SendDlgItemMessageW(d,FIELD_MODE,CB_SETCURSEL,int(c.options.mode),0);
        for (auto name:chineseNames) SendDlgItemMessageW(d,FIELD_CHINESE,CB_ADDSTRING,0,LPARAM(name.data()));
        SendDlgItemMessageW(d,FIELD_CHINESE,CB_SETCURSEL,chineseIndex(c.options),0);
        CheckDlgButton(d,FIELD_ZHUYIN,c.options.zhuyin);
        CheckDlgButton(d,FIELD_SPACE,c.options.spacing);
        CheckDlgButton(d,FIELD_AUTO,c.options.automatic);
        value(d,FIELD_NAME,c.title,80);value(d,FIELD_KEYS,c.keys,2048);
        value(d,FIELD_LEFT,c.left,256);value(d,FIELD_SELECTED,c.selected,256);
        value(d,FIELD_RIGHT,c.right,256);value(d,FIELD_EXPECT,c.expected,2048);
        return TRUE;
    }
    if (msg!=WM_COMMAND) return FALSE;
    if (LOWORD(w)==IDCANCEL) {EndDialog(d,0);return TRUE;}
    if (LOWORD(w)==FIELD_ACTION) {actionMenu(d);return TRUE;}
    if (LOWORD(w)!=IDOK) return FALSE;
    auto& c=*reinterpret_cast<Case*>(GetWindowLongPtrW(d,DWLP_USER));
    c.title=field(d,FIELD_NAME);c.keys=field(d,FIELD_KEYS);
    if (c.title.empty() || c.keys.empty()) {
        MessageBoxW(d,L"Enter a name and an input sequence.",L"New test case",MB_OK|MB_ICONINFORMATION);
        return TRUE;
    }
    c.left=field(d,FIELD_LEFT);c.selected=field(d,FIELD_SELECTED);c.right=field(d,FIELD_RIGHT);
    c.expected=field(d,FIELD_EXPECT);
    auto selected=SendDlgItemMessageW(d,FIELD_MODE,CB_GETCURSEL,0,0);
    if (selected<0 || size_t(selected)>=std::size(modeNames)) return TRUE;
    c.options.mode=Mode(selected);
    c.options.spacing=IsDlgButtonChecked(d,FIELD_SPACE)==BST_CHECKED;
    const auto chinese=SendDlgItemMessageW(d,FIELD_CHINESE,CB_GETCURSEL,0,0);
    if (chinese<0 || size_t(chinese)>=std::size(chineseNames)) return TRUE;
    setChinese(c.options,int(chinese));
    c.options.zhuyin=IsDlgButtonChecked(d,FIELD_ZHUYIN)==BST_CHECKED;
    c.options.automatic=IsDlgButtonChecked(d,FIELD_AUTO)==BST_CHECKED;
    c.group=L"Custom";c.hint=L"Custom sequence for this session.";c.policy={};
    EndDialog(d,1);return TRUE;
}
INT_PTR CALLBACK wordProc(HWND d,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_INITDIALOG) {
        SetWindowLongPtrW(d,DWLP_USER,l);
        value(d,FIELD_WORD,L"myname",ReadingLimit);value(d,FIELD_VALUE,L"山田",120);return TRUE;
    }
    if (msg!=WM_COMMAND) return FALSE;
    if (LOWORD(w)==IDCANCEL) {EndDialog(d,0);return TRUE;}
    if (LOWORD(w)!=IDOK) return FALSE;
    auto& host=*reinterpret_cast<Live*>(GetWindowLongPtrW(d,DWLP_USER));
    if (!host.addWord(field(d,FIELD_WORD),field(d,FIELD_VALUE))) {
        MessageBoxW(d,L"Choose a shortcut of up to 48 Latin letters and an expansion of up to 120 characters.",
                    L"Personal word",MB_OK|MB_ICONINFORMATION);
        return TRUE;
    }
    EndDialog(d,1);return TRUE;
}
}
bool makeCase(HWND owner,Case& c) {
    return DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(CASE_DIALOG),owner,caseProc,LPARAM(&c))==1;
}
bool makeWord(HWND owner,Live& live) {
    return DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(WORD_DIALOG),owner,wordProc,LPARAM(&live))==1;
}
Text compareText(const Lexicon& lex,const Case& sample) {
    if (!sample.policy.allows()) return L"Inspection disabled for this field.";
    Text info=sample.title+L"\r\n\r\nBefore caret     "+visible(sample.left)+L"\r\nSelection     "+
        visible(sample.selected)+L"\r\nAfter caret     "+visible(sample.right)+L"\r\nInput     "+visible(sample.keys)+
        L"\r\nExpected     "+visible(sample.expected)+L"\r\n";
    auto variant=[&](View name,Options options) {
        auto copy=sample;copy.options=options;
        auto result=run(lex,copy);
        info+=L"\r\n"+Text(name)+L"    ·    "+result.detail+L"\r\n"+visible(result.actual)+L"\r\n";
    };
    auto o=sample.options;
    variant(Text(L"Original settings  /  ")+Text(modeNames[int(o.mode)])+(o.zhuyin ? L"  /  Zhuyin" : L"  /  Pinyin")+
            L"  /  "+Text(chineseNames[chineseIndex(o)]),o);
    o.zhuyin=!o.zhuyin;
    variant(o.zhuyin ? L"Zhuyin input" : L"Pinyin input",o);
    for (int i=0;i<int(std::size(chineseNames));++i) {
        o=sample.options;
        if (i==chineseIndex(o)) continue;
        setChinese(o,i);
        variant(chineseNames[i],o);
    }
    o=sample.options;o.automatic=!o.automatic;
    variant(o.automatic ? L"Automatic edits on":L"Automatic edits off",o);
    o=sample.options;o.spacing=!o.spacing;
    variant(o.spacing ? L"CJK spacing on":L"CJK spacing off",o);
    for (int i=0;i<int(std::size(modeNames));++i) {
        o=sample.options;
        if (i==int(o.mode)) continue;
        o.mode=Mode(i);variant(modeNames[i],o);
    }
    return info;
}
namespace {
INT_PTR CALLBACK compareProc(HWND window,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_INITDIALOG) {
        SendDlgItemMessageW(window,FIELD_RESULTS,EM_SETLIMITTEXT,2*1048576,0);
        SetDlgItemTextW(window,FIELD_RESULTS,reinterpret_cast<const wchar_t*>(l));
        SetFocus(GetDlgItem(window,IDOK));return FALSE;
    }
    if (msg==WM_COMMAND && (LOWORD(w)==IDOK || LOWORD(w)==IDCANCEL)) {
        EndDialog(window,1);return TRUE;
    }
    return FALSE;
}
}
static INT_PTR CALLBACK traceProc(HWND window,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_INITDIALOG) {
        SetWindowTextW(window,L"Shiftless Playground    /    Full trace");
        SetDlgItemTextW(window,FIELD_DESCRIPTION,
            L"Each step shows the resulting document. The caret is ┃ and brackets mark a selection. Offsets count UTF-16 units from zero.");
    }
    return compareProc(window,msg,w,l);
}
void traceDialog(HWND owner,const Case& item,const Result& result) {
    auto info=traceText(item,result);
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(COMPARE_DIALOG),owner,traceProc,LPARAM(info.c_str()));
}
#if MORI_WITH_LLM
static INT_PTR CALLBACK trialProc(HWND window,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_INITDIALOG) SetWindowTextW(window,L"Shiftless Playground    /    Assistance comparison");
    return compareProc(window,msg,w,l);
}
void trialDialog(HWND owner,View info) {
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(COMPARE_DIALOG),owner,trialProc,LPARAM(Text(info).c_str()));
}
#endif
void compareDialog(HWND owner,const Lexicon& lex,const Case& item) {
    auto info=compareText(lex,item);
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(COMPARE_DIALOG),owner,compareProc,LPARAM(info.c_str()));
}
bool checkForms(HWND owner,Live& editor) {
    // The dialogs use ordinary Windows resources. Check the actual controls
    // and Unicode defaults without opening a modal loop or showing a window.
    auto instance=GetModuleHandleW(nullptr);
    Case test{L"",L"Draft",L"",L"I think ",L"women",L".",L"{F6}{Pick:我们}\nHi",L"I think 我们.\nHi"};
    test.options.zhuyin=true;
    test.options.traditional=true;
    test.options.hongKong=true;
    auto dialog=CreateDialogParamW(instance,MAKEINTRESOURCEW(CASE_DIALOG),owner,caseProc,LPARAM(&test));
    if(!dialog) return false;
    bool ok=field(dialog,FIELD_KEYS)==test.keys && field(dialog,FIELD_EXPECT)==test.expected &&
        SendDlgItemMessageW(dialog,FIELD_MODE,CB_GETCOUNT,0,0)==LRESULT(std::size(modeNames)) &&
        SendDlgItemMessageW(dialog,FIELD_CHINESE,CB_GETCOUNT,0,0)==LRESULT(std::size(chineseNames)) &&
        SendDlgItemMessageW(dialog,FIELD_CHINESE,CB_GETCURSEL,0,0)==2 &&
        IsDlgButtonChecked(dialog,FIELD_AUTO)==BST_CHECKED &&
        IsDlgButtonChecked(dialog,FIELD_ZHUYIN)==BST_CHECKED;
    ok=ok && GetDlgItem(dialog,FIELD_ACTION);
    for (auto [name,token]:shortcuts) if (!token.empty()) {
        auto script=actions(token);
        ok=ok && script.size()==1 && script[0].label.size()>1;
    }
    auto input=GetDlgItem(dialog,FIELD_KEYS);
    SetWindowTextW(input,L"Hi!");
    SendMessageW(input,EM_SETSEL,2,2);
    insertAction(input,L"{Caret:0}");
    SendMessageW(input,EM_REPLACESEL,TRUE,LPARAM(L"2"));
    ok=ok && field(dialog,FIELD_KEYS)==L"Hi{Caret:2}!";
    SetWindowTextW(input,L"");
    insertAction(input,L"{Dictate:auto:text}");
    SendMessageW(input,EM_REPLACESEL,TRUE,LPARAM(L"こんにちは"));
    ok=ok && field(dialog,FIELD_KEYS)==L"{Dictate:auto:こんにちは}";
    SetWindowTextW(input,L"");
    insertAction(input,L"{Final:1:auto:text}");
    SendMessageW(input,EM_REPLACESEL,TRUE,LPARAM(L"你好"));
    ok=ok && field(dialog,FIELD_KEYS)==L"{Final:1:auto:你好}";
    DestroyWindow(dialog);
    dialog=CreateDialogParamW(instance,MAKEINTRESOURCEW(WORD_DIALOG),owner,wordProc,LPARAM(&editor));
    if(!dialog) return false;
    ok=ok && field(dialog,FIELD_VALUE)==L"山田";
    DestroyWindow(dialog);
    dialog=CreateDialogParamW(instance,MAKEINTRESOURCEW(COMPARE_DIALOG),owner,compareProc,LPARAM(test.keys.c_str()));
    if(!dialog) return false;
    ok=ok && field(dialog,FIELD_RESULTS)==test.keys;
    DestroyWindow(dialog);return ok;
}
bool saveReport(HWND owner,View filename,const std::string& bytes) {
    wchar_t file[MAX_PATH]{};
    std::copy_n(filename.begin(),std::min<size_t>(filename.size(),MAX_PATH-1),file);
    OPENFILENAMEW dlg{};dlg.lStructSize=sizeof(dlg);dlg.hwndOwner=owner;
    dlg.lpstrFilter=L"JSON report\0*.json\0";dlg.lpstrFile=file;dlg.nMaxFile=MAX_PATH;dlg.lpstrDefExt=L"json";
    dlg.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    if (!GetSaveFileNameW(&dlg)) return false;
    auto h=CreateFileW(file,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    DWORD n=0;
    bool ok=h!=INVALID_HANDLE_VALUE && WriteFile(h,bytes.data(),DWORD(bytes.size()),&n,nullptr) && n==bytes.size();
    if (h!=INVALID_HANDLE_VALUE) CloseHandle(h);
    if (!ok) MessageBoxW(owner,L"Could not write the report.",L"Export",MB_ICONERROR);
    return ok;
}
}
