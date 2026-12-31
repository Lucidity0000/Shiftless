#include "writing.h"
#include "words.h"
#include <windows.h>
#include <algorithm>

namespace mori {
namespace {
constexpr bool alpha(wchar_t c) {return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z');}
constexpr bool upper(wchar_t c) {return c>=L'A' && c<=L'Z';}
bool member(View values,View key) {
    if (key.empty()) return false;
    while (!values.empty()) {
        const auto split=values.find(L' ');
        if (values.substr(0,split)==key) return true;
        if (split==View::npos) break;
        values.remove_prefix(split+1);
    }
    return false;
}
Text capitalize(View src,Text out) {
    if (!src.empty() && upper(src.front()) && !out.empty() && out[0]>=L'a' && out[0]<=L'z')
        out[0]-=32;
    return out;
}
Text inflect(View base) {
    Text word(base);
    if (word.ends_with(L"y") && word.size()>1 && View(L"aeiou").find(word[word.size()-2])==View::npos)
        return word.substr(0,word.size()-1)+L"ies";
    if (word.ends_with(L"s")||word.ends_with(L"x")||word.ends_with(L"sh")||
        word.ends_with(L"ch")||word.ends_with(L"o")) return word+L"es";
    return word+L"s";
}
constexpr View modals=L"can could may might shall should will would must can't couldn't shouldn't wouldn't won't mustn't";
constexpr View pronouns=L"he she it i we you they";
bool auxiliary(View word) {
    return member(modals,word) || member(L"do does did don't doesn't didn't",word);
}
}
View agreementSubject(View last,View previous,View earlier) {
    if (!member(pronouns,last)) return last;
    // Questions invert the subject and auxiliary. Coordinated pronouns
    // require plural agreement, unlike "He left and I am here".
    if (auxiliary(previous) || member(L"has have had",previous)) return previous;
    if (previous==L"and" && member(pronouns,earlier)) return L"they";
    return last;
}
namespace {
Text agreement(View subject,View verb,bool explicitSubject) {
    const bool third=member(L"he she it this that everyone someone nobody everybody somebody anyone anybody",subject);
    const bool plural=member(L"we they you these those",subject);
    const bool first=subject==L"i";
    if (third || plural || first) {
        if (member(L"am is are",verb)) return third ? L"is" : first ? L"am" : L"are";
        if (member(L"has have",verb)) return third ? L"has" : L"have";
        if (member(L"do does",verb)) return third ? L"does" : L"do";
        if (member(L"don't doesn't dont doesnt",verb)) return third ? L"doesn't" : L"don't";
        if (member(L"was were",verb)) return plural ? L"were" : L"was";
    }
    const bool aux=auxiliary(subject);
    // "Can she ...?" and "She can ..." have a clear subject. In
    // "the can is empty" and "a will has ..." the same words are nouns.
    if (aux && explicitSubject) {
        if (verb==L"has") return L"have";
        if (verb==L"does") return L"do";
        if (member(modals,subject) && member(L"is am are",verb)) return L"be";
    }
    if (third || plural || first || aux) {
        constexpr View bases=L"go work eat run like write speak read play use try fly study learn know feel want need make take see walk watch say live look sleep love enjoy think understand travel teach finish move type help come fix start keep bring carry meet drink drive send arrive leave call listen wait reply return ask explain begin pass miss change build check open close plan decide discuss support develop save";
        View rest=bases;
        while (!rest.empty()) {
            auto split=rest.find(L' ');auto root=rest.substr(0,split);
            if (third && root==verb) return inflect(root);
            if (!third && verb.starts_with(root.substr(0,root.size()-1)) && inflect(root)==verb) return Text(root);
            if (split==View::npos) break;
            rest.remove_prefix(split+1);
        }
    }
    if (member(L"should could would might must",subject) && verb==L"of") return L"have";
    if (member(L"have has had",subject)) {
        constexpr words::Row past[]={{L"went",L"gone"},{L"did",L"done"},{L"ate",L"eaten"},
            {L"saw",L"seen"},{L"wrote",L"written"},{L"took",L"taken"},{L"spoke",L"spoken"},
            {L"broke",L"broken"},{L"chose",L"chosen"},{L"gave",L"given"},
            {L"drove",L"driven"},{L"drank",L"drunk"},{L"ran",L"run"},{L"came",L"come"},
            {L"forgot",L"forgotten"},{L"began",L"begun"},{L"fell",L"fallen"},{L"flew",L"flown"},
            {L"knew",L"known"},{L"grew",L"grown"},{L"threw",L"thrown"},{L"sang",L"sung"}};
        for (auto r:past) if (verb==r.key) return Text(r.value);
    }
    return {};
}
bool vowelSound(View key) {
    if (key.starts_with(L"honest") || key.starts_with(L"hour") || key.starts_with(L"honor") ||
        key.starts_with(L"heir")) return true;
    if (key.starts_with(L"univers") || key.starts_with(L"use") || key.starts_with(L"unit") ||
        key.starts_with(L"unique") || key.starts_with(L"union") || key.starts_with(L"uniform") ||
        key.starts_with(L"unicorn") || key.starts_with(L"unifi") || key.starts_with(L"unify") ||
        key.starts_with(L"euro") || key==L"one" || key==L"once" || key.starts_with(L"usual")) return false;
    return View(L"aeiou").find(key.front())!=View::npos;
}
Text proofread(View original,View after) {
    Text result;
    View last,previous,earlier,oldest;
    Text normalized=lower(original);
    const View fold=normalized;
    for (size_t i=0;i<original.size();) {
        if (!alpha(original[i])) {
            if (original[i]!=L' ') last=previous=earlier=oldest={};
            result+=original[i++];continue;
        }
        const auto start=i++;
        while (i<original.size() && (alpha(original[i]) ||
            (original[i]==L'\'' && i+1<original.size() && alpha(original[i+1])))) ++i;
        const auto raw=original.substr(start,i-start),key=fold.substr(start,i-start);
        if (key==last && member(L"the a an and or of to for in on is are with from it",key)) {
            if (!result.empty() && result.back()==L' ') result.pop_back();
            continue;
        }
        if ((last==L"a" || last==L"an") && key.size()>1 && result.size()>last.size() &&
            !upper(raw[1]) && result.back()==L' ') {
            size_t at=result.size()-last.size()-1;
            auto prior=View(result).substr(at,last.size());
            if (lower(prior)==last) result.replace(at,last.size(),capitalize(prior,vowelSound(key) ? L"an" : L"a"));
        }
        const bool adverb=member(L"really often always sometimes usually never also already ever still just",last);
        const auto subject=adverb ? agreementSubject(previous,earlier,oldest) : agreementSubject(last,previous,earlier);
        const auto preceding=adverb ? earlier : previous;
        // In "the items that were delivered", agreement belongs to the
        // antecedent. A relative pronoun is not a singular demonstrative.
        const bool relative=subject==L"that" && preceding.ends_with(L"s");
        const auto adjacent=adverb ? previous : last;
        const bool explicitSubject=member(pronouns,adjacent) || member(pronouns,preceding);
        Text change=relative ? Text{} : agreement(subject,key,explicitSubject);
        if (key==L"i") change=L"I";
        if (change.empty()) for (const auto& fix:words::fixes) if (fix.key==key) {change=fix.value;break;}
        if (change.empty() || (raw.size()>1 && upper(raw[1]))) result+=raw;
        else result+=capitalize(raw,change);
        oldest=earlier;earlier=previous;previous=last;last=key;
    }
    for (const auto& r:words::revisions) {
        size_t i=0;
        while ((i=result.find(r.key,i))!=Text::npos) {result.replace(i,r.key.size(),r.value);i+=r.value.size();}
    }
    // Match the noun as a whole. A bookcase or desk is not a book,
    // including when the selection cuts between 書 and 桌.
    for (size_t i=1;i+1<result.size();++i) {
        if (View(L"一二两兩三四五六七八九十几幾每这這那0123456789").find(result[i-1])==View::npos) continue;
        auto next=i+2<result.size() ? result[i+2] : after.empty() ? wchar_t{} : after.front();
        if (next && View(L" ，。、！？：；,.!?和给給了的").find(next)==View::npos) continue;
        const auto word=View(result).substr(i,2);
        if (word==L"张书" || word==L"張書" || word==L"个书" || word==L"個書") result[i]=L'本';
        if (word==L"只车") result[i]=L'辆';
        if (word==L"隻車") result[i]=L'輛';
        if (word==L"条猫") result[i]=L'只';
        if (word==L"條貓") result[i]=L'隻';
    }
    return result;
}
Text simplify(Text text) {
    constexpr words::Row rules[]={
        {L"in order to",L"to"},{L"at this point in time",L"now"},{L"due to the fact that",L"because"},
        {L"in the event that",L"if"},{L"for the purpose of",L"for"},{L"in spite of the fact that",L"although"},
        {L"at the present time",L"now"},{L"a large number of",L"many"},{L"prior to",L"before"},
        {L"utilize",L"use"},{L"as a result of",L"because of"},{L"make a decision",L"decide"},
        {L"has the ability to",L"can"},{L"reach out to",L"contact"},{L"please be advised that",L"please note that"},
        {L"することができます",L"できます"},{L"というふうに思います",L"と思います"},
        {L"在目前这个阶段",L"目前"},{L"由于这个原因",L"因此"},{L"在此之前",L"此前"}};
    auto fold=lower(text);
    for (auto r:rules) {
        size_t pos=0;
        while ((pos=fold.find(r.key,pos))!=View::npos) {
            size_t end=pos+r.key.size();
            if ((pos && alpha(fold[pos-1])) || (end<fold.size() && alpha(fold[end]))) {pos=end;continue;}
            text.replace(pos,r.key.size(),capitalize(View(text).substr(pos,r.key.size()),Text(r.value)));
            fold.replace(pos,r.key.size(),r.value);pos+=r.value.size();
        }
    }
    return text;
}
}
Text mapWidth(View text,bool wide) {
    if (text.empty()) return {};
    Text out(text.size()*2,L'\0');
    const auto n=LCMapStringEx(L"ja-JP",wide ? LCMAP_FULLWIDTH : LCMAP_HALFWIDTH,
        text.data(),int(text.size()),out.data(),int(out.size()),nullptr,nullptr,0);
    if (!n) return {};
    out.resize(n);
    return out;
}
bool technical(Context ctx) {
    auto line=ctx.left.substr(ctx.left.find_last_of(L"\r\n")+1);
    const auto word=line.substr(line.find_last_of(L" \t，。！？、")+1);
    if (word.starts_with(L"\\") && word.find_first_of(L"\\/:",1)==View::npos) return false;
    if (word.find_first_of(L"@/#_")!=View::npos || word.find(L":\\")!=View::npos ||
        word.find(L"::")!=View::npos || word.find(L'\\',1)!=View::npos ||
        word.find_first_of(L"0123456789")!=View::npos ||
        (word.find(L'.')!=View::npos && !word.ends_with(L"."))) return true;
    if (std::count(line.begin(),line.end(),wchar_t(96))%2) return true;
    if (line.find(L" = ")!=View::npos && line.find(L"// ")==View::npos &&
        line.find_first_of(L"⁰¹²³⁴⁵⁶⁷⁸⁹∫∏∑√±∞")==View::npos) return true;
    for (auto token:{L"-> ",L"::",L"==",L"&&",L"||",L"();",L"(){",L"://",L" => "})
        if (line.find(token)!=View::npos && line.find(L"// ")==View::npos) return true;
    for (auto prefix:{L"const ",L"import ",L"#include ",L"def ",L"function ",L"let ",L"var ",L"return ",L"git ",L"npm ",L"cmake ",L"PS ",L"$ "})
        if (line.starts_with(prefix)) return true;
    return !ctx.right.empty() && (alpha(ctx.right[0]) || View(L"0123456789_@/").find(ctx.right[0])!=View::npos);
}
Panel review(Context ctx,bool traditional,bool hongKong) {
    Panel p;p.stamp=ctx.stamp();p.intent=Intent::review;p.expanded=true;
    const bool selection=!ctx.selected.empty();
    auto raw=selection ? ctx.selected : ctx.left.substr(ctx.left.find_last_of(L"\r\n")+1);
    if (raw.empty() || raw.find_first_of(L"\n\r\t")!=View::npos ||
        raw.find_first_of(L"@/\\_=")!=View::npos || (!selection && raw.size()==LeftLimit)) return p;
    p.raw=raw;p.before=selection ? 0 : raw.size();
    const auto lang=script(raw);
    Text corrected=proofread(raw,ctx.right);
    if (traditional && lang==Language::chinese)
        corrected=mapChinese(corrected,true,hongKong,selection ? ctx.left : View{},ctx.right);
    p.offer(corrected,lang,Source::grammar,220);
    p.offer(simplify(corrected),lang,Source::synonym,180);
    return p;
}
}
