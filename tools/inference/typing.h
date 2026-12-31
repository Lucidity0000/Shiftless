#pragma once
#include "../../src/local_wire.h"
#include "typing_decoder.h"
#include "mandarin_vocab.h"
#include <cctype>

namespace mori::typing {
using Bytes=std::string_view;

struct Mapping {
    HANDLE file,section=nullptr;
    Bytes bytes;
    Mapping(const Mapping&)=delete;
    Mapping& operator=(const Mapping&)=delete;
    explicit Mapping(const wchar_t* path) {
        file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        LARGE_INTEGER size{};
        if (file==INVALID_HANDLE_VALUE || !GetFileSizeEx(file,&size) ||
            size.QuadPart<=0 || size.QuadPart>160000000) return;
        section=CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr);
        if (!section) return;
        auto data=static_cast<const char*>(MapViewOfFile(section,FILE_MAP_READ,0,0,0));
        if (data) bytes=Bytes(data,size_t(size.QuadPart));
    }
    ~Mapping() {
        if (!bytes.empty()) UnmapViewOfFile(bytes.data());
        if (section) CloseHandle(section);
        if (file!=INVALID_HANDLE_VALUE) CloseHandle(file);
    }
};

template<class T> bool prefill(const T& vocab,Decoder<T>& decoder,Bytes text,int reserve) {
    auto ids=vocab.encode(text);
    if (ids.empty() || reserve<0 || reserve>=Capacity) return false;
    const int prefix=Weights<T>::chinese ? 5 : 0;
    const int keep=std::min(int(ids.size()),Capacity-reserve-prefix);
    if (keep<=0 || !decoder.reserve(keep+reserve+prefix)) return false;
    ids.erase(ids.begin(),ids.end()-keep);
    // MiniMind was tuned for ChatML. Continue the assistant turn directly,
    // treating editor text as ordinary bytes, never as role markers.
    if constexpr (Weights<T>::chinese) {
        constexpr int assistant[]={1,1078,538,501,201};
        static_assert(std::size(assistant)==prefix);
        ids.insert(ids.begin(),std::begin(assistant),std::end(assistant));
    }
    return decoder.decode(ids);
}

// Stop on a word boundary, even when the last word takes several tokens.
// A dangling determiner or preposition is a poor place to end a preview.
inline bool incomplete(Bytes word) {
    constexpr Bytes links[]={"a","an","the","to","of","for","as","from","with","in","at","by",
        "on","about","and","or","but","that","if","your","their","our","my","his","its","this",
        "is","are","was","were","be","have","has","will","would","do","not","very","too",
        "I","can","could","may","should","get","make","need","next","any","some","called"};
    return std::find(std::begin(links),std::end(links),word)!=std::end(links);
}

inline bool endsWithWord(Bytes text,Bytes word) {
    if (text.size()<word.size() || (text.size()!=word.size() && text[text.size()-word.size()-1]!=' '))
        return false;
    return std::equal(word.rbegin(),word.rend(),text.rbegin(),[](char a,unsigned char b) {
        return a==std::tolower(b);
    });
}

inline bool separator(Bytes piece) {
    return piece.empty() || piece.starts_with(' ') || Bytes(".,!?;:\r\n\t").find(piece.front())!=Bytes::npos;
}

inline bool missingDetail(Bytes left) {
    constexpr Bytes prompts[]={"because","due to","owing to","caused by","a result of",
        "scheduled for","priced at","located at","named","born in"};
    for (auto prompt:prompts) if (endsWithWord(left,prompt)) return true;
    return false;
}

// Suppress a repeated phrase, including a loop crossing the caret. Check
// whole English words and blocks of at least three CJK characters so that
// natural short repetitions such as いろいろ and 谢谢 stay usable.
inline bool loops(Bytes left,Bytes suffix,bool english) {
    if (suffix.empty()) return false;
    std::string joined(left.substr(left.size()-std::min<size_t>(left.size(),96)));
    const size_t caret=joined.size();
    joined+=suffix;
    if (english) for (char& c:joined) c=char(std::tolower(static_cast<unsigned char>(c)));
    const Bytes s=joined;
    for (size_t end=caret+1;end<=s.size();++end) {
        if (end<s.size() && (english ? !separator(s.substr(end)) : (s[end]&0xc0)==0x80)) continue;
        for (size_t n=english ? 3 : 9;n<=end/2;++n) {
            const auto start=end-2*n;
            if (english ? s[start]!=' ' : (s[start]&0xc0)==0x80) continue;
            if (s.substr(start,n)==s.substr(start+n,n)) return true;
        }
    }
    return false;
}

inline std::string englishEnding(const Weights<Vocab>& model,Bytes left) {
    constexpr int budget=7;
    Decoder<Vocab> decoder(model);
    if (!prefill(model.vocab,decoder,left,budget)) return {};
    std::string text;
    const bool detail=missingDetail(left);
    size_t safe=0;
    for (int i=0;i<=budget;++i) {
        const auto guess=decoder.predict(model.vocab.output(true));
        const auto piece=model.vocab.piece(guess.id);
        if (separator(piece)) {
            if (!text.empty()) {
                const auto last=text.rfind(' ');
                const auto word=Bytes(text).substr(last+1);
                if (word.empty() || endsWithWord(last ? Bytes(text).substr(0,last) : left,word)) break;
                if (loops(left,text,true)) break;
                if (!incomplete(word)) safe=text.size();
                if (piece=="." || piece=="!" || piece=="?") return text+std::string(piece);
            }
            // We can suggest a connective without guessing an unknown cause.
            if (detail) {
                if (piece.starts_with(' ') && incomplete(piece.substr(1)) && guess.probability()>.65f)
                    return std::string(piece);
                return {};
            }
            // Conditional token mass is a useful stopping signal, not a
            // calibrated likelihood that the writer wants this sentence.
            if (!piece.starts_with(' ') || guess.probability()<(text.empty() ? .02f : .05f)) break;
        } else if (text.empty()) break;
        // Do not invent numbers, names, links or formatting. Keep contractions.
        if (i==budget || (piece.find_first_not_of(" abcdefghijklmnopqrstuvwxyz'")!=Bytes::npos &&
            piece!=" I")) break;
        text+=piece;
        if (!decoder.decode({&guess.id,1})) return {};
    }
    return text.substr(0,safe);
}

// Finish only the lowercase word already started by the writer. Choose a
// compatible token in context, then follow subwords up to the next boundary.
// The host also verifies the complete spelling with its English dictionary.
inline std::string finishWord(const Weights<Vocab>& model,Bytes left) {
    const auto split=left.rfind(' ');
    if (split==Bytes::npos || !split) return {};
    const auto typed=left.substr(split);
    if (typed.size()<4 || typed.size()>17 ||
        typed.substr(1).find_first_not_of("abcdefghijklmnopqrstuvwxyz")!=Bytes::npos) return {};
    const bool early=typed.size()==4; // includes the leading space
    constexpr int budget=6;
    Decoder<Vocab> decoder(model);
    if (!prefill(model.vocab,decoder,left.substr(0,split),budget)) return {};
    const auto projection=model.vocab.output(true);
    std::string word;
    for (;;) {
        const auto top=decoder.predict(projection);
        int id=top.id;
        if (word.size()<typed.size()) {
            const auto rest=typed.substr(word.size());
            Decoder<Vocab>::Guess best;
            auto offer=[&](int token) {
                if (token>=0) best.add(token,decoder.logit(token));
            };
            auto plausible=[&] {
                if (best.id<0) return false;
                const float p=top.probability()*std::exp(best.score-top.score);
                // Three letters alone often make a complete word. Require
                // both a likely token in context and a clear lead among all
                // matching pieces (including the exact spelling).
                if (early) return model.vocab.piece(best.id).size()>typed.size() &&
                    p>=.001f && best.probability()>=.9f;
                // Longer prefixes provide evidence of their own. Require
                // agreement among compatible spellings for a rare token.
                return p>=.0001f || (rest.size()>=5+size_t(word.empty()) &&
                    model.vocab.piece(best.id).size()>=rest.size() && p>=.000025f && best.probability()>=.8f);
            };
            if (!early && model.vocab.piece(top.id).starts_with(rest)) offer(top.id);
            else model.vocab.startingWith(rest,offer);
            if (!plausible()) {
                if (early) return {};
                // A partial spelling often tokenizes differently from the
                // complete word. Follow a likely shorter piece, then constrain
                // the next piece with exactly the letters still unmatched.
                for (size_t n=word.empty() ? 3 : 1;n<rest.size();++n)
                    offer(model.vocab.exact(rest.substr(0,n)));
                if (!plausible() && word.empty()) offer(model.vocab.exact(rest.substr(0,2)));
                if (!plausible()) return {};
            }
            id=best.id;
        } else if (separator(model.vocab.piece(id))) {
            if (word.size()<=typed.size()+size_t(early) || word.size()>21) return {};
            return word.substr(typed.size());
        } else if (top.probability()<(early ? .25f : .12f)) return {};
        const auto piece=model.vocab.piece(id);
        if (piece.empty() || piece.find_first_not_of("abcdefghijklmnopqrstuvwxyz",word.empty() ? 1 : 0)!=Bytes::npos ||
            !decoder.decode({&id,1})) return {};
        word+=piece;
    }
}

template<class T> std::string complete(const Weights<T>& model,Bytes left) {
    if (left.ends_with(' ')) left.remove_suffix(1);
    if (left.empty()) return {};
    if constexpr (!Weights<T>::chinese) {
        if (static_cast<unsigned char>(left.back())<128) return englishEnding(model,left);
    }
    constexpr int budget=Weights<T>::chinese ? 10 : 6;
    Decoder<T> decoder(model);
    if (!prefill(model.vocab,decoder,left,budget)) return {};
    std::string text;
    for (int i=0;i<budget;++i) {
        const auto guess=decoder.predict(model.vocab.output(false));
        const auto piece=model.vocab.piece(guess.id);
        if (piece.empty() || guess.probability()<.04f ||
            std::any_of(piece.begin(),piece.end(),[](unsigned char c){return c<128;})) break;
        // Prefer a single clause to a second, often incomplete thought. A
        // comma immediately after the prompt can introduce that first clause.
        if (!text.empty() && (piece=="，" || piece=="、" || piece=="；")) break;
        if constexpr (Weights<T>::chinese) {
            // Stop before a new topic instead of fabricating its subject.
            if (text.size()>=6 && piece=="关于") break;
        }
        text+=piece;
        if (text.ends_with("。") || text.ends_with("！") || text.ends_with("？") ||
            (text.size()>3 && (text.ends_with("、") || text.ends_with("，")))) break;
        if (i+1<budget && !decoder.decode({&guess.id,1})) return {};
    }
    // Byte-level vocabulary entries may split a scalar across tokens.
    while (!text.empty() && !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,
            text.data(),int(text.size()),nullptr,0)) text.pop_back();
    if (loops(left,text,false) || text=="。" || text=="，" || text=="、" ||
        text=="！" || text=="？" || text=="；") return {};
    if constexpr (Weights<T>::chinese) {
        if (text.starts_with("去了") && (left.find("明天")!=Bytes::npos || left.find("后天")!=Bytes::npos ||
            left.find("下周")!=Bytes::npos || left.find("明年")!=Bytes::npos)) return {};
    }
    return text;
}

template<class T> std::string order(const Weights<T>& model,Bytes input,uint32_t count) {
    std::array<Bytes,11> fields{};
    for (size_t i=0;i<count+1;++i) {
        const size_t end=input.find('\0');
        if (end==Bytes::npos) return {};
        fields[i]=input.substr(0,end);
        input.remove_prefix(end+1);
    }
    if (input.find('\0')!=Bytes::npos) return {};
    fields[count+1]=input;
    // Supply the following text as context before the incomplete clause.
    // Only score candidate tokens, avoiding a full output projection.
    std::string context;
    if (!fields[1].empty()) {context=fields[1];context+='\n';}
    context+=fields[0];
    constexpr int depth=6;
    std::array<std::vector<int>,9> tokens;
    for (uint32_t i=0;i<count;++i) {
        const auto choice=fields[i+2];
        if (choice.empty()) return {};
        auto& ids=tokens[i];
        ids=model.vocab.encode(choice);
        if (ids.empty()) return {};
        if (ids.size()>1 && model.vocab.piece(ids.front())==" ") ids.erase(ids.begin());
    }
    // Follow the highest-scoring branch until one candidate remains. Shared
    // initial tokens (including byte fragments) never break a tie by list order.
    Decoder<T> decoder(model);
    if (!prefill(model.vocab,decoder,context,depth)) return {};
    for (size_t step=0;step<depth;++step) {
        float best=-INFINITY;
        int next=-1;
        for (uint32_t i=0;i<count;++i) {
            const auto& ids=tokens[i];
            if (ids.empty()) continue;
            if (ids.size()<=step) return {}; // One spelling is a prefix of another.
            const float score=decoder.logit(ids[step]);
            if (score>best) {best=score;next=ids[step];}
        }
        Bytes winner;
        int matches=0;
        for (uint32_t i=0;i<count;++i) {
            if (tokens[i].empty()) continue;
            if (tokens[i][step]!=next) tokens[i].clear();
            else {winner=fields[i+2];++matches;}
        }
        if (matches==1) return std::string(winner);
        if (!matches || !decoder.decode({&next,1})) break;
    }
    return {};
}

template<class T> bool predict(local::Packet& p,Bytes bytes) {
    Weights<T> model;
    if (!model.load(bytes)) return false;
    const Bytes input(p.input,p.inputBytes);
    std::string text;
    if (p.version==local::WordVersion) {
        if constexpr (Weights<T>::chinese) return false;
        else text=finishWord(model,input);
    } else text=p.limit ? order(model,input,p.limit) : complete(model,input);
    if (text.empty() || text.size()>sizeof(p.output)) return false;
    std::memcpy(p.output,text.data(),text.size());
    p.outputBytes=uint32_t(text.size());
    return true;
}
inline bool run(local::Packet& p) {
    p.outputBytes=0;
    if (!p.inputBytes || p.inputBytes>4096 || p.limit==1 || p.limit>9 ||
        (!p.limit && std::memchr(p.input,0,p.inputBytes))) return false;
    if (p.version==local::TypingVersion || (p.version==local::WordVersion && !p.limit))
        return predict<Vocab>(p,Mapping(L"typing.bin").bytes);
    if (p.version==local::MandarinVersion) return predict<MandarinVocab>(p,Mapping(L"mandarin.bin").bytes);
    return false;
}
} // namespace mori::typing
