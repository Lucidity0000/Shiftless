#include "mori.h"
#include <algorithm>
#include <cstring>
#include <limits>

namespace mori {
namespace {
constexpr uint32_t directory = 8 + 65537 * 4;
uint32_t read32(const uint8_t* p) {
    uint32_t val;
    std::memcpy(&val,p,4);
    return val;
}
struct Syllable { View latin, kana; };
constexpr Syllable syllables[] = {
    {L"kya",L"きゃ"},{L"kyu",L"きゅ"},{L"kyo",L"きょ"},{L"kye",L"きぇ"},
    {L"gya",L"ぎゃ"},{L"gyu",L"ぎゅ"},{L"gyo",L"ぎょ"},
    {L"sha",L"しゃ"},{L"shu",L"しゅ"},{L"sho",L"しょ"},{L"she",L"しぇ"},
    {L"sya",L"しゃ"},{L"syu",L"しゅ"},{L"syo",L"しょ"},{L"shi",L"し"},
    {L"jya",L"じゃ"},{L"jyu",L"じゅ"},{L"jyo",L"じょ"},
    {L"zya",L"じゃ"},{L"zyu",L"じゅ"},{L"zyo",L"じょ"},
    {L"cha",L"ちゃ"},{L"chu",L"ちゅ"},{L"cho",L"ちょ"},{L"che",L"ちぇ"},{L"chi",L"ち"},
    {L"tya",L"ちゃ"},{L"tyu",L"ちゅ"},{L"tyo",L"ちょ"},{L"tsu",L"つ"},
    {L"nya",L"にゃ"},{L"nyu",L"にゅ"},{L"nyo",L"にょ"},
    {L"hya",L"ひゃ"},{L"hyu",L"ひゅ"},{L"hyo",L"ひょ"},
    {L"bya",L"びゃ"},{L"byu",L"びゅ"},{L"byo",L"びょ"},
    {L"pya",L"ぴゃ"},{L"pyu",L"ぴゅ"},{L"pyo",L"ぴょ"},
    {L"mya",L"みゃ"},{L"myu",L"みゅ"},{L"myo",L"みょ"},
    {L"rya",L"りゃ"},{L"ryu",L"りゅ"},{L"ryo",L"りょ"},
    {L"xtsu",L"っ"},{L"ltsu",L"っ"},{L"xtu",L"っ"},{L"ltu",L"っ"},
    {L"thi",L"てぃ"},{L"dhi",L"でぃ"},{L"twu",L"とぅ"},{L"dwu",L"どぅ"},
    {L"ja",L"じゃ"},{L"ji",L"じ"},{L"ju",L"じゅ"},{L"je",L"じぇ"},{L"jo",L"じょ"},
    {L"fa",L"ふぁ"},{L"fi",L"ふぃ"},{L"fu",L"ふ"},{L"fe",L"ふぇ"},{L"fo",L"ふぉ"},
    {L"va",L"ゔぁ"},{L"vi",L"ゔぃ"},{L"vu",L"ゔ"},{L"ve",L"ゔぇ"},{L"vo",L"ゔぉ"},
    {L"wa",L"わ"},{L"wi",L"うぃ"},{L"we",L"うぇ"},{L"wo",L"を"},
    {L"ya",L"や"},{L"yu",L"ゆ"},{L"yo",L"よ"},{L"-",L"ー"}
};
constexpr View vowels = L"aiueo", consonants = L"kgsztdnhbpmrxl";
constexpr View rows[] = {L"かきくけこ",L"がぎぐげご",L"さしすせそ",L"ざじずぜぞ",
    L"たちつてと",L"だぢづでど",L"なにぬねの",L"はひふへほ",L"ばびぶべぼ",L"ぱぴぷぺぽ",
    L"まみむめも",L"らりるれろ",L"ぁぃぅぇぉ",L"ぁぃぅぇぉ"};
} // namespace

Text hiragana(View s) {
    Text result;
    result.reserve(s.size());
    while (!s.empty()) {
        const wchar_t first = s[0], second = s.size() > 1 ? s[1] : 0;
        const auto v = vowels.find(first);
        if (v != View::npos) {
            result += L"あいうえお"[v];
            s.remove_prefix(1);
        } else if (first == L'n' && second != L'y' && vowels.find(second) == View::npos) {
            result += L'ん';
            s.remove_prefix(second == L'\'' || s == L"nn" ? 2 : 1);
        } else if ((first == second && first != L'-') || s.starts_with(L"tch")) {
            result += L'っ';
            s.remove_prefix(1);
        } else if (const auto row = consonants.find(first), col = vowels.find(second);
                   row != View::npos && col != View::npos && !rows[row].empty()) {
            result += rows[row][col];
            s.remove_prefix(2);
        } else {
            const auto it = std::find_if(std::begin(syllables),std::end(syllables),
                [s](const auto& part){return s.starts_with(part.latin);});
            if (it == std::end(syllables)) return {};
            result += it->kana;
            s.remove_prefix(it->latin.size());
        }
    }
    return result;
}
Text katakana(View hira) {
    Text out(hira);
    for (auto& c : out) if (c >= 0x3041 && c <= 0x3096) c += 0x60;
    return out;
}

Lexicon::Lexicon(const void* data, size_t size) {
    static_assert(sizeof(wchar_t) == 2, "This Windows pack stores UTF-16LE");
    const auto* b = static_cast<const uint8_t*>(data);
    if (b && size >= directory && std::memcmp(b,"MORI0001",8) == 0 &&
        read32(b+8) == directory && read32(b+directory-4) == size) {
        bytes_ = b;
        size_ = size;
    }
}
Text Lexicon::Match::text() const {
    Text value(length,L'\0');
    if (length) std::memcpy(value.data(), data, length*2);
    return value;
}
size_t Lexicon::find(Language language, View key, Match* matches, size_t cap) const {
    if (!bytes_ || key.empty() || key.size() > 32) return 0;
    uint8_t encoded[32];
    uint32_t hash = static_cast<uint32_t>(language) + 1;
    const int base = language == Language::japanese ? 0x3000 : 0;
    for (size_t i=0; i<key.size(); ++i) {
        const int c = key[i] - base;
        if (c < 0 || c > 255) return 0;
        encoded[i] = static_cast<uint8_t>(c);
        hash = (hash * 40503u + c) & 65535u;
    }
    const auto* slot = bytes_ + 8 + hash*4;
    size_t pos = read32(slot), end = read32(slot+4), count = 0;
    if (pos < directory || end > size_) return 0;
    while (pos+4 <= end && count < cap) {
        const auto* p = bytes_+pos;
        pos += 4 + p[1] + 2*p[2];
        if (pos > end) break;
        if (p[0] == static_cast<uint8_t>(language) && p[1] == key.size() &&
            std::memcmp(p+4,encoded,key.size()) == 0)
            matches[count++] = {p+4+p[1],p[2],p[3]};
    }
    return count;
}
bool Lexicon::english(View key) const {
    Match match;
    return find(Language::english,key,&match,1) != 0;
}

void Lexicon::paths(Panel& menu, Language lang, View key, Language context, bool guarded, bool traditional) const {
    const bool jp = lang == Language::japanese;
    const int prior = context == lang ? 18 : 0;
    Match matches[MaxChoices];
    const size_t cap=menu.intent==Intent::reparse ? MaxChoices : 8;
    const bool native=traditional && !jp && traditionalPy_;
    const auto exact=native ? traditionalFind(key,matches,cap) : 0;
    const auto n=exact ? exact : find(lang,key,matches,cap);
    for (size_t i=0; i<n; ++i) {
        const int score = 85 + matches[i].weight/6 + prior - int(i);
        const bool confident = i == 0 && !guarded && menu.raw.size() >= 5 &&
            (jp ? key.size() >= 3 : matches[i].length >= 2) &&
            (matches[i].weight >= 94 || context == lang);
        menu.offer(matches[i].text(),lang,Source::conversion,score,confident,exact!=0);
    }
    // Bounded Viterbi over complete readings. Keep only backpointers and
    // never join an arbitrary untranslated tail to a converted prefix.
    if (n || key.size() < 3 || key.size() > ReadingLimit) return;
    struct Path {
        int score = -100000, pieces = 0;
        size_t prev = 0;
        Match best{};
        bool native=false;
    };
    std::array<Path,ReadingLimit+1> path;
    path[0].score = 0;
    for (size_t start=0; start<key.size(); ++start) {
        if (path[start].score < -90000 || path[start].pieces >= 10) continue;
        const size_t limit = std::min(key.size(), start+(jp ? 12 : 18));
        for (size_t end=start+1; end<=limit; ++end) {
            Match best;
            const auto piece=key.substr(start,end-start);
            const bool hit=native && traditionalFind(piece,&best,1);
            if (!hit && !find(lang,piece,&best,1)) continue;
            const int score = path[start].score + best.weight - 280;
            if (score > path[end].score)
                path[end] = {score,path[start].pieces+1,start,best,hit && (!start || path[start].native)};
        }
    }
    const auto total = path[key.size()];
    if (!total.pieces) return;
    Text result;
    for (size_t i=key.size(); i; i=path[i].prev) result.insert(0,path[i].best.text());
    const int strength = 280 + total.score / total.pieces;
    const bool confident = !guarded && menu.raw.size() >= 7 && strength >= 130 &&
                           total.pieces <= 5 && (context == lang || !jp);
    menu.offer(std::move(result),lang,Source::conversion,60 + strength/7 + prior + (confident ? 18 : 0),confident,total.native);
}

void Lexicon::convert(Panel& panel, View reading, Language context, bool guarded, Options options) const {
    if (reading.empty() || reading.size() > ReadingLimit) return;
    auto hira = hiragana(reading);
    if (hira.empty() && std::all_of(reading.begin(),reading.end(),[](wchar_t c){
        return (c>=0x3041 && c<=0x3096) || (c>=0x30a1 && c<=0x30f6) || c==L'ー';
    })) {
        hira=reading;
        for (auto& c:hira) if (c>=0x30a1 && c<=0x30f6) c-=0x60;
        panel.offer(hira,Language::japanese,Source::kana,58);
    }
    if (!hira.empty()) {
        paths(panel,Language::japanese,hira,context,guarded);
        panel.offer(hira,Language::japanese,Source::kana,58);
        panel.offer(katakana(hira),Language::japanese,Source::kana,52);
    }
    if (!options.zhuyin && reading.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz'") == View::npos) {
        if (reading.find(L'\'') == View::npos) paths(panel,Language::chinese,reading,context,guarded,options.traditional);
        else {
            Text joined(reading);
            std::erase(joined,L'\'');
            if (!joined.empty()) paths(panel,Language::chinese,joined,context,guarded,options.traditional);
        }
        if (panel.intent==Intent::reparse && reading.size()>=3 && reading.size()<=32) {
            // Substitute a single common pronunciation contrast. Exact
            // dictionary hits outrank fuzzy ones. Never invent a phrase
            // by joining unmatched fragments of the altered spelling.
            constexpr struct Pair {View a,b;} contrasts[]={
                {L"zh",L"z"},{L"ch",L"c"},{L"sh",L"s"},{L"n",L"l"},{L"f",L"h"},
                {L"ang",L"an"},{L"eng",L"en"},{L"ing",L"in"}
            };
            Text altered(reading);
            std::erase(altered,L'\'');
            auto probe=[&](size_t at,View from,View to) {
                if (altered.compare(at,from.size(),from)!=0) return;
                altered.replace(at,from.size(),to);
                Match candidates[3];
                const auto native=options.traditional ? traditionalFind(altered,candidates,3) : 0;
                const auto n=native ? native : find(Language::chinese,altered,candidates,3);
                for (size_t j=0;j<n;++j)
                    panel.offer(candidates[j].text(),Language::chinese,Source::rescue,
                                70+candidates[j].weight/12-int(j),false,native!=0);
                altered.replace(at,to.size(),from);
            };
            for (size_t i=0;i<altered.size();++i) for (const auto& [a,b]:contrasts) {
                probe(i,a,b);
                probe(i,b,a);
            }
        }
    }
}
} // namespace mori
