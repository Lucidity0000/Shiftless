#include "assist_internal.h"
#include "model.h"
#include "proofread.h"
#include "words.h"
#include "writing.h"
#include <algorithm>

namespace mori::assist {
namespace {
constexpr auto ja=Language::japanese,zh=Language::chinese,en=Language::english;
bool any(View text,std::initializer_list<View> cues) {
    for (auto cue:cues) if (text.find(cue)!=View::npos) return true;
    return false;
}
bool letter(wchar_t c) {return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z');}
// English cues must be complete words. In particular, "driver", "wheat",
// "stable" and "chair" are unrelated to river, eat, table and hair.
bool mentions(View text,std::initializer_list<View> cues) {
    for (auto cue:cues) {
        for (size_t i=text.find(cue);i!=View::npos;i=text.find(cue,i+1)) {
            if (!letter(cue.front())) return true;
            if (i && letter(text[i-1])) continue;
            const auto end=i+cue.size();
            if (end==text.size() || !letter(text[end]) ||
                (text[end]==L's' && (end+1==text.size() || !letter(text[end+1])))) return true;
        }
    }
    return false;
}
void replaceAll(Text& s,View from,View to) {
    if (from.empty()) return;
    for (size_t pos=0;(pos=s.find(from,pos))!=Text::npos;pos+=to.size()) s.replace(pos,from.size(),to);
}
Text regional(const Job& j,View value) {
    return mapChinese(value,j.options.traditional,j.options.hongKong,j.left,j.right);
}
enum class Reading { other, hashi, kikai, lifa, quanli };
Reading classify(View raw) {
    auto matches=[&](View key) {
        return raw.size()==key.size() && std::equal(raw.begin(),raw.end(),key.begin(),
            [](wchar_t c,wchar_t k){return (c>=L'A' && c<=L'Z' ? c+32 : c)==k;});
    };
    if (matches(L"hashi") || raw==L"はし" || raw==L"ハシ" || raw==L"箸" || raw==L"橋" || raw==L"端")
        return Reading::hashi;
    if (matches(L"kikai") || raw==L"きかい" || raw==L"キカイ" || raw==L"機械" || raw==L"機会")
        return Reading::kikai;
    if (matches(L"lifa") || raw==L"立法" || raw==L"理髮" || raw==L"理发" ||
        raw==L"ㄌㄧㄈㄚ" || raw==L"ㄌㄧˇㄈㄚˇ" || raw==L"xuz8") return Reading::lifa;
    if (matches(L"quanli") || raw==L"權力" || raw==L"權利" || raw==L"权力" || raw==L"权利" ||
        raw==L"ㄑㄩㄢㄌㄧ" || raw==L"ㄑㄩㄢˊㄌㄧˋ" || raw==L"fm0xu" || raw==L"fm06xu4")
        return Reading::quanli;
    return Reading::other;
}
View sense(View raw,View context) {
    const auto kind=classify(raw);
    if (kind==Reading::hashi) {
        if (mentions(context,{L"noodle",L"sushi",L"ramen",L"eat",L"eating",L"rice",L"pick up",
                             L"麺",L"寿司",L"壽司",L"筷",L"食べ",L"ラーメン"})) return L"箸";
        if (mentions(context,{L"river",L"cross",L"crossed",L"crossing",L"overpass",L"stream",
                             L"canal",L"川",L"渡",L"河"})) return L"橋";
        if (mentions(context,{L"edge",L"end of",L"corner",L"table",L"端",L"机の",L"桌"})) return L"端";
    }
    if (kind==Reading::kikai) {
        if (mentions(context,{L"machine",L"factory",L"repair",L"工場",L"故障",L"修理",L"操作"})) return L"機械";
        if (mentions(context,{L"chance",L"opportunity",L"貴重",L"逃さ",L"またの",L"恵まれ"})) return L"機会";
    }
    if (kind==Reading::lifa) {
        if (mentions(context,{L"salon",L"hair",L"haircut",L"hairdresser",L"barber",L"barbershop",
                             L"剪",L"髮",L"头发"})) return L"理髮";
        if (mentions(context,{L"parliament",L"politics",L"political",L"senate",L"law",L"bill",
                             L"legislature",L"国会",L"國會",L"议会",L"議會",L"法案"})) return L"立法";
    }
    if (kind==Reading::quanli) {
        if (mentions(context,{L"right",L"vote",L"freedom",L"基本",L"合法",L"保障",L"投票",L"自由"})) return L"權利";
        if (mentions(context,{L"power",L"authority",L"abuse",L"濫用",L"滥用",L"鬥爭",L"斗争"})) return L"權力";
    }
    return {};
}
bool sendRequest(View s) {
    if (s.ends_with(L' ')) s.remove_suffix(1);
    constexpr View key=L"please send";
    return key.size()<=s.size() && std::equal(s.rbegin(),s.rbegin()+key.size(),key.rbegin(),
        [](wchar_t c,wchar_t k){return k==(c>=L'A' && c<=L'Z' ? c+32 : c);}) &&
        (s.size()==key.size() || !letter(s[s.size()-key.size()-1]));
}
View ending(View s) {
    if (!sendRequest(s)) return model::resumeEnding(s);
    const View suffix=mentions(lower(s),{L"web",L"link",L"site",L"url",L"website",L"webpage"}) ?
        L" me the link" : L" me the file";
    return suffix.substr(s.ends_with(L' ') ? 1 : 0);
}
Text math(Text text) {
    if (any(text,{L"://",L"@",L"\u0060",L"const ",L"=="})) return {};
    constexpr words::Row ops[]={{L" squared",L"²"},{L" cubed",L"³"},{L" plus ",L" + "},{L" minus ",L" − "},
        {L" times ",L" × "},{L" divided by ",L" ÷ "},{L" equals ",L" = "},{L"的平方",L"²"},
        {L"の二乗",L"²"},{L"加上",L" + "},{L"たす",L" + "}};
    for (auto& op:ops) replaceAll(text,op.key,op.value);
    constexpr View digits=L"0123456789+-ni",upper=L"⁰¹²³⁴⁵⁶⁷⁸⁹⁺⁻ⁿⁱ",lower=L"₀₁₂₃₄₅₆₇₈₉₊₋ₙᵢ";
    for (auto& r:words::symbols) if (r.key.starts_with(L"\\")) replaceAll(text,r.key,r.value);
    for (size_t i=1;i+1<text.size();++i) {
        if (text[i]!=L'^' && text[i]!=L'_') continue;
        auto map=text[i]==L'^' ? upper : lower;
        size_t k=i+1;
        if (text[k]==L'+' || text[k]==L'-') ++k;
        if (k>=text.size() || digits.find(text[k])==View::npos) continue;
        if (text[k]==L'n' || text[k]==L'i') ++k;
        else while (k<text.size() && text[k]>=L'0' && text[k]<=L'9') ++k;
        if (k<text.size() && View(L" +-*/=()[],").find(text[k])==View::npos) continue;
        for (size_t n=i+1;n<k;++n) text[n-1]=map[digits.find(text[n])];
        text.erase(k-1,1);
    }
    return text;
}
Text typography(View input) {
    Text result;
    result.reserve(input.size());
    bool quoted=false;
    for (size_t i=0;i<input.size();) {
        if (input[i]==L'\r' || input[i]==L'\n') {result+=input[i++];continue;}
        size_t end=std::min(input.size(),input.find_first_of(L"\r\n",i));
        auto line=input.substr(i,end-i);
        i=end;
        if (any(line,{L"://",L"@",L"\u0060",L" = ",L"::",L"const ",L"\\",L"==",L"{",L"www."})) {
            result+=line;continue;
        }
        const auto lang=script(line);
        for (size_t n=0;n<line.size();++n) {
            auto c=line[n];
            if (c==L'"') {result+=quoted ? L'”' : L'“';quoted=!quoted;continue;}
            if (!quoted) {
                if (c==L' ' && n && line[n-1]==L' ') continue;
                if (c>=L'Ａ' && c<=L'ｚ') c-=0xfee0;
                if (lang!=en && n && line[n-1]>=0x3000) {
                    if (c==L',') c=lang==ja ? L'、' : L'，';
                    if (c==L'.') c=L'。';
                    if (c==L'?' || c==L'!') c+=0xfee0;
                }
            }
            result+=c;
        }
    }
    return result;
}
// review() already computes both grammar and concision. For a review
// request, fork the output only at the first line that has two variants.
Text corrected(const Job& j,bool shorter,Text* concise=nullptr) {
    Text output;
    View src=j.original;
    Text* alternate=nullptr;
    while (!src.empty()) {
        auto n=std::min(src.size(),src.find_first_of(L"\n\r\t"));
        auto line=src.substr(0,n);
        src.remove_prefix(n);
        if (output.empty() && !src.empty()) output.reserve(j.original.size());
        if (line.empty() || line.find_first_of(L"\u0060@/\\_={}")!=View::npos ||
            any(line,{L"::",L"const ",L"www.",L"#include "})) {
            output+=line;
            if (alternate) *alternate+=line;
        } else {
            const View left=output.empty() ? View(j.left) : View{};
            const View right=src.empty() ? View(j.right) : View{};
            auto p=review({left,line,right},false);
            Text* main=&p.raw;
            Text* variant=nullptr;
            for (auto& candidate:p.choices) {
                if (candidate.source==Source::grammar || shorter) main=&candidate.text;
                else if (concise) variant=&candidate.text;
            }
            auto part=proofreadLine(j,main->empty() ? Text(line) : std::move(*main),left,right);
            if (variant) {
                if (!alternate) {
                    alternate=concise;
                    alternate->reserve(j.original.size());
                    *alternate=output;
                }
                *alternate+=proofreadLine(j,std::move(*variant),left,right);
            } else if (alternate) *alternate+=part;
            if (output.empty() && src.empty()) return part;
            output+=part;
        }
        if (!src.empty()) {
            output+=src.front();
            if (alternate) *alternate+=src.front();
            src.remove_prefix(1);
        }
    }
    return output;
}
View toneName(Tone tone) {
    switch (tone) {
    case Tone::concise:return L"Concise";
    case Tone::professional:return L"Professional";
    case Tone::friendly:return L"Friendly";
    case Tone::natural:return L"Natural";
    default:return L"Suggested wording";
    }
}
Text rephrase(const Job& j,Text text,Tone tone) {
    text=consistentStyle(j,std::move(text),tone);
    if (text.find_first_of(L"\u0060\"「」『』“”@/\\_={}\r\n")!=Text::npos) return text;
    const bool professional=tone==Tone::professional || tone==Tone::formal || tone==Tone::polite;
    const bool friendly=tone==Tone::friendly || tone==Tone::casual;
    if (tone==Tone::formal && text.starts_with(L"We may ship ")) text.replace(0,12,L"We may be able to ship ");
    constexpr words::Row verbs[]={{L"send",L"sending"},{L"check",L"checking"},{L"review",L"reviewing"},
        {L"share",L"sharing"},{L"update",L"updating"},{L"confirm",L"confirming"},{L"call",L"calling"},
        {L"open",L"opening"},{L"close",L"closing"},{L"provide",L"providing"},{L"help",L"helping"}};
    if (text.starts_with(L"Please ") && text.find_first_of(L".!?")>=text.size()-1) {
        const auto verb=View(text).substr(7,text.find_first_of(L" .!?",7)-7);
        for (auto [base,gerund]:verbs) if (base==verb) {
            if (tone==Tone::concise) {
                text.erase(0,7);text.front()-=32;
            } else if (professional || friendly || tone==Tone::natural) {
                if (tone==Tone::natural)
                    text.replace(0,7+base.size(),L"Would you mind "+Text(gerund));
                else text.replace(0,7,friendly ? L"Can you " : L"Would you please ");
                if (text.ends_with(L'.') || text.ends_with(L'!')) text.back()=L'?';
                else if (!text.ends_with(L'?')) text+=L'?';
            }
            return text;
        }
    }
    if (text.starts_with(L"Thank you for ") && friendly) text.replace(0,13,L"Thanks for");
    if (text.starts_with(L"Thanks for ") && professional) text.replace(0,10,L"Thank you for");
    if (professional) {
        replaceAll(text,L"送ってください",L"お送りいただけますか");
        replaceAll(text,L"送って。",L"送っていただけますか。");
        replaceAll(text,L"確認してください",L"ご確認いただけますか");
    } else if (friendly) {
        replaceAll(text,L"送ってください",L"送ってね");
        replaceAll(text,L"確認してください",L"確認してね");
    } else if (tone==Tone::concise) {
        replaceAll(text,L"送ってください",L"送付願います");
        replaceAll(text,L"確認してください",L"確認願います");
    } else if (tone==Tone::natural) {
        replaceAll(text,L"送ってください",L"送ってもらえますか");
        replaceAll(text,L"確認してください",L"確認してもらえますか");
    }
    if ((text.starts_with(L"請") || text.starts_with(L"请")) && text.size()>2 &&
        text.find_first_of(L"。！？.!?")>=text.size()-1 && View(L"確确將将發发傳传查回提").find(text[1])!=View::npos) {
        const bool traditional=text.front()==L'請';
        if (professional) text.insert(1,L"您");
        else if (friendly) text.replace(0,1,traditional ? L"麻煩你" : L"麻烦你");
        else if (tone==Tone::concise) text.erase(0,1);
        else if (tone==Tone::natural) {
            text.replace(0,1,L"可以");
            if (View(L"。！？.!?").find(text.back())!=View::npos) text.pop_back();
            if (text.ends_with(L'嗎') || text.ends_with(L'吗')) text.pop_back();
            text+=traditional ? L"嗎？" : L"吗？";
        }
    }
    return text;
}
struct Suggestions {
    const Job& j;
    Result& out;
    Action action;
    Text key;
    Suggestions(const Job& job,Result& r) : j(job),out(r),action(j.request.action) {
        if (action<=Action::explain || action==Action::symbol || !j.styles.empty()) key=lower(j.original);
    }
    Text context() const {return lower(j.left+L" "+j.right);}
    bool insertion() const {return action==Action::complete || action==Action::reply;}
    void add(Text value,View label,bool style=false,unsigned confidence=0,Tone tone=Tone::neutral) {
        if (value.empty() || out.alternatives.size()>=MaxChoices) return;
        if (action==Action::reply && j.request.instruction.empty()) return;
        if (std::any_of(out.alternatives.begin(),out.alternatives.end(),[&](auto& a){return a.text==value;})) return;
        if (!insertion() && action!=Action::explain && !safeReplacement(j,value)) return;
        Alternative a{std::move(value),Text(label),{},confidence,tone};
        if (action==Action::review || action==Action::rewrite || action==Action::typography ||
            (action==Action::reconsider && key.find(L' ')!=Text::npos))
            a.changes=changes(j.original,a.text,style);
        out.alternatives.push_back(std::move(a));
    }
    void reviewAlternatives() {
        Text concise;
        auto grammar=corrected(j,false,&concise);
        auto consistent=consistentStyle(j,grammar);
        const auto index=out.alternatives.size();
        if (!index && concise.empty() && consistent==grammar) {
            add(std::move(grammar),L"Grammar and spelling");
            return;
        }
        if (grammar!=j.original) add(grammar,L"Grammar and spelling");
        const bool added=out.alternatives.size()>index;
        if (consistent!=grammar) add(std::move(consistent),L"Consistent terminology and Japanese register",true);
        add(std::move(concise),L"Corrections and optional concision",true);
        if (grammar==j.original || out.alternatives.size()<=size_t(added)) return;

        // Both lists are in source order. Reuse the grammar diff for the
        // concise version and any personalized wording offered before it.
        auto mark=[&](const std::vector<Change>& fixes) {
            for (auto& alt:out.alternatives) {
                auto fix=fixes.begin();
                for (auto& item:alt.changes) {
                    if (!item.style) continue;
                    while (fix!=fixes.end() && fix->start<item.start) ++fix;
                    if (fix==fixes.end()) break;
                    if (item.start==fix->start && item.length==fix->length && item.text==fix->text) item.style=false;
                }
            }
        };
        if (added) mark(out.alternatives[index].changes);
        else mark(changes(j.original,grammar,false));
    }
    void symbol() {
        words::findSymbols(key,[&](View mark,View name){add(Text(mark),name);});
        constexpr struct Symbol {View en,ja,zh,mark;} symbols[]={
            {L"less than or equal to",L"小なりイコール",L"小于等于",L"≤"},
            {L"greater than or equal to",L"大なりイコール",L"大于等于",L"≥"},
            {L"approximately equal",L"ほぼ等しい",L"约等于",L"≈"},
            {L"identical to",L"合同",L"恒等于",L"≡"},
            {L"not equal",L"ノットイコール",L"不等于",L"≠"},
            {L"square root",L"平方根",L"平方根",L"√"},
            {L"infinity",L"無限大",L"无穷大",L"∞"},
            {L"integral",L"積分",L"积分",L"∫"},
            {L"sum",L"総和",L"求和",L"∑"},
            {L"right arrow",L"右矢印",L"右箭头",L"→"}
        };
        auto plain=mapChinese(key,false);
        for (auto& row:symbols)
            if (plain==row.en || key==row.ja || plain==row.zh ||
                (key.size()>=4 && row.en.find(key)!=View::npos)) add(Text(row.mark),row.en);
        for (auto& r:words::symbols) if (key==r.key || (r.key.starts_with(L"\\") && key==r.key.substr(1)))
            add(Text(r.value),r.key);
    }
    void reading() {
        bool zhAllowed=!j.options.zhuyin || !j.readings.phonetic.empty();
        const auto kind=classify(key);
        const auto best=kind==Reading::other ? View{} : sense(key,context());
        auto meanings=[&](Language language,std::initializer_list<words::Row> rows) {
            for (bool first:{true,false}) for (auto [value,note]:rows)
                if ((value==best)==first) add(language==zh ? regional(j,value) : Text(value),note);
        };
        if (action==Action::reconsider || action==Action::japanese) {
            if (kind==Reading::hashi) meanings(ja,{{L"箸",L"はし · chopsticks"},
                {L"橋",L"はし · bridge"},{L"端",L"はし · edge or end"}});
            if (kind==Reading::kikai) meanings(ja,{{L"機会",L"きかい · opportunity"},{L"機械",L"きかい · machine"}});
        }
        if (action==Action::reconsider || action==Action::chinese) {
            const bool committed=!key.empty() && key.front()>=0x3400 && key.front()<=0x9fff;
            if ((!j.options.zhuyin && key==L"lifa") || (committed && kind==Reading::lifa))
                meanings(zh,{{L"理髮",L"lǐfà · haircut"},{L"立法",L"lìfǎ · legislation"}});
            if ((!j.options.zhuyin && key==L"quanli") || (committed && kind==Reading::quanli))
                meanings(zh,{{L"權利",L"quánlì · rights"},{L"權力",L"quánlì · power"}});
            // For Bopomofo, only reorder candidates already verified by
            // the dictionary. A semantic cue must never invent a reading.
            if (!best.empty() && !j.readings.phonetic.empty())
                for (const auto& c:j.readings.choices)
                    if (c.language==zh && c.source==Source::conversion && regional(j,c.text)==regional(j,best))
                        add(regional(j,c.text),L"Context · "+j.readings.phonetic);
            if (!j.options.zhuyin && key==L"mingtiankeyima")
                add(regional(j,L"明天可以吗"),L"míngtiān kěyǐ ma · Would tomorrow work?");
        }
        if (action==Action::reconsider || action==Action::english)
            add(corrected(j,false),L"Spelling and grammar");
        for (const auto& c:j.readings.choices) {
            if (c.source==Source::literal || (c.language==zh && !zhAllowed && c.source==Source::conversion)) continue;
            if (action==Action::english && c.language!=en) continue;
            if (action==Action::japanese && c.language!=ja) continue;
            if (action==Action::chinese && c.language!=zh) continue;
            Text note(label(c.source,c.language));
            if (c.language==zh && !j.readings.phonetic.empty()) note+=L" · "+j.readings.phonetic;
            add(c.language==zh && c.source==Source::conversion ? regional(j,c.text) : c.text,note);
        }
        if (action==Action::english && out.alternatives.empty())
            out.message=L"Keep the spelling shown in Original.";
    }
    void translate() {
        auto target=j.request.target;
        const bool polite=j.request.tone==Tone::polite || j.request.tone==Tone::formal ||
            j.request.tone==Tone::professional;
        auto offer=[&](View english,View japanese,View chinese,View note) {
            add(target==en ? Text(english) : target==ja ? Text(japanese) : regional(j,chinese),note);
        };
        // For selected words, disambiguate using only authorized neighbors.
        // A neutral selection still offers both readings, with usage notes.
        const auto surrounding=context();
        const auto simplified=mapChinese(key,false);
        auto senses=[&](View english,View japanese,View chinese,View note,
                        View secondJapanese,View secondChinese,View secondNote,
                        std::initializer_list<View> secondCues) {
            if (key!=english && key!=japanese && key!=secondJapanese && simplified!=chinese && simplified!=secondChinese &&
                key!=chinese && key!=secondChinese && key!=regional(j,chinese) &&
                key!=regional(j,secondChinese)) return;
            const bool multiple=key==english;
            const bool second=multiple ? mentions(surrounding,secondCues) :
                (key==secondJapanese || key==secondChinese || simplified==secondChinese || key==regional(j,secondChinese));
            if (second) offer(english,secondJapanese,secondChinese,secondNote);
            if (!second || multiple) offer(english,japanese,chinese,note);
            if (!second && multiple) offer(english,secondJapanese,secondChinese,secondNote);
        };
        senses(L"bank",L"銀行",L"银行",L"Finance",L"川岸",L"河岸",L"Riverside",
            {L"river",L"stream",L"water",L"boat",L"fishing",L"川",L"河",L"釣",L"钓"});
        senses(L"port",L"港",L"港口",L"Harbor",L"ポート",L"端口",L"Computing",
            {L"tcp",L"udp",L"usb",L"server",L"network",L"firewall",L"socket",L"伺服器",L"服务器",L"サーバ"});
        senses(L"mouse",L"ネズミ",L"老鼠",L"Animal",L"マウス",L"鼠标",L"Computer accessory",
            {L"click",L"cursor",L"computer",L"keyboard",L"wireless",L"usb",L"电脑",L"電腦",L"クリック"});
        senses(L"cloud",L"雲",L"云",L"Weather",L"クラウド",L"云端",L"Computing",
            {L"server",L"storage",L"upload",L"computing",L"backup",L"伺服器",L"服务器",L"サーバ"});
        // Keep the technical noun phrase byte-for-byte, or honor an explicit
        // translation in personal vocabulary for ordinary terminology.
        constexpr struct Command {View english,japanese,chinese;} commands[]={
            {L"update",L"更新してください",L"更新"},{L"install",L"インストールしてください",L"安装"},
            {L"restart",L"再起動してください",L"重启"},{L"check",L"確認してください",L"检查"},
            {L"review",L"確認してください",L"审阅"},{L"open",L"開いてください",L"打开"},
            {L"close",L"閉じてください",L"关闭"},{L"use",L"使ってください",L"使用"}
        };
        auto command=[&](View from,View to) {
            if (from.empty() || to.empty() || j.original.size()>from.size()+32) return;
            View input=j.original;
            const bool stop=input.ends_with(L'.') || input.ends_with(L'。');
            if (stop) input.remove_suffix(1);
            const auto chinese=mapChinese(input,false);
            const auto chineseTerm=mapChinese(from,false);
            for (auto row:commands) {
                const auto enHead=L"Please "+Text(row.english)+L" ";
                const auto zhHead=L"请"+Text(row.chinese);
                const auto prefix=input.substr(0,input.size()-std::min(input.size(),from.size()));
                const bool matches=(input.ends_with(from) && (lower(prefix)==lower(enHead) || lower(prefix)==lower(enHead)+L"the ")) ||
                    chinese==zhHead+chineseTerm || chinese==zhHead+L" "+chineseTerm ||
                    input==Text(from)+L"を"+Text(row.japanese);
                if (!matches) continue;
                auto value=target==en ? enHead+Text(to) : target==ja ? Text(to)+L"を"+Text(row.japanese) :
                    regional(j,zhHead)+(letter(to.front()) ? L" " : L"")+Text(to);
                if (stop) value+=target==en ? L'.' : L'。';
                add(std::move(value),from==to ? L"Preserve technical term" : L"Your terminology");
                return;
            }
        };
        if (j.request.instruction.empty())
            for (const auto& entry:j.styles) if (entry.kind==StyleKind::translate) command(entry.key,entry.value);
        if (j.technicalTerms.size()==1) command(j.technicalTerms.front(),j.technicalTerms.front());
        if (key==L"break the ice" || key==L"緊張をほぐす" || key==L"打破僵局") {
            if (j.request.literal) offer(L"break the ice",L"氷を割る",L"打破冰面",L"Literal · physical ice");
            else offer(L"break the ice",L"緊張をほぐす",L"打破僵局",L"Idiom · help people feel at ease");
        }
        constexpr struct Idiom {View english,japanese,chinese,literalJa,literalZh,note;} idioms[]={
            {L"on the same page",L"認識が一致している",L"达成共识",L"同じページに",L"在同一页上",L"A shared understanding"},
            {L"a piece of cake",L"朝飯前",L"小菜一碟",L"ケーキ一切れ",L"一块蛋糕",L"An easy task"},
            {L"kill two birds with one stone",L"一石二鳥",L"一举两得",L"一つの石で二羽の鳥を仕留める",L"一石二鸟",L"Achieve two goals at once"},
            {L"when in Rome",L"郷に入っては郷に従え",L"入乡随俗",L"ローマにいるとき",L"在罗马时",L"Respect local customs"},
            {L"keep an eye on",L"目を配る",L"留意",L"目を向けておく",L"盯着",L"Watch something carefully"}
        };
        for (const auto& row:idioms) {
            const bool english=key==lower(row.english);
            if (!english && key!=row.japanese && simplified!=row.chinese && key!=regional(j,row.chinese)) continue;
            if (j.request.literal && english) offer(row.english,row.literalJa,row.literalZh,L"Literal phrasing");
            else offer(row.english,row.japanese,row.chinese,row.note);
        }
        if (key==L"thank you" || key==L"ありがとうございます" || key==L"谢谢" || key==L"謝謝")
            offer(L"Thank you",polite ? L"ありがとうございます" : L"ありがとう",polite ? L"谢谢您" : L"谢谢",L"Gratitude");
        for (auto& c:j.readings.choices) if (c.language==target && c.source==Source::translation)
            add(target==zh ? regional(j,c.text) : c.text,L"Dictionary translation");
    }
    void explain() {
        if (key==L"手紙" || key==L"手纸") {
            add(j.options.zhuyin ?
                L"Japanese 手紙 (てがみ) means a letter. 手紙を書く means to write a letter. Mandarin 手纸 (ㄕㄡˇ ㄓˇ) means toilet paper." :
                L"Japanese 手紙 (てがみ) means a letter. 手紙を書く means to write a letter. Mandarin 手纸 (shǒuzhǐ) means toilet paper.",
                L"Same characters, different meanings");
        }
        for (auto& row:words::concepts)
            if (key==lower(row.en) || key==row.ja || key==row.zh || key==row.taiwan)
                add(Text(row.en)+L" · Japanese "+Text(row.ja)+L" · Mandarin "+
                    (j.options.traditional && !j.options.hongKong && !row.taiwan.empty() ?
                     Text(row.taiwan) : regional(j,row.zh)),L"Related terms");
    }
    void rules() {
        for (auto& e:j.styles) {
            if (lower(e.key)!=key || e.value.empty() || !j.request.instruction.empty()) continue;
            if ((e.kind==StyleKind::translate && action==Action::translate) ||
                ((e.kind==StyleKind::variant || e.kind==StyleKind::name || e.kind==StyleKind::avoid) &&
                (action==Action::reconsider || action==Action::replace || action==Action::rewrite || action==Action::review)))
                add(e.value,L"Your preferred wording",true);
        }
        switch(action) {
        case Action::reconsider:case Action::english:case Action::japanese:case Action::chinese:reading();break;
        case Action::replace:
            if (key==L"hold fast" || (key==L"fast" && context().find(L"hold ")!=Text::npos))
                add(key==L"fast" ? L"firmly" : L"hold firmly",L"Adverb · securely");
            if (key.find(L"fast response")!=Text::npos || (key==L"fast" && j.right.starts_with(L" response"))) {
                for (auto term:{L"prompt",L"quick"}) {
                    Text value=j.original;value.replace(key.find(L"fast"),4,term);
                    add(std::move(value),View(term)==L"prompt" ? L"Timely · professional" : L"Quick · conversational");
                }
            }
            for (const auto& c:j.readings.choices) if (c.source==Source::synonym)
                add(c.text,L"Same-language alternative");
            break;
        case Action::translate:translate();break;
        case Action::explain:explain();break;
        case Action::review:reviewAlternatives();break;
        case Action::rewrite: {
            const auto direct=corrected(j,true);
            const auto full=corrected(j,false);
            auto present=[&](Tone tone) {
                auto value=rephrase(j,tone==Tone::concise ? direct : full,tone);
                if (value!=full || tone<=Tone::formal)
                    add(std::move(value),toneName(tone),true,0,tone);
            };
            if (j.request.tone!=Tone::neutral) present(j.request.tone);
            if (j.request.instruction.empty()) {
                for (auto tone:{Tone::concise,Tone::professional,Tone::friendly,Tone::natural})
                    if (tone!=j.request.tone) present(tone);
            }
            add(direct,L"Suggested wording",true);
            break;
        }
        case Action::symbol:symbol();break;
        case Action::math:add(math(j.original),L"Unicode math");break;
        case Action::typography:add(typography(j.original),L"Spacing, quotes and punctuation",true);break;
        case Action::complete: {
            if (!j.wordInsertion.empty()) {
                if (j.keep.empty() && permitsContinuation(j.original,j.wordInsertion,j.right,j.styles))
                    add(j.wordInsertion,L"Complete this word",false,95);
                break;
            }
            Text prefix=j.left+j.original;
            auto offer=[&](View text,unsigned confidence) {
                Text value(text);
                if (prepareEnding(j,value,true)) add(std::move(value),L"Continuation",false,confidence);
            };
            if (j.request.scope==Scope::paragraph && j.request.instruction.empty())
                offer(paragraphEnding(prefix),94);
            const auto tone=j.request.tone!=Tone::neutral ? j.request.tone : contextTone(prefix,&j.styles);
            if (tone!=Tone::neutral && j.request.instruction.empty()) offer(styledEnding(prefix,tone),91);
            if (j.options.traditional && continuationLanguage(prefix)==zh) prefix=mapChinese(prefix,false);
            const auto continuation=afterPunctuation(prefix);
            if (!continuation.best.empty()) {
                offer(continuation.best,continuation.confidence);
                if (j.right.empty()) offer(continuation.other,continuation.confidence-12);
            } else {
                // Reuse the same topic model for explicit and inline previews.
                // "Please send" without a topic keeps its generic fallback.
                const auto known=model::knownEndings(prefix);
                if (!known.empty() && !(sendRequest(prefix) && prefix.size()<=View(L"please send ").size())) {
                    const auto ranked=model::rank({0,prefix,{},{},{}},false);
                    if (!ranked.ghost.empty()) offer(ranked.ghost,ranked.confidence);
                }
                if (out.alternatives.empty()) offer(ending(prefix),92);
                if (out.alternatives.empty() && !j.right.empty()) offer(matchingEnding(prefix,j.right),90);
                if (!out.alternatives.empty() && j.right.empty())
                    for (auto suffix:known) offer(suffix,65);
            }
            break;
        }
        case Action::reply:break;
        }
    }
};

Text lineEndings(View original,Text output) {
    if (original.find_first_of(L"\r\n")==View::npos) return output;
    replaceAll(output,L"\\r\\n",L"\n");
    replaceAll(output,L"\\n",L"\n");
    replaceAll(output,L"\\r",L"\n");
    replaceAll(output,L"\r\n",L"\n");
    if (original.find(L"\r\n")!=View::npos) replaceAll(output,L"\n",L"\r\n");
    else if (original.find(L'\r')!=View::npos) replaceAll(output,L"\n",L"\r");
    return output;
}
bool hasScript(View text,Language target) {
    for (wchar_t c:text) {
        if (target==en && ((c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z'))) return true;
        if (target==ja && c>=0x3040 && c<=0x30ff) return true;
        if (target!=en && c>=0x3400 && c<=0x9fff) return true;
    }
    return false;
}
bool fits(const Job& j,View value) {
    if (value.empty() || value.find(L"<|")!=View::npos) return false;
    const auto a=j.request.action;
    if (a==Action::explain) {
        if (j.options.zhuyin && hasScript(j.original,zh) &&
            value.find_first_of(L"ㄅㄆㄇㄈㄉㄊㄋㄌㄍㄎㄏㄐㄑㄒㄓㄔㄕㄖㄗㄘㄙㄧㄨㄩ")==View::npos) return false;
        return true;
    }
    // Don't duplicate a neighboring clause or include prompt field labels
    // in a span replacement, even if the reader asks for another version.
    if (value.starts_with(L"Target:") || value.starts_with(L"Context only:") ||
        (j.left.size()>=5 && value.starts_with(j.left)) ||
        (a!=Action::complete && j.right.size()>=5 && value.ends_with(j.right))) return false;
    if (a==Action::translate || a==Action::reply) {
        if (!hasScript(value,j.request.target)) return false;
        if (a==Action::reply) {
            const Text context=lower(j.original+L" "+j.request.instruction);
            const Text folded=lower(value);
            for (auto term:{L"attached",L"attachment",L"enclosed",L"添付",L"附件"})
                if (folded.find(term)!=Text::npos && context.find(term)==Text::npos) return false;
            for (auto c:value) if (c>=L'0' && c<=L'9' && context.find(c)==Text::npos) return false;
        }
        return true;
    }
    if (a==Action::chinese) return hasScript(value,zh);
    if (a==Action::japanese) return hasScript(value,ja);
    if (a==Action::english) return hasScript(value,en);
    if (a==Action::review || a==Action::rewrite || a==Action::replace) {
        if (hasScript(j.original,zh) && !hasScript(value,zh)) return false;
        if (!hasScript(j.original,ja) && hasScript(j.original,en) && !hasScript(value,en)) return false;
    }
    if (a==Action::reconsider && j.original.size()<=ReadingLimit && j.original.find(L' ')==Text::npos) {
        if (value.size()>j.original.size()*2+3 || value.find_first_of(L".!?。！？")!=View::npos) return false;
        if (j.options.zhuyin && !hasScript(j.original,zh) && hasScript(value,zh) && j.readings.phonetic.empty()) return false;
    }
    return true;
}
}
bool hasEnding(View left) {return sendRequest(left) || model::canResume(left) || !afterPunctuation(left).best.empty();}
bool hasSense(View raw) {return classify(raw)!=Reading::other;}
Language continuationLanguage(View left) {
    // A clause can finish in kanji. Kana in an earlier clause should not
    // divert a later Mandarin continuation to the Japanese model.
    const auto last=left.find_last_not_of(L" \t\r\n.,;:。！？!?，、；：");
    if (last==View::npos) return en;
    const bool wide=left.substr(last+1).find_first_of(L"。！？，、；：")!=View::npos;
    const bool colon=left.substr(last+1).find_first_of(L":：")!=View::npos;
    left=left.substr(0,last+1);
    auto tail=left.substr(left.find_last_of(L"\r\n。！？!?，、；：,;:")+1);
    // Split after a sentence period without splitting a name such as Node.js.
    for (auto p=tail.rfind(L'.');p!=View::npos;p=p ? tail.rfind(L'.',p-1) : View::npos) {
        if (p+1<tail.size() && (tail[p+1]==L' ' || tail[p+1]==L'\t' || tail[p+1]>=0x3040)) {
            tail.remove_prefix(p+1);
            break;
        }
    }
    if (colon) {
        const auto label=tail.substr(tail.find_last_of(L" \t")+1);
        if (const auto language=languageLabel(label)) return *language;
    }
    // A trailing English name or product followed by full-width punctuation
    // often belongs to an otherwise unspaced Japanese or Chinese clause.
    if (script(tail)==en) {
        // An isolated product/identifier inside an Asian clause is not a
        // switch to English. Several English words are stronger evidence.
        const auto name=tail.find_last_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+#._");
        if (name!=View::npos) {
            const auto product=tail.substr(name+1);
            const auto before=tail.substr(0,name+1).find_last_not_of(L" \t");
            if (before!=View::npos && tail[before]>=0x3040 && !product.empty() &&
                (wide || (product.front()>=L'A' && product.front()<=L'Z') ||
                 product.find_first_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+#")!=View::npos))
                tail=tail.substr(0,before+1);
        }
    }
    const auto language=script(tail);
    if (language==zh && std::any_of(tail.begin(),tail.end(),[](wchar_t c){return c>=0x3040 && c<=0x30ff;}))
        return ja;
    return language;
}
Text traditionalEnding(View text,bool hongKong,View left) {
    auto value=mapChinese(text,true,hongKong,left);
    // The context model's web-link label has a Taiwan surface form.
    // Apply it only to the proposed insertion, never to the writer's text.
    if (!hongKong) replaceAll(value,L"鏈接",L"連結");
    return value;
}
void contextual(const RankRequest& job,Ranking& result) {
    auto& a=job.assist;
    if (!a.enabled || a.manual) return;
    if (a.ordering && !job.choices.empty() && hasSense(job.raw)) {
        auto preferred=sense(job.raw,lower(job.left+L" "+job.right));
        if (!preferred.empty()) for (size_t i=0;i<std::min(job.choices.size(),MaxChoices);++i)
            if (job.choices[i]==preferred || (preferred==L"理髮" && job.choices[i]==L"理发") ||
                (preferred==L"權利" && job.choices[i]==L"权利") || (preferred==L"權力" && job.choices[i]==L"权力")) {
                result.bonus[i]=120;
                result.assisted=true;
            }
    }
    if (a.completion && (job.right.empty() || job.allowContinuation)) {
        const auto prefix=job.left+job.raw;
        if (job.allowContinuation && !job.finishWord && job.raw.empty()) {
            auto value=a.paragraph ? paragraphEnding(prefix) : Text{};
            unsigned confidence=94;
            if (value.empty() && (a.paragraph || job.styles)) {
                value=styledEnding(prefix,contextTone(prefix,job.styles.get()));
                confidence=91;
            }
            if (!value.empty()) {
                result.ghost=std::move(value);
                result.assisted=true;
                result.confidence=confidence;
                return;
            }
        }
        if (!result.ghost.empty()) return;
        if (job.finishWord && job.allowContinuation) {
            auto target=contextualWord(prefix);
            if (!target.empty() && target.starts_with(job.raw)) {
                result.ghost=target.substr(job.raw.size());
                result.finishWord=true;
                result.confidence=95;
            }
        }
        if (result.ghost.empty()) {
            const auto continuation=afterPunctuation(prefix);
            if (!continuation.best.empty()) {
                result.ghost=continuation.best;
                if (prefix.ends_with(L' ') && result.ghost.starts_with(L' ')) result.ghost.erase(0,1);
                else if (!prefix.ends_with(L' ') && letter(result.ghost.front())) result.ghost.insert(0,1,L' ');
                result.confidence=continuation.confidence;
            } else {
                result.ghost=ending(prefix);
                if (!result.ghost.empty()) result.confidence=92;
            }
        }
        if (!result.ghost.empty()) result.assisted=true;
    }
}
Result evaluate(const Job& j,Ticket ticket,const std::function<void(const Result&)>& preview) {
    Result result;
    if (!j || !allowed(j.options,j.request.action) || j.original.empty() || j.original.size()>PassageLimit ||
        j.request.tone>Tone::natural || j.request.target>zh || ticket.cancelled()) {
        result.message=j.error.empty() ? L"Request unavailable." : j.error;
        return result;
    }
    Suggestions suggestions(j,result);
    suggestions.rules();
    const auto action=j.request.action;
    // A language model may not weaken explicit Mandarin tone constraints,
    // even if it can infer a more common homophone from the context.
    const bool restrictedReading=action<=Action::chinese && j.options.zhuyin &&
        (!j.readings.phonetic.empty() || action==Action::chinese);
    const bool knownUsage=action==Action::explain && (j.original==L"手紙" || j.original==L"手纸");
    const bool fixedCompletion=action==Action::complete && (j.constrainedWord || !j.keep.empty() ||
        (!j.request.version && j.request.instruction.empty() && result.alternatives.size()>1));
    const bool hasProvider=j.options.models.qwen() ||
        (action==Action::complete && j.options.models.compact() && compactCompletion(j));
    if (hasProvider && j.request.useModel && !restrictedReading && !knownUsage && !fixedCompletion && !ticket.cancelled()) {
        if (preview && !result.alternatives.empty()) preview(result);
        if (ticket.cancelled()) return {};
        if (action==Action::complete && (j.incompleteWord || !j.wordEndings.empty()) && !j.request.version &&
            j.request.tone==Tone::neutral && j.request.instruction.empty() && result.alternatives.empty() &&
            std::all_of(j.styles.begin(),j.styles.end(),[](const Style& e){return e.kind==StyleKind::avoid;}) &&
            j.options.models.compact() && typingAvailable()) {
            auto suffix=j.wordEndings.empty() ? Text{} : finishWord(j.original,result,ticket,j.options.models);
            if (ticket.cancelled()) return {};
            if (!suffix.empty() && std::find(j.wordEndings.begin(),j.wordEndings.end(),suffix)!=j.wordEndings.end() &&
                fitsWordEnding(View(j.original).substr(j.original.rfind(L' ')+1),suffix,j.right) &&
                permitsContinuation(j.original,suffix,j.right,j.styles)) {
                result.generated=true;
                result.alternatives.push_back({std::move(suffix),L"Local LLM · finish this word",{},WordScore});
                return result;
            }
            // An already complete word can still take a phrase after it.
            if (j.incompleteWord || !suffix.empty()) {
                result.message=L"No reliable word ending found.";
                return result;
            }
        }
        Text value=generate(j,result,ticket);
        if (ticket.cancelled()) return {};
        if (!value.empty()) {
            while (!value.empty() && (value.back()==L'\n' || value.back()==L'\r')) value.pop_back();
            if (value.size()>=2 && value.front()==L'"' && value.back()==L'"' && !j.original.starts_with(L"\"") &&
                std::count(value.begin(),value.end(),L'"')==2)
                value=value.substr(1,value.size()-2);
            if (action!=Action::explain) value=lineEndings(j.original,std::move(value));
            if ((action==Action::translate || action==Action::reply) && j.request.target==zh && !value.empty())
                value=regional(j,value);
            if ((action==Action::symbol && value.size()>4) || !fits(j,value) ||
                (action==Action::complete && !prepareEnding(j,value,compactCompletion(j)))) value.clear();
            const auto n=result.alternatives.size();
            if (n==MaxChoices) result.alternatives.pop_back();
            suggestions.add(value,L"Local LLM · check meaning and tone",action==Action::rewrite || action==Action::typography,
                            action==Action::complete ? PhraseScore : 0,action==Action::rewrite ? j.request.tone : Tone::neutral);
            auto& alts=result.alternatives;
            auto match=std::find_if(alts.begin(),alts.end(),[&](const auto& a){return a.text==value;});
            result.generated=action!=Action::complete || match!=alts.end();
            if (match!=alts.end() && (!j.request.instruction.empty() || action==Action::rewrite ||
                action==Action::explain || (j.request.version && action==Action::complete)))
                std::rotate(alts.begin(),match,match+1);
            else if (match==alts.end() && action!=Action::complete && value!=j.original)
                result.message=L"The generated wording did not pass the preservation checks.";
        } else if (action!=Action::complete || !result.workerKiB)
            result.message=L"Model unavailable or response incomplete. Showing built-in results.";
    }
    if (action==Action::complete && !j.request.version && j.request.instruction.empty())
        std::stable_sort(result.alternatives.begin(),result.alternatives.end(),
            [](const Alternative& a,const Alternative& b){return a.confidence>b.confidence;});
    if (result.alternatives.empty() && result.message.empty())
        result.message=action==Action::complete ? L"No reliable continuation found. The original is unchanged." :
            L"No reliable change found. The original is unchanged.";
    if (j.request.version && result.alternatives.size()>1 &&
        (!result.generated || (action!=Action::rewrite && action!=Action::explain &&
          action!=Action::reply && action!=Action::complete))) {
        auto& alts=result.alternatives;
        std::rotate(alts.begin(),alts.begin()+j.request.version%alts.size(),alts.end());
    }
    return result;
}
} // namespace mori::assist
