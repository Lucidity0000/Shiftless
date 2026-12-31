#include "readings.h"
#include "assist_internal.h"
#include "words.h"
#include "writing.h"
#include <algorithm>

namespace mori::assist {
namespace {
// Lexicon::zhuyin has already parsed both physical keys and direct input.
// An omitted tone can match a known tone. Every supplied tone must agree
// on its syllable, and a missing tone alone is not an incomplete reading.
bool extendsZhuyin(View typed,View full) {
    constexpr View tones=L"ˉˊˇˋ˙";
    while (!typed.empty() && !full.empty()) {
        if (typed.front()==full.front()) typed.remove_prefix(1);
        else if (tones.find(full.front())==View::npos) return false;
        full.remove_prefix(1);
    }
    return typed.empty() && full.find_first_not_of(tones)!=View::npos;
}
constexpr words::Row phonetic[]={
    {L"ㄋㄧˇㄏㄠˇ",L"你好"},{L"ㄋㄧㄣˊㄏㄠˇ",L"您好"},
    {L"ㄒㄧㄝˋㄒㄧㄝ˙",L"谢谢"},{L"ㄗㄞˋㄐㄧㄢˋ",L"再见"},
    {L"ㄓㄨㄥˉㄨㄣˊ",L"中文"},{L"ㄓㄨㄥˉㄍㄨㄛˊ",L"中国"},
    {L"ㄉㄧㄢˋㄋㄠˇ",L"电脑"},{L"ㄕㄡˇㄐㄧˉ",L"手机"},
    {L"ㄊㄞˊㄨㄢˉ",L"台湾"},{L"ㄒㄧㄤˉㄍㄤˇ",L"香港"},
    {L"ㄓㄨˋㄧㄣˉ",L"注音"},{L"ㄕㄨˉㄖㄨˋㄈㄚˇ",L"输入法"},
    {L"ㄐㄧㄣˉㄊㄧㄢˉ",L"今天"},{L"ㄇㄧㄥˊㄊㄧㄢˉ",L"明天"},
    {L"ㄕˋㄐㄧㄝˋ",L"世界"},{L"ㄊㄧㄢˉㄑㄧˋ",L"天气"}
};
}
void predictReadings(const Session& session,Context ctx,Panel& menu) {
    const auto& o=session.options();
    const auto& a=o.assist;
    const View raw=menu.raw;
    if (!a.enabled || a.manual || !a.completion || a.minConfidence>85 || o.mode==Mode::code ||
        o.mode==Mode::literal || !ctx.allowed() || !ctx.selected.empty() || !ctx.right.empty() ||
        menu.expanded || menu.dismissed || !menu.ghost.empty() || raw.size()<3 || raw.size()>ReadingLimit ||
        raw.size()!=menu.before || !ctx.left.ends_with(raw) || session.rejected(raw) || session.rejected(ctx.left))
        return;
    const auto before=ctx.left.substr(0,ctx.left.size()-raw.size());
    const bool bopomofo=o.zhuyin && !menu.phonetic.empty();
    if (!bopomofo && (raw.size()<4 || raw.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz")!=View::npos ||
        session.lexicon().english(raw) || session.vocabulary().lookup(raw) || technical(ctx))) return;
    if (std::any_of(session.styles().begin(),session.styles().end(),[&](const Style& style) {
        return (style.kind==StyleKind::preserve || style.kind==StyleKind::name) && lower(style.key)==raw;
    })) return;
    const int ceiling=!menu.choices.empty() && menu.choices.front().automatic ? menu.choices.front().score-1 : 160;
    auto offer=[&](View value,Language language,size_t missing) {
        if (value.size()>a.maxLength || missing>6) return;
        Text rendered=language==Language::chinese && o.traditional ?
            mapChinese(value,true,o.hongKong,before) : Text(value);
        if (session.rejected(rendered) || !permitsContinuation(before,rendered,{},session.styles()) ||
            std::any_of(menu.choices.begin(),menu.choices.end(),[&](const Choice& existing) {
                return existing.text==rendered;
            })) return;
        const int rank=148-int(missing)*3+(script(before)==language ? 8 : 0);
        menu.offer(std::move(rendered),language,Source::conversion,std::min(rank,ceiling));
    };
    if (bopomofo) {
        for (auto [key,value]:phonetic)
            if (extendsZhuyin(menu.phonetic,key))
                offer(value,Language::chinese,key.size()-menu.phonetic.size());
        return;
    }
    auto match=[&](const auto& entries,Language language) {
        for (auto [key,value]:entries)
            if (key.size()>raw.size() && key.starts_with(raw))
                offer(value,language,key.size()-raw.size());
    };
    if (!o.zhuyin) match(words::chinese,Language::chinese);
    match(words::japanese,Language::japanese);
}
}
