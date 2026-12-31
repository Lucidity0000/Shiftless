#include "settings.h"
#include "voice.h"
#include <windows.h>
#include <wincrypt.h>
#include <algorithm>
#include <cstring>
#include <span>
#include <stdexcept>

namespace mori {
using Bytes=std::vector<uint8_t>;
namespace {
struct Writer {
    Bytes bytes;
    template<class T> void put(T v) {
        auto raw=reinterpret_cast<const uint8_t*>(&v);
        bytes.insert(bytes.end(),raw,raw+sizeof(T));
    }
    void str(View text) {put(uint16_t(text.size()));for (auto c:text) put(c);}
};
struct Reader {
    std::span<const uint8_t> rest;
    template<class T> T take() {
        if (rest.size()<sizeof(T)) throw std::runtime_error("Invalid profile");
        T x;std::memcpy(&x,rest.data(),sizeof(T));rest=rest.subspan(sizeof(T));return x;
    }
    Text str() {
        auto n=take<uint16_t>();
        if (n>120) throw std::runtime_error("Oversized entry");
        Text text;while (n--) text+=take<wchar_t>();return text;
    }
};
class Handle {
public:
    HANDLE h;
    ~Handle() {if (h!=INVALID_HANDLE_VALUE) CloseHandle(h);}
    explicit operator bool() const {return h!=INVALID_HANDLE_VALUE;}
};
bool readFile(const Text& path,Bytes& buf) {
    Handle f{CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
                          OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)};
    if (!f) return GetLastError()==ERROR_FILE_NOT_FOUND || GetLastError()==ERROR_PATH_NOT_FOUND;
    LARGE_INTEGER size{};
    // The existing vocabulary and styles plus 128 aliases and 128 correction
    // pairs with executable scopes can exceed the earlier 256 KiB limit.
    if (!GetFileSizeEx(f.h,&size) || size.QuadPart<1 || size.QuadPart>320*1024) return false;
    buf.resize(size_t(size.QuadPart));DWORD n=0;
    return ReadFile(f.h,buf.data(),DWORD(buf.size()),&n,nullptr) && n==buf.size();
}
struct Blob : DATA_BLOB {
    Blob() : DATA_BLOB{} {}
    ~Blob() {if (pbData) {SecureZeroMemory(pbData,cbData);LocalFree(pbData);}}
};
}
class ProfileCodec {
    static constexpr uint32_t basic=0x3249524d, withStyles=0x3349524d, withTriggers=0x3449524d;
    static constexpr uint32_t current=MORI_WITH_LLM ? 0x3649524d : 0x3549524d;
    static constexpr uint32_t withVoice=MORI_WITH_LLM ? 0x3849524d : 0x3749524d;
    static void packVoice(Writer& w,const voice::Profile& p,bool personal) {
        if (!voice::validShortcut(p.shortcut) || !voice::validPack(p.pack))
            throw std::runtime_error("Invalid voice settings");
        w.put(uint8_t(p.learning | p.context<<1 | p.removeFillers<<2 | p.numbers<<3 |
                      p.insertOnRelease<<4 | p.shortcutEnabled<<5 | p.toggleShortcut<<6));
        w.put(uint8_t(p.shortcut));
        w.str(p.pack);
        if (!personal) return;
        w.put(uint16_t(p.preferences().size()));
        for (const auto& c:p.preferences()) {
            w.str(c.app);w.put(uint8_t(c.mode));
            w.str(c.original);w.str(c.correction);w.put(uint8_t(c.count));
        }
        w.put(uint16_t(p.aliases().size()));
        for (const auto& a:p.aliases()) {
            w.str(a.app);w.put(uint8_t(a.mode ? unsigned(*a.mode)+1 : 0));
            w.str(a.spoken);w.str(a.literal);
        }
    }
    static bool unpackVoice(Reader& r,voice::Profile& p,bool personal) {
        const auto flags=r.take<uint8_t>();
        p.shortcut=r.take<uint8_t>();
        p.pack=r.str();
        if ((flags&128) || !voice::validShortcut(p.shortcut) || !voice::validPack(p.pack)) return false;
        p.context=flags&2;p.removeFillers=flags&4;p.numbers=flags&8;
        p.insertOnRelease=flags&16;p.shortcutEnabled=flags&32;p.toggleShortcut=flags&64;
        if (personal) {
            // Reuse the same validation used by the editor. Existing terms
            // may predate a conflicting alias, so restore corrections first.
            p.learning=true;
            const auto count=r.take<uint16_t>();
            if (count>128) return false;
            for (size_t i=0;i<count;++i) {
                if (!p.setApplication(r.str())) return false;
                auto mode=Mode(r.take<uint8_t>());
                auto original=r.str(),correction=r.str();
                auto hits=r.take<uint8_t>();
                if (!hits || !p.learn(original,correction,mode) || p.preferences().size()!=i+1) return false;
                p.corrections_.back().count=hits;
            }
            p.resetUndo();
            p.setApplication(L"shiftlesspad.exe");
            const auto aliases=r.take<uint16_t>();
            if (aliases>128) return false;
            for (size_t i=0;i<aliases;++i) {
                auto app=r.str();
                auto mode=r.take<uint8_t>();
                auto spoken=r.str(),literal=r.str();
                if (!p.setAlias(spoken,literal,mode ? std::optional<Mode>(Mode(mode-1)) : std::nullopt,app) ||
                    p.aliases().size()!=i+1) return false;
            }
        }
        p.learning=flags&1;
        return true;
    }
public:
    static Bytes pack(const Session& s,const voice::Profile* speech) {
        Writer w;w.put(speech ? withVoice : current);
        const auto& o=s.options_;
        w.put(uint8_t(o.traditional|o.spacing<<1|o.remember<<2|o.shared<<3|o.automatic<<4|
                      o.zhuyin<<5|o.hongKong<<6));
        if (!validShortcuts(o.shortcuts)) throw std::runtime_error("Invalid shortcuts");
        w.put(uint8_t(o.conversion|o.spelling<<1|o.punctuation<<2|o.pairing<<3|o.adaptive<<4));
        for (auto key:o.shortcuts) w.put(uint8_t(key));
#if MORI_WITH_LLM
        if (!o.models.valid()) throw std::runtime_error("Invalid model settings");
        w.put(uint8_t(o.models.backend));
        w.put(uint8_t(o.models.cpuPercent));
        w.put(uint16_t(o.models.maxTokens));
        const auto& a=o.assist;
        w.put(uint8_t(a.enabled|a.manual<<1|a.ordering<<2|a.completion<<3|a.review<<4|
                      a.rewrite<<5|a.translation<<6|a.pauseLearning<<7));
        if (a.minConfidence>100 || !a.maxLength || a.maxLength>96)
            throw std::runtime_error("Invalid prediction limits");
        w.put(uint8_t(a.correction|a.proofreading<<1|a.space<<2|a.punctuation<<3|
                      a.trusted<<4|a.paragraph<<5));
        w.put(uint8_t(a.minConfidence));
        w.put(uint8_t(a.maxLength));
#endif
        if (o.remember) {
            w.put(s.preferences_.clock_);
            for (const auto& pick:s.preferences_.picks_) {w.put(pick.pair);w.put(pick.last);w.put(pick.hits);}
            w.put(uint16_t(s.vocabulary().words.size()));
            for (const auto& entry:s.vocabulary().words) {
                w.str(entry.key);w.str(entry.value);w.put(uint8_t(entry.language));
            }
#if MORI_WITH_LLM
            w.put(uint16_t(s.styles().size()));
            for (const auto& e:s.styles()) {
                w.put(uint8_t(e.kind));w.put(uint8_t(e.language));w.put(uint8_t(e.pinned));
                w.str(e.key);w.str(e.value);w.str(e.app);
            }
#endif
        }
        if (speech) packVoice(w,*speech,o.remember);
        return std::move(w.bytes);
    }
    static bool unpack(Session& out,Reader r,Mode mode,std::shared_ptr<const voice::Profile>& speech) {
        auto version=r.take<uint32_t>();
        const bool voiceProfile=version==withVoice;
        if (voiceProfile) version=current;
        const bool extended=MORI_WITH_LLM && (version==withStyles || version==withTriggers || version==current);
        if (!extended && version!=basic && version!=current) return false;
        auto flags=r.take<uint8_t>();
        // Older Traditional profiles use Taiwan. Pre-Zhuyin profiles keep Pinyin.
        if (flags&0x80) return false;
        Session temp(*out.lex_);
        temp.configure({mode,bool(flags&1),bool(flags&2),bool(flags&4),bool(flags&8),bool(flags&16),
                        bool(flags&32),bool(flags&64)});
        if (version==current) {
            auto& o=temp.options_;
            auto edits=r.take<uint8_t>();
            if (edits&0xe0) return false;
            o.conversion=edits&1;o.spelling=edits&2;o.punctuation=edits&4;
            o.pairing=edits&8;o.adaptive=edits&16;
            for (auto& key:o.shortcuts) key=r.take<uint8_t>();
            if (!validShortcuts(o.shortcuts)) return false;
#if MORI_WITH_LLM
            o.models={Backend(r.take<uint8_t>()),r.take<uint8_t>(),r.take<uint16_t>()};
            if (!o.models.valid()) return false;
#endif
        }
#if MORI_WITH_LLM
        if (extended) {
            auto a=r.take<uint8_t>();
            auto& settings=temp.options_.assist;
            settings={bool(a&1),bool(a&2),bool(a&4),bool(a&8),bool(a&16),bool(a&32),bool(a&64),bool(a&128)};
            if (version==withTriggers || version==current) {
                auto triggers=r.take<uint8_t>();
                settings.correction=triggers&1;
                settings.proofreading=triggers&2;
                settings.space=triggers&4;
                settings.punctuation=triggers&8;
                settings.trusted=triggers&16;
                settings.paragraph=triggers&32;
                settings.minConfidence=r.take<uint8_t>();
                settings.maxLength=r.take<uint8_t>();
                if ((triggers&0xc0) || settings.minConfidence>100 ||
                    !settings.maxLength || settings.maxLength>96) return false;
            } else if (settings.enabled && !settings.manual) {
                // Existing background ranking permission did not authorize review.
                settings.correction=settings.proofreading=false;
            }
        }
#endif
        if (flags&4) {
            temp.preferences_.clock_=r.take<uint32_t>();
            for (auto& p:temp.preferences_.picks_) {
                p={r.take<uint64_t>(),r.take<uint32_t>(),r.take<uint8_t>()};
                if (p.hits>8) return false;
            }
            auto n=r.take<uint16_t>();
            if (n>256) return false;
            while (n--) {
                auto key=r.str();auto output=r.str();
                if (!temp.addWord(key,output,Language(r.take<uint8_t>()))) return false;
            }
#if MORI_WITH_LLM
            if (extended) {
                auto count=r.take<uint16_t>();
                if (count>128) return false;
                while (count--) {
                    Style e;
                    e.kind=StyleKind(r.take<uint8_t>());e.language=Language(r.take<uint8_t>());
                    e.pinned=r.take<uint8_t>()!=0;
                    e.key=r.str();e.value=r.str();e.app=r.str();
                    if (!temp.setStyle(std::move(e))) return false;
                }
            }
#endif
        }
        if (voiceProfile) {
            auto p=std::make_shared<voice::Profile>();
            if (!unpackVoice(r,*p,flags&4) || !r.rest.empty()) return false;
            speech=std::move(p);
        }
        if (!r.rest.empty()) return false;
        temp.revision_=out.revision_+1;
        out=std::move(temp);return true;
    }
};
namespace win {
Text settingsPath(const wchar_t* name) {
    wchar_t directory[2048];
    const auto n=GetEnvironmentVariableW(L"LOCALAPPDATA",directory,DWORD(std::size(directory)));
    if (n<3 || n>=std::size(directory) || directory[1]!=L':' || directory[2]!=L'\\') return {};
    const auto missing=[](const Text& path) {
        if (GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES) return false;
        const auto error=GetLastError();
        return error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND;
    };
    auto path=Text(directory,n)+L"\\Shiftless\\"+name;
    // Resolve each edition and the shared allowlist independently. Access
    // errors and malformed files must never select a different configuration.
    if (missing(path)) {
        auto legacy=Text(directory,n)+L"\\Mori\\"+name;
        if (!missing(legacy)) return legacy;
    }
    return path;
}
void Settings::load(Session& s,Mode mode,voice::Profile* speech) noexcept {
    ready_=false;snapshot_.clear();file_.clear();savedVoice_.reset();
    s.reset();s.configure({mode});
    savedRevision_=s.learningRevision();
    try {
        if (speech) *speech={};
        if (mode==Mode::incognito || mode==Mode::literal) return;
        file_=settingsPath(profileName);
        if (file_.empty() || !readFile(file_,snapshot_)) return;
        if (snapshot_.empty()) {ready_=true;return;}
        DATA_BLOB input{DWORD(snapshot_.size()),snapshot_.data()};Blob clear;
        if (!CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&clear)) return;
        ready_=ProfileCodec::unpack(s,Reader{{clear.pbData,clear.cbData}},mode,savedVoice_);
        if (ready_ && savedVoice_ && speech) *speech=*savedVoice_;
        savedRevision_=s.learningRevision();
    } catch (...) {ready_=false;}
}
bool Settings::save(const Session& s,bool explicitChange,const voice::Profile* speech) noexcept {
    const auto& o=s.options();
    if (o.mode==Mode::incognito || o.mode==Mode::literal || (!explicitChange && !o.remember)) return true;
    if (!ready_) return false;
    try {
        // Hosts without a speech UI preserve the most recent loaded settings.
        // The host application's identity and its undo stack are never saved.
        if (!explicitChange && savedRevision_==s.learningRevision() &&
            (!speech || (savedVoice_ ? speech->sameSettings(*savedVoice_) : speech->sameSettings({})))) return true;
        std::shared_ptr<const voice::Profile> next=savedVoice_;
        if (speech || (next && !o.remember)) {
            auto p=std::make_shared<voice::Profile>(speech ? *speech : *next);
            if (!o.remember) {p->clearCorrections();p->clearAliases();}
            p->resetUndo();
            p->setApplication(L"shiftlesspad.exe");
            if (p->sameSettings({})) next.reset();
            else next=std::move(p);
        }
        auto dir=file_.substr(0,file_.find_last_of(L'\\'));
        if (!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return false;
        // Never overwrite changes made by another running editor.
        Handle lock{CreateFileW((file_+L".lock").c_str(),GENERIC_WRITE|DELETE,0,nullptr,
                               OPEN_ALWAYS,FILE_FLAG_DELETE_ON_CLOSE,nullptr)};
        Bytes latest;
        if (!lock || !readFile(file_,latest) || latest!=snapshot_) return false;
        auto clear=ProfileCodec::pack(s,next.get());
        DATA_BLOB in{DWORD(clear.size()),clear.data()};Blob encrypted;
        BOOL ok=CryptProtectData(&in,L"Shiftless",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&encrypted);
        SecureZeroMemory(clear.data(),clear.size());
        if (!ok) return false;
        auto tmp=file_+L".new";
        {
            Handle target{CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL,nullptr)};
            DWORD n=0;
            if (!target || !WriteFile(target.h,encrypted.pbData,encrypted.cbData,&n,nullptr) ||
                n!=encrypted.cbData || !FlushFileBuffers(target.h)) return false;
        }
        if (!MoveFileExW(tmp.c_str(),file_.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return false;
        snapshot_.assign(encrypted.pbData,encrypted.pbData+encrypted.cbData);
        savedVoice_=std::move(next);
        savedRevision_=s.learningRevision();
        return true;
    } catch (...) {return false;}
}
}
}
