#include "assist_internal.h"
#include <algorithm>

namespace mori::assist {
namespace {
bool alpha(wchar_t c) {return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z');}
bool digit(wchar_t c) {return c>=L'0' && c<=L'9';}
size_t next(View s,size_t i) {
    if (i>=s.size()) return s.size();
    auto c=s[i++];
    if (alpha(c)) while (i<s.size() && (alpha(s[i]) || s[i]==L'\'')) ++i;
    else if (digit(c)) while (i<s.size() && digit(s[i])) ++i;
    else if (i<s.size() && ((c>=0xd800 && c<=0xdbff) || (c==L'\r' && s[i]==L'\n'))) ++i;
    return i;
}
size_t count(View s,View word) {
    size_t total=0;
    if (!word.empty()) for (size_t pos=0;(pos=s.find(word,pos))!=View::npos;pos+=word.size()) ++total;
    return total;
}
size_t termCount(View input,View term) {
    // Substrings cannot stand in for the original identifier: API in
    // "APIs", C++ in "C++Builder" and foo_bar in "foo_bar_baz" differ.
    auto part=[](wchar_t c){return alpha(c) || digit(c) || c==L'_' || c==L'#' || c==L'+';};
    auto join=[](wchar_t c){return c==L'.' || c==L'/' || c==L'-';};
    size_t n=0;
    for (size_t i=0;(i=input.find(term,i))!=View::npos;i+=term.size()) {
        auto end=i+term.size();
        if ((i && part(input[i-1])) || (end<input.size() && part(input[end]))) continue;
        if ((i>=2 && join(input[i-1]) && part(input[i-2])) ||
            (end+1<input.size() && join(input[end]) && part(input[end+1]))) continue;
        if ((i>=2 && input.substr(i-2,2)==L"::") || input.substr(end).starts_with(L"::")) continue;
        ++n;
    }
    return n;
}
size_t wordCount(View s,View target) {
    size_t n=0;
    for (size_t i=0;(i=s.find(target,i))!=View::npos;++i) {
        auto e=i+target.size();
        if ((!i || !alpha(s[i-1])) && (e==s.size() || !alpha(s[e]))) ++n;
    }
    return n;
}
View trimmed(View s) {
    while (s.starts_with(L' ')) s.remove_prefix(1);
    while (s.ends_with(L' ')) s.remove_suffix(1);
    return s;
}
// In a conversation, the model can return the previous speaker's line or
// the signature instead of editing the selection. The helper strips final
// line breaks, so comparing the entire untrimmed context misses these.
bool copiesNeighbor(const Job& job,View output) {
    constexpr View space=L" \r\n\t";
    const auto first=output.find_first_not_of(space);
    if (first==View::npos) return false;
    output=output.substr(first,output.find_last_not_of(space)-first+1);
    const View left=job.left,right=job.right;
    const auto end=left.find_last_not_of(space);
    if (end!=View::npos && left.find_first_of(L"\r\n",end+1)!=View::npos) {
        const auto line=left.substr(0,end+1);
        if (trimmed(line.substr(line.find_last_of(L"\r\n")+1))==output) return true;
    }
    const auto start=right.find_first_not_of(space);
    if (start!=View::npos && right.find_first_of(L"\r\n")<start) {
        const auto line=right.substr(start);
        if (trimmed(line.substr(0,line.find_first_of(L"\r\n")))==output) return true;
    }
    return false;
}
// Compare the preserved streams in place, including boundaries between
// consecutive numbers. Neither stream needs a passage-sized copy.
View nextBreak(View s,size_t& i) {
    while (i<s.size() && s[i]!=L'\r' && s[i]!=L'\n' && s[i]!=L'\t') ++i;
    if (i==s.size()) return {};
    return s.substr(i++,1);
}
View nextNumber(View s,size_t& i) {
    while (i<s.size() && !digit(s[i])) ++i;
    if (i==s.size()) return {};
    size_t start=i;
    if (i && (s[i-1]==L'+' || s[i-1]==L'-')) --start;
    while (i<s.size() && (digit(s[i]) || (View(L".:,/-").find(s[i])!=View::npos &&
           i+1<s.size() && digit(s[i+1])))) ++i;
    if (i<s.size() && s[i]==L'%') ++i;
    return s.substr(start,i-start);
}
bool sameTokens(View a,View b,auto scan) {
    size_t i=0,k=0;
    for (;;) {
        auto token=scan(a,i);
        if (token!=scan(b,k)) return false;
        if (token.empty()) return true;
    }
}
Text mathDigits(View v) {
    constexpr View superscript=L"⁰¹²³⁴⁵⁶⁷⁸⁹⁺⁻",subscript=L"₀₁₂₃₄₅₆₇₈₉₊₋",plain=L"0123456789+-";
    Text out;
    for (size_t i=0;i<v.size();++i) {
        auto c=v[i];
        if (v.substr(i).starts_with(L" squared") || v.substr(i).starts_with(L"的平方") ||
            v.substr(i).starts_with(L"の二乗")) out+=L'2';
        if (v.substr(i).starts_with(L" cubed")) out+=L'3';
        auto n=superscript.find(c);
        if (n==View::npos) n=subscript.find(c);
        if (n!=View::npos) c=plain[n];
        if (digit(c) || c==L'(' || c==L')' || c==L'[' || c==L']') out+=c;
    }
    return out;
}
}
// Walk UTF-16 word boundaries with bounded re-synchronization. No document
// sized edit-distance matrix. Large rewrites become one reviewable group.
std::vector<Change> changes(View a,View b,bool style) {
    std::vector<Change> out;
    size_t i=0,k=0;
    while (i<a.size() || k<b.size()) {
        auto ia=next(a,i),kb=next(b,k);
        if (a.substr(i,ia-i)==b.substr(k,kb-k)) {i=ia;k=kb;continue;}
        constexpr size_t lookahead=96;
        size_t end=a.size(),stop=b.size(),best=lookahead;
        if (out.size()<127) {
            // Each token spans at least one unit. Cache only boundaries
            // reached in this window to avoid rescanning long words.
            size_t offsets[lookahead+1];
            offsets[0]=k;
            size_t cached=0;
            for (size_t x=i;x<a.size() && x-i<best;) {
                auto ax=next(a,x);
                for (size_t t=0;t<lookahead;++t) {
                    auto y=offsets[t];
                    if (y==b.size() || x-i+y-k>=best) break;
                    if (t==cached) offsets[++cached]=next(b,y);
                    auto by=offsets[t+1];
                    if (ax-x==by-y && a.substr(x,ax-x)==b.substr(y,by-y)) {
                        // Avoid splitting two unrelated edits on a stray space.
                        const bool space=a[x]==L' ';
                        if (!space || a.substr(ax,next(a,ax)-ax)==b.substr(by,next(b,by)-by)) {
                            end=x;stop=y;best=x-i+y-k;break;
                        }
                    }
                }
                x=ax;
            }
        }
        // Keep short kana conjugations together. Splitting at every
        // common glyph can leave an invalid verb after a partial edit.
        if (!out.empty()) {
            auto& last=out.back();
            auto prior=last.start+last.length;
            const auto between=a.substr(prior,i-prior);
            const auto removed=last.length ? a.substr(last.start,last.length) : a.substr(i,end-i);
            const auto added=last.length ? b.substr(k,stop-k) : View(last.text);
            // A short word move is a single correction. Accepting just
            // its insertion or deletion would duplicate or drop the word.
            const bool move=i>prior && i-prior<=48 &&
                ((last.length && last.text.empty() && i==end) || (!last.length && k==stop)) &&
                !trimmed(removed).empty() && trimmed(removed)==trimmed(added) &&
                between.find_first_of(L"\r\n\t.,;:!?、。！？，；：")==View::npos;
            if (move || (i>prior && i-prior<=2 && a[i-1]>=0x3040 && a[i-1]<=0x9fff &&
                between.find_first_of(L"、。！？「」『』・，")==View::npos)) {
                last.text+=a.substr(prior,i-prior);
                last.text+=b.substr(k,stop-k);
                last.length=end-last.start;
                i=end;k=stop;
                continue;
            }
        }
        out.push_back({i,end-i,Text(b.substr(k,stop-k)),{},style});
        i=end;k=stop;
    }
    return out;
}
bool safeReplacement(const Job& j,View output) {
    const auto a=j.request.action;
    const View input=j.original;
    if (output.empty() || output.size()>PassageLimit*2 || input==output) return false;
    if ((a==Action::review || a==Action::rewrite) && copiesNeighbor(j,output)) return false;
    for (const auto& term:j.keep)
        if (term.empty() || count(input,term)!=count(output,term) ||
            termCount(input,term)!=termCount(output,term)) return false;
    for (const auto& term:j.technicalTerms)
        if (term.empty() || termCount(input,term)!=termCount(output,term)) return false;
    if (!j.styles.empty()) {
        const auto before=lower(input),after=lower(output);
        for (const auto& e:j.styles) {
            if (e.key.empty()) continue;
            const auto key=lower(e.key);
            if (e.kind==StyleKind::avoid && count(after,key)>count(before,key)) return false;
            if (e.kind!=StyleKind::preserve && e.kind!=StyleKind::name) continue;
            if (e.kind==StyleKind::name && before==key && output==e.value) continue;
            if (termCount(before,key)!=termCount(after,key)) return false;
            // Style matching in prepare() is case insensitive. Preserve
            // the writer's exact casing for every occurrence in the span.
            size_t x=0,y=0;
            for (;;) {
                x=before.find(key,x);
                y=after.find(key,y);
                if (x==Text::npos || y==Text::npos) {
                    if (x!=y) return false;
                    break;
                }
                if (input.substr(x,key.size())!=output.substr(y,key.size())) return false;
                x+=key.size();y+=key.size();
            }
        }
    }
    if (!sameTokens(input,output,nextBreak)) return false;
    if (a==Action::math && mathDigits(input)!=mathDigits(output)) return false;
    if (a!=Action::math && !((a==Action::chinese || a==Action::reconsider) && j.options.zhuyin && !j.readings.phonetic.empty()) &&
        !sameTokens(input,output,nextNumber)) return false;
    constexpr View opening=L"\u0060{\"「『“",closing=L"\u0060}\"」』”";
    for (size_t i=0;i<input.size();) {
        auto pos=opening.find(input[i]);
        if (pos!=View::npos) {
            auto e=input.find(closing[pos],i+1);
            if (e!=View::npos) {
                auto phrase=input.substr(i,e+1-i);
                if (a==Action::typography && pos>=2) phrase=phrase.substr(1,phrase.size()-2);
                if (output.find(phrase)==View::npos) return false;
                i=e+1;continue;
            }
        }
        auto start=i;
        if (input.substr(i).starts_with(L"http") || input.substr(i).starts_with(L"www.")) {
            i=std::min(input.size(),input.find_first_of(L" \r\n\t",start));
            if (output.find(input.substr(start,i-start))==View::npos) return false;
            continue;
        }
        if (!alpha(input[i])) {++i;continue;}
        i=next(input,i);
        auto token=input.substr(start,i-start);
        if (token.size()>1 && token.substr(1).find_first_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ")!=View::npos &&
            output.find(token)==View::npos && a!=Action::english && a!=Action::japanese &&
            a!=Action::chinese && a!=Action::reconsider) return false;
    }
    if (a==Action::review || a==Action::rewrite || a==Action::replace || a==Action::typography) {
        auto before=lower(input),after=lower(output);
        for (auto term:{L"may",L"might",L"possibly",L"probably",L"perhaps",L"could",
            L"not",L"never",L"no",L"cannot",L"monday",L"tuesday",L"wednesday",L"thursday",
            L"friday",L"saturday",L"sunday",L"kg",L"km",L"cm",L"ml",L"mg",L"mph",L"mm"})
            if (wordCount(before,term)!=wordCount(after,term)) return false;
        for (auto term:{L"n't",L"可能",L"也许",L"也許",L"かもしれ",L"ません",L"ない",L"不",L"没",L"沒"})
            if (count(before,term)!=count(after,term)) return false;
    }
    return true;
}
} // namespace mori::assist
