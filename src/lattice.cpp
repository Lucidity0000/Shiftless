#include "lattice.h"
#include "morphology.h"
#include <algorithm>
#include <cstring>

namespace mori {
namespace {
using namespace morph;
constexpr auto en=Language::english,ja=Language::japanese,zh=Language::chinese;
enum Kind : uint8_t { literal, dictionary, reviewed, englishAtom };
constexpr int impossible=-999;
constexpr bool latin(wchar_t c) {return c>=L'a' && c<=L'z';}
constexpr bool cjk(wchar_t c) {return (c>=0x3040 && c<=0x30ff) || (c>=0x3400 && c<=0x9fff);}
bool function(View s) {
    constexpr View words[]={L"the",L"in",L"are",L"at",L"on",L"is",L"to",L"an",L"a",L"she",
                            L"that",L"and",L"for",L"of",L"by",L"these",L"he",L"it",L"with",L"we",
                            L"no",L"made",L"so",L"go",L"ai",L"can",L"all",L"do",L"you",L"has",L"am"};
    return std::find(std::begin(words),std::end(words),s)!=std::end(words);
}
uint8_t previousTag(View text) {
    while (!text.empty() && text.back()==L' ') text.remove_suffix(1);
    if (text.empty()) return start;
    if (!cjk(text.back())) return latin(text.back()) ? english : start;
    if (text.size()>12) text.remove_prefix(text.size()-12);
    auto lang=script(text);
    if (text.ends_with(L"我們") || text.ends_with(L"你們") || text.ends_with(L"他們")) return zPronoun;
    if (text.ends_with(L"說") || text.ends_with(L"愛") || text.ends_with(L"學習")) return zVerb;
    if (text.ends_with(L"學校") || text.ends_with(L"中國") || text.ends_with(L"臺灣")) return zPlace;
    if (text.ends_with(L"学校") && !text.ends_with(L"去学校")) return jPlace;
    if (text.ends_with(L"會")) return zModal;
    if (text.ends_with(L"來")) return zGo;
    for (auto c:text) if (c>=0x3040 && c<=0x30ff) lang=ja;
    size_t length=0;
    uint8_t tag=lang==ja ? jNoun : zNoun;
    for (const auto& word:wordTable) {
        if (word.value.size()<length || stem(word.tag) ||
            (word.value.size()==length && language(word.tag)!=lang) ||
            word.value.back()!=text.back() || !text.ends_with(word.value)) continue;
        length=word.value.size(); tag=word.tag;
    }
    return tag;
}

// Quantized part-of-speech bigrams. A stem is not a complete output and
// participates only in licensed connections, regardless of beam score.
constexpr int link(uint8_t a,uint8_t b) {
    if (stem(a) || inflection(b)) {
        if (((a==jStem || a==jIchidan) && b==jPolite) ||
            ((a==jTeStem || a==jIchidan) && b==jTeEnding) ||
            (a==jDeStem && b==jDeEnding) || (a==jAdjStem && b==jAdjEnding)) return 40;
        if (a==jNegativeStem && b==jNegativeEnding) return 64;
        return impossible;
    }
    if (a==start) return 0;
    if (language(a)!=language(b)) return -12;
    if (language(a)==en) return a==functionWord || b==functionWord ? 16 : 7;
    switch (a) {
    case zPronoun:
        if (b==zTime || b==zVerb || b==zLink || b==zModal || b==zGo ||
            b==zAdverb || b==zLocation || b==zQuality || b==zPossessive) return 48;
        break;
    case zPossessive:
        if (b==zNoun || b==zPlace) return 40;
        break;
    case zRequest:
        if (b==zPronoun || b==zVerb || b==zGo) return 41;
        break;
    case zPlace:
        if (b==zNoun) return 33;
        break;
    case zNumeral:
        if (b==zMeasure) return 52;
        break;
    case zMeasure:
        if (b==zNoun) return 48;
        break;
    case zTime:
        if (b==zPronoun || b==zModal || b==zGo || b==zVerb || b==zAdverb || b==zLocation) return 42;
        if (b==zNoun || b==zLink) return 21;
        break;
    case zModal:
        if (b==zGo || b==zVerb || b==zLocation || b==zAdverb || b==zNumeral || b==zNoun) return 43;
        break;
    case zGo: case zLocation:
        if (b==zPlace) return 52;
        if (b==zVerb) return 34;
        break;
    case zAdverb:
        if (b==zQuality || b==zVerb || b==zGo || b==zModal || b==zLink) return 38;
        break;
    case zVerb: case zLink:
        if (b==zNoun || b==zPronoun || b==zPlace || b==zQuality || b==zParticle ||
            b==zPossessive || b==zNumeral) return 35;
        break;
    case zNoun:
        if (b==zAdverb || b==zQuality || b==zLink) return 31;
        if (b==zParticle) return 35;
        break;
    case zQuality:
        if (b==zParticle) return 40;
        break;
    case jPerson: case jNoun: case jPlace:
        if (b==jTopic || b==jParticle || b==jObject || b==jEnd) return 40;
        if (b==jVerb || stem(b)) return 17;
        break;
    case jTopic: case jParticle:
        if (b==jPerson || b==jPlace || b==jNoun || b==jAdj || b==jVerb || stem(b)) return 35;
        if (b==jEnd) return 20;
        break;
    case jObject:
        if (b==jVerb || stem(b)) return 47;
        if (b==jNoun) return 20;
        break;
    case jAdverb:
        if (b==jNoun || b==jVerb || b==jAdj || b==jEnd || stem(b)) return 42;
        break;
    case jAdj: case jAdjEnding: case jPolite: case jVerb: case jTeEnding: case jDeEnding:
    case jNegativeEnding: case jEnd:
        if (b==jEnd) return 32;
        break;
    }
    return 0;
}

constexpr int trigram(uint8_t a,uint8_t b,uint8_t c) {
    if (a==zPronoun && (b==zTime || b==zModal) && (c==zGo || c==zVerb)) return 18;
    if (a==zTime && b==zGo && c==zPlace) return 21;
    if (a==zPronoun && b==zLink && c==zNoun) return 18;
    if (a==zNumeral && b==zMeasure && c==zNoun) return 22;
    if (a==zNoun && b==zAdverb && c==zQuality) return 19;
    if (a==jTopic && (b==jNoun || b==jAdj) && c==jEnd) return 19;
    if ((a==jNoun || a==jPlace) && (b==jParticle || b==jObject) && (stem(c) || c==jVerb)) return 18;
    if (a==functionWord && b==english && c==functionWord) return 20;
    return 0;
}
size_t predecessor(View key,size_t startAt) {
    return startAt && key[startAt-1]==L' ' ? startAt-1 : startAt;
}
} // namespace

void Lattice::clear() {
    // Drop all user-derived symbols. Backpointers contain only dictionary
    // offsets and lengths, but clear them too at a context boundary.
    if (owner_) {
        graph_={};
        reading_={};
        owner_=nullptr;
    }
    used_=prior_=0;
}

void Lattice::advance(const Lexicon& lex,View key,size_t end) {
    auto& out=graph_[end];
    out.count=0;
    if (key[end-1]==L' ') return;
    size_t token=end;
    while (token && key[token-1]!=L' ') --token;

    auto append=[&](size_t at,uint8_t tag,uint8_t kind,int base,uint32_t ref,uint8_t len) {
        auto& parent=graph_[predecessor(key,at)];
        const auto lang=language(tag);
        for (uint8_t i=0;i<parent.count;++i) {
            const auto& prev=parent.steps[i];
            // An ordinary English word must cover its whole token. Only
            // high-information English atoms may border CJK without a gap.
            if (at>token && prev.kind==literal) continue;
            if (at>token && kind==englishAtom && prev.lang==en) continue;
            int bonus=link(prev.tag,tag);
            if (bonus==impossible) continue;
            // Japanese particles never start a free-standing word. This
            // avoids splitting nihao as に + は + を, or watashi as は + たし.
            if (((tag==jTopic && len==1) || tag==jParticle || tag==jObject ||
                 (tag==jEnd && len==1)) && bonus<15) continue;
            if (bonus>0 && (kind==dictionary || prev.kind==dictionary)) bonus/=2;
            if (at && prev.kind!=literal && prev.kind!=englishAtom) {
                auto& grand=graph_[predecessor(key,prev.start)].steps[prev.parent];
                bonus+=trigram(grand.tag,prev.tag,tag);
            }
            const int score=prev.score+bonus+base;
            if (out.count==Width && score<=out.steps.back().score) continue;
            // Keep distinct paths, including homophones, but remove duplicate
            // segmentations of the same output in render() below.
            size_t k=std::min<size_t>(out.count,Width-1);
            while (k && out.steps[k-1].score<score) {out.steps[k]=out.steps[k-1];--k;}
            out.steps[k]={ref,int16_t(score),uint8_t(at),i,len,lang,tag,kind};
            if (out.count<Width) ++out.count;
        }
    };
    const auto tail=key.substr(token,end-token);
    const bool known=lex.english(tail);
    append(token,function(tail) ? functionWord : english,literal,
           known ? int(tail.size())*10+6 : int(tail.size())*3,0,uint8_t(tail.size()));

    uint16_t node=0;
    for (size_t i=end;i;) {
        node=trie.find(node,key[--i]);
        if (!node) break;
        if (i<token && i && key[i-1]!=L' ') continue;
        for (auto ref=trie.nodes[node].first;ref;ref=trie.next[ref-1]) {
            const auto& w=wordTable[ref-1];
            if (!pinyin_ && language(w.tag)==zh) continue;
            // A reviewed multi-character word outweighs speculative
            // splits into unrelated homophones or particles.
            // A long licensed verb ending is stronger evidence than a
            // split into a short ending and another word (て + 今 + した).
            const bool phrase=w.value.size()>=2 && end-i>=(inflection(w.tag) ? 6u : 4u);
            const int score=int(end-i)*10-17+(phrase ? 34 : 0);
            append(i,w.tag,reviewed,score,ref-1,uint8_t(w.value.size()));
        }
    }

    // Dictionary lookup is bounded by edge length and used for content
    // words. Function words, short particles and morphology come from the
    // trie, avoiding arbitrary one-character dictionary joins.
    constexpr View atoms[]={L"hello",L"world",L"windows",L"linux",L"python",L"english",L"openai"};
    for (auto atom:atoms) if (tail.ends_with(atom))
        append(end-atom.size(),english,englishAtom,int(atom.size())*10-8,0,uint8_t(atom.size()));
    for (size_t len=3;len<=14 && len<=tail.size();++len) {
        const auto at=end-len;
        if (!graph_[predecessor(key,at)].count) continue;
        const auto piece=tail.substr(tail.size()-len);
        auto packed=[&](Language l,View word) {
            Lexicon::Match found[2];
            const auto n=lex.find(l,word,found,2);
            for (size_t i=0;i<n;++i) {
                const auto& hit=found[i];
                if (hit.weight<88 || (l==zh && hit.length<2)) continue;
                // Most all-hiragana hits are particles or inflections. Their
                // grammar is handled by the trie rather than guessing noun.
                if (l==ja) {
                    bool content=false;
                    for (size_t k=0;k<hit.length && !content;++k) {
                        wchar_t c;
                        std::memcpy(&c,hit.data+k*sizeof(c),sizeof(c));
                        content=c>0x309f;
                    }
                    if (!content) continue;
                }
                const auto score=int(len)*10-39+hit.weight/15-int(i)*7;
                append(at,l==ja ? jNoun : zNoun,dictionary,score,
                       uint32_t(hit.data-lex.bytes_),hit.length);
            }
        };
        if (pinyin_ && len>=4) packed(zh,piece);
        if (View(L"aiueon").find(piece.back())!=View::npos) {
            const auto kana=hiragana(piece);
            if (kana.size()>=2) packed(ja,kana);
        }
    }
}

bool Lattice::extend(const Lexicon& lex,Context context,Panel& panel,bool pinyin) {
    static_assert(Limit==ReadingLimit);
    if (!context.allowed()) {clear();return false;}
    const bool explicitRequest=panel.intent==Intent::reparse;
    const auto ctx=context.bounded();
    const bool selected=!ctx.selected.empty();
    if ((!explicitRequest && (selected || panel.intent!=Intent::typing)) ||
        (panel.raw.empty() && !ctx.left.ends_with(L'-')) || panel.dismissed || panel.raw.size()>Limit) return false;
    if (!panel.choices.empty()) {
        const auto& top=panel.choices.front();
        if (top.source==Source::symbol || top.source==Source::snippet || top.source==Source::spelling ||
            top.source==Source::grammar) return false;
    }
    if (!selected && (!ctx.left.ends_with(panel.suffix) || panel.before>ctx.left.size())) return false;
    View source=selected ? ctx.selected : ctx.left.substr(0,ctx.left.size()-panel.suffix.size());
    if (!source.ends_with(panel.raw) || source.empty() || source.back()==L' ') return false;
    if (!explicitRequest && !ctx.right.empty() &&
        View(L" \r\n\t.,!?;:)]}，。！？、」）").find(ctx.right.front())==View::npos) return false;

    // Look back at most six whole typed tokens. A technical boundary or an
    // explicit extra space isolates any earlier words from this conversion.
    size_t at=source.size(), count=0;
    if (selected) at=0;
    else while (at && count<6) {
        size_t end=at-(count ? 1 : 0);
        size_t begin=end;
        while (begin && (latin(source[begin-1]) || source[begin-1]==L'-')) --begin;
        if (begin==end || source.size()-begin>Limit) break;
        const auto token=source.substr(begin,end-begin);
        // Support long-vowel spelling only for reviewed loanwords. Hyphens
        // in all other input are hard boundaries, including command flags.
        if (token.find(L'-')!=View::npos && token!=L"ko-hi-" && token!=L"ra-men") break;
        if (begin && !cjk(source[begin-1]) &&
            View(L" \r\n\t([{\"，。！？、（「").find(source[begin-1])==View::npos) break;
        at=begin; ++count;
        if (!at || source[at-1]!=L' ') break;
    }
    // Explicitly selected mixed text may include capitalized English.
    // Fold only for search. Literal spans keep their original case.
    const auto original=source.substr(at);
    const auto folded=selected ? lower(original) : Text{};
    const View reading=selected ? View(folded) : original;
    if (reading.empty() || reading.size()<panel.raw.size() || reading.size()>Limit ||
        reading.front()==L' ' || reading.find(L"  ")!=View::npos ||
        reading.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz -")!=View::npos) return false;
    const auto prefix=selected ? ctx.left : source.substr(0,at);
    const uint8_t prev=previousTag(prefix);
    if (&lex!=owner_ || prev!=prior_ || pinyin_!=pinyin) {
        pinyin_=pinyin;
        used_=0;prior_=prev;owner_=&lex;
        graph_[0].count=1;
        graph_[0].steps[0]={0,0,0,0,0,language(prev),prev,literal};
    }
    // Reuse exactly the common prefix. Changing the first letter or the
    // preceding grammar class invalidates all later states. Backspace
    // normally drops just the final column.
    size_t common=0;
    while (common<used_ && common<reading.size() && reading_[common]==reading[common]) ++common;
    for (size_t i=common;i<reading.size();++i) {
        reading_[i]=reading[i];
        advance(lex,reading,i+1);
    }
    used_=reading.size();
    const auto& final=graph_[used_];
    if (!final.count) return false;

    struct Path {
        std::array<const Step*,Limit> parts{};
        size_t n=0;
        const Step& operator[](size_t i) const {return *parts[n-1-i];}
    };
    auto recover=[&](size_t k) {
        Path path;
        for (size_t pos=used_;pos;) {
            auto& step=graph_[pos].steps[k];
            path.parts[path.n++]=&step;
            k=step.parent;
            pos=predecessor(reading,step.start);
        }
        return path;
    };
    size_t best=0;
    while (best<final.count && stem(final.steps[best].tag)) ++best;
    if (best==final.count) return false;
    const auto path=recover(best);
    const auto& last=path[path.n-1];
    if (last.kind==literal && !selected) return false;

    // Trim unrelated history. A past word separated by a space may only
    // change when a grammatical link connects it to the new evidence.
    size_t first=0;
    if (!selected) {
        first=path.n-1;
        while (first) {
            const auto& current=path[first];
            const auto& prior=path[first-1];
            if (reading[current.start-1]==L' ' &&
                (prior.lang==en || current.lang==en || link(prior.tag,current.tag)<20)) break;
            --first;
        }
    }
    const size_t offset=path[first].start;
    const auto raw=reading.substr(offset);
    if (raw.size()<panel.raw.size()) return false;
    const bool extended=raw.size()>panel.raw.size();
    const bool one=(first+1==path.n);
    const bool known=lex.english(raw) || raw==L"ramen" || raw==L"sushi";
    const bool priorEvidence=!first && prev!=start && link(prev,path[0].tag)>=25;
    // "are made", "women he ...", "sushi to go" and similar phrases
    // need a non-English token or stronger grammatical evidence.
    if (extended && !explicitRequest && !priorEvidence) {
        bool ambiguous=false, englishOnly=true;
        for (View rest=raw;!rest.empty();) {
            const auto gap=rest.find(L' ');
            const auto token=rest.substr(0,gap);
            if (!lex.english(token) && token!=L"ramen") {englishOnly=false;break;}
            if (function(token) && (path.n-first<=2 || (token!=L"ai" && token!=L"he"))) ambiguous=true;
            if (gap==View::npos) break;
            rest.remove_prefix(gap+1);
        }
        if (ambiguous && englishOnly) return false;
    }
    if (!extended && !panel.choices.empty() && panel.choices.front().score>=175) {
        if (panel.choices.front().automatic || !priorEvidence) return false;
    }
    if (one && (last.kind!=reviewed || inflection(last.tag))) return false;

    size_t trusted=0,grammatical=0,languageChanges=0;
    bool bad=false;
    for (size_t i=first;i<path.n;++i) {
        const auto& part=path[i];
        if (part.kind==reviewed) ++trusted;
        if (part.kind==literal && !selected) bad=true;
        if (i>first) {
            const int strength=link(path[i-1].tag,part.tag);
            if (strength>=20) ++grammatical;
            if (path[i-1].lang!=part.lang) ++languageChanges;
        }
    }
    if (bad || !trusted) return false;
    const auto pieces=path.n-first;
    const bool deliberateMix=pieces==2 && languageChanges==1 && raw.size()>=9 &&
        path[first].length>=2 && path[first+1].length>=2;
    const bool completePhrase=(grammatical && trusted>=2) ||
        (pieces==2 && trusted==2 && raw.size()>=8 && path[first].length>=2 && last.length>=2);
    const bool loneWord=one && !known && raw.size()>=4 && last.length>=2 && last.tag!=jEnd;
    if (!explicitRequest && (known && !priorEvidence)) return false;
    if (!selected && !priorEvidence && !completePhrase && !deliberateMix && !loneWord) return false;
    // Preserve very short input unless supported by committed text. This
    // leaves e.g. "wo ai" available for the next syllable of "wo ai ni".
    if (!explicitRequest && raw.size()<6 && !one && !priorEvidence) return false;
    bool automatic=!explicitRequest && !selected && (!known || priorEvidence) &&
        (priorEvidence || loneWord ||
         (completePhrase && (grammatical || languageChanges==0)) || deliberateMix);
    if (languageChanges && !deliberateMix) automatic=false;
    if (pieces>2 && trusted*2<pieces) automatic=false;
    if (last.lang==en && !deliberateMix) automatic=false;

    auto render=[&](const Path& candidate) {
        Text result;
        size_t i=0;
        while (i<candidate.n && candidate[i].start<offset) ++i;
        if (i>=candidate.n || candidate[i].start!=offset || stem(candidate[candidate.n-1].tag)) return result;
        for (;i<candidate.n;++i) {
            const auto& part=candidate[i];
            if (!result.empty() && (candidate[i-1].lang==en || part.lang==en)) result+=L' ';
            if (part.kind==dictionary) {
                const size_t old=result.size();
                result.resize(old+part.length);
                std::memcpy(result.data()+old,lex.bytes_+part.ref,part.length*sizeof(wchar_t));
            } else if (part.kind==reviewed) result+=wordTable[part.ref].value;
            else result+=original.substr(part.start,part.length);
        }
        return result;
    };
    auto value=render(path);
    if (value.empty() || value==original.substr(offset) || value.size()>Limit+8) return false;
    if (extended) {
        panel.raw=raw;
        panel.before=raw.size()+panel.suffix.size();
        panel.choices.clear();
        panel.cursor=0;
        panel.ghost.clear();
    }
    for (auto& c:panel.choices) c.automatic=false;
    panel.offer(std::move(value),last.lang,Source::conversion,190,automatic);
    for (size_t i=best+1;i<final.count;++i) {
        if (final.steps[i].score+36<last.score) break;
        auto alternative=render(recover(i));
        if (alternative.empty() || alternative==raw) continue;
        panel.offer(std::move(alternative),final.steps[i].lang,Source::conversion,166-int(i));
    }
    if (explicitRequest && (panel.choices.empty() || panel.choices.back().source!=Source::literal)) {
        if (panel.choices.size()>=MaxChoices) panel.choices.pop_back();
        panel.offer(Text(original.substr(offset)),en,Source::literal,0);
    }
    return true;
}
} // namespace mori
