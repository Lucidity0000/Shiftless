#pragma once
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mori::typing {
struct TokenRange {int begin,end;};
// Shared read-only, unaligned little-endian access to both vocabulary packs.
class MappedVocab {
protected:
    std::string_view bytes_;
    uint32_t word(size_t pos) const {
        uint32_t value;
        std::memcpy(&value,bytes_.data()+pos,sizeof(value));
        return value;
    }
    bool intact(int count) const {
        if (bytes_.size()%4 || word(8)!=uint32_t(count)) return false;
        uint32_t sum=2166136261u;
        for (size_t p=16;p<bytes_.size();p+=4) sum=(sum^word(p))*16777619u;
        return sum==word(12);
    }

    // Return the byte length of one Unicode scalar, rejecting malformed UTF-8.
    static size_t width(std::string_view s) {
        const auto c=static_cast<unsigned char>(s.front());
        if (c<0x80) return 1;
        if (c<0xc2 || c>0xf4) return 0;
        const size_t n=c<0xe0 ? 2 : c<0xf0 ? 3 : 4;
        if (s.size()<n) return 0;
        for (size_t i=1;i<n;++i) if ((s[i]&0xc0)!=0x80) return 0;
        const auto b=static_cast<unsigned char>(s[1]);
        if ((c==0xe0 && b<0xa0) || (c==0xed && b>=0xa0) ||
            (c==0xf0 && b<0x90) || (c==0xf4 && b>=0x90)) return 0;
        return n;
    }
};

// LLM-jp unigram tokenizer. The ten extra output rows in the network are
// not vocabulary entries.
class Vocab : private MappedVocab {
public:
    static constexpr int size=99574, firstPiece=264;
private:
    // Vocabulary rows in this tokenizer are largely grouped by script. Keep
    // contiguous runs, rounding out to small blocks for sequential reads.
    // All IDs remain available to the tokenizer and to candidate ranking.
    struct Projection {
        std::vector<TokenRange> ranges;
        void include(int id) {
            constexpr int block=64;
            if (ranges.empty() || id>=ranges.back().end+block)
                ranges.push_back({id-id%block,0});
            ranges.back().end=std::min(size,id-id%block+block);
        }
    };
    Projection english_,japanese_;
    static constexpr size_t index=16+8*size, strings=index+4*(size-firstPiece);
    size_t offset(int id) const {return id==size ? bytes_.size() : word(16+8*id);}
    float score(int id) const {return std::bit_cast<float>(word(20+8*id));}
    int sorted(int i) const {return int(word(index+4*i));}
    int lowerBound(std::string_view prefix,int lo=0) const {
        int hi=size-firstPiece;
        while (lo<hi) {
            const int mid=lo+(hi-lo)/2;
            if (piece(sorted(mid))<prefix) lo=mid+1;
            else hi=mid;
        }
        return lo;
    }
public:
    bool init(std::string_view bytes) {
        bytes_={};
        if (bytes.size()!=1885376 || !bytes.starts_with("MORIVC01")) return false;
        Vocab v;
        v.bytes_=bytes;
        if (!v.intact(size) || v.offset(0)!=strings) return false;
        for (int id=0;id<size;++id) {
            const auto n=v.offset(id+1)-v.offset(id);
            const auto s=v.score(id);
            if (v.offset(id+1)>bytes.size() || n>48 || (id<8 ? n!=0 : id<firstPiece ? n!=1 : !n) ||
                !std::isfinite(s) || s>0 || s< -127.5f) return false;
            if (id>=firstPiece) {
                const int entry=v.sorted(id-firstPiece);
                if (entry<firstPiece || entry>=size) return false;
            }
            // Keep stop and byte tokens in both projections. Include Latin
            // words with or without the tokenizer's leading space. Japanese
            // continuations use unspaced kana, kanji and punctuation.
            auto token=v.piece(id);
            const auto lead=token.empty() ? 0 : static_cast<unsigned char>(token.front());
            if (id<firstPiece || (lead>=0xe3 && lead<=0xe9) || lead==0xef)
                v.japanese_.include(id);
            if (token.starts_with(' ')) token.remove_prefix(1);
            if (id<firstPiece || token.empty() || static_cast<unsigned char>(token.front())<128 ||
                token.starts_with("’")) v.english_.include(id);
        }
        *this=std::move(v);
        return true;
    }
    std::span<const TokenRange> output(bool english) const {
        return english ? english_.ranges : japanese_.ranges;
    }
    // A byte fallback token is one raw byte. Decode adjacent pieces together.
    std::string_view piece(int id) const {
        if (id<8 || id>=size || bytes_.empty()) return {};
        const auto begin=offset(id);
        return bytes_.substr(begin,offset(id+1)-begin);
    }
    // Share the tokenizer's sorted index with constrained word decoding.
    int exact(std::string_view token) const {
        if (bytes_.empty() || token.empty()) return -1;
        const int i=lowerBound(token);
        return i<size-firstPiece && piece(sorted(i))==token ? sorted(i) : -1;
    }
    template<class F> void startingWith(std::string_view prefix,F visit) const {
        if (bytes_.empty() || prefix.empty()) return;
        for (int lo=lowerBound(prefix);lo<size-firstPiece;++lo) {
            const int id=sorted(lo);
            if (!piece(id).starts_with(prefix)) break;
            visit(id);
        }
    }
    std::vector<int> encode(std::string_view utf8) const {
        if (bytes_.empty() || utf8.empty() || utf8.size()>32768) return {};
        // The packer represents the tokenizer's space marker as an actual
        // space. Prefix once and leave special-token-looking text literal.
        std::string text(" ");
        text.reserve(utf8.size()+1);
        while (!utf8.empty()) {
            const auto n=width(utf8);
            if (!n) return {};
            if (utf8.starts_with("\xe2\x96\x81")) text+=' ';
            else text.append(utf8.data(),n);
            utf8.remove_prefix(n);
        }
        struct Step {
            double total=-std::numeric_limits<double>::infinity();
            size_t from=0;
            int id=0;
        };
        std::vector<Step> best(text.size()+1);
        best[0].total=0;
        for (size_t begin=0;begin<text.size();) {
            const auto tail=std::string_view(text).substr(begin);
            const size_t one=width(tail);
            auto offer=[&](size_t len,int id,double cost) {
                auto& next=best[begin+len];
                const double total=best[begin].total+cost;
                if (total>next.total) next={total,begin,id};
            };
            // Extend by whole characters while at least one vocabulary
            // entry has this prefix. Consider every matching length.
            bool single=false;
            int lo=0;
            for (size_t n=one;;) {
                const auto prefix=tail.substr(0,n);
                lo=lowerBound(prefix,lo);
                if (lo==size-firstPiece) break;
                const int id=sorted(lo);
                const auto token=piece(id);
                if (!token.starts_with(prefix)) break;
                if (token.size()==n) {
                    offer(n,id,score(id));
                    if (n==one) single=true;
                }
                if (n==tail.size()) break;
                n+=width(tail.substr(n));
            }
            // SentencePiece unknowns cost min_score - 10 per scalar. Expand
            // only the winning unknown spans into byte IDs on backtracking.
            if (!single) offer(one,0,-137.5);
            begin+=one;
        }
        std::vector<int> ids;
        for (size_t pos=text.size();pos;) {
            const auto& step=best[pos];
            if (step.id) ids.push_back(step.id);
            else for (size_t j=pos;j>step.from;--j)
                ids.push_back(8+static_cast<unsigned char>(text[j-1]));
            pos=step.from;
        }
        std::reverse(ids.begin(),ids.end());
        return ids;
    }
};
} // namespace mori::typing
