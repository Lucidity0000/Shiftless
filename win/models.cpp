#include "models.h"
#include "model_ids.h"
#include "assist.h"

namespace mori::win {
namespace {
constexpr const wchar_t* names[]={L"Automatic",L"Compact only",L"Qwen only",L"Built-in rules only"};
constexpr const wchar_t* hints[]={
    L"Use compact models for typing and Qwen for longer requests, translation and rewriting.",
    L"Use LLM-jp for English and Japanese typing and MiniMind for Mandarin. Keep passage tools on local rules.",
    L"Use Qwen for writing and sentence predictions. Compact word endings are disabled.",
    L"Use dictionaries, local rules and the built-in context ranker without running model helpers."
};
constexpr unsigned cpu[]={10,25,50,75,100}, tokens[]={64,128,256,512,1024,2048,4096};
INT_PTR CALLBACK modelProc(HWND dialog,UINT message,WPARAM w,LPARAM l) {
    auto* models=reinterpret_cast<Models*>(GetWindowLongPtrW(dialog,DWLP_USER));
    auto index=[&](int id){return size_t(SendDlgItemMessageW(dialog,id,CB_GETCURSEL,0,0));};
    auto update=[&] {
        const auto i=index(IDC_BACKEND);
        if (i>=std::size(names)) return;
        SetDlgItemTextW(dialog,IDC_BACKEND_HINT,hints[i]);
        EnableWindow(GetDlgItem(dialog,IDC_CPU),Backend(i)!=Backend::rules);
        EnableWindow(GetDlgItem(dialog,IDC_TOKENS),Backend(i)==Backend::qwen || Backend(i)==Backend::automatic);
    };
    if (message==WM_INITDIALOG) {
        models=reinterpret_cast<Models*>(l);
        SetWindowLongPtrW(dialog,DWLP_USER,l);
        auto add=[&](int id,const wchar_t* text,bool selected){
            auto n=SendDlgItemMessageW(dialog,id,CB_ADDSTRING,0,LPARAM(text));
            if (selected) SendDlgItemMessageW(dialog,id,CB_SETCURSEL,WPARAM(n),0);
            return n;
        };
        for (size_t i=0;i<std::size(names);++i) add(IDC_BACKEND,names[i],Backend(i)==models->backend);
        // A saved profile may contain valid limits between the UI presets.
        auto limits=[&](int id,const auto& presets,unsigned value,const wchar_t* unit) {
            auto append=[&](unsigned n) {
                const auto row=add(id,(std::to_wstring(n)+unit).c_str(),n==value);
                SendDlgItemMessageW(dialog,id,CB_SETITEMDATA,row,n);
            };
            for (auto n:presets) append(n);
            if (index(id)==size_t(CB_ERR)) append(value);
        };
        limits(IDC_CPU,cpu,models->cpuPercent,L"%");
        limits(IDC_TOKENS,tokens,models->maxTokens,L" tokens");
        Text status=L"LLM-jp + MiniMind   ";
        status+=assist::typingAvailable() ? L"Available" : L"Unavailable";
        status+=L"      |      Qwen 2.5   ";
        status+=assist::available() ? L"Available" : L"Unavailable";
        SetDlgItemTextW(dialog,IDC_PACK_STATUS,status.c_str());
        update();
        return TRUE;
    }
    if (message!=WM_COMMAND || !models) return FALSE;
    switch (LOWORD(w)) {
    case IDC_BACKEND:if (HIWORD(w)==CBN_SELCHANGE) update();return TRUE;
    case IDOK:{
        auto limit=[&](int id){return unsigned(SendDlgItemMessageW(dialog,id,CB_GETITEMDATA,index(id),0));};
        const Models next{Backend(index(IDC_BACKEND)),limit(IDC_CPU),limit(IDC_TOKENS)};
        if (!next.valid()) return TRUE;
        *models=next;
        EndDialog(dialog,IDOK);return TRUE;
    }
    case IDCANCEL:EndDialog(dialog,IDCANCEL);return TRUE;
    default:return FALSE;
    }
}
INT_PTR showModels(HWND owner,Options& options,DLGPROC proc) {
    Models result=options.models;
    const auto response=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(IDD_MODELS),owner,
                                        proc,LPARAM(&result));
    if (response==IDOK) options.models=result;
    return response;
}

// Complete the self-test during initialization, before Windows shows the
// dialog. Drive the real controls and Apply/Cancel handlers.
template<int response>
INT_PTR CALLBACK testProc(HWND dialog,UINT message,WPARAM w,LPARAM l) {
    const auto handled=modelProc(dialog,message,w,l);
    if (message!=WM_INITDIALOG) return handled;
    auto select=[&](int id,const wchar_t* value) {
        const auto row=SendDlgItemMessageW(dialog,id,CB_FINDSTRINGEXACT,WPARAM(-1),LPARAM(value));
        if (row==CB_ERR) return false;
        SendDlgItemMessageW(dialog,id,CB_SETCURSEL,WPARAM(row),0);
        SendMessageW(dialog,WM_COMMAND,MAKEWPARAM(id,CBN_SELCHANGE),0);
        return true;
    };
    if (SendDlgItemMessageW(dialog,IDC_TOKENS,CB_GETCURSEL,0,0)==CB_ERR ||
        SendDlgItemMessageW(dialog,IDC_CPU,CB_GETCURSEL,0,0)==CB_ERR ||
        !select(IDC_TOKENS,L"128 tokens") || !select(IDC_CPU,L"25%") ||
        !select(IDC_BACKEND,L"Compact only") || IsWindowEnabled(GetDlgItem(dialog,IDC_TOKENS)) ||
        !IsWindowEnabled(GetDlgItem(dialog,IDC_CPU))) EndDialog(dialog,-1);
    else SendMessageW(dialog,WM_COMMAND,response,0);
    return handled;
}
}
bool chooseModels(HWND owner,Options& options) {
    return showModels(owner,options,modelProc)==IDOK;
}
bool testModels(HWND owner) {
    Options o;
    o.models={Backend::automatic,37,1500};
    const auto initial=o.models;
    return showModels(owner,o,testProc<IDCANCEL>)==IDCANCEL && o.models==initial &&
           showModels(owner,o,testProc<IDOK>)==IDOK && o.models==Models{Backend::compact,25,128};
}
}
