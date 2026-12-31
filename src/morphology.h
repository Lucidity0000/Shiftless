#pragma once
#include "words.h"
#include <array>

// Grammar classes shared by the word model and the small conjugation lexicon.
// All weights are integer preferences; only relative differences matter.
namespace mori::morph {
enum Tag : uint8_t {
    start, english, functionWord,
    zNoun, zPronoun, zTime, zVerb, zModal, zGo, zPlace, zLink, zQuality, zAdverb, zParticle, zLocation,
    zPossessive, zNumeral, zMeasure, zRequest,
    jNoun, jPerson, jPlace, jTopic, jObject, jParticle, jVerb, jAdj, jEnd, jAdverb,
    jStem, jPolite, jIchidan, jTeStem, jDeStem, jTeEnding, jDeEnding, jAdjStem, jAdjEnding,
    jNegativeStem, jNegativeEnding
};
constexpr Language language(uint8_t tag) {
    return tag>=jNoun ? Language::japanese : tag>=zNoun ? Language::chinese : Language::english;
}
constexpr bool stem(uint8_t tag) {
    return tag==jIchidan || tag==jStem || tag==jTeStem || tag==jDeStem || tag==jAdjStem || tag==jNegativeStem;
}
constexpr bool inflection(uint8_t tag) {
    return tag==jPolite || tag==jTeEnding || tag==jDeEnding || tag==jAdjEnding || tag==jNegativeEnding;
}
struct Word { View key, value; Tag tag; };
constexpr Word extra[] = {
    {L"ai",L"爱",zVerb},{L"ta",L"他",zPronoun},{L"nin",L"您",zPronoun},
    {L"qu",L"去",zGo},{L"lai",L"来",zGo},{L"dao",L"到",zGo},{L"hui",L"回",zGo},
    {L"zou",L"走",zVerb},{L"kan",L"看",zVerb},{L"ting",L"听",zVerb},{L"mai",L"买",zVerb},
    {L"chi",L"吃",zVerb},{L"he",L"喝",zVerb},{L"shuo",L"说",zVerb},{L"xie",L"写",zVerb},
    {L"xue",L"学",zVerb},{L"du",L"读",zVerb},{L"zuo",L"做",zVerb},
    {L"xue xi",L"学习",zVerb},{L"lianxi",L"练习",zVerb},{L"fanyi",L"翻译",zVerb},
    {L"tiao",L"条",zMeasure},{L"tai",L"台",zMeasure},{L"jian",L"件",zMeasure},
    {L"ri wen",L"日文",zNoun},{L"riwen",L"日文",zNoun},{L"yuyan",L"语言",zNoun},
    {L"yinyue",L"音乐",zNoun},{L"xinwen",L"新闻",zNoun},{L"youxi",L"游戏",zNoun},
    {L"shuxue",L"数学",zNoun},{L"wenti",L"问题",zNoun},{L"dongxi",L"东西",zNoun},
    {L"yao",L"要",zModal},{L"neng",L"能",zModal},{L"xiang",L"想",zModal},{L"hui",L"会",zModal},
    {L"ba",L"吧",zParticle},{L"le",L"了",zParticle},{L"ne",L"呢",zParticle},{L"de",L"的",zPossessive},
    {L"ni de",L"你的",zPossessive},{L"wo de",L"我的",zPossessive},{L"ta de",L"他的",zPossessive},
    {L"jiao",L"叫",zVerb},{L"zhidao",L"知道",zVerb},{L"ren shi",L"认识",zVerb},
    {L"jiu",L"就",zAdverb},{L"hai",L"还",zAdverb},{L"shei",L"谁",zPronoun},
    {L"duo",L"多",zQuality},{L"shao",L"少",zQuality},{L"gou",L"够",zQuality},{L"duoshao",L"多少",zNumeral},
    {L"kuai",L"快",zQuality},{L"man",L"慢",zQuality},{L"mang",L"忙",zQuality},
    {L"nan",L"难",zQuality},{L"rongyi",L"容易",zQuality},{L"you",L"有",zVerb},
    {L"renshi",L"认识",zVerb},{L"mingzi",L"名字",zNoun},{L"bangzhu",L"帮助",zNoun},
    {L"ren",L"人",zNoun},{L"zhe",L"这",zPronoun},{L"na",L"那",zPronoun},
    {L"yi",L"一",zNumeral},{L"liang",L"两",zNumeral},{L"san",L"三",zNumeral},
    {L"bei",L"杯",zMeasure},{L"ben",L"本",zMeasure},{L"ge",L"个",zMeasure},
    {L"fen",L"份",zMeasure},{L"ping",L"瓶",zMeasure},
    {L"ke yi",L"可以",zModal},{L"shen me",L"什么",zPronoun},{L"xiang qu",L"想去",zGo},
    {L"xi huan",L"喜欢",zVerb},{L"zhi dao",L"知道",zVerb},{L"shang hai",L"上海",zPlace},
    {L"meitian",L"每天",zTime},{L"xiageyue",L"下个月",zTime},{L"xiagexingqi",L"下个星期",zTime},
    {L"wanshang",L"晚上",zTime},{L"xiawu",L"下午",zTime},{L"zaoshang",L"早上",zTime},
    {L"shangwu",L"上午",zTime},{L"zhoumo",L"周末",zTime},{L"zhege",L"这个",zPronoun},
    {L"nage",L"那个",zPronoun},{L"hen",L"很",zAdverb},{L"bu",L"不",zAdverb},
    {L"ye",L"也",zAdverb},{L"zhen",L"真",zAdverb},{L"yiyang",L"一样",zQuality},
    {L"dou",L"都",zAdverb},{L"huanying",L"欢迎",zVerb},
    {L"yiding",L"一定",zAdverb},{L"yiqi",L"一起",zAdverb},{L"yijing",L"已经",zAdverb},
    {L"feichang",L"非常",zAdverb},{L"haochi",L"好吃",zQuality},{L"haokan",L"好看",zQuality},
    {L"piaoliang",L"漂亮",zQuality},{L"kaixin",L"开心",zQuality},{L"gaoxing",L"高兴",zQuality},
    {L"shangban",L"上班",zVerb},{L"chifan",L"吃饭",zVerb},{L"wan",L"玩",zVerb},
    {L"jia",L"家",zPlace},{L"gongsi",L"公司",zPlace},{L"nali",L"哪里",zPlace},
    {L"cha",L"茶",zNoun},{L"kafei",L"咖啡",zNoun},{L"fan",L"饭",zNoun},
    {L"shu",L"书",zNoun},{L"dianying",L"电影",zNoun},{L"zhongcan",L"中餐",zNoun},
    {L"shousi",L"寿司",zNoun},{L"hanbao",L"汉堡",zNoun},{L"yingwen",L"英文",zNoun},
    {L"zheli",L"这里",zPlace},{L"meiguo",L"美国",zPlace},{L"nanjing",L"南京",zPlace},

    {L"boku",L"僕",jPerson},{L"bokuwa",L"僕は",jTopic},{L"bokuha",L"僕は",jTopic},
    {L"ore",L"俺",jPerson},{L"kare",L"彼",jPerson},{L"kanojo",L"彼女",jPerson},
    {L"watashitachi",L"私たち",jPerson},{L"anata",L"あなた",jPerson},
    {L"kore",L"これ",jNoun},{L"sore",L"それ",jNoun},{L"are",L"あれ",jNoun},
    {L"wa",L"は",jTopic},{L"ha",L"は",jTopic},{L"ga",L"が",jTopic},
    {L"o",L"を",jObject},{L"wo",L"を",jObject},{L"ni",L"に",jParticle},
    {L"no",L"の",jParticle},{L"to",L"と",jParticle},{L"mo",L"も",jParticle},
    {L"e",L"へ",jParticle},{L"he",L"へ",jParticle},{L"de",L"で",jParticle},
    {L"kara",L"から",jParticle},{L"made",L"まで",jParticle},
    {L"ka",L"か",jEnd},{L"yo",L"よ",jEnd},{L"ne",L"ね",jEnd},{L"da",L"だ",jEnd},
    {L"deshita",L"でした",jEnd},{L"desune",L"ですね",jEnd},{L"desuyo",L"ですよ",jEnd},
    {L"janai",L"じゃない",jEnd},{L"dewaarimasen",L"ではありません",jEnd},

    {L"ii",L"いい",jAdj},{L"suki",L"好き",jAdj},{L"sugoi",L"すごい",jAdj},
    {L"yokatta",L"良かった",jAdj},
    {L"hajimemashite",L"はじめまして",jNoun},{L"ohisashiburi",L"お久しぶり",jNoun},
    {L"hisashiburi",L"久しぶり",jNoun},{L"nanji",L"何時",jNoun},{L"nannichi",L"何日",jNoun},
    {L"nanyoubi",L"何曜日",jNoun},{L"itsumo",L"いつも",jAdverb},
    {L"chotto",L"ちょっと",jAdverb},{L"mata",L"また",jAdverb},{L"doushite",L"どうして",jAdverb},
    {L"naze",L"なぜ",jAdverb},{L"nan",L"何",jNoun},{L"nani",L"何",jNoun},
    {L"ko-hi-",L"コーヒー",jNoun},{L"ra-men",L"ラーメン",jNoun},
    {L"atarashii",L"新しい",jAdj},
    {L"muzukashii",L"難しい",jAdj},{L"ureshii",L"嬉しい",jAdj},
    {L"mizu",L"水",jNoun},{L"ocha",L"お茶",jNoun},{L"sushi",L"寿司",jNoun},
    {L"koohii",L"コーヒー",jNoun},{L"gohan",L"ご飯",jNoun},{L"ramen",L"ラーメン",jNoun},
    {L"tabemono",L"食べ物",jNoun},{L"nomimono",L"飲み物",jNoun},
    {L"hon",L"本",jNoun},{L"eiga",L"映画",jNoun},{L"inu",L"犬",jNoun},
    {L"daigaku",L"大学",jPlace},{L"uchi",L"家",jPlace},{L"ie",L"家",jPlace},
    {L"eki",L"駅",jPlace},{L"kaisha",L"会社",jPlace},{L"kaishain",L"会社員",jNoun},
    {L"benkyou",L"勉強",jNoun},{L"kyoto",L"京都",jPlace},{L"oosaka",L"大阪",jPlace},
    {L"doko",L"どこ",jPlace},{L"ima",L"今",jNoun},{L"mainichi",L"毎日",jNoun},

    // Productive Japanese inflections. Different stems license different endings.
    {L"tanoshi",L"楽し",jAdjStem},{L"oishi",L"美味し",jAdjStem},{L"kawai",L"かわい",jAdjStem},
    {L"muzukashi",L"難し",jAdjStem},{L"ureshi",L"嬉し",jAdjStem},{L"utukushi",L"美し",jAdjStem},
    {L"utsukushi",L"美し",jAdjStem},{L"atataka",L"暖か",jAdjStem},{L"sugo",L"すご",jAdjStem},
    {L"haya",L"速",jAdjStem},{L"yasu",L"安",jAdjStem},{L"taka",L"高",jAdjStem},
    {L"atsu",L"暑",jAdjStem},{L"samu",L"寒",jAdjStem},{L"atarashi",L"新し",jAdjStem},
    {L"omoshiro",L"面白",jAdjStem},{L"isogashi",L"忙し",jAdjStem},
    {L"katta",L"かった",jAdjEnding},{L"kunai",L"くない",jAdjEnding},
    {L"kunakatta",L"くなかった",jAdjEnding},{L"kute",L"くて",jAdjEnding},
    {L"tabe",L"食べ",jIchidan},{L"mi",L"見",jIchidan},{L"oki",L"起き",jIchidan},
    {L"ne",L"寝",jIchidan},{L"kangae",L"考え",jIchidan},{L"oshie",L"教え",jIchidan},
    {L"shi",L"し",jIchidan},{L"iki",L"行き",jStem},{L"ki",L"来",jIchidan},
    {L"yomi",L"読み",jStem},{L"nomi",L"飲み",jStem},{L"kaeri",L"帰り",jStem},
    {L"kaki",L"書き",jStem},{L"kiki",L"聞き",jStem},{L"tsukai",L"使い",jStem},
    {L"hanashi",L"話し",jStem},{L"aruki",L"歩き",jStem},{L"kai",L"買い",jStem},
    {L"ai",L"会い",jStem},{L"at",L"会っ",jTeStem},{L"machi",L"待ち",jStem},{L"mat",L"待っ",jTeStem},
    {L"asobi",L"遊び",jStem},{L"ason",L"遊ん",jDeStem},{L"oyogi",L"泳ぎ",jStem},
    {L"hashiri",L"走り",jStem},{L"hashit",L"走っ",jTeStem},{L"hataraki",L"働き",jStem},
    {L"hatarai",L"働い",jTeStem},{L"nari",L"なり",jStem},{L"nat",L"なっ",jTeStem},
    {L"hajime",L"始め",jIchidan},{L"tsukure",L"作れ",jIchidan},
    {L"it",L"行っ",jTeStem},{L"kaet",L"帰っ",jTeStem},{L"kai",L"書い",jTeStem},
    {L"kat",L"買っ",jTeStem},{L"kii",L"聞い",jTeStem},{L"tsukat",L"使っ",jTeStem},
    {L"arui",L"歩い",jTeStem},{L"hanashi",L"話し",jTeStem},
    {L"non",L"飲ん",jDeStem},{L"yon",L"読ん",jDeStem},{L"oyoi",L"泳い",jDeStem},
    {L"mashita",L"ました",jPolite},{L"masen",L"ません",jPolite},
    {L"masendeshita",L"ませんでした",jPolite},{L"mashou",L"ましょう",jPolite},
    {L"tai",L"たい",jPolite},{L"takunai",L"たくない",jPolite},
    {L"takatta",L"たかった",jPolite},{L"takunakatta",L"たくなかった",jPolite},
    {L"teimasen",L"ていません",jTeEnding},{L"teimasendeshita",L"ていませんでした",jTeEnding},
    {L"teinai",L"ていない",jTeEnding},{L"teinakatta",L"ていなかった",jTeEnding},
    {L"deimasen",L"でいません",jDeEnding},{L"deimasendeshita",L"でいませんでした",jDeEnding},
    {L"deinai",L"でいない",jDeEnding},{L"deinakatta",L"でいなかった",jDeEnding},
    // Plain negatives use the a-row of godan verbs and the irregular 来
    // reading こ. Keep them separate from the polite and て/で stems.
    {L"ika",L"行か",jNegativeStem},{L"kaera",L"帰ら",jNegativeStem},{L"yoma",L"読ま",jNegativeStem},
    {L"noma",L"飲ま",jNegativeStem},{L"kaka",L"書か",jNegativeStem},{L"kika",L"聞か",jNegativeStem},
    {L"hanasa",L"話さ",jNegativeStem},{L"tsukawa",L"使わ",jNegativeStem},{L"kawa",L"買わ",jNegativeStem},
    {L"aruka",L"歩か",jNegativeStem},{L"mata",L"待た",jNegativeStem},{L"asoba",L"遊ば",jNegativeStem},
    {L"oyoga",L"泳が",jNegativeStem},{L"hashira",L"走ら",jNegativeStem},{L"hataraka",L"働か",jNegativeStem},
    {L"nara",L"なら",jNegativeStem},{L"awa",L"会わ",jNegativeStem},
    {L"hajime",L"始め",jNegativeStem},{L"tsukure",L"作れ",jNegativeStem},
    {L"tabe",L"食べ",jNegativeStem},{L"mi",L"見",jNegativeStem},{L"oki",L"起き",jNegativeStem},
    {L"ne",L"寝",jNegativeStem},{L"kangae",L"考え",jNegativeStem},{L"oshie",L"教え",jNegativeStem},
    {L"ko",L"来",jNegativeStem},{L"shi",L"し",jNegativeStem},
    {L"nai",L"ない",jNegativeEnding},{L"nakatta",L"なかった",jNegativeEnding},
    {L"naide",L"ないで",jNegativeEnding},{L"naidekudasai",L"ないでください",jNegativeEnding},
    {L"nakutemo",L"なくても",jNegativeEnding},{L"nakereba",L"なければ",jNegativeEnding},
    {L"ta",L"た",jTeEnding},{L"te",L"て",jTeEnding},{L"teru",L"てる",jTeEnding},
    {L"teiru",L"ている",jTeEnding},{L"teimasu",L"ています",jTeEnding},
    {L"teita",L"ていた",jTeEnding},{L"temo",L"ても",jTeEnding},{L"tehoshii",L"てほしい",jTeEnding},
    {L"teimashita",L"ていました",jTeEnding},{L"tekudasai",L"てください",jTeEnding},
    {L"da",L"だ",jDeEnding},{L"de",L"で",jDeEnding},{L"deiru",L"でいる",jDeEnding},
    {L"deita",L"でいた",jDeEnding},{L"demo",L"でも",jDeEnding},{L"dehoshii",L"でほしい",jDeEnding},
    {L"deimasu",L"でいます",jDeEnding},{L"deimashita",L"でいました",jDeEnding},
    {L"dekudasai",L"でください",jDeEnding},
    {L"iku",L"行く",jVerb},{L"suru",L"する",jVerb},{L"arimasu",L"あります",jVerb},
    {L"imasu",L"います",jVerb},{L"miru",L"見る",jVerb},{L"yomu",L"読む",jVerb},
    {L"kaku",L"書く",jVerb},{L"kiku",L"聞く",jVerb},{L"nomu",L"飲む",jVerb},
    {L"kaeru",L"帰る",jVerb},{L"kuru",L"来る",jVerb},{L"hanasu",L"話す",jVerb}
};

constexpr Tag classify(View output, Language lang) {
    if (lang==Language::chinese) {
        if (output==L"我们" || output==L"我" || output==L"你" || output==L"你们" || output==L"他们" ||
            output==L"谢谢你" || output==L"什么") return zPronoun;
        if (output==L"请问" || output==L"请") return zRequest;
        if (output==L"今天" || output==L"昨天" || output==L"明天" || output==L"现在") return zTime;
        if (output==L"可以" || output==L"我想") return zModal;
        if (output==L"在") return zLocation;
        if (output==L"是" || output==L"我是" || output==L"你是") return zLink;
        if (output==L"吗") return zParticle;
        if (output==L"喜欢" || output==L"我喜欢" || output==L"学习" || output==L"工作" || output==L"没有") return zVerb;
        if (output==L"很好" || output==L"好" || output==L"很好吃" || output==L"快乐") return zQuality;
        if (output==L"北京" || output==L"中国" || output==L"上海" || output==L"台湾" || output==L"日本" ||
            output==L"香港" || output==L"深圳" || output==L"广州" || output==L"东京" || output==L"学校") return zPlace;
        return zNoun;
    }
    if (output==L"私" || output==L"先生" || output==L"友達") return jPerson;
    if (output==L"私は" || output==L"今日は") return jTopic;
    if (output==L"です" || output==L"ですか") return jEnd;
    if (output==L"ます") return jPolite;
    if (output==L"行きます" || output==L"できます" || output==L"食べる" ||
        output==L"分かります" || output==L"ください") return jVerb;
    if (output==L"かわいい" || output==L"美味しい" || output==L"楽しい" || output==L"大好き" || output==L"美しい") return jAdj;
    if (output==L"日本" || output==L"東京" || output==L"大阪" || output==L"京都" || output==L"学校") return jPlace;
    return jNoun;
}

// Reverse trie: appending a character needs only the edges ending here.
// Sibling lists avoid 26-way tables in the many nodes with one outgoing edge.
constexpr auto wordTable=[] {
    std::array<Word,std::size(words::japanese)+std::size(words::chinese)+std::size(words::spaced)+std::size(extra)> table{};
    size_t i=0;
    for (auto [key,value]:words::japanese) table[i++]={key,value,classify(value,Language::japanese)};
    for (auto [key,value]:words::chinese) table[i++]={key,value,classify(value,Language::chinese)};
    for (auto [key,value]:words::spaced) table[i++]={key,value,classify(value,Language::chinese)};
    for (auto w:extra) table[i++]=w;
    return table;
}();
constexpr size_t trieCapacity=[] {
    size_t n=1;
    for (const auto& word:wordTable) n+=word.key.size();
    return n;
}();
struct Trie {
    struct Node {uint16_t child=0, sibling=0, first=0; wchar_t letter=0;};
    std::array<Node,trieCapacity> nodes{};
    std::array<uint16_t,wordTable.size()> next{};
    constexpr uint16_t find(uint16_t parent, wchar_t c) const {
        auto id=nodes[parent].child;
        while (id && nodes[id].letter!=c) id=nodes[id].sibling;
        return id;
    }
    constexpr Trie() {
        uint16_t used=0;
        for (uint16_t id=0;id<wordTable.size();++id) {
            const auto key=wordTable[id].key;
            uint16_t at=0;
            for (size_t i=key.size();i;--i) {
                auto child=find(at,key[i-1]);
                if (!child) {
                    child=++used;
                    nodes[child]={0,nodes[at].child,0,key[i-1]};
                    nodes[at].child=child;
                }
                at=child;
            }
            next[id]=nodes[at].first;
            nodes[at].first=id+1;
        }
    }
};
constexpr Trie trie{};
} // namespace mori::morph
