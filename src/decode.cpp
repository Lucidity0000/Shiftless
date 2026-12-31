#include "mori.h"
#include "words.h"
#include "writing.h"
#include "senses.h"
#include <algorithm>
#include <utility>

namespace mori {
namespace {
constexpr auto en = Language::english, ja = Language::japanese, zh = Language::chinese;
constexpr bool ascii(wchar_t c) {return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z');}
constexpr bool latin(wchar_t c) {return ascii(c) || c == L'\'';}
constexpr bool cyrillic(wchar_t c) {return c>=0x400 && c<=0x4ff;}
constexpr bool kana(wchar_t c) {return c>=0x3041 && c<=0x30ff;}
constexpr bool han(wchar_t c) {return c>=0x3400 && c<=0x9fff;}
constexpr bool space(wchar_t c) {return c == L' ' || c == L'\t' || c == L'\n' || c == L'\r';}
bool wordEnd(View left, View word) {
    return left.ends_with(word) && (left.size()==word.size() || !ascii(left[left.size()-word.size()-1]));
}
Text matchCase(View raw, View proposal) {
    Text result(proposal);
    if (!raw.empty() && !result.empty() && raw.front() >= L'A' && raw.front() <= L'Z' &&
        result.front() >= L'a' && result.front() <= L'z') result.front() -= 32;
    return result;
}
bool branded(View raw) {
    return raw.size() > 1 && raw.substr(1).find_first_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ") != View::npos;
}
View exponent(View left) {
    const auto i=left.find_last_of(L"^_");
    if (i==View::npos || left.size()-i<2 || left.size()-i>7) return {};
    // Attach to a single variable, but never rewrite an identifier suffix.
    if (i && !space(left[i-1]) && View(L"([{").find(left[i-1])==View::npos &&
        !(ascii(left[i-1]) && (i==1 || space(left[i-2]) ||
           View(L"+-=*/([{").find(left[i-2])!=View::npos))) return {};
    auto tail=left.substr(i+1);
    if (tail==L"n" || (tail==L"i" && left[i]==L'_')) return left.substr(i);
    if (tail.front()==L'+' || tail.front()==L'-') tail.remove_prefix(1);
    if (tail.empty() || tail.find_first_not_of(L"0123456789")!=View::npos) return {};
    return left.substr(i);
}
Text exponentText(View key) {
    const View from=L"0123456789+-ni";
    const View to=key.front()==L'^' ? L"⁰¹²³⁴⁵⁶⁷⁸⁹⁺⁻ⁿⁱ" : L"₀₁₂₃₄₅₆₇₈₉₊₋ₙᵢ";
    Text out;
    for (auto c:key.substr(1)) out+=to[from.find(c)];
    return out;
}
View tail(View left, bool explicitRequest) {
    if (left.empty()) return {};
    const auto c = left.back();
    if (!explicitRequest) {
        for (const auto& row : words::symbols) {
            if (row.key.front() == L'\\' || !left.ends_with(row.key)) continue;
            const auto pos = left.size()-row.key.size();
            if (!pos || space(left[pos-1])) return left.substr(pos);
        }
    }
    size_t pos = left.size();
    if (latin(c) || cyrillic(c)) {
        while (pos && (latin(left[pos-1]) || cyrillic(left[pos-1]))) --pos;
        if (pos && (left[pos-1] == L'\\' || left[pos-1] == L';')) --pos;
    } else if (explicitRequest && (kana(c) || han(c))) {
        while (pos && (kana(left[pos-1]) || han(left[pos-1]))) --pos;
    }
    return left.substr(pos);
}
bool looksTechnical(View left, View right) {
    const auto split = left.find_last_of(L" \t\n\r，。！？、");
    const auto run = left.substr(split == View::npos ? 0 : split+1);
    if (run.empty()) return false;
    if (!right.empty() && (latin(right.front()) || cyrillic(right.front()) ||
        View(L"0123456789_@/").find(right.front())!=View::npos)) return true;
    return run.find_first_of(L"@/#_0123456789=.") != View::npos ||
           run.find(L":\\") != View::npos || run.find(L'\\',1) != View::npos;
}
template<size_t N>
View match(const words::Row (&table)[N], View key) {
    for (const auto& [spelling, value] : table) if (key==spelling) return value;
    return {};
}
template<class Visit>
void aliases(View list,Visit visit) {
    while (!list.empty()) {
        const auto sep=list.find(L'|');
        visit(list.substr(0,sep));
        if (sep==View::npos) break;
        list.remove_prefix(sep+1);
    }
}
void glossary(Panel& p, View key,const Options& options) {
    for (const auto& entry : words::concepts) {
        bool english = key == lower(entry.en);
        const bool japanese = key == entry.ja, chinese = key == entry.zh || (!key.empty() && key==entry.taiwan);
        aliases(entry.other,[&](View v) {if (key==lower(v)) english = true;});
        if (!english && !japanese && !chinese) continue;
        if (p.intent == Intent::translate) {
            if (!english) p.offer(Text(entry.en),en,Source::translation,180);
            if (!japanese) p.offer(Text(entry.ja),ja,Source::translation,175);
            // Japanese and Simplified can be identical, e.g. 中国. Apply
            // the region before offer() deduplicates the two languages.
            if (!chinese) {
                if (options.traditional && !options.hongKong && !entry.taiwan.empty())
                    p.offer(Text(entry.taiwan),zh,Source::translation,171,false,true);
                // If the two original strings collapsed into one choice,
                // prioritize the requested regional spelling on Enter.
                auto value=options.traditional ? mapChinese(entry.zh,true,options.hongKong) : Text(entry.zh);
                const bool regional=entry.ja==entry.zh && value!=entry.ja;
                p.offer(std::move(value),zh,Source::translation,regional ? 176 : 170,false,options.traditional);
            }
        } else if (english) {
            auto add = [&](View word) {
                if (lower(word)!=key) p.offer(matchCase(p.raw,word),en,Source::synonym,160);
            };
            add(entry.en);
            aliases(entry.other,add);
        }
    }
    if (p.intent == Intent::synonyms) {
        constexpr words::Row extra[] = {{L"开心",L"高兴"},{L"高兴",L"开心"},{L"美丽",L"漂亮"},
            {L"漂亮",L"美丽"},{L"重要",L"关键"},{L"快",L"迅速"},{L"速い",L"迅速な"},
            {L"嬉しい",L"喜ばしい"},{L"美しい",L"綺麗な"},{L"ありがとう",L"感謝します"}};
        if (auto v=match(extra,key);!v.empty()) p.offer(Text(v),script(v),Source::synonym,160);
    }
}
void grammar(Panel& p, View left, View key) {
    if (!left.ends_with(L' ')) return;
    const auto prev = lower(left);
    View rest=prev;
    auto takeWord=[&] {
        while (rest.ends_with(L' ')) rest.remove_suffix(1);
        const auto end=rest.size();
        while (!rest.empty() && latin(rest.back())) rest.remove_suffix(1);
        return View(prev).substr(rest.size(),end-rest.size());
    };
    const auto last=takeWord(),previous=takeWord();
    const auto subject=agreementSubject(last,previous,takeWord());
    const bool third = subject==L"he" || subject==L"she" || subject==L"it";
    const bool plural = subject==L"we" || subject==L"you" || subject==L"they";
    View suggestion;
    if (third && (key==L"are" || key==L"am")) suggestion=L"is";
    if (third && key==L"have") suggestion=L"has";
    if (third && key==L"do") suggestion=L"does";
    if (third && (key==L"don't" || key==L"dont")) suggestion=L"doesn't";
    if (third && key==L"go") suggestion=L"goes";
    if (plural && (key==L"is" || key==L"am")) suggestion=L"are";
    if ((plural || subject==L"i") && key==L"has") suggestion=L"have";
    if (plural && key==L"was") suggestion=L"were";
    if (subject==L"i" && (key==L"is" || key==L"are")) suggestion=L"am";
    if (key==L"of" && (subject==L"should" || subject==L"could" || subject==L"would")) suggestion=L"have";
    if (!suggestion.empty()) p.offer(matchCase(p.raw,suggestion),en,Source::grammar,208);
}
void completion(Panel& p,Context ctx,[[maybe_unused]] const Options& options) {
    if (!ctx.selected.empty() || (!ctx.right.empty() && ctx.right.front()!=L'\n' && ctx.right.front()!=L'\r')) return;
    View left=ctx.left;
    const bool gap=!left.empty() && left.back()==L' ';
    if (gap) left.remove_suffix(1);
    const auto fold = lower(left);
    for (const auto& [head,end] : words::phrases) {
        if (!wordEnd(fold,head)) continue;
#if MORI_WITH_LLM
        if (options.assist.enabled && !options.assist.manual && options.assist.completion &&
            !words::greetingFits(left.substr(0,left.size()-head.size()),head)) continue;
#endif
        if (gap && end.front()!=L' ') break;
        p.ghost=end.substr(gap ? 1 : 0);
        break;
    }
}
void rescue(const Lexicon& lex, Panel& p, View key, bool searchEnglish, bool pinyin) {
    constexpr View ru = L"йцукенгшщзхъфывапролджэячсмитьбю";
    constexpr View us = L"qwertyuiop[]asdfghjkl;'zxcvbnm,.";
    constexpr View jis = L"たていすかんなにらせちとしはきくまのりつさそひこみも";
    auto layout = [&](View from, View to) {
        Text mapped;
        for (const auto c : key) {
            auto n = from.find(c);
            if (n==View::npos || n>=to.size()) return;
            mapped+=to[n];
        }
        if (lex.english(mapped)) p.offer(mapped,en,Source::rescue,139);
        if (auto v=match(words::japanese,mapped);!v.empty()) p.offer(Text(v),ja,Source::rescue,138);
        if (auto v=match(words::chinese,mapped);pinyin && !v.empty()) p.offer(Text(v),zh,Source::rescue,138);
    };
    if (key.empty() || key.size()>20) return;
    if (cyrillic(key.front())) { layout(ru,us); return; }
    if (kana(key.front())) { layout(jis,L"qwertyuiopasdfghjklzxcvbnm"); return; }
    if (!searchEnglish || key.size()<4 || key.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz")!=View::npos) return;
    // QWERTY with both hands offset a key. Never silently change layout.
    layout(L"wertyuiopsdfghjklxcvbnm",L"qwertyuioasdfghjkzxcvbn");
    layout(L"qwertyuioasdfghjkzxcvbn",L"wertyuiopsdfghjklxcvbnm");
    auto test = [&](View variant, int score) {
        if (variant != key && lex.english(variant)) p.offer(matchCase(p.raw,variant),en,Source::rescue,score);
    };
    Text variant(key);
    for (size_t i=1; i<key.size(); ++i) {
        std::swap(variant[i],variant[i-1]);
        test(variant,132);
        if (auto v=match(words::japanese,variant);!v.empty()) p.offer(Text(v),ja,Source::rescue,148);
        if (auto v=match(words::chinese,variant);pinyin && !v.empty()) p.offer(Text(v),zh,Source::rescue,148);
        std::swap(variant[i],variant[i-1]);
    }
    if (lex.indexSize()) {
        if (p.intent==Intent::reparse || (key.size()>=5 && p.choices.empty()))
            lex.suggestEnglish(p,key);
        return;
    }
    if (p.intent != Intent::reparse) return;
    for (size_t i=0; i<=key.size(); ++i) {
        if (i<key.size()) {
            variant=key;
            variant.erase(i,1);
            test(variant,113);
        }
        variant=key;
        variant.insert(i,1,L'a');
        for (wchar_t c=L'a';c<=L'z';++c) {
            variant[i]=c;
            test(variant,110);
        }
        if (i==key.size()) break;
        variant=key;
        for (wchar_t c=L'a';c<=L'z';++c) {
            variant[i]=c;
            test(variant,108);
        }
    }
}
} // namespace

Language script(View text) {
    for (auto c=text.rbegin();c!=text.rend();++c) {
        if (kana(*c) || *c==L'、') return ja;
        if (*c==L'，') return zh;
        if (han(*c)) {
            // A kanji noun following a kana particle still belongs to
            // the Japanese clause. Do not cross a punctuation boundary.
            auto end=text.substr(0,size_t(c.base()-text.begin()));
            if (end.ends_with(L"日本語")) return ja;
            if (end.ends_with(L"你好") || end.ends_with(L"中文") || end.ends_with(L"谢谢") ||
                end.ends_with(L"謝謝")) return zh;
            auto prior=c;
            for (size_t i=0;i<10 && prior!=text.rend() && han(*prior);++i) ++prior;
            return prior!=text.rend() && kana(*prior) && *prior!=L'・' ? ja : zh;
        }
        if (ascii(*c) || cyrillic(*c) || (*c>=L'0' && *c<=L'9') || *c==L'\n') return en;
    }
    return en;
}
Text lower(View text) {
    Text result(text);
    for (auto& c:result) if ((c>=L'A' && c<=L'Z') || (c>=L'А' && c<=L'Я')) c+=32;
    return result;
}
View label(Source src, Language lang) {
    switch(src) {
    case Source::literal: return L"Original";
    case Source::spelling: return L"Spelling";
    case Source::grammar: return L"Grammar";
    case Source::conversion: return lang == ja ? L"Japanese" : L"Chinese";
    case Source::kana: return L"Kana";
    case Source::rescue: return L"Rescue";
    case Source::synonym: return L"Synonym";
    case Source::translation: return L"Lookup";
    case Source::symbol: return L"Symbol";
    case Source::snippet: return L"Expansion";
    }
    return L"";
}
void Panel::offer(Text text, Language lang, Source src, int score, bool automatic, bool nativeTraditional) {
    // A template can move the caret even if it keeps the original letters.
    if (text.empty() || (src!=Source::literal && src!=Source::snippet && text==raw)) return;
    auto same=std::find_if(choices.begin(),choices.end(),[&](const auto& c){return c.text==text;});
    if (same!=choices.end()) {
        if (same->score>=score) return;
        choices.erase(same);
    }
    const auto pos=std::find_if(choices.begin(),choices.end(),[&](const auto& c){return c.score<score;});
    if (pos==choices.end() && choices.size()>=MaxChoices) return;
    choices.insert(pos,{std::move(text),lang,src,score,automatic,nativeTraditional});
    if (choices.size()>MaxChoices) choices.pop_back();
}

Panel decode(const Lexicon& lex, const Preferences& prefs, Context context, Intent intent, View previous, View suffix, Options options) {
    const bool pinyin=!options.zhuyin;
    Panel p;
    if (!context.allowed()) return p;
    const auto ctx=context.bounded();
    p.stamp=ctx.stamp();
    p.intent=intent;
    p.expanded=intent!=Intent::typing;
    View left=ctx.left;
    const bool selection=!ctx.selected.empty();
    if (selection && !p.expanded) return p;
    if (p.expanded && !selection && previous.empty()) {
        while (!left.empty() && left.back()==L' ') left.remove_suffix(1);
        suffix=ctx.left.substr(left.size());
    }
    p.suffix=suffix;
    auto raw = selection ? ctx.selected : !previous.empty() ? previous : tail(left,p.expanded);
    if (!selection && previous.empty() && (intent==Intent::typing || intent==Intent::reparse)) {
        // Colon mode accepts a partial name at a token boundary. A colon
        // in a path, URL, time or identifier never starts this search.
        const auto search=left.ends_with(L':') ? left.substr(0,left.size()-1) : left;
        const auto colon=search.rfind(L':');
        if (colon!=View::npos && (!colon || space(left[colon-1]) || View(L"([{").find(left[colon-1])!=View::npos)) {
            const auto span=left.substr(colon);
            if (span.size()>=2 && span.size()<=ReadingLimit && span.find_first_of(L"\\/@#\t\r\n")==View::npos) {
                if (span.find(L' ')==View::npos) raw=span;
                else words::findSymbols(lower(span),[&](View,View){raw=span;});
            }
        }
    }
    if (!selection && previous.empty() && (intent==Intent::synonyms || intent==Intent::translate)) {
        // Prefer the longest matching expression, including an unspaced CJK
        // suffix or multiword English greeting at the caret.
        auto fold=lower(left);
        const auto simple=!left.empty() && han(left.back()) ? mapChinese(left,false) : Text{};
        size_t length=0;
        for (const auto& entry:words::concepts) {
            auto consider=[&](View term) {
                if (term.size()<=length || term.size()>fold.size()) return;
                if (ascii(term.front()) ? wordEnd(fold,lower(term)) : left.ends_with(term)) length=term.size();
            };
            for (auto term:{entry.en,entry.ja,entry.zh,entry.taiwan}) consider(term);
            aliases(entry.other,consider);
            if (entry.zh.size()>length && simple.size()==left.size() && simple.ends_with(entry.zh)) length=entry.zh.size();
        }
        if (length) raw=left.substr(left.size()-length);
    }
    if (!selection && previous.empty() && (intent==Intent::typing || intent==Intent::reparse)) {
        const auto power=exponent(left);
        if (!power.empty()) {
            p.raw=power;
            p.before=power.size()+suffix.size();
            p.offer(exponentText(power),en,Source::symbol,240,!p.expanded && !prefs.rejected(power));
            if (p.expanded) p.offer(p.raw,en,Source::literal,0);
            return p;
        }
    }
    if (!selection && previous.empty() && (intent==Intent::typing || intent==Intent::reparse)) {
        if (!left.empty() && (kana(left.back()) || han(left.back()))) {
            for (const auto& [phrase,fix]:words::revisions) {
                if (left.ends_with(phrase)) {raw=phrase;break;}
            }
        } else if (pinyin && raw.size()<left.size() && left[left.size()-raw.size()-1]==L' ') {
            for (const auto& [phrase,converted]:words::spaced) {
                if (!left.ends_with(phrase)) continue;
                const auto pos=left.size()-phrase.size();
                if (!pos || space(left[pos-1]) || han(left[pos-1]) || kana(left[pos-1]) ||
                    View(L"，、。！？").find(left[pos-1])!=View::npos) {
                    raw=phrase;
                    break;
                }
            }
        }
    }
    if (raw.size()>ReadingLimit && !(selection && intent==Intent::reparse)) return p;
    p.raw=raw;
    p.before=selection ? 0 : raw.size()+suffix.size();
    const auto key=lower(raw);
    if ((intent==Intent::typing || intent==Intent::reparse) && key.starts_with(L':')) {
        words::findSymbols(key,[&](View mark,View){p.offer(Text(mark),en,Source::symbol,240);});
        if (p.expanded && !p.choices.empty()) p.offer(p.raw,en,Source::literal,0);
        return p;
    }
    if (intent==Intent::synonyms || intent==Intent::translate) {
        glossary(p,key,options);
        if (p.choices.empty() && !key.empty() && han(key.front()))
            glossary(p,mapChinese(key,false),options);
        if (intent==Intent::translate && p.choices.empty()) {
            if (auto v=match(words::japanese,key);!v.empty()) glossary(p,v,options);
            if (auto v=match(words::chinese,key);pinyin && !v.empty()) glossary(p,v,options);
            if (!pinyin && p.choices.empty() && lex.zhuyin(p,prefs,ctx,previous,options.traditional)) {
                auto readings=std::move(p.choices);
                p.choices.clear();
                for (const auto& reading:readings) {
                    glossary(p,options.traditional ? mapChinese(reading.text,false) : reading.text,options);
                    if (!p.choices.empty()) break;
                }
            }
        }
        return p;
    }
    if (intent==Intent::reparse && !key.empty() && han(key.front())) {
        const auto prefix=selection ? ctx.left : left.substr(0,left.size()-std::min(left.size(),raw.size()));
        p.offer(mapChinese(raw,true,options.hongKong,prefix,ctx.right),zh,Source::translation,172);
        p.offer(mapChinese(raw,false),zh,Source::translation,171);
    }
    if (intent==Intent::reparse && selection && raw.size()>ReadingLimit) {
        p.offer(mapWidth(raw,false),en,Source::rescue,72);
        p.offer(mapWidth(raw,true),ja,Source::rescue,71);
        if (!p.choices.empty()) p.offer(p.raw,en,Source::literal,0);
        return p;
    }
    if (auto revision=match(words::revisions,raw); !revision.empty())
        p.offer(Text(revision),script(revision),Source::grammar,220);
    if (auto phrase=match(words::spaced,raw); pinyin && !phrase.empty() &&
        (p.expanded || !looksTechnical(left,ctx.right)))
        p.offer(Text(phrase),zh,Source::conversion,180,true);
    if (!p.expanded && !raw.empty()) {
        const auto base = left.substr(0,left.size()-raw.size());
        if (base.empty() || space(base.back()) || han(base.back()) || kana(base.back()) ||
            View(L"([{").find(base.back())!=View::npos) {
            if (auto v=match(words::symbols,raw); !v.empty()) p.offer(Text(v),en,Source::symbol,240,true);
            if (auto v=match(words::snippets,key); !v.empty()) p.offer(Text(v),en,Source::snippet,240,true);
        }
    }
    if (!p.expanded && p.choices.empty() && looksTechnical(left,ctx.right)) return p;
    if (!p.expanded) completion(p,ctx,options);
    if (raw.empty()) return p;
    if (p.choices.empty()) {
        const auto prefix=selection || !previous.empty() ? left : left.substr(0,left.size()-raw.size());
        const auto lang=script(prefix);
        const bool proper=branded(raw);
        const bool known=lex.english(key);
        const bool preserve=proper || raw.front()!=key.front();
        // Safeguard ambiguous English forms including short names and auxiliaries.
        const bool collision=key==L"women" || key==L"wo" || key==L"ni" || key==L"shi" ||
            key==L"shiitake" || key==L"kanji" || key==L"tokyo" || key==L"osaka" ||
            key==L"taiwan" || key==L"beijing" || key==L"shanghai" || key==L"pinyin" ||
            ((key==L"katakana" || key==L"hiragana") && lang==en && !prefix.empty());
        if (const auto fix=match(words::fixes,key);!fix.empty() && !proper)
            p.offer(matchCase(raw,fix),en,Source::spelling,210,true);
        if (auto v=match(words::japanese,key);!v.empty())
            p.offer(Text(v),ja,Source::conversion,175,!preserve && !collision);
        if (auto v=match(words::chinese,key);pinyin && !v.empty())
            p.offer(Text(v),zh,Source::conversion,175,!preserve && !collision && key.size()>=3 && key!=L"zai");
        if (key==L"hashi") {
            p.offer(L"橋",ja,Source::conversion,156);
            p.offer(L"箸",ja,Source::conversion,155);
            p.offer(L"端",ja,Source::conversion,154);
        }
        if (pinyin && key==L"shi") {
            p.offer(L"市",zh,Source::conversion,165);
            p.offer(L"时",zh,Source::conversion,164);
            p.offer(L"十",zh,Source::conversion,163);
            p.offer(L"诗",zh,Source::conversion,162);
        }
        if (!proper && !selection) grammar(p,prefix,key);
        const bool afterHan=options.traditional && lang==zh && !prefix.empty() &&
            han(prefix.back()) && key.size()<=4;
        if (p.expanded || (!proper && (!known || !p.choices.empty() || afterHan))) {
            lex.convert(p,key,lang,known || preserve || collision,options);
            rescue(lex,p,key,!known && (p.expanded || p.choices.empty() || p.choices[0].score<150),pinyin);
        }
        if ((!proper || p.expanded) && previous.empty()) senses::rank(p,prefix,ctx.right,pinyin);
    }
    if (intent==Intent::reparse && selection) {
        p.offer(mapWidth(raw,false),en,Source::rescue,72);
        p.offer(mapWidth(raw,true),ja,Source::rescue,71);
    }
    if (intent==Intent::reparse)
        words::findSymbols(key,[&](View mark,View){p.offer(Text(mark),en,Source::symbol,100);});
    const bool rejected=prefs.rejected(key);
    for (auto& item:p.choices) {
        if (rejected || p.expanded) item.automatic=false;
        if (!options.traditional || item.language!=zh) item.score+=prefs.boost(key,item.text);
    }
    std::stable_sort(p.choices.begin(),p.choices.end(),[](const Choice& a,const Choice& b){return a.score>b.score;});
    for (size_t i=1; i<p.choices.size(); ++i) p.choices[i].automatic=false;
    if (p.expanded && !p.choices.empty() && p.choices.back().text!=raw) {
        if (p.choices.size()>=MaxChoices) p.choices.pop_back();
        p.offer(Text(raw),en,Source::literal,0);
    }
    return p;
}
} // namespace mori
