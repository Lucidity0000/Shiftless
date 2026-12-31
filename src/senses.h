#pragma once
#include "mori.h"
#include <algorithm>

namespace mori::senses {
// The same cues work on mixed-language text and either Mandarin keyboard.
// Zhuyin can only reorder exact candidates whose tones have been checked.
struct Sense {
    View reading, spelling, cues, traditional{};
};
constexpr Sense japanese[]={
    {L"kami",L"紙",L"paper|printer|print|印刷|用紙|折り|書く|一枚|折る|列印"},
    {L"kami",L"髪",L"hair|haircut|salon|shampoo|美容院|理髪|洗う|切る|長い|頭髮"},
    {L"kami",L"神",L"god|shrine|temple|prayer|神社|教会|祈る|祈り|信仰"},
    {L"ame",L"雨",L"rain|umbrella|forecast|weather|傘|天気|降る|予報|下雨"},
    {L"ame",L"飴",L"sweet|candy|sugar|甘い|お菓子|なめる|舐める|糖果"},
    {L"kikai",L"機械",L"machine|factory|repair|工場|修理|装置|機器"},
    {L"kikai",L"機会",L"opportunity|chance|貴重|得る|逃す|好機|機會"},
    {L"kaeru",L"帰る",L"home|return|家に|帰宅|実家|回家"},
    {L"kaeru",L"変える",L"change|modify|設定|予定を|方法を|色を"},
    {L"kaeru",L"蛙",L"frog|pond|池|鳴き声|青蛙"},
    {L"hana",L"花",L"flower|bloom|garden|庭|咲く|花瓶|花園"},
    {L"hana",L"鼻",L"nose|sneeze|allergy|風邪|くしゃみ|鼻水|鼻子"},
    {L"kumo",L"雲",L"cloud|sky|空に|天気|空を|天空"},
    {L"kumo",L"蜘蛛",L"spider|web|insect|糸|巣|虫|蜘蛛"}
};
constexpr Sense mandarin[]={
    {L"yiyuan",L"医院",L"hospital|doctor|patient|medical|医生|醫生|病人|看病|急诊|急診|病院",L"醫院"},
    {L"yiyuan",L"议员",L"parliament|election|legislator|选举|選舉|選挙|国会|國會|投票|当选|當選",L"議員"},
    {L"yiyuan",L"意愿",L"wishes|wish|willingness|个人|個人|尊重|本人",L"意願"},
    {L"yiyuan",L"亿元",L"billion|revenue|投资|投資|营收|營收|预算|預算",L"億元"},
    {L"gongshi",L"公式",L"formula|equation|math|计算|計算|数学|數學|代入"},
    {L"gongshi",L"共识",L"consensus|agreement|达成|達成|谈判|談判",L"共識"},
    {L"gongshi",L"工时",L"hours|overtime|加班|薪资|薪資|打卡",L"工時"},
    {L"quanli",L"权利",L"rights|freedom|vote|公民|保障|维护|維護|投票|合法|人身",L"權利"},
    {L"quanli",L"权力",L"power|authority|滥用|濫用|掌握|行使公|政治",L"權力"},
    {L"quanli",L"全力",L"effort|以赴|尽|盡|使出"},
    {L"lifa",L"理发",L"haircut|salon|barber|剪头发|剪頭髮|发型|髮型|理髮店",L"理髮"},
    {L"lifa",L"立法",L"law|parliament|legislation|国会|國會|议会|議會|法案|法律"},
    {L"shijian",L"时间",L"time|clock|几点|幾點|安排|约定|約定",L"時間"},
    {L"shijian",L"事件",L"incident|event|发生|發生|调查|調查|突发|突發"},
    {L"shijian",L"实践",L"practice|theory|理论|理論|付诸|付諸",L"實踐"}
};
inline bool mentions(View context,View cues) {
    auto letter=[](wchar_t c){return c>=L'a' && c<=L'z';};
    while (!cues.empty()) {
        const auto end=cues.find(L'|');
        auto cue=cues.substr(0,end);
        for (size_t at=context.find(cue);at!=View::npos;at=context.find(cue,at+1)) {
            const auto stop=at+cue.size();
            if (!letter(cue.front()) || ((!at || !letter(context[at-1])) &&
                (stop==context.size() || !letter(context[stop])))) return true;
        }
        if (end==View::npos) break;
        cues.remove_prefix(end+1);
    }
    return false;
}
inline void rank(Panel& panel,View left,View right,bool pinyin) {
    if (left.empty() && right.empty()) return;
    const bool phonetic=!panel.phonetic.empty();
    View raw=panel.raw;
    Text normalized;
    if (!phonetic && panel.intent==Intent::reparse && raw.size()<=10) {
        // A selected reading can be kana or separated romanized syllables.
        // Normalize only for cue lookup; retain the original replacement span.
        if (!raw.empty() && raw.front()>=0x3041 && raw.front()<=0x30f6) {
            for (const auto& row:japanese) {
                auto kana=hiragana(row.reading);
                if (raw==kana || raw==katakana(kana)) {raw=row.reading;break;}
            }
        } else {
            normalized=lower(raw);
            std::erase(normalized,L' ');
            std::erase(normalized,L'\'');
            raw=normalized;
        }
    }
    if (!phonetic && (raw.size()<3 || raw.size()>7)) return;
    const auto before=left.substr(left.find_last_of(L"\r\n。！？.!?;；")+1);
    const auto after=right.substr(0,right.find_first_of(L"\r\n。！？.!?;；"));
    Text context;
    const Sense* preferred=nullptr;
    auto lookup=[&](const auto& rows, Language language) {
        for (const auto& row:rows) {
            if (phonetic) {
                if (std::none_of(panel.choices.begin(),panel.choices.end(),[&](const Choice& c){
                    return c.source==Source::conversion && (c.text==row.spelling || c.text==row.traditional);
                })) continue;
            } else if (raw!=row.reading) continue;
            if (context.empty()) context=lower(before.substr(before.size()-std::min<size_t>(32,before.size())))+
                                         L" "+lower(after);
            if (!mentions(context,row.cues)) continue;
            if (preferred) return; // Conflicting cues leave the original order alone.
            preferred=&row;
        }
        if (!preferred) return;
        auto found=std::find_if(panel.choices.begin(),panel.choices.end(),[&](const Choice& c){
            return c.source==Source::conversion && c.language==language &&
                (c.text==preferred->spelling || c.text==preferred->traditional);
        });
        const bool automatic=!panel.choices.empty() && panel.choices.front().automatic &&
            panel.choices.front().language==language && found!=panel.choices.end();
        if (found!=panel.choices.end())
            panel.offer(found->text,language,Source::conversion,204,automatic,found->nativeTraditional);
        else if (!phonetic) panel.offer(Text(preferred->spelling),language,Source::conversion,204);
    };
    if (!phonetic) lookup(japanese,Language::japanese);
    if (!preferred && (phonetic || pinyin)) lookup(mandarin,Language::chinese);
}
} // namespace mori::senses
