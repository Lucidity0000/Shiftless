#pragma once
#include "typing_vocab.h"

namespace mori::typing {
// MiniMind2-Small byte-level BPE. Every byte has its own initial ID.
// The three special tokens are never recognized in editor text.
class MandarinVocab : private MappedVocab {
public:
    static constexpr int size=6400, firstPiece=3;
    static std::span<const TokenRange> output(bool) {
        static constexpr TokenRange all[]={{0,size}};
        return all;
    }
private:
    static constexpr int firstMerge=259, nMerges=size-firstMerge;
    static constexpr size_t alphabet=20+4*(size+1), pairs=alphabet+512, ranges=pairs+6*nMerges;
    size_t offset(int id) const {return word(20+4*id);}
    int small(size_t pos) const {
        uint16_t value;
        std::memcpy(&value,bytes_.data()+pos,sizeof(value));
        return value;
    }
    // Each merge has a unique rank and produces ID 259 + rank.
    int merge(int a,int b) const {
        const uint32_t key=a*size+b;
        int lo=0,hi=nMerges;
        while (lo<hi) {
            const int mid=lo+(hi-lo)/2;
            const auto value=word(pairs+6*mid);
            if (key==value) return small(pairs+6*mid+4);
            if (value<key) lo=mid+1;
            else hi=mid;
        }
        return size;
    }
    // Find the last Unicode category transition at or before this scalar.
    unsigned category(uint32_t cp) const {
        uint32_t lo=0,hi=word(16);
        while (lo+1<hi) {
            const auto mid=lo+(hi-lo)/2;
            if ((word(ranges+4*mid)>>2)<=cp) lo=mid;
            else hi=mid;
        }
        return word(ranges+4*lo)&3;
    }
public:
    bool init(std::string_view bytes) {
        bytes_={};
        if (bytes.size()<ranges+4 || bytes.size()>256*1024 || !bytes.starts_with("MORIVZ01")) return false;
        MandarinVocab v;
        v.bytes_=bytes;
        if (!v.intact(size) || !v.word(16) || v.offset(0)!=ranges+4ull*v.word(16) ||
            v.offset(size)!=bytes.size()) return false;
        for (int id=0;id<size;++id) {
            const auto n=v.offset(id+1)-v.offset(id);
            if (n>16 || (id<firstPiece ? n!=0 : id<firstMerge ? n!=1 : n<2)) return false;
        }
        for (int b=0;b<256;++b) {
            const int id=v.small(alphabet+2*b);
            if (id<firstPiece || id>=firstMerge || static_cast<unsigned char>(v.piece(id).front())!=b) return false;
        }
        for (int i=0;i<nMerges;++i) {
            const auto id=v.small(pairs+6*i+4);
            if (id<firstMerge || id>=size) return false;
        }
        bytes_=bytes;
        return true;
    }
    std::string_view piece(int id) const {
        if (bytes_.empty() || id<firstPiece || id>=size) return {};
        const auto begin=offset(id);
        return bytes_.substr(begin,offset(id+1)-begin);
    }
    std::vector<int> encode(std::string_view text) const {
        // This tokenizer is for short, bounded typing contexts only.
        if (bytes_.empty() || text.empty() || text.size()>1024) return {};
        struct Unit {size_t byte;unsigned kind;};
        std::vector<Unit> units;
        units.reserve(text.size()+1);
        for (size_t pos=0;pos<text.size();) {
            const auto n=width(text.substr(pos));
            if (!n) return {};
            uint32_t cp=static_cast<unsigned char>(text[pos])&(n==1 ? 127 : (127>>n));
            for (size_t i=1;i<n;++i) cp=(cp<<6)|(text[pos+i]&63);
            units.push_back({pos,category(cp)});
            pos+=n;
        }
        const auto count=units.size();
        units.push_back({text.size(),4});
        // ByteLevel's ordered alternatives: contractions, optional space
        // plus a homogeneous run, then whitespace (leave a final space
        // before a word for the next run).
        auto endOfRun=[&](size_t i) {
            const auto tail=text.substr(units[i].byte);
            if (tail.front()=='\'') {
                constexpr std::string_view endings[]={"'s","'t","'re","'ve","'m","'ll","'d"};
                for (auto suffix:endings) if (tail.starts_with(suffix)) return i+suffix.size();
            }
            if (tail.front()==' ' && i+1<count && units[i+1].kind!=3) ++i;
            size_t end=i+1;
            while (units[end].kind==units[i].kind) ++end;
            if (units[i].kind==3 && end<count && end>i+1) --end;
            return end;
        };
        std::vector<int> ids;
        struct Token {int id,rank;};
        std::vector<Token> run;
        for (size_t i=0;i<count;) {
            const size_t end=endOfRun(i);
            run.clear();
            for (size_t p=units[i].byte;p<units[end].byte;++p) {
                const int id=small(alphabet+2*static_cast<unsigned char>(text[p]));
                if (!run.empty()) run.back().rank=merge(run.back().id,id);
                run.push_back({id,size});
            }
            // For short runs a linear minimum avoids a heap. After merging
            // the leftmost best pair only its two neighbors need new ranks.
            for (;;) {
                auto it=std::min_element(run.begin(),run.end(),[](auto a,auto b){return a.rank<b.rank;});
                if (it->rank==size) break;
                it->id=it->rank;
                run.erase(it+1);
                if (it!=run.begin()) (it-1)->rank=merge((it-1)->id,it->id);
                it->rank=it+1==run.end() ? size : merge(it->id,(it+1)->id);
            }
            for (auto t:run) ids.push_back(t.id);
            i=end;
        }
        return ids;
    }
};
} // namespace mori::typing
