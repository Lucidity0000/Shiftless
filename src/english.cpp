#include "mori.h"
#include "words.h"
#include <algorithm>
#include <cstring>

namespace mori {
namespace {
constexpr uint32_t Bins=1u<<17, DirectoryEnd=12+4*(Bins+1);
uint32_t u24(const uint8_t* p) {return p[0]|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16);}
uint32_t u32(const uint8_t* p) {uint32_t v;std::memcpy(&v,p,4);return v;}
// Bounded traversal for an explicit request. The automatic keystroke
// path only follows one edge per prefix with canExtendEnglish().
template<class F>
void visitWords(const uint8_t* index,size_t size,View key,int remaining,F visit) {
    auto walk=[&](auto&& self,size_t node,View rest)->void {
        if (node+4>size || --remaining<0) return;
        if (rest.empty()) visit(u24(index+node+1));
        const auto count=index[node];
        size_t edge=node+4;
        for (int i=0;i<count && edge<size && remaining>0;++i) {
            const size_t length=index[edge++];
            if (!length || edge+length+3>size) return;
            size_t j=0;
            while (j<rest.size() && j<length && rest[j]==index[edge+j]) ++j;
            if (j==length || j==rest.size())
                self(self,u24(index+edge+length),rest.substr(j));
            edge+=length+3;
        }
    };
    walk(walk,u32(index+12+4*Bins),key);
}
int proximity(wchar_t a,wchar_t b) {
    constexpr View rows[]={L"qwertyuiop",L"asdfghjkl",L"zxcvbnm"};
    int x=0,y=0;
    for(int i=0;i<3;++i) {
        const auto j=rows[i].find(a);
        if(j!=View::npos) {x=i+int(j)*2;y=i;break;}
    }
    for(int i=0;i<3;++i) {
        const auto j=rows[i].find(b);
        if(j!=View::npos) return std::abs(y-i)<=1 && std::abs(x-i-int(j)*2)<=2 ? 11 : 0;
    }
    return 0;
}
// Verify every deletion hit, including hash collisions, in linear time.
int editScore(View a,View b) {
    while (!a.empty() && !b.empty() && a[0]==b[0]) {a.remove_prefix(1);b.remove_prefix(1);}
    if (a.size()==b.size()) {
        if (a.empty()) return 0;
        if (a.substr(1)==b.substr(1)) return 105+proximity(a[0],b[0]);
        if (a.size()>1 && a[0]==b[1] && a[1]==b[0] && a.substr(2)==b.substr(2)) return 132;
    } else if (a.size()+1==b.size() && a==b.substr(1)) return 118;
    return 0;
}
// Search the compressed dictionary only on F6. Each trie depth keeps an
// edit-distance row, so siblings can reuse the common prefix, including
// transpositions that span two compressed edges. The score budget allows
// two errors, never three. All results still require explicit selection.
template<class F>
void doubleEdits(const uint8_t* index,size_t size,View key,F propose) {
    if (key.size()<5 || key.size()>20) return;
    constexpr int limit=20;
    int rows[23][21]{};
    wchar_t path[22]{};
    for (size_t i=1;i<=key.size();++i) rows[0][i]=10*int(i);
    unsigned budget=24000;
    auto walk=[&](auto&& self,size_t node,size_t depth)->void {
        if (node+4>size || !budget) return;
        const int cost=rows[depth][key.size()];
        if (u24(index+node+1) && cost>10 && cost<=limit && depth>=4)
            propose(View(path,depth),100-cost+4*(path[0]==key[0])+(path[depth-1]==key.back()));
        size_t edge=node+4;
        for (int i=0;i<index[node] && edge<size && budget;++i) {
            const size_t length=index[edge++];
            if (!length || edge+length+3>size) return;
            const auto* word=index+edge;
            edge+=length+3;
            if (depth+length>key.size()+2) continue;
            size_t d=depth;
            int best=0;
            for (;d<depth+length && budget;) {
                --budget;
                const wchar_t ch=word[d-depth];
                path[d++]=ch;
                auto& row=rows[d];
                const auto& prev=rows[d-1];
                best=row[0]=10*int(d);
                for (size_t j=1;j<=key.size();++j) {
                    const int sub=key[j-1]==ch ? 0 : prev[j-1]<=10 && proximity(key[j-1],ch) ? 9 : 10;
                    row[j]=std::min({prev[j]+10,row[j-1]+10,prev[j-1]+sub});
                    if (d>=2 && j>=2 && key[j-2]==ch && key[j-1]==path[d-2])
                        row[j]=std::min(row[j],rows[d-2][j-2]+8);
                    best=std::min(best,row[j]);
                }
                if (best>limit) break;
            }
            if (d==depth+length && best<=limit)
                self(self,u24(word+length),d);
        }
    };
    walk(walk,u32(index+12+4*Bins),0);
}
}
void Lexicon::attachEnglish(const void* data,size_t length) {
    auto b=static_cast<const uint8_t*>(data);
    if (!b || !bytes_ || length<DirectoryEnd || std::memcmp(b,"MORIENG1",8) ||
        u32(b+8)!=size_ || u32(b+12)!=DirectoryEnd || u32(b+12+4*Bins)>=length) return;
    index_=b;indexSize_=length;
}
#if MORI_WITH_LLM
bool Lexicon::canExtendEnglish(View prefix) const {
    if (!index_ || prefix.empty()) return false;
    // Follow a single path in the compressed trie. Do not enumerate words
    // or allocate a list on the keystroke path.
    size_t node=u32(index_+12+4*Bins);
    while (node+4<=indexSize_) {
        if (prefix.empty()) return index_[node]!=0;
        size_t edge=node+4;
        bool found=false;
        for (int i=0;i<index_[node] && edge<indexSize_;++i) {
            const auto n=index_[edge++];
            if (!n || edge+n+3>indexSize_) return false;
            if (index_[edge]==prefix.front()) {
                for (size_t j=1;j<std::min<size_t>(n,prefix.size());++j)
                    if (index_[edge+j]!=prefix[j]) return false;
                if (prefix.size()<n) return true;
                prefix.remove_prefix(n);
                node=u24(index_+edge+n);
                found=true;
                break;
            }
            edge+=n+3;
        }
        if (!found) return false;
    }
    return false;
}
std::vector<Text> Lexicon::englishEndings(View prefix) const {
    std::vector<Text> suffixes;
    if (!index_ || prefix.empty()) return suffixes;
    visitWords(index_,indexSize_,prefix,256,[&](size_t pos) {
        if (!pos || pos+4>size_ || bytes_[pos]!=0) return;
        const size_t n=bytes_[pos+1];
        if (n<=prefix.size() || n>32 || n-prefix.size()>16 || pos+4+n>size_) return;
        const auto* word=bytes_+pos+4;
        if (std::equal(prefix.begin(),prefix.end(),word))
            suffixes.emplace_back(word+prefix.size(),word+n);
    });
    return suffixes;
}
#endif
void Lexicon::suggestEnglish(Panel& p,View key) const {
    if (!index_ || key.size()<4 || key.size()>20 || key.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz")!=View::npos) return;
    auto propose=[&](View candidate,int score) {
        Text output(candidate);
        if (!p.raw.empty() && p.raw.front()>=L'A' && p.raw.front()<=L'Z') output.front()-=32;
        p.offer(std::move(output),Language::english,Source::rescue,score);
    };
    auto read=[&](size_t pos,bool prefix) {
        if (!pos || pos+4>size_ || bytes_[pos]!=0) return;
        size_t n=bytes_[pos+1];
        if (!n || n>32 || pos+4+n>size_ || (!prefix && n!=key.size() && n!=key.size()+1)) return;
        wchar_t word[32];
        for(size_t j=0;j<n;++j) word[j]=bytes_[pos+4+j];
        View candidate(word,n);
        if (prefix) {
            if (candidate.starts_with(key) && n>key.size()) propose(candidate,75-int(n-key.size()));
        } else if (int score=editScore(key,candidate)) propose(candidate,score);
    };
    for(size_t cut=0;cut<=key.size();++cut) {
        if (cut && cut<key.size() && key[cut]==key[cut-1]) continue;
        uint32_t hash=2166136261u;
        wchar_t buf[20];size_t len=0;
        for(size_t i=0;i<key.size();++i) if (i!=cut) {
            buf[len++]=key[i];
            hash=(hash^key[i])*16777619u;
        }
        if (cut<key.size() && english({buf,len})) propose({buf,len},118);
        auto slot=index_+12+4*(hash&(Bins-1));
        size_t begin=u32(slot),end=u32(slot+4);
        if (end>indexSize_ || begin<DirectoryEnd) continue;
        for(size_t j=begin;j+3<=end && j-begin<384;j+=3) read(u24(index_+j),false);
    }
    if (p.intent!=Intent::reparse) return;
    // A short romaji reading may be within two edits of dozens of names.
    // Keep only the strongest rescues so both kana scripts remain reachable.
    struct Rescue {Text value;int score=0;};
    std::array<Rescue,6> best{};
    doubleEdits(index_,indexSize_,key,[&](View candidate,int score) {
        // CMUdict contains many proper names. In a tie, prefer a known
        // correction or dictionary headword, and preserve transposed letters.
        if (std::any_of(std::begin(words::fixes),std::end(words::fixes),
                        [&](const auto& row){return row.value==candidate;}) ||
            std::any_of(std::begin(words::concepts),std::end(words::concepts),
                        [&](const auto& row){return row.en==candidate;})) score+=7;
        if (key.size()==candidate.size() &&
            std::is_permutation(key.begin(),key.end(),candidate.begin())) score+=4;
        if (score<=best.back().score || !english(candidate)) return;
        auto pos=best.size()-1;
        while (pos && best[pos-1].score<score) {
            best[pos]=std::move(best[pos-1]);
            --pos;
        }
        best[pos]={Text(candidate),score};
    });
    for (const auto& item:best) if (item.score) propose(item.value,item.score);
    // Explicit rescue can also finish an incomplete word. Limit traversal.
    visitWords(index_,indexSize_,key,64,[&](size_t pos){read(pos,true);});
}
}
