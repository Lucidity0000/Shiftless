#include "proofread.h"
#include "assist_internal.h"
#include "words.h"
#include "writing.h"
#include <algorithm>

namespace mori::assist {
namespace {
bool upper(wchar_t c) {return c>=L'A' && c<=L'Z';}
bool alpha(wchar_t c) {return upper(c) || (c>=L'a' && c<=L'z');}
bool wordPart(wchar_t c) {return alpha(c) || c==L'\'' || c==L'_' || (c>=L'0' && c<=L'9');}
bool asian(wchar_t c) {return (c>=0x3040 && c<=0x30ff) || (c>=0x3400 && c<=0x9fff);}
bool contains(View s,std::initializer_list<View> terms) {
    return std::any_of(terms.begin(),terms.end(),[&](View term){return s.find(term)!=View::npos;});
}
View tail(View s,size_t n) {return s.substr(s.size()-std::min(s.size(),n));}
struct WordCue {View stem,lead;};
constexpr WordCue cues[]={
    {L"ques",L"ask a "},{L"ques",L"ask you a "},{L"ques",L"ask me a "},{L"ques",L"have a "},
    {L"ques",L"have any "},{L"ques",L"have several "},{L"ques",L"have some "},{L"ques",L"answer any "},
    {L"attachm",L"send an "},{L"attachm",L"as an "},{L"appointm",L"schedule an "},
    {L"appointm",L"book an "},{L"docum",L"open a "},{L"docum",L"save a "},
    {L"suggesti",L"make a "},{L"suggesti",L"have any "}
};

// A real-word confusion needs stronger evidence than a spelling error.
// The cues can straddle a selection boundary, but the changed token cannot.
void disambiguate(Text& text,View before,View after) {
    constexpr struct Usage { View token,prior,next,preferred; } rules[]={
        {L"effect",L"will ",L" the outcome",L"affect"},
        {L"effect",L"may ",L" the result",L"affect"},
        {L"effect",L"will ",L" your",L"affect"},
        {L"affect",L"the ",L" of the change",L"effect"},
        {L"affect",L"side ",{},L"effect"},
        {L"loose",L"to ",L" weight",L"lose"},
        {L"loose",L"don't ",L" your",L"lose"},
        {L"lose",L"a ",L" connection",L"loose"},
        {L"weather",L"know ",L" or not",L"whether"},
        {L"weather",L"decide ",L" to",L"whether"},
        {L"except",L"please ",L" my apologies",L"accept"},
        {L"accept",L"everyone ",L" me",L"except"},
        {L"there",{},L" own",L"their"},
        {L"their",{},L" is a",L"there"},
        {L"your",{},L" welcome",L"you're"},
        {L"right",L"please ",L" down",L"write"},
        {L"stationary",L"office ",L" supplies",L"stationery"},
        {L"principal",L"agree in ",{},L"principle"},
        {L"compliment",L"a perfect ",L" to",L"complement"}
    };
    auto joined=Text(before)+lower(text)+Text(after);
    for (const auto& rule:rules) {
        for (size_t pos=before.size();(pos=joined.find(rule.token,pos))!=Text::npos;) {
            const auto end=pos+rule.token.size();
            if (end>before.size()+text.size()) break;
            const auto left=View(joined).substr(0,pos),right=View(joined).substr(end);
            const auto raw=View(text).substr(pos-before.size(),rule.token.size());
            if (!left.ends_with(rule.prior) || !right.starts_with(rule.next) ||
                (left.size()>rule.prior.size() && wordPart(left[left.size()-rule.prior.size()-1])) ||
                (right.size()>rule.next.size() && wordPart(right[rule.next.size()])) ||
                std::any_of(raw.begin()+1,raw.end(),upper)) {pos=end;continue;}
            if (rule.token==L"your") {
                // "We appreciate your welcome" is already correct.
                const auto last=left.find_last_not_of(L' ');
                if ((last!=View::npos && View(L".!?").find(left[last])==View::npos) ||
                    (right.size()>rule.next.size() && View(L".!?").find(right[rule.next.size()])==View::npos))
                    {pos=end;continue;}
            }
            const auto capital=upper(raw.front());
            text.replace(pos-before.size(),rule.token.size(),rule.preferred);
            if (capital) text[pos-before.size()]-=32;
            joined.replace(pos,rule.token.size(),rule.preferred);
            pos+=rule.preferred.size();
        }
    }
}

void agreement(Text& text,Text& folded) {
    // Match an initial quantifier, then only the main predicate. A lone
    // verb after a relative pronoun can agree with a nearer subject, as in
    // "The list of applications that are installed". Leave that verb alone.
    for (size_t start=0;start<folded.size();) {
        auto end=std::min(folded.size(),folded.find_first_of(L".?!;。！？；",start));
        auto sentence=View(folded).substr(start,end-start);
        const auto offset=sentence.find_first_not_of(L' ');
        if (offset==View::npos) {start=end+1;continue;}
        sentence.remove_prefix(offset);
        const auto starts=[&](std::initializer_list<View> cues) {
            return std::any_of(cues.begin(),cues.end(),[&](View cue){return sentence.starts_with(cue);});
        };
        const bool singular=starts({L"the list of ",L"the number of ",L"each of ",L"one of ",L"the collection of ",
            L"the quality of ",L"the cost of ",L"the price of ",L"the set of ",L"every one of "});
        const bool plural=starts({L"a number of ",L"both of ",L"several of ",L"many of ",L"these two "});
        if (!singular && !plural) {start=end+1;continue;}
        constexpr words::Row verbs[]={{L" is ",L" are "},{L" was ",L" were "},{L" has ",L" have "}};
        size_t count=0,at=View::npos;
        View from,to;
        for (auto [one,many]:verbs) {
            for (auto verb:{one,many}) {
                for (auto i=sentence.find(verb);i!=View::npos;i=sentence.find(verb,i+1)) {
                    ++count;
                    if (at!=View::npos && i<=at) continue;
                    at=i;from=verb;to=singular ? one : many;
                }
            }
        }
        const auto subject=sentence.substr(0,at==View::npos ? at : at+1);
        const bool relative=contains(subject,{L" that ",L" which ",L" who "});
        if (count==(relative ? 2u : 1u) && from!=to &&
            !contains(subject,{L",",L" and ",L" or ",L" but ",L" because ",L" when ",L" if "}) &&
            text.compare(start+offset+at,from.size(),from)==0) {
            text.replace(start+offset+at,from.size(),to);
            folded.replace(start+offset+at,from.size(),to);
            end=end-from.size()+to.size();
        }
        start=end+1;
    }
}

// Match whole expressions, not arbitrary substrings of names or words
// ("meat meal", "sweetmeat", "MeatMe"). A selected word may borrow cues
// from either side but the replacement must fit entirely in the target.
void english(Text& text,View left,View right) {
    constexpr words::Row phrases[]={
        {L"meat me",L"meet me"},{L"meat us",L"meet us"},
        {L"hear form you",L"hear from you"},{L"hearing form you",L"hearing from you"},
        {L"look forward hearing",L"look forward to hearing"},
        {L"looking forward hearing",L"looking forward to hearing"},
        {L"look forward to hear from",L"look forward to hearing from"},
        {L"i going to",L"I am going to"},{L"we going to",L"we are going to"},
        {L"could please you",L"could you please"},{L"can please you",L"can you please"},
        {L"thankyou",L"thank you"},{L"thank youfor",L"thank you for"},
        {L"pleaselet",L"please let"},{L"pleasesend",L"please send"},
        {L"let meknow",L"let me know"},{L"aswell",L"as well"},
        {L"to morrow",L"tomorrow"},
        {L"re ceive",L"receive"},{L"ques tions",L"questions"},{L"ques tion",L"question"}
    };
    const auto before=lower(tail(left,LeftLimit)),after=lower(right.substr(0,RightLimit));
    disambiguate(text,before,after);
    auto folded=lower(text);
    if (folded==L"meat" && (before.empty() || !wordPart(before.back())) &&
        (after.starts_with(L" me") || after.starts_with(L" us")) &&
        (after.size()==3 || !wordPart(after[3])) && (text==L"meat" || text==L"Meat")) {
        text[2]=L'e';
        return;
    }
    for (auto [key,value]:phrases) {
        for (size_t at=0;(at=folded.find(key,at))!=Text::npos;) {
            const size_t end=at+key.size();
            const auto prev=at ? text[at-1] : before.empty() ? 0 : before.back();
            const auto next=end<text.size() ? text[end] : after.empty() ? 0 : after.front();
            if (wordPart(prev) || wordPart(next) ||
                View(text).substr(at+1,key.size()-1).find_first_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ")!=View::npos) {
                at=end;
                continue;
            }
            const bool initial=upper(text[at]);
            text.replace(at,key.size(),value);
            if (initial && !upper(text[at])) text[at]-=32;
            folded.replace(at,key.size(),lower(value));
            at+=value.size();
        }
    }
    agreement(text,folded);
    // Capitalize known sentence openings only in complete sentences. A
    // selected fragment or an unfamiliar lowercase name stays literal.
    for (size_t start=0;start<text.size();) {
        const auto end=text.find_first_of(L".?!。！？",start);
        if (end==Text::npos) break;
        const auto leftEdge=start ? View(text).substr(0,start) : View(before);
        const auto prev=leftEdge.find_last_not_of(L' ');
        const auto first=text.find_first_not_of(L' ',start);
        if (first<end && (prev==View::npos || View(L".?!。！？").find(leftEdge[prev])!=View::npos)) {
            auto line=View(text).substr(first,end-first);
            for (View opening:{L"please ",L"we ",L"he ",L"she ",L"they ",L"could you ",L"can you ",L"thank you "})
                if (line.starts_with(opening)) {text[first]-=32;break;}
        }
        start=end+1;
    }
    for (size_t i=0;i<text.size();) {
        if (!alpha(text[i])) {++i;continue;}
        size_t end=i+1;
        while (end<text.size() && alpha(text[end])) ++end;
        if (end-i>=4 && (!i || text[i-1]==L' ') && (end==text.size() ? after.empty() || !wordPart(after.front()) :
            View(L" .,;:!?").find(text[end])!=View::npos)) {
            auto head=View(text).substr(0,end);
            Text joined;
            if (!before.empty() && end<LeftLimit) {joined=before+Text(head);head=joined;}
            if (auto full=trustedWord(head)) {
                text.replace(i,end-i,*full);
                end=i+full->size();
            }
        }
        i=end;
    }
}

// A committed homophone needs a stronger signal than a candidate being
// ordered during typing. Limit the cues to nearby text on the same line,
// including a following sentence if the caller authorized one.
void reconvert(Text& text,View left,View right,const Options& options) {
    const auto prefix=tail(left,24);
    const Text context=Text(prefix)+text+Text(right.substr(0,24));
    for (size_t i=0;i<text.size();++i) {
        const auto rest=View(text).substr(i);
        const size_t at=prefix.size()+i;
        const auto before=tail(View(context).substr(0,at),24);
        if (rest.front()==L'橋' || rest.front()==L'箸') {
            const auto after=View(context).substr(at+1,24);
            if (!after.starts_with(L'を') && !after.starts_with(L'で') && !after.starts_with(L'が') &&
                !after.starts_with(L'。') && !after.starts_with(L'は')) continue;
            const bool river=contains(before,{L"川に架か",L"川の",L"川を渡"}) ||
                after.starts_with(L"を渡") || after.starts_with(L"で川を渡") || after.starts_with(L"が架か");
            const bool meal=(after.starts_with(L"で") || after.starts_with(L"を使") ||
                after.starts_with(L"を持") || after.starts_with(L"を取") || after.starts_with(L"を買")) &&
                contains(after,{L"麺",L"寿司",L"ラーメン",L"ご飯"}) &&
                contains(after,{L"食べ",L"つか",L"掴",L"挟"});
            if (river!=meal) text[i]=river ? L'橋' : L'箸';
        }
        if (rest.size()<2) continue;
        const auto after=View(context).substr(at+2,24);
        if (rest.starts_with(L"機会") && (after.starts_with(L"を操作") ||
            after.starts_with(L"を修理") || after.starts_with(L"が故障"))) text[i+1]=L'械';
        if (rest.starts_with(L"機械") && (after.starts_with(L"を逃") ||
            after.starts_with(L"に恵まれ") || after.starts_with(L"を活か"))) text[i+1]=L'会';
        if (rest.starts_with(L"理髮") || rest.starts_with(L"理发") || rest.starts_with(L"立法")) {
            const bool salon=contains(before,{L"髮廊",L"发廊",L"剪頭髮",L"剪头发"}) ||
                contains(after,{L"剪頭髮",L"剪头发",L"理髮師",L"理发师",L"髮型師",L"发型师"});
            const bool law=(contains(before,{L"議會",L"议会",L"國會",L"国会"}) &&
                contains(before,{L"通過",L"通过",L"推動",L"推动",L"討論",L"讨论",L"審議",L"审议"})) ||
                (contains(after,{L"議會",L"议会",L"國會",L"国会"}) && contains(after,{L"法案",L"表決",L"表决"}));
            if (law==salon || after.starts_with(L"店") || after.starts_with(L"師") ||
                after.starts_with(L"师") || after.starts_with(L"院")) continue;
            if (salon && rest.starts_with(L"立法")) text.replace(i,2,options.traditional ? L"理髮" : L"理发");
            else if (law && !rest.starts_with(L"立法")) text.replace(i,2,L"立法");
            continue;
        }
        if (rest.starts_with(L"權力") || rest.starts_with(L"权力") ||
            rest.starts_with(L"權利") || rest.starts_with(L"权利")) {
            const bool rights=before.ends_with(L"基本") || before.ends_with(L"合法") ||
                contains(after,{L"投票權",L"投票权",L"言論自由",L"言论自由"});
            const bool power=before.ends_with(L"濫用") || before.ends_with(L"滥用") ||
                after.starts_with(L"鬥爭") || after.starts_with(L"斗争");
            if (rights!=power) text[i+1]=rights ? L'利' : L'力';
        }
    }
}
void asianGrammar(Text& text,View right) {
    constexpr words::Row phrases[]={
        {L"行くます",L"行きます"},{L"行くました",L"行きました"},
        {L"食べるます",L"食べます"},{L"食べるました",L"食べました"},
        {L"しましたです",L"しました"},{L"ますた。",L"ました。"},
        {L"書くました",L"書きました"},{L"読みますです",L"読みます"},
        {L"寫的很好",L"寫得很好"},{L"說的很好",L"說得很好"},
        {L"跑的很慢",L"跑得很慢"},{L"唱的很好",L"唱得很好"},
        {L"請在說一次",L"請再說一次"},{L"请在说一次",L"请再说一次"},
        {L"請在試一次",L"請再試一次"},{L"请在试一次",L"请再试一次"},
        {L"因該",L"應該"},{L"因该",L"应该"},{L"我以經",L"我已經"},{L"我以经",L"我已经"}
    };
    for (auto [key,value]:phrases)
        for (size_t at=0;(at=text.find(key,at))!=Text::npos;at+=value.size())
            text.replace(at,key.size(),value);
    // Distinguish a location from a destination (学校に勉強しに行く)
    // and an activity from a different verb, such as 働きかける.
    for (size_t at=0;(at=text.find(L'に',at))!=Text::npos;++at) {
        const auto place=View(text).substr(0,at);
        auto activity=View(text).substr(at+1);
        Text joined;
        if (activity.size()<4 && !right.empty()) {
            joined=Text(activity)+Text(right.substr(0,4-activity.size()));
            activity=joined;
        }
        if ((place.ends_with(L"学校") || place.ends_with(L"教室") || place.ends_with(L"図書館")) &&
            activity.starts_with(L"勉強") && !activity.starts_with(L"勉強しに") && !activity.starts_with(L"勉強に"))
            text[at]=L'で';
        if (place.ends_with(L"会社") && (activity.starts_with(L"働きま") || activity.starts_with(L"働いて")))
            text[at]=L'で';
    }
    // Correct the order of a time adverb and 去 only for a known
    // destination, never for a relative clause like 我去昨天開會的地方.
    auto next=[&](size_t i){return i<text.size() ? text[i] : right.empty() ? wchar_t{} : right.front();};
    for (size_t at=1;(at=text.find(L'去',at))!=Text::npos;++at) {
        if (View(L"我你他她").find(text[at-1])==View::npos || at+5>text.size()) continue;
        const auto when=View(text).substr(at+1,2),where=View(text).substr(at+3,2);
        if ((when==L"昨天" || when==L"今天" || when==L"明天") &&
            (where==L"学校" || where==L"學校" || where==L"公司" || where==L"上班" ||
             where==L"上課" || where==L"上课") &&
            (!next(at+5) || View(L"。！？，；,.!?").find(next(at+5))!=View::npos))
            std::rotate(text.begin()+at,text.begin()+at+1,text.begin()+at+3);
    }
    constexpr View quantities=L"一二三四五六七八九十百千兩两幾几這这那每0123456789";
    for (size_t i=1;i+1<text.size();++i) {
        if (quantities.find(text[i-1])==View::npos || View(L"张張个個").find(text[i])==View::npos) continue;
        if ((text[i+1]==L'書' || text[i+1]==L'书') && (!next(i+2) || alpha(next(i+2)) ||
            View(L" 。，、！？：；,.!?和給给的了").find(next(i+2))!=View::npos)) text[i]=L'本';
    }
}
Text spacing(View input,bool mixed,bool japanese) {
    Text out;
    out.reserve(input.size());
    for (size_t i=0;i<input.size();++i) {
        auto c=input[i];
        const wchar_t prev=out.empty() ? 0 : out.back();
        const wchar_t next=i+1<input.size() ? input[i+1] : 0;
        if (c==L' ' && (alpha(prev) || asian(prev)) && View(L",.;:!?，。！？；：、").find(next)!=View::npos)
            continue;
        if (c==L' ' && prev==L' ' && out.size()>1 && alpha(out[out.size()-2]) && alpha(next)) continue;
        if (asian(prev)) {
            if (c==L',') c=japanese ? L'、' : L'，';
            else if (c==L'.' && !wordPart(next) && next!=L'.') c=L'。';
            else if (View(L":;!?").find(c)!=View::npos) c+=0xfee0;
        }
        if ((mixed && ((alpha(prev) && asian(c)) || (asian(prev) && alpha(c)))) ||
            (alpha(c) && View(L",;").find(prev)!=View::npos && i>1 && alpha(input[i-2]))) out+=L' ';
        out+=c;
    }
    return out;
}
}
std::optional<Text> trustedWord(View left) {
    left=tail(left,LeftLimit);
    left=left.substr(left.find_last_of(L"\r\n\t")+1);
    const auto word=left.substr(left.rfind(L' ')+1);
    if (word.size()<4 || word.size()>10 || word==L"quest") return {};
    const auto before=left.substr(0,left.size()-word.size());
    for (auto [stem,cue]:cues) {
        if (!word.starts_with(stem) || before.size()<cue.size()) continue;
        if (before.size()>cue.size() && wordPart(before[before.size()-cue.size()-1])) continue;
        if (lower(tail(before,cue.size()))!=cue || technical({left,{},{}})) continue;
        auto full=contextualWord(left);
        if (!full.empty() && full!=Text(word)+L's') return full;
    }
    return {};
}
Text proofreadLine(const Job& job,Text line,View left,View right) {
    left=left.substr(left.find_last_of(L"\r\n\t")+1);
    right=right.substr(0,right.find_first_of(L"\r\n\t"));
    const bool cjk=std::any_of(line.begin(),line.end(),asian);
    if (std::any_of(line.begin(),line.end(),alpha)) english(line,left,right);
    if (cjk) {
        reconvert(line,left,right,job.options);
        asianGrammar(line,right);
    }
    const bool japanese=cjk && std::any_of(line.begin(),line.end(),[](wchar_t c){return c>=0x3040 && c<=0x30ff;});
    if (job.options.traditional && !japanese && script(line)==Language::chinese)
        line=mapChinese(line,true,job.options.hongKong,left,right);
    return spacing(line,job.options.spacing,japanese);
}

Text consistentStyle(const Job& job,Text text,Tone tone) {
    // Never normalize code or quoted speech. Keep a single grammar-only
    // alternative available even when a terminology change is also possible.
    if (text.find_first_of(L"\u0060\"「」『』“”@/\\_={}")!=Text::npos) return text;
    auto termAt=[&](View key,size_t begin=0) {
        for (auto i=text.find(key,begin);i!=Text::npos;i=text.find(key,i+1)) {
            if (i && wordPart(key.front()) && wordPart(text[i-1])) continue;
            const auto end=i+key.size();
            if (end<text.size() && wordPart(key.back()) && wordPart(text[end])) continue;
            // サーバ is a variant of サーバー, not a separate occurrence
            // in サーバー or the first part of サーバールーム.
            if (end<text.size() && key.back()>=0x30a0 && key.back()<=0x30ff &&
                text[end]>=0x30a0 && text[end]<=0x30ff) continue;
            return i;
        }
        return Text::npos;
    };
    auto unify=[&](View old,View preferred) {
        for (auto i=termAt(old);i!=Text::npos;i=termAt(old,i+preferred.size())) {
            if (text.size()-old.size()+preferred.size()>PassageLimit*2) return;
            text.replace(i,old.size(),preferred);
        }
    };
    constexpr words::Row variants[]={
        {L"email",L"e-mail"},{L"website",L"web site"},{L"color",L"colour"},{L"behavior",L"behaviour"},
        {L"organization",L"organisation"},{L"customize",L"customise"},{L"analyze",L"analyse"},
        {L"サーバー",L"サーバ"},{L"ユーザー",L"ユーザ"},{L"コンピューター",L"コンピュータ"},
        {L"ソフトウェア",L"ソフトウエア"},{L"軟體",L"軟件"},{L"硬體",L"硬件"},{L"網路",L"網絡"}
    };
    for (auto [a,b]:variants) {
        const auto first=termAt(a),second=termAt(b);
        if (first==Text::npos || second==Text::npos) continue;
        if (first<second) unify(b,a);
        else unify(a,b);
    }
    if (job.request.instruction.empty()) {
        // Apply the highest-priority spelling last so an ordinary variant
        // cannot undo a pinned preference in the opposite direction.
        for (bool pinned:{false,true}) for (const auto& entry:job.styles)
            if (entry.pinned==pinned && entry.kind==StyleKind::variant && !entry.key.empty() && !entry.value.empty())
                unify(entry.key,entry.value);
    }
    // Match complete sentence endings, longest first. Limit transformations
    // to known verbs, retaining tense and leaving ambiguous endings intact.
    constexpr words::Row verbs[]={
        {L"しました",L"した"},{L"します",L"する"},{L"しています",L"している"},
        {L"行きます",L"行く"},{L"行きました",L"行った"},{L"来ます",L"来る"},{L"来ました",L"来た"},
        {L"食べます",L"食べる"},{L"食べました",L"食べた"},{L"見ます",L"見る"},{L"見ました",L"見た"},
        {L"読みます",L"読む"},{L"読みました",L"読んだ"},{L"書きます",L"書く"},{L"書きました",L"書いた"},
        {L"送ります",L"送る"},{L"送りました",L"送った"},{L"思います",L"思う"},{L"思いました",L"思った"},
        {L"あります",L"ある"},{L"ありました",L"あった"},{L"できます",L"できる"},
        {L"予定です",L"予定だ"},{L"必要です",L"必要だ"},{L"大丈夫です",L"大丈夫だ"},
        {L"好きです",L"好きだ"},{L"元気です",L"元気だ"},{L"学生です",L"学生だ"}
    };
    std::optional<bool> polite;
    if (tone==Tone::professional || tone==Tone::formal || tone==Tone::polite) polite=true;
    if (tone==Tone::casual || tone==Tone::friendly) polite=false;
    for (size_t start=0;start<text.size();) {
        auto end=std::min(text.size(),text.find_first_of(L"。！？\r\n",start));
        const auto sentence=View(text).substr(start,end-start);
        if (!polite && (sentence.ends_with(L"ます") || sentence.ends_with(L"です") ||
            sentence.ends_with(L"ました") || sentence.ends_with(L"でした"))) polite=true;
        for (auto [formal,plain]:verbs) {
            const bool isFormal=sentence.ends_with(formal);
            if (!isFormal && (!sentence.ends_with(plain) || sentence.ends_with(L"ました") ||
                sentence.ends_with(L"でした"))) continue;
            // The kana at the end of あした are not a conjugated verb.
            if (!isFormal && plain==L"した" && sentence.size()>plain.size()) {
                const auto prior=sentence[sentence.size()-plain.size()-1];
                if (prior>=0x3040 && prior<=0x309f && prior!=L'を' && prior!=L'に') continue;
            }
            if (!polite) polite=isFormal;
            if (*polite!=isFormal) {
                auto source=isFormal ? formal : plain,target=isFormal ? plain : formal;
                text.replace(end-source.size(),source.size(),target);
                end=end-source.size()+target.size();
            }
            break;
        }
        start=end+1;
    }
    return text;
}
}
