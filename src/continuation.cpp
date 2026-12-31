#include "assist_internal.h"
#include "model.h"
#include "ranker.h"
#include "writing.h"
#include <algorithm>

namespace mori::assist {
namespace {
constexpr View punctuation=L".,!?:;、，。！？；：…";
constexpr View closers=L")]}）】」』”’\"";
bool letter(wchar_t c) {return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z');}
bool digit(wchar_t c) {return c>=L'0' && c<=L'9';}
bool insideNumber(View text,size_t i) {
    return (text[i]==L'.' || text[i]==L',') && i && i+1<text.size() && digit(text[i-1]) && digit(text[i+1]);
}
bool wordPart(wchar_t c) {return letter(c) || digit(c) || c==L'_' || c==L'\'' || c==L'’';}
uint32_t scalar(View text,size_t i) {
    const auto c=text[i];
    if (c>=0xd800 && c<=0xdbff && i+1<text.size() && text[i+1]>=0xdc00 && text[i+1]<=0xdfff)
        return 0x10000+((c-0xd800)<<10)+(text[i+1]-0xdc00);
    return c;
}
bool attached(uint32_t c) {
    // Decomposed accents, kana voicing, variation selectors and emoji
    // modifiers must travel with the character they modify.
    return (c>=0x300 && c<=0x36f) || c==0x3099 || c==0x309a || c==0xff9e || c==0xff9f ||
        (c>=0xfe00 && c<=0xfe0f) || (c>=0xe0100 && c<=0xe01ef) ||
        (c>=0x1f3fb && c<=0x1f3ff) || c==0x20e3 || (c>=0xe0020 && c<=0xe007f);
}
size_t symbolEnd(View text,size_t pos) {
    auto regional=[](uint32_t c){return c>=0x1f1e6 && c<=0x1f1ff;};
    const auto first=scalar(text,pos);
    pos+=first>0xffff ? 2 : 1;
    if (regional(first) && pos<text.size() && regional(scalar(text,pos))) pos+=2;
    while (pos<text.size()) {
        auto c=scalar(text,pos);
        if (c==0x200d && pos+1<text.size()) c=scalar(text,++pos);
        else if (!attached(c)) break;
        pos+=c>0xffff ? 2 : 1;
    }
    return pos;
}
bool boundary(View text,size_t pos) {
    if (!pos || pos==text.size()) return true;
    if ((text[pos]>=0xdc00 && text[pos]<=0xdfff) || attached(scalar(text,pos)) ||
        text[pos]==0x200d || text[pos-1]==0x200d) return false;
    return !wordPart(text[pos-1]) || !wordPart(text[pos]);
}
View skipSpaces(View text) {
    while (text.starts_with(L' ')) text.remove_prefix(1);
    return text;
}
bool hasContent(View text) {
    return std::any_of(text.begin(),text.end(),[](wchar_t c) {
        return c>L' ' && punctuation.find(c)==View::npos && closers.find(c)==View::npos;
    });
}
bool stop(wchar_t c) {
    return punctuation.find(c)!=View::npos || closers.find(c)!=View::npos;
}
}

bool canInsertBefore(View right,bool afterSpace) {
    if (right.empty() || right.front()==L'\r' || right.front()==L'\n' || right.front()==L' ') return true;
    if (afterSpace && letter(right.front())) {
        // A caret just before a complete word can join a matching phrase.
        // An address, path or identifier is not such a word.
        size_t n=1;
        while (n<right.size() && letter(right[n])) ++n;
        if (n==right.size()) return true;
        return right[n]==L' ' || canInsertBefore(right.substr(n));
    }
    if (!stop(right.front())) return false;
    if (right.size()==1) return true;
    // Leave file extensions, host names, decimals and operators alone.
    const auto c=right[1];
    if (right.front()==L'.' && wordPart(c)) return false;
    if (right.front()==L',' && digit(c)) return false;
    if (right.front()==L':' && (c==L'/' || c==L'\\' || c==L':' || digit(c))) return false;
    return c!=L'=';
}

bool cjkJoin(View right) {
    auto cjk=[](wchar_t c) {return (c>=0x3041 && c<=0x30ff) || (c>=0x3400 && c<=0x9fff);};
    return right.size()>=2 && cjk(right.front()) && cjk(right[1]);
}

Text wordGap(const Lexicon& lex,const Preferences& history,Context ctx) {
    // Work only on an intact, lower-case token. Looking at either half in
    // isolation would also match addresses, code and already complete words.
    if (!ctx.allowed() || !ctx.selected.empty() || ctx.right.empty() ||
        ctx.right.front()<L'a' || ctx.right.front()>L'z') return {};
    constexpr View letters=L"abcdefghijklmnopqrstuvwxyz";
    const auto start=ctx.left.find_last_not_of(letters)+1;
    const auto stem=ctx.left.substr(start);
    if (stem.size()<3 || stem.size()>16 || (!start && ctx.position>ctx.left.size()+1) ||
        (start && View(L" \t\n\r(“\"").find(ctx.left[start-1])==View::npos)) return {};
    const auto tail=ctx.right.substr(0,ctx.right.find_first_not_of(letters));
    if (tail.size()<2 || tail.size()>15 || stem.size()+tail.size()<6 ||
        !canInsertBefore(ctx.right.substr(tail.size())) || technical({ctx.left,{},{}}) ||
        history.rejected(stem) || !lex.canExtendEnglish(stem)) return {};
    const auto raw=Text(stem).append(tail);
    if (lex.english(raw) || history.rejected(raw)) return {};
    Text insertion;
    for (const auto& ending:lex.englishEndings(stem)) {
        if (!ending.ends_with(tail) || ending.size()<=tail.size() || ending.size()>tail.size()+5) continue;
        // Ambiguous "ass|ance" could be assistance or assurance. Withhold
        // the suggestion rather than picking the first dictionary entry.
        if (!insertion.empty() || history.rejected(Text(stem)+ending) ||
            !fitsWordEnding(stem,ending,ctx.right.substr(tail.size()))) return {};
        const auto expected=contextualWord(ctx.left);
        if (!expected.empty() && expected!=Text(stem)+ending) return {};
        insertion=ending.substr(0,ending.size()-tail.size());
    }
    return insertion;
}

Text contextualWord(View left) {
    // A determiner supplies number for a small set of common count nouns.
    // Require a meaningful prefix and an exact word boundary on the cue.
    const auto split=left.rfind(L' ');
    if (split==View::npos || !split) return {};
    const auto stem=left.substr(split+1);
    if (stem.size()<4 || stem.size()>13) return {};
    constexpr View nouns[]={L"question",L"suggestion",L"recommendation",L"document",L"attachment",
                            L"message",L"appointment",L"invitation",L"comment",L"request",L"example"};
    for (auto noun:nouns) {
        if (stem.size()>noun.size() || !noun.starts_with(stem)) continue;
        const auto previous=left.substr(0,split);
        const auto cue=lower(previous.substr(previous.find_last_of(L" \t\r\n")+1));
        const bool vowel=View(L"aeiou").find(noun.front())!=View::npos;
        if ((cue==L"a" && vowel) || (cue==L"an" && !vowel)) return {};
        for (View singular:{L"a",L"an",L"one",L"another",L"each",L"every",L"single",L"this",L"that"})
            if (cue==singular && stem!=noun) return Text(noun);
        for (View plural:{L"any",L"some",L"many",L"few",L"several",L"both",L"these",L"those",L"two"})
            if (cue==plural) return Text(noun)+L's';
    }
    return {};
}

// Repeated sentence openings in the *current* paragraph are useful for
// parallel instructions. Never look across line breaks, repeat identifiers
// or interpolate a number. If prior endings disagree, abstain.
Text paragraphEnding(View left) {
    left=left.substr(left.find_last_of(L"\r\n\t")+1);
    if (left.size()<10) return {};
    constexpr View stops=L".!?。！？";
    const auto split=left.find_last_of(stops);
    if (split==View::npos || split+1>=left.size()) return {};
    const auto key=skipSpaces(left.substr(split+1));
    if (key.empty() || key.size()>64 || key.find_first_of(L"0123456789/@#_")!=View::npos) return {};
    // Require an introductory clause. Avoid filling in facts such as
    // "My password is " or "The delivery address is " from an earlier line.
    const auto keyEnd=key.find_last_not_of(L' ');
    if (keyEnd==View::npos || View(L",、，").find(key[keyEnd])==View::npos) return {};
    if (letter(key.front())) {
        if (!key.ends_with(L' ') || key.size()<7 || std::count(key.begin(),key.end(),L' ')<2) return {};
    } else if (key.size()<4 || key.front()<0x3040 || key.front()>0x9fff) return {};
    View agreed;
    while (left.size()>key.size()) {
        left=skipSpaces(left);
        const auto stop=left.find_first_of(stops);
        if (stop==View::npos) break;
        const auto sentence=left.substr(0,stop+1);
        left.remove_prefix(stop+1);
        if (!sentence.starts_with(key)) continue;
        const auto rest=sentence.substr(key.size());
        if (rest.size()<3 || rest.size()>64 || rest.find_first_of(L"0123456789/@#_\\=<>\u0060{}:\"「」")!=View::npos ||
            (!agreed.empty() && rest!=agreed)) return {};
        // A period followed immediately by a letter is often part of a URL.
        if (rest.ends_with(L'.') && !left.empty() && letter(left.front())) return {};
        // Credentials can be ordinary words, even in a repeated clause.
        if (credentialContext(sentence)) return {};
        agreed=rest;
    }
    return Text(agreed);
}

Text styledEnding(View left,Tone tone) {
    const auto tail=lower(left.substr(left.find_last_of(L"\r\n")+1));
    View source=tail;
    const bool space=source.ends_with(L' ');
    if (space) source.remove_suffix(1);
    const bool professional=tone==Tone::professional || tone==Tone::polite || tone==Tone::formal;
    const bool friendly=tone==Tone::friendly || tone==Tone::casual;
    const bool concise=tone==Tone::concise;
    if (!professional && !friendly && !concise) return {};
    auto ends=[&](View key) {
        return source.ends_with(key) && (source.size()==key.size() ||
            !letter(source[source.size()-key.size()-1]));
    };
    View result;
    if (ends(L"thank you.") || ends(L"thank you!") || ends(L"thanks!"))
        result=friendly ? L" Have a great day!" : concise ? L" Best wishes." : L" I look forward to your response.";
    else if (ends(L"if you have any questions,"))
        result=friendly ? L" just let me know!" : concise ? L" please ask." : L" please feel free to contact me.";
    else if (source.ends_with(L"谢谢。") || source.ends_with(L"谢谢！") || source.ends_with(L"謝謝！") || source.ends_with(L"謝謝。"))
        result=friendly ? L"祝你今天愉快！" : concise ? L"再见。" : L"期待您的回复。";
    else if (source.ends_with(L"ありがとう。") || source.ends_with(L"ありがとうございます。"))
        result=friendly ? L"またね！" : concise ? L"では、また。" : L"引き続きよろしくお願いいたします。";
    if (space && result.starts_with(L' ')) result.remove_prefix(1);
    return Text(result);
}

std::optional<Language> languageLabel(View label) {
    const auto key=lower(label);
    if (key==L"english" || key==L"英文" || key==L"英語" || key==L"英语") return Language::english;
    if (key==L"japanese" || key==L"日本語" || key==L"日文" || key==L"日语" || key==L"日語")
        return Language::japanese;
    if (key==L"chinese" || key==L"中文" || key==L"中国語" || key==L"漢語" || key==L"汉语")
        return Language::chinese;
    return {};
}
Continuations afterPunctuation(View left) {
    // Reusable clause openings and closings. Lower-ranked variants are for
    // the explicit chooser. Free-form contexts go to the worker.
    if (left.ends_with(L' ')) left.remove_suffix(1);
    if (left.size()<3 || punctuation.find(left.back())==View::npos) return {};
    const auto mark=left.back();
    left.remove_suffix(1);
    const bool sentence=View(L".!?。！？").find(mark)!=View::npos;
    const auto ends=[left](View cue) {
        if (cue.size()>left.size()) return false;
        const auto offset=left.size()-cue.size();
        if (offset && letter(cue.front()) && wordPart(left[offset-1])) return false;
        return std::equal(cue.begin(),cue.end(),left.begin()+offset,[](wchar_t a,wchar_t b) {
            return a==(b>=L'A' && b<=L'Z' ? b+32 : b);
        });
    };
    // In parallel multilingual copy the label names the language of the
    // next phrase. Supply a short equivalent only for an unambiguous source.
    if (mark==L':' || mark==L'：') {
        left=left.substr(0,left.find_last_not_of(L" \t")+1);
        auto colon=left.find_last_of(L" \t。！？.!?");
        const auto label=left.substr(colon+1);
        const auto prior=left.substr(0,colon+1);
        const auto last=prior.find_last_not_of(L" \t。！？.!?");
        if (last==View::npos) return {};
        if (const auto language=languageLabel(label)) {
            const auto source=lower(prior.substr(0,last+1));
            const bool english=*language==Language::english,japanese=*language==Language::japanese;
            constexpr struct Pair {View en,ja,zh,tw;} rows[]={
                {L"Thank you",L"ありがとうございます",L"谢谢",L"謝謝"},
                {L"Hello",L"こんにちは",L"你好",L"你好"},
                {L"Good morning",L"おはようございます",L"早上好",L"早安"},
                {L"See you tomorrow",L"また明日",L"明天见",L"明天見"},
                {L"Please confirm",L"ご確認ください",L"请确认",L"請確認"}
            };
            for (auto row:rows) {
                auto from=[&](View term) {
                    if (!source.ends_with(lower(term))) return false;
                    const auto p=source.size()-term.size();
                    return !p || View(L" :：。！？.!?").find(source[p-1])!=View::npos;
                };
                if ((english && from(row.en)) || (japanese && from(row.ja)) ||
                    (*language==Language::chinese && (from(row.zh) || from(row.tw)))) return {};
                if (from(row.en) || from(row.ja) || from(row.zh) || from(row.tw))
                    return {english ? row.en : japanese ? row.ja : row.zh,{},92};
            }
        }
    }
    if (sentence) {
        if (ends(L"thanks")) return {L" Have a great day!",L" I appreciate it.",84};
        if (ends(L"thank you") || ends(L"thanks for your help") || ends(L"thank you for your time"))
            return {L" I look forward to hearing from you.",L" Have a great day!",87};
        if (ends(L"let me know") || ends(L"please confirm"))
            return {L" Thank you!",L" Thanks for your help.",85};
        if (ends(L"the report is ready") || ends(L"the draft is ready"))
            return {L" Please let me know if you have any questions.",L" Please review it when you have time.",88};
        if (ends(L"谢谢") || ends(L"谢谢您的帮助") || ends(L"感谢您的帮助"))
            return {L"期待您的回复。",L"祝您一切顺利！",88};
        if (ends(L"你好")) return {L"很高兴认识你。",L"最近怎么样？",84};
        if (ends(L"您好")) return {L"很高兴认识您。",L"请问有什么可以帮您的吗？",84};
        if (ends(L"ありがとうございます") || ends(L"お世話になっております"))
            return {L"よろしくお願いいたします。",L"引き続きよろしくお願いいたします。",89};
        if (ends(L"初めまして")) return {L"よろしくお願いします。",L"どうぞよろしくお願いいたします。",87};
        if (ends(L"こんにちは")) return {L"よろしくお願いします。",L"お元気ですか？",83};
        if (ends(L"ありがとう")) return {L"またね！",L"また明日！",83};
    } else {
        if (ends(L"if you have any questions") || ends(L"if you need anything"))
            return {L" please let me know.",L" please don't hesitate to ask.",95};
        if (ends(L"thank you") || ends(L"thanks"))
            return {L" I appreciate your help.",L" and have a great day!",84};
        if (ends(L"if possible")) return {L" please let me know.",L" please confirm.",84};
        if (ends(L"如果您有任何问题") || ends(L"如有任何问题"))
            return {L"请随时告诉我。",L"请随时联系我。",95};
        if (ends(L"你好")) return {L"很高兴认识你！",L"请多指教。",90};
        if (ends(L"您好")) return {L"很高兴认识您！",L"请多指教。",90};
        if (ends(L"谢谢") || ends(L"感谢您的帮助")) return {L"期待您的回复。",L"祝您一切顺利！",85};
        if (ends(L"初めまして")) return {L"よろしくお願いします。",L"どうぞよろしくお願いいたします。",87};
        if (ends(L"こんにちは")) return {L"よろしくお願いします。",L"お元気ですか？",86};
        if (ends(L"よろしければ"))
            return {L"ご確認ください。",L"ご連絡ください。",87};
        if (ends(L"お忙しいところ恐れ入りますが") || ends(L"お手数ですが"))
            return {L"ご確認をお願いいたします。",L"よろしくお願いいたします。",92};
    }
    return {};
}

bool fitsWordEnding(View word,View suffix,View right) {
    if (suffix.empty() || !canInsertBefore(right)) return false;
    if (!right.starts_with(L' ')) return true;
    // Don't complete "any ques| questions" to "any questions questions".
    const auto following=skipSpaces(right);
    const size_t n=word.size()+suffix.size();
    if (following.size()<n || !boundary(following,n)) return true;
    const auto next=lower(following.substr(0,n));
    return !next.starts_with(word) || !next.ends_with(suffix);
}

bool fitFollowing(Text& value,View right,bool automatic) {
    right=right.substr(0,right.find_first_of(L"\r\n"));
    if (right.empty()) return hasContent(value);
    const bool joined=cjkJoin(right);
    if (automatic && !joined && !canInsertBefore(right,true)) return false;

    // Keep the writer's punctuation, including the style of a full stop
    // and closing quotes. Never consume any part of the document.
    auto following=skipSpaces(right);
    if (!following.empty()) {
        while (!value.empty() && (value.back()==L' ' || punctuation.find(value.back())!=View::npos))
            value.pop_back();
    }
    if (!hasContent(value)) return false;
    const auto proposal=lower(value),existing=lower(right);
    const auto start=skipSpaces(proposal),next=skipSpaces(existing);
    if (next.starts_with(start) || (!next.empty() && start.starts_with(next) && boundary(start,next.size())))
        return false;
    // A model can echo just the object of a following clause, for example
    // "the file" before an existing "me the file." Leave that clause alone.
    const auto clause=next.substr(0,next.find_first_of(punctuation));
    for (size_t i=clause.find(start);i!=View::npos;i=clause.find(start,i+1))
        if (i && clause[i-1]==L' ' && boundary(clause,i+start.size())) return false;

    // Compare at word boundaries, so "time" cannot eat the beginning of
    // "timeline". Match the longest overlap before considering a shorter one.
    bool overlap=false;
    for (size_t n=std::min(existing.size(),proposal.size());n;--n) {
        const auto cut=proposal.size()-n;
        // A single shared kana or Han character is too weak to infer a
        // phrase. A Latin word at the edge of the window may be cut short.
        if (automatic && ((joined && n<2) ||
            (n==RightLimit && wordPart(existing.back())))) continue;
        if (!proposal.ends_with(View(existing).substr(0,n)) || !boundary(proposal,cut) ||
            !boundary(existing,n) || !hasContent(View(existing).substr(0,n))) continue;
        value.resize(cut);
        overlap=true;
        break;
    }
    if (!hasContent(value)) return false;
    if (wordPart(value.back()) && wordPart(right.front())) return false;
    // Before existing prose, a prefix-only model has no evidence that an
    // unrelated clause would fit. Require an actual join for automatic use.
    return !automatic || following.empty() || stop(following.front()) || overlap;
}

Text matchingEnding(View prefix,View right) {
    // The left context alone can favor "me the details" when "the file"
    // follows the caret. Only offer a unique matching insertion. Return
    // the raw ending so all providers go through the same final checks.
    if (right.empty() || skipSpaces(right).empty() || stop(skipSpaces(right).front())) return {};
    Text insertion;
    View raw;
    for (auto ending:model::knownEndings(prefix)) {
        Text candidate(ending);
        if (!fitFollowing(candidate,right,true)) continue;
        if (!insertion.empty() && candidate!=insertion) return {};
        insertion=std::move(candidate);
        raw=ending;
    }
    return Text(raw);
}

Text firstWord(View text) {
    // A leading separator belongs with the word it introduces. Take one
    // unspaced character at a time, including its marks or joined emoji.
    auto i=text.find_first_not_of(L" \t，、,");
    if (i==View::npos) i=text.find_first_not_of(L" \t");
    if (i==View::npos) return {};
    for (size_t n=i;n<text.size();++n) {
        const auto c=text[n];
        if (insideNumber(text,n)) continue;
        if (n==i && n+1<text.size() && (text[n+1]==0xfe0f || text[n+1]==0x20e3))
            return Text(text.substr(0,symbolEnd(text,n)));
        if (c>=0x3000 || (c>=0x2600 && c<=0x27bf) ||
            View(L" \t\n\r,.!?;:，。！？、").find(c)!=View::npos)
            return Text(text.substr(0,n==i ? symbolEnd(text,n) : n));
    }
    return Text(text);
}
Text firstPhrase(View text) {
    const auto begin=text.find_first_not_of(L" \t，、,");
    if (begin==View::npos) return {};
    for (size_t i=begin;i<text.size();++i) {
        if (View(L"。！？、，,.!?;；\n\r").find(text[i])==View::npos) continue;
        if (insideNumber(text,i)) continue;
        return Text(text.substr(0,symbolEnd(text,i)));
    }
    return Text(text);
}

Text portion(const Job& job,View continuation,Portion part) {
    if (part==Portion::full) return Text(continuation);
    if (!job.wordInsertion.empty() && continuation==job.wordInsertion) return job.wordInsertion;
    auto value=part==Portion::word ? firstWord(continuation) : firstPhrase(continuation);
    if (value.empty()) return {};
    // A shortened preview can meet a different word on the right. Keep
    // the separating space in "hearing |from you" when taking one word.
    if (!job.right.empty() && wordPart(value.back()) && wordPart(job.right.front())) {
        if (!continuation.substr(value.size()).starts_with(L' ')) return {};
        value+=L' ';
    }
    if (!permitsContinuation(job.original,value,job.right,job.styles)) return {};
    return value;
}

bool compactCompletion(const Job& j) {
    const auto& r=j.request;
    return r.action==Action::complete && r.tone==Tone::neutral && !r.version && r.instruction.empty() &&
        j.styles.empty() && j.left.empty() &&
        j.original.size()<=(j.options.assist.paragraph ? LeftLimit : ReadingLimit) &&
        (canInsertBefore(j.right,j.original.ends_with(L' ')) || cjkJoin(j.right));
}

bool prepareEnding(const Job& j,Text& value,bool requireJoin) {
    if (value.empty() || j.original.empty() || !j.keep.empty()) return false;
    // A short prefix such as "go" can also begin a new word like "good".
    if (j.original.size()>=2 && value.starts_with(j.original) && boundary(value,j.original.size()))
        value.erase(0,j.original.size());
    if (value.empty() || value.size()>256 || std::any_of(value.begin(),value.end(),
            [](wchar_t c){return c<32 || c==0x7f || c==0x2028 || c==0x2029;})) return false;
    if (j.options.traditional && continuationLanguage(j.original)==Language::chinese)
        value=traditionalEnding(value,j.options.hongKong,j.original);
    if (j.original.back()==L' ') value.erase(0,value.find_first_not_of(L' '));
    else if (!value.empty() && letter(value.front())) value.insert(value.begin(),L' ');
    return fitFollowing(value,j.right,requireJoin) && permitsContinuation(j.original,value,j.right,j.styles);
}
} // namespace mori::assist
