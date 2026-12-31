#include "manage.h"
#include "manage_ids.h"
#include <commdlg.h>
#include <algorithm>
#include <set>

namespace mori::win {
namespace {
constexpr View tags[]={L"en",L"ja",L"zh"};
constexpr size_t fileLimit=256*1024;
Text keyName(unsigned vk) {return L"F"+std::to_wstring(vk-VK_F1+1);}

// TSV includes the output language so a kanji-only Japanese entry can
// round-trip without guessing its language from the characters.
std::string encode(const Vocabulary& vocabulary) {
    Text rows;
    for (const auto& e:vocabulary.words)
        rows+=e.key+L"\t"+e.value+L"\t"+tags[size_t(e.language)].data()+L"\r\n";
    const auto n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,rows.data(),int(rows.size()),nullptr,0,nullptr,nullptr);
    if (!n) return {};
    std::string result(n,'\0');
    if (!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,rows.data(),int(rows.size()),result.data(),n,nullptr,nullptr))
        return {};
    return result;
}

// Stage the complete merge before committing even a single entry. Invalid
// UTF-8, duplicate keys, invalid fields and exceeding capacity abort the merge.
Text merge(Session& session,std::string_view data,size_t& replaced) {
    replaced=0;
    if (data.empty() || data.size()>fileLimit) return L"Choose a nonempty file up to 256 KiB.";
    const auto n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data(),int(data.size()),nullptr,0);
    Text decoded(n,L'\0');
    if (!n || MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data(),int(data.size()),decoded.data(),n)!=n)
        return L"Save the file as UTF-8 and try again.";
    View rest=decoded;
    if (rest.starts_with(L'\ufeff')) rest.remove_prefix(1);
    Session draft=session;
    std::set<Text> seen;
    unsigned number=0;
    while (!rest.empty()) {
        ++number;
        const auto end=rest.find(L'\n');
        auto line=rest.substr(0,end);
        rest.remove_prefix(end==View::npos ? rest.size() : end+1);
        if (line.ends_with(L'\r')) line.remove_suffix(1);
        if (line.empty()) continue;
        const auto first=line.find(L'\t');
        auto error=[&](View why){return L"Line "+std::to_wstring(number)+L". "+Text(why);};
        if (first==View::npos) return error(L"Separate key and expansion with a tab.");
        const auto key=line.substr(0,first);
        line.remove_prefix(first+1);
        const auto last=line.find(L'\t');
        const auto value=line.substr(0,last);
        auto lang=script(value);
        if (last!=View::npos) {
            const auto tag=line.substr(last+1);
            const auto found=std::find(std::begin(tags),std::end(tags),tag);
            if (found==std::end(tags)) return error(L"Use en, ja or zh for the language.");
            lang=Language(found-std::begin(tags));
        }
        if (!draft.addWord(key,value,lang)) return error(L"Invalid entry or dictionary full.");
        const auto normalized=lower(key);
        if (!seen.insert(normalized).second) return error(L"Duplicate key in file.");
        if (session.vocabulary().lookup(normalized)) ++replaced;
    }
    if (seen.empty()) return L"No entries found.";
    session=std::move(draft);
    return {};
}

bool readDictionary(const wchar_t* path,std::string& bytes) {
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (f==INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    const bool valid=GetFileSizeEx(f,&size) && size.QuadPart>0 && size.QuadPart<=LONGLONG(fileLimit);
    if (valid) bytes.resize(size_t(size.QuadPart));
    DWORD n{};
    const bool ok=valid && ReadFile(f,bytes.data(),DWORD(bytes.size()),&n,nullptr) && n==bytes.size();
    CloseHandle(f);
    return ok;
}
bool writeDictionary(const wchar_t* path,const Vocabulary& words) {
    const auto bytes=encode(words);
    if (bytes.empty()) return false;
    const Text tmp=Text(path)+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (f==INVALID_HANDLE_VALUE) return false;
    DWORD n{};
    const bool ok=WriteFile(f,bytes.data(),DWORD(bytes.size()),&n,nullptr) && n==bytes.size() && FlushFileBuffers(f);
    CloseHandle(f);
    if (ok && MoveFileExW(tmp.c_str(),path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(tmp.c_str());
    return false;
}

template<class Confirm>
Text importDictionary(const wchar_t* path,Session& draft,Confirm confirm) {
    std::string bytes;
    if (!readDictionary(path,bytes))
        return L"Choose a readable, nonempty UTF-8 file up to 256 KiB.";
    Session next=draft;
    size_t replaced=0;
    auto error=merge(next,bytes,replaced);
    if (!error.empty()) return error;
    if (replaced && !confirm(replaced)) return L"Import canceled. The list is unchanged.";
    draft=std::move(next);
    return {};
}

struct Dictionary {
    Session draft;
    Text current{};
    bool filling=false,dirty=false;
    void status(HWND dialog,View msg) {
        SetDlgItemTextW(dialog,IDC_WORD_STATUS,Text(msg).c_str());
    }
    void select(HWND dialog,const Vocabulary::Entry* entry) {
        filling=true;
        current=entry ? entry->key : Text{};
        SetDlgItemTextW(dialog,IDC_WORD_KEY,current.c_str());
        SetDlgItemTextW(dialog,IDC_WORD_TEXT,entry ? entry->value.c_str() : L"");
        SendDlgItemMessageW(dialog,IDC_WORD_LANGUAGE,CB_SETCURSEL,entry ? int(entry->language)+1 : 0,0);
        EnableWindow(GetDlgItem(dialog,IDC_WORD_REMOVE),entry!=nullptr);
        EnableWindow(GetDlgItem(dialog,IDC_WORD_REVERT),FALSE);
        filling=dirty=false;
    }
    void refresh(HWND dialog,View key={}) {
        const auto& words=draft.vocabulary().words;
        SendDlgItemMessageW(dialog,IDC_WORD_LIST,LB_RESETCONTENT,0,0);
        const auto* selected=draft.vocabulary().lookup(key);
        auto list=GetDlgItem(dialog,IDC_WORD_LIST);
        auto dc=GetDC(list);
        auto old=SelectObject(dc,HFONT(SendMessageW(list,WM_GETFONT,0,0)));
        LONG width=0;
        for (const auto& e:words) {
            const auto line=e.key+L"    →    "+e.value+L"       ["+tags[size_t(e.language)].data()+L"]";
            const auto row=SendMessageW(list,LB_ADDSTRING,0,LPARAM(line.c_str()));
            if (&e==selected) SendMessageW(list,LB_SETCURSEL,row,0);
            SIZE s{};GetTextExtentPoint32W(dc,line.c_str(),int(line.size()),&s);
            width=std::max(width,s.cx);
        }
        SelectObject(dc,old);ReleaseDC(list,dc);
        SendMessageW(list,LB_SETHORIZONTALEXTENT,width+8,0);
        SetDlgItemTextW(dialog,IDC_WORD_COUNT,(std::to_wstring(words.size())+L" / 256 entries").c_str());
        EnableWindow(GetDlgItem(dialog,IDC_WORD_EXPORT),!words.empty());
        select(dialog,selected);
    }
    void init(HWND dialog) {
        for (auto label:{L"Detect",L"English",L"Japanese",L"Chinese"})
            SendDlgItemMessageW(dialog,IDC_WORD_LANGUAGE,CB_ADDSTRING,0,LPARAM(label));
        refresh(dialog);
        status(dialog,draft.options().remember ? L"Apply list saves changes on this PC. Cancel discards list edits." :
            L"Apply list keeps changes for this session only. Enable saving in Settings to keep them on this PC.");
    }
    bool store(HWND dialog) {
        wchar_t key[ReadingLimit+2]{},value[122]{};
        GetDlgItemTextW(dialog,IDC_WORD_KEY,key,int(std::size(key)));
        GetDlgItemTextW(dialog,IDC_WORD_TEXT,value,int(std::size(value)));
        auto lang=SendDlgItemMessageW(dialog,IDC_WORD_LANGUAGE,CB_GETCURSEL,0,0);
        const auto normalized=lower(key);
        if (current.empty() && !*key && !*value) {
            select(dialog,nullptr);
            status(dialog,L"Enter a key and expansion to add an entry.");
            return true;
        }
        if (current!=normalized && draft.vocabulary().lookup(normalized)) {
            status(dialog,L"That key already exists. Select its entry to edit it.");
            return false;
        }
        // Renaming still works at the 256-entry limit and never loses the
        // original if the replacement fails validation.
        Session next=draft;
        if (!current.empty() && current!=normalized) next.removeWord(current);
        if (!next.addWord(key,value,lang>0 ? Language(lang-1) : script(value))) {
            status(dialog,L"Check the key, expansion and entry limit. Both fields are required.");
            return false;
        }
        draft=std::move(next);
        refresh(dialog,normalized);
        status(dialog,L"Entry saved in the list. Choose Apply list to use your changes.");
        return true;
    }
    void switchEntry(HWND dialog,Text key) {
        // Saving may rename an entry, re-sort the list and invalidate every
        // pointer. Resolve both the old and requested rows by key.
        const bool valid=!dirty || store(dialog);
        const auto& words=draft.vocabulary();
        const auto* row=words.lookup(valid ? key : current);
        const auto index=row ? WPARAM(row-words.words.data()) : WPARAM(-1);
        SendDlgItemMessageW(dialog,IDC_WORD_LIST,LB_SETCURSEL,index,0);
        if (!valid) return;
        select(dialog,row);
        if (!row) SetFocus(GetDlgItem(dialog,IDC_WORD_KEY));
    }
    void transfer(HWND dialog,bool save) {
        if (dirty && !store(dialog)) return;
        wchar_t path[4096]{};
        OPENFILENAMEW file{};
        file.lStructSize=sizeof(file);
        file.hwndOwner=dialog;
        file.lpstrFile=path;
        file.nMaxFile=DWORD(std::size(path));
        file.lpstrFilter=L"UTF-8 tab-separated values (*.tsv)\0*.tsv\0All files\0*.*\0";
        file.lpstrDefExt=L"tsv";
        file.lpstrTitle=save ? L"Export list as unencrypted UTF-8 text" : L"Import entries into the list";
        file.Flags=OFN_NOCHANGEDIR|OFN_DONTADDTORECENT|OFN_HIDEREADONLY|OFN_PATHMUSTEXIST|
                   (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
        if (save ? !GetSaveFileNameW(&file) : !GetOpenFileNameW(&file)) {
            if (CommDlgExtendedError()) status(dialog,L"Could not open the file picker.");
            return;
        }
        if (save) {
            status(dialog,writeDictionary(path,draft.vocabulary()) ?
                L"Exported the list as plain text. Keep this file private." : L"Could not write the file.");
            return;
        }
        auto error=importDictionary(path,draft,[dialog](size_t replaced) {
            return MessageBoxW(dialog,(L"Replace "+std::to_wstring(replaced)+
                L" matching entries in this list?").c_str(),L"Import entries",MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)==IDYES;
        });
        if (!error.empty()) {status(dialog,error);return;}
        refresh(dialog);
        status(dialog,L"Imported into the list. Choose Apply list to keep your changes.");
    }
    bool command(HWND dialog,int id,int event) {
        switch(id) {
        case IDC_WORD_LIST:
            if (event==LBN_SELCHANGE) {
                const size_t index=SendDlgItemMessageW(dialog,IDC_WORD_LIST,LB_GETCURSEL,0,0);
                const auto& rows=draft.vocabulary().words;
                if (index<rows.size() && rows[index].key!=current) switchEntry(dialog,rows[index].key);
            }
            break;
        case IDC_WORD_NEW:
            switchEntry(dialog,{});
            break;
        case IDC_WORD_REVERT:
            select(dialog,draft.vocabulary().lookup(current));
            SetFocus(GetDlgItem(dialog,IDC_WORD_KEY));
            status(dialog,L"Discarded changes to this entry.");
            break;
        case IDC_WORD_KEY:case IDC_WORD_TEXT:case IDC_WORD_LANGUAGE:
            if (!filling && (event==EN_CHANGE || event==CBN_SELCHANGE)) {
                dirty=true;
                EnableWindow(GetDlgItem(dialog,IDC_WORD_REVERT),TRUE);
                status(dialog,L"Changing rows saves this entry in the list. Revert entry discards your edits.");
            }
            break;
        case IDC_WORD_DATE:case IDC_WORD_TIME:case IDC_WORD_CURSOR:
            SetFocus(GetDlgItem(dialog,IDC_WORD_TEXT));
            SendDlgItemMessageW(dialog,IDC_WORD_TEXT,EM_REPLACESEL,TRUE,
                LPARAM(id==IDC_WORD_DATE ? L"{date}" : id==IDC_WORD_TIME ? L"{time}" : L"{cursor}"));
            break;
        case IDC_WORD_SAVE:store(dialog);break;
        case IDC_WORD_REMOVE:
            if (draft.removeWord(current)) {
                refresh(dialog);
                status(dialog,L"Entry removed from list. Cancel discards all list edits.");
            }
            break;
        case IDC_WORD_IMPORT:case IDC_WORD_EXPORT:transfer(dialog,id==IDC_WORD_EXPORT);break;
        case IDOK:
            if (!dirty || store(dialog)) EndDialog(dialog,IDOK);
            break;
        default:return false;
        }
        return true;
    }
};

struct Bindings {
    Options settings;
    void choose(HWND dialog) {
        for (size_t i=0;i<settings.shortcuts.size();++i) {
            const auto id=IDC_BIND_REPARSE+int(i);
            const auto row=SendDlgItemMessageW(dialog,id,CB_FINDSTRINGEXACT,WPARAM(-1),
                                                LPARAM(keyName(settings.shortcuts[i]).c_str()));
            SendDlgItemMessageW(dialog,id,CB_SETCURSEL,row,0);
        }
        validate(dialog);
    }
    void init(HWND dialog) {
        for (int id=IDC_BIND_REPARSE;id<=IDC_BIND_REVIEW;++id) {
            for (unsigned vk=VK_F1;vk<=VK_F24;++vk) {
                if (vk==VK_F2 || vk==VK_F10) continue;
                const auto row=SendDlgItemMessageW(dialog,id,CB_ADDSTRING,0,LPARAM(keyName(vk).c_str()));
                SendDlgItemMessageW(dialog,id,CB_SETITEMDATA,row,vk);
            }
        }
        choose(dialog);
    }
    bool validate(HWND dialog) {
        for (size_t i=0;i<settings.shortcuts.size();++i) {
            const auto id=IDC_BIND_REPARSE+int(i);
            const auto row=SendDlgItemMessageW(dialog,id,CB_GETCURSEL,0,0);
            settings.shortcuts[i]=unsigned(SendDlgItemMessageW(dialog,id,CB_GETITEMDATA,row,0));
        }
        const bool ok=validShortcuts(settings.shortcuts);
        EnableWindow(GetDlgItem(dialog,IDOK),ok);
        SetDlgItemTextW(dialog,IDC_BIND_STATUS,!ok ? L"Each command needs its own key." :
#if MORI_WITH_LLM
            L"With LLM assistance enabled, hold Shift with these keys to use the dictionary tools. Reactivate the Windows keyboard to load changes."
#else
            L"Changes apply here immediately. Reactivate the Windows keyboard to load them in other applications."
#endif
        );
        return ok;
    }
    bool command(HWND dialog,int id,int event) {
        if (id==IDC_BIND_DEFAULTS) {settings.shortcuts=Options{}.shortcuts;choose(dialog);}
        else if (id==IDOK) {if (validate(dialog)) EndDialog(dialog,IDOK);}
        else if (event==CBN_SELCHANGE) validate(dialog);
        else return false;
        return true;
    }
};

template<class State>
INT_PTR CALLBACK dialogProc(HWND dialog,UINT msg,WPARAM w,LPARAM l) {
    if (msg==WM_INITDIALOG) {
        SetWindowLongPtrW(dialog,DWLP_USER,l);
        reinterpret_cast<State*>(l)->init(dialog);
        return TRUE;
    }
    if (msg!=WM_COMMAND) return FALSE;
    if (LOWORD(w)==IDCANCEL) {EndDialog(dialog,IDCANCEL);return TRUE;}
    auto state=reinterpret_cast<State*>(GetWindowLongPtrW(dialog,DWLP_USER));
    return state && state->command(dialog,LOWORD(w),HIWORD(w));
}

bool testDictionaryFiles(const Lexicon& lex) {
    wchar_t folder[MAX_PATH]{},file[MAX_PATH]{};
    const auto n=GetTempPathW(MAX_PATH,folder);
    if (!n || n>=MAX_PATH || !GetTempFileNameW(folder,L"mor",0,file)) return false;
    struct TempFile {
        const wchar_t* name;
        ~TempFile() {DeleteFileW(name);}
    } cleanup{file};
    auto decline=[](size_t){return false;};
    auto approve=[](size_t count){return count==1;};
    Session source(lex),dest(lex);
    if (importDictionary(file,dest,approve).empty() || !source.addWord(L"station",L"東京駅",Language::japanese) ||
        !source.addWord(L"hello",L"Hi {cursor} 🙂") || !writeDictionary(file,source.vocabulary()) ||
        !dest.addWord(L"hello",L"Existing")) return false;
    const auto original=encode(dest.vocabulary());
    if (importDictionary(file,dest,decline).empty() || encode(dest.vocabulary())!=original ||
        !importDictionary(file,dest,approve).empty() || encode(dest.vocabulary())!=encode(source.vocabulary()))
        return false;
    const auto expected=encode(dest.vocabulary());
    // An interrupted overwrite must leave the original export intact.
    if (!source.addWord(L"hello",L"Updated")) return false;
    auto locked=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (locked==INVALID_HANDLE_VALUE) return false;
    const bool overwritten=writeDictionary(file,source.vocabulary());
    CloseHandle(locked);
    std::string bytes;
    if (overwritten || !readDictionary(file,bytes) || bytes!=expected ||
        !writeDictionary(file,source.vocabulary()) || !readDictionary(file,bytes) || bytes!=encode(source.vocabulary()))
        return false;
    for (const std::string& invalid:{std::string("test\tOK\nbad\t\xff"),std::string("bad\tX\0Y",7),
                                    std::string("test\tOK\nTEST\tCollision"),std::string(fileLimit+1,'a')}) {
        auto out=CreateFileW(file,GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if (out==INVALID_HANDLE_VALUE) return false;
        DWORD written{};
        const bool ok=WriteFile(out,invalid.data(),DWORD(invalid.size()),&written,nullptr) && written==invalid.size();
        CloseHandle(out);
        if (!ok || importDictionary(file,dest,approve).empty() || encode(dest.vocabulary())!=expected) return false;
    }
    return true;
}
} // namespace

Text commandName(Key command,const Options& options) {
    const auto index=size_t(command)-size_t(Key::reparse);
    return index<options.shortcuts.size() ? keyName(options.shortcuts[index]) : Text{};
}

bool manageWords(HWND owner,Session& session) {
    if (session.options().mode==Mode::incognito || session.options().mode==Mode::literal) return false;
    Dictionary dictionary{session};
    if (DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(IDD_DICTIONARY),owner,
                        dialogProc<Dictionary>,LPARAM(&dictionary))!=IDOK) return false;
    if (session.learningRevision()==dictionary.draft.learningRevision()) return false;
    session=std::move(dictionary.draft);
    return true;
}

bool chooseShortcuts(HWND owner,Options& options) {
    Bindings bindings{options};
    if (DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(IDD_BINDINGS),owner,
                        dialogProc<Bindings>,LPARAM(&bindings))!=IDOK) return false;
    options.shortcuts=bindings.settings.shortcuts;
    return true;
}

bool testManagement(HWND owner,const Lexicon& lex) {
    // Exercise the same native controls and codecs as the modal dialogs.
    // Use a disposable session and a unique temporary file.
    if (!testDictionaryFiles(lex)) return false;
    const auto module=GetModuleHandleW(nullptr);
    Dictionary dictionary{Session(lex)};
    auto dlg=CreateDialogParamW(module,MAKEINTRESOURCEW(IDD_DICTIONARY),owner,
                                dialogProc<Dictionary>,LPARAM(&dictionary));
    if (!dlg) return false;
    auto click=[&](int id){SendMessageW(dlg,WM_COMMAND,id,0);};
    auto& draft=dictionary.draft;
    auto inspect=[&](View key,View value) {
        auto entry=draft.vocabulary().lookup(key);
        return entry && entry->value==value;
    };
    SetDlgItemTextW(dlg,IDC_WORD_KEY,L"Greet");
    SetDlgItemTextW(dlg,IDC_WORD_TEXT,L"Hello ");
    SendDlgItemMessageW(dlg,IDC_WORD_TEXT,EM_SETSEL,6,6);
    click(IDC_WORD_CURSOR);click(IDC_WORD_DATE);click(IDC_WORD_TIME);click(IDC_WORD_SAVE);
    bool ok=inspect(L"greet",L"Hello {cursor}{date}{time}");
    SetDlgItemTextW(dlg,IDC_WORD_KEY,L"bad key");
    click(IDC_WORD_SAVE);
    ok=ok && inspect(L"greet",L"Hello {cursor}{date}{time}");
    SetDlgItemTextW(dlg,IDC_WORD_KEY,L"name");
    SetDlgItemTextW(dlg,IDC_WORD_TEXT,L"山田");
    SendDlgItemMessageW(dlg,IDC_WORD_LANGUAGE,CB_SETCURSEL,2,0);
    click(IDC_WORD_SAVE);
    ok=ok && inspect(L"name",L"山田") && !draft.vocabulary().lookup(L"greet");
    const auto bytes=encode(draft.vocabulary());
    click(IDC_WORD_REMOVE);
    ok=ok && draft.vocabulary().words.empty();
    auto switchTo=[&](int row) {
        SendDlgItemMessageW(dlg,IDC_WORD_LIST,LB_SETCURSEL,row,0);
        SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(IDC_WORD_LIST,LBN_SELCHANGE),0);
    };
    SetDlgItemTextW(dlg,IDC_WORD_KEY,L"alpha");
    SetDlgItemTextW(dlg,IDC_WORD_TEXT,L"One");
    click(IDC_WORD_NEW);
    SetDlgItemTextW(dlg,IDC_WORD_KEY,L"beta");
    SetDlgItemTextW(dlg,IDC_WORD_TEXT,L"Two");
    switchTo(0);
    ok=ok && dictionary.current==L"alpha" && inspect(L"beta",L"Two");
    SetDlgItemTextW(dlg,IDC_WORD_KEY,L"gamma");
    switchTo(1); // Renaming alpha changes the row index of beta.
    ok=ok && dictionary.current==L"beta" && inspect(L"gamma",L"One");
    SetDlgItemTextW(dlg,IDC_WORD_KEY,L"bad key");
    switchTo(1);
    ok=ok && dictionary.current==L"beta" && dictionary.dirty &&
        SendDlgItemMessageW(dlg,IDC_WORD_LIST,LB_GETCURSEL,0,0)==0;
    click(IDC_WORD_REVERT);
    ok=ok && !dictionary.dirty && inspect(L"beta",L"Two");
    draft.forgetWords();
    DestroyWindow(dlg);
    if (!ok || bytes.empty()) return false;
    size_t replaced{};
    if (!merge(draft,"\xef\xbb\xbf"+bytes+"test\tTest\n",replaced).empty() || replaced ||
        !inspect(L"name",L"山田") || draft.vocabulary().lookup(L"name")->language!=Language::japanese ||
        !inspect(L"test",L"Test")) return false;
    for (auto bad:{"new\tNew\r\nNAME\tX\tzz","new\tX\nNew\tY","test\tX\nbad\t","new\t\xff","wrong delimiter"})
        if (merge(draft,bad,replaced).empty() || draft.vocabulary().words.size()!=2 ||
            !inspect(L"name",L"山田") || !inspect(L"test",L"Test")) return false;
    if (!merge(draft,"test\tUpdated",replaced).empty() || replaced!=1 || !inspect(L"test",L"Updated"))
        return false;
    draft.configure({Mode::incognito});
    if (merge(draft,bytes,replaced).empty() || !draft.vocabulary().words.empty()) return false;

    Bindings bindings{Options{}};
    dlg=CreateDialogParamW(module,MAKEINTRESOURCEW(IDD_BINDINGS),owner,
                           dialogProc<Bindings>,LPARAM(&bindings));
    if (!dlg) return false;
    auto assign=[&](const wchar_t* value) {
        auto row=SendDlgItemMessageW(dlg,IDC_BIND_REPARSE,CB_FINDSTRINGEXACT,WPARAM(-1),LPARAM(value));
        SendDlgItemMessageW(dlg,IDC_BIND_REPARSE,CB_SETCURSEL,row,0);
        SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(IDC_BIND_REPARSE,CBN_SELCHANGE),0);
        return IsWindowEnabled(GetDlgItem(dlg,IDOK));
    };
    ok=!assign(L"F7") && assign(L"F24") && commandName(Key::reparse,bindings.settings)==L"F24";
    click(IDC_BIND_DEFAULTS);
    DestroyWindow(dlg);
    return ok && bindings.settings.shortcuts==Options{}.shortcuts;
}
} // namespace mori::win
