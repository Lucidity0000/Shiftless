#include "voice.h"
#include "writing.h"
#include <algorithm>

namespace mori::voice {
namespace {
constexpr size_t maxTranscript=4096;
constexpr View stops=L".?!。？！", spaces=L" \u3000";
// This noncharacter is rejected in every input, including alias values.
constexpr wchar_t aliasMarker=0xffff;
bool uppercase(wchar_t c) {return c>=L'A' && c<=L'Z';}
bool lowercase(wchar_t c) {return c>=L'a' && c<=L'z';}
bool letter(wchar_t c) {return uppercase(c) || lowercase(c);}
bool latin(wchar_t c) {
    return letter(c) || (c>=0xc0 && c<=0x24f && c!=0xd7 && c!=0xf7) || (c>=0x1e00 && c<=0x1eff);
}
bool digit(wchar_t c) {return c>=L'0' && c<=L'9';}
bool han(wchar_t c) {return (c>=0x3400 && c<=0x9fff) || (c>=0xf900 && c<=0xfaff);}
bool kana(wchar_t c) {return (c>=0x3040 && c<=0x30ff) || (c>=0xff66 && c<=0xff9f);}
bool asian(wchar_t c) {return han(c) || kana(c);}
wchar_t first(View s) {return s.empty() ? 0 : s.front();}
wchar_t last(View s) {return s.empty() ? 0 : s.back();}
void capitalize(Text& s) {if (lowercase(first(s))) s[0]-=32;}

bool valid(View text) {
    if (text.empty() || text.size()>maxTranscript) return false;
    bool high=false;
    for (auto c:text) {
        if (c<32 || (c>=0x7f && c<=0x9f) || c>=0xfffc ||
            (c>=0x2028 && c<=0x202e) || (c>=0x2066 && c<=0x2069) ||
            (c>=0xdc00 && c<=0xdfff)!=high) return false;
        high=c>=0xd800 && c<=0xdbff;
    }
    return !high;
}

View trim(View s) {
    while (!s.empty() && spaces.find(s.front())!=View::npos) s.remove_prefix(1);
    while (!s.empty() && spaces.find(s.back())!=View::npos) s.remove_suffix(1);
    return s;
}

// A language tag describes the utterance, not every word. In mixed speech
// change only Han runs with a Mandarin cue. In particular, a bare Japanese
// title, a quoted term or a word adjacent to kana must keep its orthography.
bool mandarin(View run,bool singleLanguage) {
    if (run.find_first_of(L"発読駅気図広仏変売実伝関転専対総観浜辺沢経円鉄楽桜団込畑働戻届済択単続薬")!=View::npos ||
        run.find(L"日本語")!=View::npos) return false;
    if (run.find_first_of(L"你您们們这這哪吗嗎么麼请說说过还帮幫给让讓头发进见语谢问时钟开确认议档项计划"
                          L"车电网线软键码输钱订约联络书门长边图转达传简写试间对")!=View::npos)
        return true;
    for (auto cue:{L"里面",L"裡面",L"裏面",L"我把",L"我的",L"放在",L"改到",L"明天",L"一下",
                  L"頭髮",L"開發",L"里了",L"裡了",L"裏了",L"謝謝",L"電腦",L"簡體",L"繁體",
                  L"臺灣",L"台灣",L"軟體",L"軟件",L"檔案",L"網路",L"網絡",L"手機",L"鍵盤",
                  L"進度",L"會議",L"確認一下",L"資料庫",L"數據庫",L"裡的",L"裏的",L"請問"})
        if (run.find(cue)!=View::npos) return true;
    // An unqualified language hint is too weak to reinterpret mixed forms
    // such as 会議 and 東京大学. Both contain standard Japanese characters.
    return singleLanguage && (mapChinese(run,false)==run || mapChinese(run,true)==run);
}

Text regional(View text,View language,const Options& options) {
    const bool chinese=language==L"zh" && std::none_of(text.begin(),text.end(),[](wchar_t c){
        return kana(c) || letter(c) || c==aliasMarker || c==L'「' || c==L'『';
    });
    Text out;
    wchar_t quote=0;
    constexpr View open=L"「『“\"‘", close=L"」』”\"’";
    for (size_t i=0;i<text.size();) {
        const auto c=text[i];
        if (quote || !han(c)) {
            if (quote==c) quote=0;
            else if (!quote && open.find(c)!=View::npos) quote=close[open.find(c)];
            out+=c;
            ++i;
            continue;
        }
        const auto start=i;
        while (i<text.size() && han(text[i])) ++i;
        const auto run=text.substr(start,i-start);
        if (!kana(last(text.substr(0,start))) && !kana(first(text.substr(i))) && mandarin(run,chinese))
            out+=mapChinese(run,options.traditional,options.hongKong);
        else out+=run;
    }
    return out;
}

// Do not change names inside addresses, paths, dotted names or identifiers.
bool protectedWord(View before,View after) {
    constexpr View join=L"_+@#/:\\-";
    return digit(last(before)) || digit(first(after)) || join.find(last(before))!=View::npos ||
        join.find(first(after))!=View::npos || before.ends_with(L'.') ||
        (after.size()>1 && after[0]==L'.' && letter(after[1]));
}

bool eligible(Mode mode) {
    return mode==Mode::writing || mode==Mode::chat || mode==Mode::code;
}
bool termChar(wchar_t c) {
    return latin(c) || asian(c) || c==L'\'' || c==L'’' || c==L'-';
}
bool joined(wchar_t a,wchar_t b) {
    return (termChar(a) || digit(a)) && (termChar(b) || digit(b)) && asian(a)==asian(b);
}
bool phrase(View text,bool literal) {
    if (text.size()>ReadingLimit || !valid(text) || text.find(L"  ")!=View::npos ||
        std::count(text.begin(),text.end(),L' ')>=6) return false;
    bool content=false;
    for (auto c:text) {
        if (latin(c) || asian(c) || digit(c)) content=true;
        else if (c!=L' ' && !termChar(c) && !(literal && View(L"_+#.").find(c)!=View::npos)) return false;
    }
    return content;
}
bool term(View text) {
    return text.size()<=32 && valid(text) && (latin(first(text)) || asian(first(text))) &&
        (latin(last(text)) || asian(last(text))) && std::all_of(text.begin(),text.end(),termChar) &&
        std::count_if(text.begin(),text.end(),asian)<=8;
}
bool executable(View app) {
    return app.size()>4 && app.size()<=120 && valid(app) && app.ends_with(L".exe") &&
        app.find_first_of(L"\\/:*?\"<>|")==View::npos;
}
bool applies(const Alias& alias,Mode mode,View app) {
    return (!alias.mode || *alias.mode==mode) && (alias.app.empty() || alias.app==app);
}
unsigned priority(const Alias& alias) {
    return (alias.app.empty() ? 0u : 2u)+(alias.mode ? 1u : 0u);
}

// Freeze literal replacements before casing, region conversion and F2
// spelling. Restore them during spacing so an alias can neither trigger
// another alias nor lose its exact casing or kanji.
Text substitute(View text,const Profile& profile,Mode mode,std::vector<View>& replacements) {
    const auto folded=lower(text);
    Text masked;
    for (size_t i=0;i<text.size();) {
        const Alias* match=nullptr;
        const auto before=text.substr(0,i);
        if (!joined(last(before),text[i])) {
            for (const auto& entry:profile.aliases()) {
                if (!applies(entry,mode,profile.application()) || !View(folded).substr(i).starts_with(entry.spoken)) continue;
                const auto after=text.substr(i+entry.spoken.size());
                if (joined(entry.spoken.back(),first(after)) || protectedWord(before,after)) continue;
                if (!match || priority(entry)>priority(*match) ||
                    (priority(entry)==priority(*match) && entry.spoken.size()>match->spoken.size())) match=&entry;
            }
        }
        if (!match) masked+=text[i++];
        else {
            replacements.push_back(match->literal);
            masked+=aliasMarker;
            i+=match->spoken.size();
        }
    }
    return masked;
}

bool lowerInSentence(View key) {
    // Deliberately narrow. A title-cased name, month or acronym should not
    // be silently lowercased just because the recognizer starts a new line.
    for (View word:{L"a",L"an",L"the",L"this",L"that",L"those",L"these",L"me",L"my",
                    L"we",L"you",L"your",L"our",L"us",L"to",L"for",L"from",L"and",
                    L"by",L"of",L"or",L"with",L"looks",L"updated"})
        if (key==word) return true;
    return false;
}

// Only skip a standalone hesitation at the beginning of an utterance. An
// affirmative 嗯 on its own, a repeated word, and quoted speech stay literal.
void stripFiller(Text& text) {
    const auto split=text.find_first_of(L",，、");
    if (split==View::npos || split>5) return;
    const auto word=lower(trim(View(text).substr(0,split)));
    if (word!=L"um" && word!=L"uh" && word!=L"嗯" && word!=L"呃" && word!=L"えっと" && word!=L"えーと") return;
    const auto rest=text.find_first_not_of(spaces,split+1);
    if (rest!=View::npos) text.erase(0,rest);
}

// Restrict normalization to explicit month/day phrases and numbers with a
// known unit. Never infer a year or turn a bare name into a date.
int dayLimit(int month) {
    constexpr int days[]={0,31,29,31,30,31,30,31,31,30,31,30,31};
    return month>=1 && month<=12 ? days[month] : 0;
}
int cjkNumber(View text) {
    constexpr View digits=L"〇一二三四五六七八九";
    if (text.empty() || text.size()>3) return -1;
    int n=0;
    bool tens=false;
    for (auto c:text) {
        if (c==L'十' && !tens) {n=(n ? n : 1)*10;tens=true;continue;}
        const auto d=digits.find(c);
        if (!d || d==View::npos || n%10) return -1;
        n+=int(d);
    }
    return n;
}
bool cjkDate(View text,Text& out,size_t& offset) {
    constexpr View marks=L"〇零一二三四五六七八九十";
    auto n=text.substr(0,5).find_first_not_of(marks);
    if (!n || n==View::npos) return false;
    if (n==4 && text[n]==L'年' && text.substr(0,4).find(L'十')==View::npos) {
        for (auto c:text.substr(0,4)) out+=wchar_t(L'0'+(c==L'零' ? 0 : View(L"〇一二三四五六七八九").find(c)));
        out+=L'年';
        offset+=5;
        return true;
    }
    if (text[n]!=L'月') return false;
    const auto day=text.substr(n+1);
    const auto end=day.substr(0,4).find_first_not_of(marks);
    if (end==View::npos || day[end]!=L'日') return false;
    auto suffix=day.substr(end+1);
    if (suffix.starts_with(L"さん") || suffix.starts_with(L"様") || suffix.starts_with(L"君")) return false;
    int m=cjkNumber(text.substr(0,n)),d=cjkNumber(day.substr(0,end));
    if (d<1 || d>dayLimit(m)) return false;
    out+=std::to_wstring(m)+L"月"+std::to_wstring(d)+L"日";
    offset+=n+2+end;
    return true;
}

template<size_t N> int wordIndex(View value,const View (&list)[N]) {
    const auto it=std::find(list,list+N,value);
    return it==list+N ? -1 : int(it-list);
}
Text quantities(View raw) {
    static constexpr View months[]={L"january",L"february",L"march",L"april",L"may",L"june",L"july",
                                    L"august",L"september",L"october",L"november",L"december"};
    static constexpr View units[]={L"minutes",L"hours",L"days",L"weeks",L"dollars",L"percent",
                                   L"seconds",L"kilometers",L"meters",L"files",L"pages"};
    static constexpr View numbers[]={L"zero",L"one",L"two",L"three",L"four",L"five",L"six",L"seven",L"eight",
        L"nine",L"ten",L"eleven",L"twelve",L"thirteen",L"fourteen",L"fifteen",L"sixteen",L"seventeen",L"eighteen",L"nineteen"};
    static constexpr View ordinals[]={L"first",L"second",L"third",L"fourth",L"fifth",L"sixth",L"seventh",
        L"eighth",L"ninth",L"tenth",L"eleventh",L"twelfth",L"thirteenth",L"fourteenth",L"fifteenth",L"sixteenth",
        L"seventeenth",L"eighteenth",L"nineteenth",L"twentieth"};
    static constexpr View tens[]={L"twenty",L"thirty",L"forty",L"fifty",L"sixty",L"seventy",L"eighty",L"ninety"};
    const auto folded=lower(raw);
    auto at=[&](size_t i) {
        const auto begin=i;
        while (i<raw.size() && letter(raw[i])) ++i;
        return View(folded).substr(begin,i-begin);
    };
    Text out;
    for (size_t i=0;i<raw.size();) {
        constexpr View open=L"「『“\"‘", close=L"」』”\"’";
        if (auto quote=open.find(raw[i]);quote!=View::npos) {
            auto end=raw.find(close[quote],i+1);
            if (end==View::npos) {out+=raw.substr(i);break;}
            out+=raw.substr(i,end-i+1);
            i=end+1;
            continue;
        }
        if (!letter(raw[i])) {
            if ((han(raw[i]) || raw[i]==L'〇') && (!i || View(L"〇零一二三四五六七八九十").find(raw[i-1])==View::npos) &&
                cjkDate(raw.substr(i),out,i)) continue;
            out+=raw[i++];
            continue;
        }
        const auto word=at(i);
        size_t end=i+word.size();
        const auto month=wordIndex(word,months)+1;
        if (month && end<raw.size() && raw[end]==L' ') {
            const auto ordinal=at(end+1);
            int day=wordIndex(ordinal,ordinals)+1;
            size_t stop=end+1+ordinal.size();
            if (ordinal==L"thirtieth") day=30;
            if ((ordinal==L"twenty" || ordinal==L"thirty") && stop<raw.size() && (raw[stop]==L' ' || raw[stop]==L'-')) {
                auto one=at(stop+1);
                const int ones=wordIndex(one,ordinals)+1;
                if (ones>=1 && ones<=9) {day=(ordinal==L"twenty" ? 20 : 30)+ones;stop+=1+one.size();}
            }
            if (day>0 && day<=dayLimit(month) && !protectedWord(raw.substr(0,i),raw.substr(stop))) {
                Text name(word);capitalize(name);
                out+=name+L" "+std::to_wstring(day);
                i=stop;
                continue;
            }
        }
        int n=wordIndex(word,numbers);
        const auto ten=wordIndex(word,tens);
        size_t stop=end;
        if (ten>=0) {
            n=(ten+2)*10;
            if (stop<raw.size() && (raw[stop]==L' ' || raw[stop]==L'-')) {
                auto one=at(stop+1);
                const int ones=wordIndex(one,numbers);
                if (ones>0 && ones<10) {n+=ones;stop+=1+one.size();}
            }
        }
        if (n>=0 && stop<raw.size() && raw[stop]==L' ' && wordIndex(at(stop+1),units)>=0 &&
            !protectedWord(raw.substr(0,i),raw.substr(stop))) {
            out+=std::to_wstring(n);
            i=stop;
        } else {out+=raw.substr(i,word.size());i=end;}
    }
    return out;
}

void spelling(Text& text,const Context& ctx,const Options& options,const Vocabulary& names) {
    const auto left=trim(ctx.left);
    bool start=left.empty() || stops.find(left.back())!=View::npos || left.ends_with(L'\r') || left.ends_with(L'\n');
    for (size_t i=0;i<text.size();) {
        if (!letter(text[i])) {
            const auto c=text[i++];
            if (spaces.find(c)==View::npos) start=stops.find(c)!=View::npos;
            continue;
        }
        const auto begin=i;
        while (i<text.size() && (letter(text[i]) || text[i]==L'\'')) ++i;
        const auto word=View(text).substr(begin,i-begin);
        if (!protectedWord(View(text).substr(0,begin),View(text).substr(i))) {
            // Only a case-preserving personal spelling. Keys that expand to
            // other words, snippets or template commands never qualify.
            const auto key=lower(word);
            const auto entry=options.spelling ? names.lookup(key) : nullptr;
            if (entry && entry->language==Language::english && lower(entry->value)==key)
                text.replace(begin,word.size(),entry->value);
            else if (options.punctuation) {
                if (start && key==word) text[begin]-=32;
                else if (!start && !begin && uppercase(word[0]) && word.substr(1)==View(key).substr(1) &&
                         lowerInSentence(key)) text[begin]+=32;
            }
        }
        start=false;
    }
}

bool gap(wchar_t a,wchar_t b,bool mixed) {
    if ((latin(a) || digit(a) || View(L".,?!:;").find(a)!=View::npos) && (latin(b) || digit(b))) return true;
    return mixed && ((latin(a) && asian(b)) || (asian(a) && latin(b)));
}

Text fit(Text text,const Context& ctx,bool mixed) {
    if (text.empty()) return {};
    if (gap(last(ctx.left),text.front(),mixed)) text.insert(text.begin(),L' ');
    if (gap(text.back(),first(ctx.right),mixed)) text+=L' ';
    return text.size()<=maxTranscript ? text : Text{};
}

void add(std::vector<Text>& choices,Text value) {
    if (std::find(choices.begin(),choices.end(),value)==choices.end()) choices.push_back(std::move(value));
}

// Replacing a highlighted word or the entire preview should never swallow
// the boundary spaces already resolved against the host document.
void finish(std::vector<Text>& choices,View original,View word) {
    if (word.size()!=original.size()) {
        const auto offset=size_t(word.data()-original.data());
        for (auto& choice:choices) {
            choice.insert(0,original.substr(0,offset));
            choice+=original.substr(offset+word.size());
        }
    }
    add(choices,Text(original));
}

enum class Shape { camel, snake, pascal };
Shape nearby(const Context& ctx) {
    // Prefer the closest identifier. Plain words or a sentence-initial
    // capital are not evidence of an identifier convention.
    auto style=[](View token)->std::optional<Shape> {
        if (token.size()<3) return {};
        if (token.find(L'_',1)<token.size()-1) return Shape::snake;
        for (size_t i=1;i<token.size();++i)
            if (uppercase(token[i]) && lowercase(token[i-1]))
                return uppercase(token.front()) ? Shape::pascal : Shape::camel;
        return {};
    };
    constexpr View chars=L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_";
    Shape best=Shape::camel;
    size_t distance=View::npos;
    for (bool left:{true,false}) {
        const auto side=left ? ctx.left : ctx.right;
        for (size_t i=side.find_first_of(chars);i!=View::npos;) {
            const auto end=std::min(side.size(),side.find_first_not_of(chars,i));
            const auto gap=left ? side.size()-end : i;
            if (auto choice=style(side.substr(i,end-i));choice && gap<distance) {
                best=*choice;
                distance=gap;
            }
            i=side.find_first_of(chars,end);
        }
    }
    return best;
}
}

bool validPack(View pack) {
    if (pack.empty()) return true;
    return pack.size()<=64 && pack.back()!=L'.' && (letter(first(pack)) || digit(first(pack))) &&
        std::all_of(pack.begin(),pack.end(),[](auto c){
            return letter(c) || digit(c) || c==L'-' || c==L'.' || c==L'_';
        });
}

bool Profile::sameSettings(const Profile& p) const {
    return learning==p.learning && context==p.context && removeFillers==p.removeFillers &&
        numbers==p.numbers && insertOnRelease==p.insertOnRelease && shortcutEnabled==p.shortcutEnabled &&
        toggleShortcut==p.toggleShortcut && shortcut==p.shortcut && pack==p.pack &&
        aliases_==p.aliases_ && corrections_==p.corrections_;
}
bool Profile::setApplication(View basename) {
    auto app=lower(basename);
    if (!executable(app)) app.clear();
    if (app!=app_) resetUndo();
    app_=std::move(app);
    return !app_.empty();
}
bool Profile::setAlias(View spoken,View literal,std::optional<Mode> mode,View app) {
    spoken=trim(spoken);literal=trim(literal);
    const auto scope=lower(app);
    if ((mode && !eligible(*mode)) || !phrase(spoken,false) || !phrase(literal,true) ||
        (!scope.empty() && !executable(scope))) return false;
    const auto key=lower(spoken);
    for (auto& entry:aliases_) if (entry.mode==mode && entry.spoken==key && entry.app==scope) {
        entry.literal=literal;
        return true;
    }
    if (aliases_.size()>=128) return false;
    aliases_.push_back({key,Text(literal),mode,scope});
    return true;
}

bool Profile::removeAlias(View spoken,std::optional<Mode> mode,View app) {
    const auto key=lower(trim(spoken)),scope=lower(app);
    return std::erase_if(aliases_,[&](const Alias& a){return a.mode==mode && a.spoken==key && a.app==scope;})!=0;
}

void Profile::record(size_t index) {
    if (undo_.size()==128) undo_.erase(undo_.begin());
    undo_.push_back(index);
}

bool Profile::learn(View original,View correction,Mode mode) {
    if (!learning || app_.empty() || (mode!=Mode::writing && mode!=Mode::chat) || original==correction ||
        !term(original) || !term(correction)) return false;
    const auto key=lower(original);
    for (const auto& entry:aliases_)
        if (applies(entry,mode,app_) && (entry.spoken==key || entry.literal==original)) return false;
    for (size_t i=0;i<corrections_.size();++i) {
        auto& c=corrections_[i];
        if (c.mode!=mode || c.app!=app_ || c.original!=original || c.correction!=correction) continue;
        if (c.count>=255) return false;
        ++c.count;
        record(i);
        return true;
    }
    if (corrections_.size()>=128) return false;
    corrections_.push_back({Text(original),Text(correction),1,mode,app_});
    record(corrections_.size()-1);
    return true;
}

bool Profile::learnEdit(View before,View after,Mode mode) {
    if (!learning || !valid(before) || !valid(after) || before==after) return false;
    size_t start=0;
    while (start<before.size() && start<after.size() && before[start]==after[start]) ++start;
    while (start && termChar(before[start-1])) --start;
    size_t end=start,next=start;
    while (end<before.size() && termChar(before[end])) ++end;
    while (next<after.size() && termChar(after[next])) ++next;
    if (before.substr(end)!=after.substr(next) || protectedWord(before.substr(0,start),before.substr(end))) return false;
    // An unspaced Han/kana run can be a sentence. Never save the surrounding
    // phrase just because it has no word separators. Reject an insertion or
    // deletion with no remaining before/after pair.
    while (start<end && start<next && asian(before[start]) && before[start]==after[start]) ++start;
    while (start<end && start<next && asian(before[end-1]) && before[end-1]==after[next-1]) {--end;--next;}
    return learn(before.substr(start,end-start),after.substr(start,next-start),mode);
}

void Profile::undo() {
    if (undo_.empty()) return;
    const auto index=undo_.back();
    undo_.pop_back();
    if (index<corrections_.size() && --corrections_[index].count==0) removeCorrection(index);
}
bool Profile::removeCorrection(size_t index) {
    if (index>=corrections_.size()) return false;
    corrections_.erase(corrections_.begin()+index);
    // Keep a placeholder for a deleted preference. Its matching host undo
    // must never withdraw an unrelated contribution.
    for (auto& item:undo_) {
        if (item==index) item=View::npos;
        else if (item!=View::npos && item>index) --item;
    }
    return true;
}
void Profile::clearCorrections() {
    corrections_.clear();
    std::fill(undo_.begin(),undo_.end(),View::npos);
}

std::vector<Text> Profile::suggest(View word,Mode mode) const {
    if (app_.empty() || !eligible(mode) || word.size()>SelectionLimit || !valid(word)) return {};
    auto raw=trim(word);
    if (View(L".,!?，、。！？").find(last(raw))!=View::npos) raw.remove_suffix(1);
    const auto key=lower(raw);
    std::vector<Text> choices;
    for (unsigned rank:{3u,2u,1u,0u})
        for (const auto& alias:aliases_) {
            if (priority(alias)!=rank || alias.spoken!=key || !applies(alias,mode,app_)) continue;
            add(choices,alias.literal);
        }
    if (learning) {
        std::vector<const Correction*> ranked;
        for (const auto& c:corrections_)
            if (c.mode==mode && c.app==app_ && c.original==raw && c.count>=2) ranked.push_back(&c);
        std::stable_sort(ranked.begin(),ranked.end(),[](auto a,auto b){return a->count>b->count;});
        for (auto c:ranked) if (choices.size()<PageChoices) add(choices,c->correction);
    }
    if (!choices.empty()) finish(choices,word,raw);
    return choices;
}

Text format(View transcript,View language,const Context& target,const Options& o,const Vocabulary& names,
            const Profile* profile) {
    if (!target.allowed() || !eligible(o.mode) || !valid(transcript) || (profile && profile->application().empty())) return {};
    const auto ctx=target.bounded();
    transcript=trim(transcript);
    if (transcript.empty() || o.mode==Mode::code || !o.automatic) return Text(transcript);
    std::vector<View> replacements;
    Text text=profile && !profile->aliases().empty() ?
        substitute(transcript,*profile,o.mode,replacements) : Text(transcript);
    if (profile && profile->removeFillers) stripFiller(text);
    if (!profile || profile->numbers) text=quantities(text);
    if (o.conversion) text=regional(text,language,o);
    const bool nearbyEnabled=!profile || profile->context;
    const auto local=nearbyEnabled ? ctx : Context{};
    spelling(text,local,o,names);
    Text result;
    const auto after=first(ctx.right);
    size_t alias=0;
    for (size_t i=0;i<text.size();++i) {
        const auto prev=last(result);
        const auto literal=text[i]==aliasMarker ? replacements.at(alias++) : View{};
        auto c=literal.empty() ? text[i] : literal.front();
        if (o.spacing && ((asian(prev) && latin(c)) || (latin(prev) && asian(c)))) result+=L' ';
        if (!literal.empty()) {result+=literal;continue;}
        if (o.punctuation && asian(prev)) {
            constexpr View narrow=L".!?:;",wide=L"。！？：；";
            const auto mark=narrow.find(c);
            if (mark!=View::npos && (i+1==text.size() || !letter(text[i+1]))) c=wide[mark];
            if (c==L',') c=script(result)==Language::japanese ? L'、' : L'，';
        }
        result+=c;
    }
    if (o.punctuation) {
        const auto end=result.back();
        const bool lineEnd=!nearbyEnabled || !after || after==L'\r' || after==L'\n';
        const auto suffix=first(trim(local.right));
        const bool sentence=stops.find(last(trim(local.selected)))!=View::npos;
        const bool phrase=!sentence && (letter(suffix) || asian(suffix) || View(L",，、;；:：").find(suffix)!=View::npos);
        // A recognizer often returns a complete sentence even for just the
        // middle of one. Preserve dotted abbreviations and ellipses.
        const bool fullStop=(end==L'.' || end==L'。') &&
            View(result).substr(0,result.size()-1).find_first_of(stops)==View::npos;
        if (stops.find(end)!=View::npos && (end==after ||
            (fullStop && (stops.find(after)!=View::npos || phrase)))) result.pop_back();
        else if ((sentence || (lineEnd && local.selected.empty())) && o.mode==Mode::writing &&
                 stops.find(after)==View::npos &&
                 (latin(end) || digit(end) || asian(end)))
            result+=asian(end) ? L'。' : L'.';
    }
    return fit(std::move(result),ctx,o.spacing);
}

std::vector<Ambiguity> ambiguities(View draft,const Context& target,Mode mode,const Profile* profile) {
    if (!target.allowed() || (mode!=Mode::writing && mode!=Mode::chat) || draft.size()>maxTranscript) return {};
    // Recognizer confidence is unavailable for many packs. Offer review
    // without substituting a word. Keep both regional scripts independent.
    static constexpr View groups[][3]={
        {L"meet",L"meat",{}},{L"write",L"right",{}},{L"their",L"there",L"they're"},
        {L"your",L"you're",{}},{L"week",L"weak",{}},
        {L"權利",L"權力",{}},{L"权利",L"权力",{}},
        {L"仕様",L"使用",{}},{L"意外",L"以外",{}},{L"橋",L"箸",L"端"}
    };
    const auto ctx=profile && !profile->context ? Context{} : target.bounded();
    const auto folded=lower(draft);
    const auto sentence=lower(ctx.left)+folded+lower(ctx.right);
    std::vector<Ambiguity> spans;
    for (size_t i=0;i<draft.size();) {
        if (!letter(draft[i]) && !han(draft[i])) {++i;continue;}
        size_t advance=1;
        for (const auto& group:groups) {
            View match;
            for (auto word:group)
                if (!word.empty() && View(folded).substr(i).starts_with(word)) {match=word;break;}
            if (match.empty()) continue;
            const auto before=View(sentence).substr(0,ctx.left.size()+i);
            const auto after=View(sentence).substr(before.size()+match.size());
            if (protectedWord(before,after)) continue;
            if (letter(match.front())) {
                if (joined(last(before),match.front()) || joined(match.back(),first(after)) ||
                    draft.substr(i+1,match.size()-1)!=match.substr(1)) continue;
            } else if (group[0]==L"仕様" || group[0]==L"意外" || group[0]==L"橋") {
                // Avoid treating shared Han characters as Japanese by default.
                if (!kana(last(before)) && !kana(first(after))) continue;
            }
            View preferred;
            const bool useContext=!profile || profile->context;
            const auto left=useContext ? trim(before) : View{}, right=useContext ? trim(after) : View{};
            if (group[0]==L"meet") {
                if (right.starts_with(L"pies") || right.starts_with(L"pie ") ||
                    left.ends_with(L"minced") || left.ends_with(L"raw")) preferred=L"meat";
                else if (right.starts_with(L"me ") || right.starts_with(L"us ") ||
                         right.starts_with(L"at ") || left.ends_with(L"please")) preferred=L"meet";
            }
            if (group[0]==L"橋") {
                if (right.starts_with(L"を渡")) preferred=L"橋";
                if (right.starts_with(L"で食")) preferred=L"箸";
            }
            if (group[0]==L"權利" || group[0]==L"权利") {
                if (left.ends_with(L"保障") || left.ends_with(L"維護") || left.ends_with(L"维护"))
                    preferred=group[0];
                if (left.ends_with(L"濫用") || left.ends_with(L"滥用")) preferred=group[1];
            }
            Ambiguity span{i,match.size(),{}};
            auto offer=[&](View word) {
                if (word.empty()) return;
                Text value(word);
                if (uppercase(draft[i])) capitalize(value);
                add(span.choices,std::move(value));
            };
            offer(preferred);
            if (profile && profile->learning)
                for (const auto& choice:profile->suggest(draft.substr(i,match.size()),mode)) add(span.choices,choice);
            offer(match);
            for (auto word:group) offer(word);
            spans.push_back(std::move(span));
            advance=match.size();
            break;
        }
        i+=advance;
    }
    return spans;
}

Text formatSpelling(View letters,const Context& target,const Options& o) {
    if (!target.allowed() || !eligible(o.mode)) return {};
    auto choices=spellings(trim(letters));
    if (choices.empty()) return {};
    if (o.mode==Mode::code || !o.automatic) return choices.front();
    return fit(std::move(choices.front()),target.bounded(),o.spacing);
}

std::vector<Text> identifiers(View words,const Context& target,const Profile* profile) {
    if (!target.allowed() || words.size()>SelectionLimit || !valid(words)) return {};
    auto rest=trim(words);
    if (rest.ends_with(L'.') || rest.ends_with(L'。')) rest.remove_suffix(1);
    if (digit(first(rest))) return {};
    Text camel,snake,pascal;
    while (!rest.empty()) {
        const auto token=rest.substr(0,rest.find_first_of(spaces));
        if (!std::all_of(token.begin(),token.end(),[](wchar_t c){return letter(c) || digit(c) || asian(c);}))
            return {};
        Text word=lower(token);
        if (!snake.empty()) snake+=L'_';
        snake+=word;
        if (camel.empty()) camel=word;
        else {capitalize(word); camel+=word;}
        capitalize(word);
        pascal+=word;
        rest=trim(rest.substr(token.size()));
    }
    if (camel.empty()) return {};
    std::vector<Text> choices;
    const auto preferred=profile && !profile->context ? Shape::camel : nearby(target.bounded());
    if (preferred==Shape::snake) add(choices,snake);
    if (preferred==Shape::pascal) add(choices,pascal);
    add(choices,camel);
    add(choices,snake);
    add(choices,pascal);
    finish(choices,words,trim(words));
    return choices;
}

std::vector<Text> spellings(View letters) {
    if (letters.size()>SelectionLimit || !valid(letters)) return {};
    Text joined;
    for (auto c:letters) {
        if (View(L" \u3000.,、。，-").find(c)!=View::npos) continue;
        if (c>=0xff21 && c<=0xff3a) c-=0xfee0;
        if (c>=0xff41 && c<=0xff5a) c-=0xfee0;
        if (!letter(c) && !digit(c) && !asian(c)) return {};
        joined+=c;
    }
    if (joined.empty() || joined.size()>ReadingLimit) return {};
    std::vector<Text> choices;
    Text title=lower(joined);
    capitalize(title);
    add(choices,title);
    for (auto& c:joined) if (lowercase(c)) c-=32;
    add(choices,joined);
    add(choices,lower(joined));
    finish(choices,letters,trim(letters));
    return choices;
}
}
