#include "mori.h"
#include "writing.h"
#include <algorithm>
#include <cstring>

namespace mori {
namespace {
constexpr size_t buckets=16384, zhHeader=8+4*(buckets+1), pyHeader=zhHeader+4;
uint32_t u32(const uint8_t* data) {
    uint32_t n;
    std::memcpy(&n,data,sizeof n);
    return n;
}

// For explicit single-character reconversion, keep each meaning available.
// Full phrases and neighboring text use the phrase dictionary.
View variants(wchar_t c) {
    constexpr View families[]={
        L"发發髮",L"干乾幹",L"后後",L"面麵",L"里裡裏",L"台臺檯颱",
        L"钟鐘鍾",L"复復複覆",L"系係繫",L"制製",L"只隻",L"松鬆",
        L"历歷曆",L"余餘",L"云雲",L"准準",L"征徵",L"于於",L"范範",
        L"尽盡儘",L"斗鬥",L"获獲穫",L"着著",L"冲沖衝",L"舍捨"
    };
    for (auto group:families) if (group.find(c)!=View::npos) return group;
    return {};
}

int contextScore(wchar_t choice,bool hk,View left,View right) {
    int score=(choice==(hk ? L'裏' : L'裡') || choice==(hk ? L'台' : L'臺')) ? 6 : 0;
    auto family=variants(choice);
    if (family.empty()) return score;
    const View simple=family.substr(0,1);
    if ((!left.empty() && left.back()>=0x3400) || (!right.empty() && right.front()>=0x3400)) {
        // An explicit choice at the start of a word takes precedence over
        // an overlapping word on the left (開台 vs 台燈 in 請開[台]燈).
        auto inPhrase=mapChinese(simple,true,hk,left,right);
        if (!left.empty() && !right.empty()) {
            const auto following=mapChinese(simple,true,hk,{},right);
            if (following!=mapChinese(simple,true,hk)) inPhrase=following;
        }
        if (inPhrase.size()==1 && inPhrase[0]==choice && inPhrase!=mapChinese(simple,true,hk))
            score+=110;
    }
    return score;
}
} // namespace

void Lexicon::attachTraditional(const void* data,size_t size) {
    traditionalPy_=traditionalZh_=nullptr;
    traditionalSize_=0;
    auto py=static_cast<const uint8_t*>(data);
    if (!py || size<pyHeader+zhHeader || std::memcmp(py,"MORITC01",8)) return;
    const auto offset=u32(py+8);
    if (offset<pyHeader || offset>size-zhHeader ||
        u32(py+12)!=pyHeader || u32(py+pyHeader-4)!=offset) return;
    auto zh=py+offset;
    if (std::memcmp(zh,"MORIBPM1",8) || u32(zh+8)!=zhHeader || u32(zh+zhHeader-4)!=size-offset) return;
    traditionalPy_=py;
    traditionalZh_=zh;
    traditionalSize_=size-offset;
}

size_t Lexicon::traditionalFind(View key,Match* hits,size_t cap) const {
    if (!traditionalPy_ || key.empty() || key.size()>32) return 0;
    uint32_t hash=0;
    char bytes[32];
    for (size_t i=0;i<key.size();++i) {
        if (key[i]<L'a' || key[i]>L'z') return 0;
        bytes[i]=char(key[i]);
        hash=(hash*40503u+key[i])&(buckets-1);
    }
    const auto* slot=traditionalPy_+12+4*hash;
    size_t pos=u32(slot), end=u32(slot+4);
    if (pos<pyHeader || end>size_t(traditionalZh_-traditionalPy_)) return 0;
    while (pos+2<=end) {
        const auto* block=traditionalPy_+pos;
        pos+=2+block[0]+4*block[1];
        if (pos>end) break;
        if (block[0]!=key.size() || std::memcmp(block+2,bytes,key.size())) continue;
        const auto* refs=block+2+key.size();
        size_t count=0;
        for (size_t i=0;i<block[1] && count<cap;++i) {
            const size_t offset=u32(refs+4*i);
            if (offset<zhHeader || offset+3>traditionalSize_) continue;
            const auto* entry=traditionalZh_+offset;
            if (!entry[1] || entry[1]>8 || offset+3+entry[0]+3*entry[1]>traditionalSize_) continue;
            hits[count++]={entry+3+entry[0]+entry[1],entry[1],entry[2]};
        }
        return count;
    }
    return 0;
}

void traditionalChoices(Panel& p,Context ctx,Options options,const Preferences& prefs) {
    const bool hk=options.hongKong;
    const auto left=ctx.left.substr(0,ctx.left.size()-p.before);
    const auto right=p.suffix.empty() ? ctx.right : View(p.suffix);
    if (p.intent==Intent::reparse && p.raw.size()==1) {
        const auto family=variants(p.raw.front());
        if (!family.empty()) {
            for (wchar_t c:family) {
                p.offer(Text(1,c),Language::chinese,Source::translation,162+contextScore(c,hk,left,right));
            }
            p.offer(p.raw,Language::english,Source::literal,0);
        }
    }
    if (!options.traditional) return;
    if (!p.ghost.empty() && script(ctx.left)==Language::chinese)
        p.ghost=mapChinese(p.ghost,true,hk,ctx.left,ctx.right);
    if (p.choices.empty()) return;
    const auto key=lower(p.raw);
    const auto& first=p.choices.front();
    const bool automatic=first.automatic && first.source==Source::conversion && first.language==Language::chinese;
    bool resolved=false;
    bool changed=false;
    for (auto& c:p.choices) {
        if (c.language!=Language::chinese || c.source==Source::literal || c.source==Source::snippet ||
            (p.intent==Intent::reparse && c.source==Source::translation)) continue;
        changed=true;
        if (!c.nativeTraditional) c.text=mapChinese(c.text,true,hk,left,right);
        else if (c.text.size()>1) c.text=regionalChinese(c.text,hk);
        if (c.source==Source::conversion || c.source==Source::rescue) {
            c.score+=prefs.boost(key,c.text);
            if (c.text.size()==1) {
                const auto bonus=contextScore(c.text.front(),hk,left,right);
                c.score+=bonus;
                // A neighboring character can resolve an otherwise short
                // reading, e.g. 頭 + fa. Keep isolated syllables manual.
                if (bonus>=100 && c.nativeTraditional && p.intent==Intent::typing &&
                    p.raw==key && p.phonetic.empty() && !left.empty()) resolved=true;
            }
        }
    }
    if (!changed) return;
    // The two input methods can offer the same term in different spellings.
    // Preserve the highest ranked occurrence after regional normalization.
    auto& choices=p.choices;
    std::stable_sort(choices.begin(),choices.end(),[](auto& a,auto& b){return a.score>b.score;});
    for (auto it=choices.begin();it!=choices.end();++it) {
        choices.erase(std::remove_if(it+1,choices.end(),[&](const Choice& c) {
            return c.text==it->text && c.source!=Source::literal;
        }),choices.end());
    }
    if ((automatic || resolved) && choices.front().language==Language::chinese && choices.front().source==Source::conversion)
        choices.front().automatic=true;
}
} // namespace mori
