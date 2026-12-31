#include "mori.h"
#include "writing.h"
#include "senses.h"
#include <algorithm>
#include <cstring>

namespace mori {
namespace {
constexpr View keys=L"1qaz2wsxedcrfv5tgbyhnujm8ik,9ol.0p;/-";
constexpr View symbols=L"ㄅㄆㄇㄈㄉㄊㄋㄌㄍㄎㄏㄐㄑㄒㄓㄔㄕㄖㄗㄘㄙㄧㄨㄩㄚㄛㄜㄝㄞㄟㄠㄡㄢㄣㄤㄥㄦ";
constexpr View tones=L"ˉˊˇˋ˙", toneKeys=L"6347";
static_assert(symbols.size()==37 && keys.size()==symbols.size());
constexpr size_t buckets=16384, directory=8+4*(buckets+1);
uint32_t get32(const uint8_t* p) {
    uint32_t n;
    std::memcpy(&n,p,4);
    return n;
}
bool bopomofo(wchar_t c) {
    return (c>=L'ㄅ' && c<=L'ㄩ') || tones.find(c)!=View::npos;
}
bool physical(wchar_t c) {
    return (c>=L'a' && c<=L'z') || (c>=L'0' && c<=L'9') || View(L"-,.;/").find(c)!=View::npos;
}
View tail(View left) {
    if (left.empty()) return {};
    const bool direct=bopomofo(left.back());
    size_t at=left.size();
    while (at && (direct ? bopomofo(left[at-1]) : physical(left[at-1]))) --at;
    return left.substr(at);
}

// A tone ends a syllable. Unmarked syllables may take any tone, with
// preference for first tone. A neutral dot can also precede a syllable.
struct Reading {
    char key[ReadingLimit]{};
    uint8_t end[ReadingLimit+1]{};
    bool neutralStart[ReadingLimit+1]{};
    size_t size=0, marked=0;
    bool direct=false, letters=false;
    Text display;
    bool parse(View raw) {
        direct=bopomofo(raw.front());
        for (size_t i=0;i<raw.size();++i) {
            const auto c=raw[i];
            if (c==L' ') {
                if (!size || !i || raw[i-1]==L' ' || i+1==raw.size()) return false;
                if (!end[size]) end[size]=6;
                display+=c;
                continue;
            }
            const auto tone=direct ? tones.find(c) : toneKeys.find(c);
            if (tone!=View::npos) {
                const auto t=uint8_t(tone+(direct ? 1 : 2));
                if (c==L'˙' && i+1<raw.size() && raw[i+1]!=L' ') {
                    if (size && !end[size]) end[size]=6;
                    if (symbols.find(raw[i+1])==View::npos) return false;
                    neutralStart[size]=true;
                } else {
                    if (!size || end[size]) return false;
                    end[size]=t;
                }
                display+=tones[t-1];
                ++marked;
                continue;
            }
            const auto pos=direct ? symbols.find(c) : keys.find(c);
            if (pos==View::npos) return false;
            key[size++]=char(keys[pos]);
            letters|=c>=L'a' && c<=L'z';
            display+=symbols[pos];
        }
        return size>0;
    }
    // Each byte describes the key count and lexical tone of one Han character.
    int match(const uint8_t* meta,size_t count,size_t start,size_t stop) const {
        int bonus=0;
        for (size_t i=0;i<count;++i) {
            const size_t next=start+(meta[i]>>4);
            if (next<=start || next>stop) return -1;
            for (size_t j=start+1;j<next;++j) if (end[j]) return -1;
            const auto tone=meta[i]&15;
            if (neutralStart[start] && tone!=5) return -1;
            if (end[next] && end[next]!=6 && end[next]!=tone) return -1;
            if (tone==1 && !end[next]) bonus+=15;
            start=next;
        }
        return start==stop ? bonus : -1;
    }
};

struct Word {
    int score=-100000;
    size_t start=0;
    const uint8_t* text=nullptr;
    uint8_t length=0, weight=0;
    bool fuzzy=false;
};
struct Matches {
    std::array<Word,ReadingLimit+1> best{};
    std::array<Word,MaxChoices> finals{};
    size_t count=0;
    void add(Word hit,size_t stop,bool last) {
        if (hit.score>best[stop].score) best[stop]=hit;
        if (!last || (count==MaxChoices && hit.score<=finals.back().score)) return;
        size_t slot=std::min(count,MaxChoices-1);
        while (slot && hit.score>finals[slot-1].score) {
            finals[slot]=finals[slot-1];
            --slot;
        }
        finals[slot]=hit;
        if (count<MaxChoices) ++count;
    }
    Text render(Word part) const {
        Text out;
        for (;;) {
            out.insert(0,part.length,L'\0');
            std::memcpy(out.data(),part.text,2*part.length);
            if (!part.start) return out;
            part=best[part.start];
        }
    }
};
} // namespace

void Lexicon::attachZhuyin(const void* data,size_t length) {
    const auto* bytes=static_cast<const uint8_t*>(data);
    zhuyin_=nullptr;
    zhuyinSize_=0;
    if (!bytes || length<directory || std::memcmp(bytes,"MORIBPM1",8) ||
        get32(bytes+8)!=directory || get32(bytes+directory-4)!=length) return;
    zhuyin_=bytes;
    zhuyinSize_=length;
}

bool Lexicon::zhuyin(Panel& p,const Preferences& prefs,Context ctx,View previous,bool traditional) const {
    if (p.raw.starts_with(L':') && !p.choices.empty() && p.choices.front().source==Source::symbol)
        return false;
    const bool native=traditional && traditionalZh_;
    const auto* table=native ? traditionalZh_ : zhuyin_;
    const size_t lengthLimit=native ? traditionalSize_ : zhuyinSize_;
    if (!table || !ctx.allowed()) return false;
    const bool typing=p.intent==Intent::typing;
    const bool selected=!ctx.selected.empty();
    View left=ctx.left;
    if (previous.empty() && !selected && left.ends_with(p.suffix)) left.remove_suffix(p.suffix.size());
    const View raw=selected ? ctx.selected : !previous.empty() ? previous : tail(left);
    if (raw.empty() || raw.size()>ReadingLimit) return false;
    const bool direct=bopomofo(raw.front());
    if (typing) {
        const auto prefix=left.substr(0,left.size()-raw.size());
        if (selected || technical({prefix,{},ctx.right})) return false;
        if (!direct && !prefix.empty() && prefix.back()<128 &&
            View(L" \t\r\n([{\"").find(prefix.back())==View::npos) return false;
        if (!direct && (english(raw) || (!p.choices.empty() &&
            (p.choices.front().automatic || p.choices.front().source==Source::snippet ||
             p.choices.front().source==Source::grammar || p.choices.front().source==Source::symbol)))) return false;
    }

    Reading input;
    if (!input.parse(raw)) return false;
    if (typing && !direct) {
        // Numeric input, file paths, version numbers and ordinary words
        // ending in a digit should remain literal. F6 can opt in explicitly.
        if (!input.letters || raw.find(L"//")!=View::npos || raw.front()==L'/' ||
            raw.front()==L'-' || raw.find(L"..")!=View::npos) return false;
        const auto nonletter=raw.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz");
        if (nonletter>=3 && nonletter!=View::npos && english(raw.substr(0,nonletter))) return false;
    }

    Matches matches;
    matches.best[0].score=0;
    auto lookup=[&](size_t start,size_t stop,uint32_t hash,bool fuzzy) {
        const auto* slot=table+8+hash*4;
        size_t pos=get32(slot), end=get32(slot+4);
        if (pos<directory || end>lengthLimit) return;
        while (pos+3<=end) {
            const auto* row=table+pos;
            const auto length=row[0], n=row[1], weight=row[2];
            pos+=3+length+3*n;
            if (pos>end) break;
            if (!n || n>8 || length!=stop-start || std::memcmp(row+3,input.key+start,length)) continue;
            const auto* meta=row+3+length;
            const int bonus=input.match(meta,n,start,stop);
            if (bonus<0) continue;
            const int score=matches.best[start].score+weight+bonus-400-(fuzzy ? 400 : 0);
            matches.add({score,start,meta+n,n,weight,fuzzy},stop,stop==input.size);
        }
    };
    for (size_t start=0;start<input.size;++start) {
        if (start && !matches.best[start].text) continue;
        uint32_t hash=0;
        for (size_t stop=start+1;stop<=std::min(input.size,start+24);++stop) {
            hash=(hash*40503u+unsigned(input.key[stop-1]))&(buckets-1);
            lookup(start,stop,hash,false);
        }
    }
    if (p.intent==Intent::reparse && input.size>=2 && input.size<=24) {
        // F6 only. A single phonetic swap has the same key count, so
        // explicit syllable boundaries, neutral dots and tones still apply.
        constexpr View pairs[]={L"ㄓㄗ",L"ㄔㄘ",L"ㄕㄙ",L"ㄋㄌ",L"ㄈㄏ",L"ㄢㄤ",L"ㄣㄥ"};
        for (size_t i=0;i<input.size;++i) {
            const char saved=input.key[i];
            const auto symbol=symbols[keys.find(saved)];
            for (auto pair:pairs) {
                const auto pos=pair.find(symbol);
                if (pos==View::npos) continue;
                input.key[i]=char(keys[symbols.find(pair[1-pos])]);
                uint32_t hash=0;
                for (size_t j=0;j<input.size;++j) hash=(hash*40503u+unsigned(input.key[j]))&(buckets-1);
                lookup(0,input.size,hash,true);
                input.key[i]=saved;
            }
        }
    }

    const bool signal=direct || input.marked || raw.find_first_of(L"0123456789/.,;")!=View::npos;
    if (!matches.count) {
        if (native) return zhuyin(p,prefs,ctx,previous,false);
        // Partial syllables can be shown while the writer continues typing.
        if (typing && signal && p.choices.empty() && input.size>1 &&
            (direct || (input.marked && !input.end[input.size]))) {
            p.phonetic=std::move(input.display);
            p.raw=raw;
            p.before=raw.size();
        }
        return false;
    }
    const auto& top=matches.finals[0];
    const bool whole=!top.start;
    const bool phrase=whole && top.length>=2;
    // Plain Latin sequences share the keyboard with two other languages.
    // Only a known phrase can automatically replace one. For single
    // syllables, prefer an explicit tone or a distinctive layout key.
    if (!signal && (!whole || (typing && (!phrase || raw.size()<4)))) return false;
    // Keep list labels like "item a." and model numbers like i7 literal.
    const bool ambiguous=!direct && ((raw.size()<=3 && !input.marked &&
        View(L",.;").find(raw.back())!=View::npos) ||
        (raw.size()==2 && input.marked && top.weight<240));
    const bool automatic=typing && !ambiguous && (direct ||
        (signal && (whole || input.marked>=2) && (input.marked || top.weight>=100)) ||
        (phrase && top.weight>=180 && raw.size()>=4));
    p.raw=raw;
    p.before=selected ? 0 : raw.size()+p.suffix.size();
    p.phonetic=std::move(input.display);
    p.ghost.clear();
    p.choices.clear();
    p.cursor=0;
    for (size_t i=0;i<matches.count;++i) {
        const auto& hit=matches.finals[i];
        Text output=matches.render(hit);
        const int score=190+std::max(-90,(hit.score-top.score)/4)+(traditional ? 0 : prefs.boost(raw,output));
        p.offer(std::move(output),Language::chinese,hit.fuzzy ? Source::rescue : Source::conversion,score,false,native);
    }
    if (!p.choices.empty()) p.choices.front().automatic=automatic;
    if (previous.empty() && p.choices.size()>1) {
        senses::rank(p,selected ? left : left.substr(0,left.size()-raw.size()),ctx.right,false);
        for (size_t i=1;i<p.choices.size();++i) p.choices[i].automatic=false;
    }
    if (p.intent==Intent::reparse) {
        if (p.choices.size()>=MaxChoices) p.choices.pop_back();
        p.offer(p.raw,Language::english,Source::literal,0);
    }
    return true;
}
} // namespace mori
