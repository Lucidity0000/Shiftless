#pragma once
#include "mori.h"

namespace mori::words {
// Hand-ranked everyday phrases complement the single-word dictionaries.
// Never put a common English collision on the automatic list.
struct Row { View key, value; };
constexpr Row japanese[] = {
    {L"konnichiwa",L"こんにちは"},{L"konnichiha",L"こんにちは"},{L"konbanwa",L"こんばんは"},
    {L"ohayou",L"おはよう"},{L"ohayougozaimasu",L"おはようございます"},
    {L"arigatou",L"ありがとう"},{L"arigato",L"ありがとう"},{L"arigatougozaimasu",L"ありがとうございます"},
    {L"arigatogozaimasu",L"ありがとうございます"},{L"gozaimasu",L"ございます"},
    {L"sumimasen",L"すみません"},{L"gomennasai",L"ごめんなさい"},{L"sayounara",L"さようなら"},
    {L"oyasumi",L"おやすみ"},{L"daijoubu",L"大丈夫"},{L"onegaishimasu",L"お願いします"},
    {L"yoroshiku",L"よろしく"},{L"yoroshikuonegaishimasu",L"よろしくお願いします"},
    {L"otsukaresama",L"お疲れ様"},{L"otsukaresamadesu",L"お疲れ様です"},
    {L"nihon",L"日本"},{L"nippon",L"日本"},{L"nihongo",L"日本語"},{L"chuugokugo",L"中国語"},
    {L"eigo",L"英語"},{L"tokyo",L"東京"},{L"toukyou",L"東京"},{L"osaka",L"大阪"},
    {L"kyouto",L"京都"},{L"watashi",L"私"},{L"watashiwa",L"私は"},{L"watashiha",L"私は"},
    {L"watashiwagakuseidesu",L"私は学生です"},{L"gakusei",L"学生"},{L"gakkou",L"学校"},
    {L"watashihagakuseidesu",L"私は学生です"},{L"watashihanihonjindesu",L"私は日本人です"},
    {L"watashiwanihonjindesu",L"私は日本人です"},{L"nihonjin",L"日本人"},
    {L"sensei",L"先生"},{L"desu",L"です"},{L"desuka",L"ですか"},{L"masu",L"ます"},
    {L"kyou",L"今日"},{L"kyouwa",L"今日は"},{L"ashita",L"明日"},{L"kinou",L"昨日"},
    {L"tenki",L"天気"},{L"iitenki",L"いい天気"},{L"kyouwaiitenkidesu",L"今日はいい天気です"},
    {L"sekai",L"世界"},{L"kanji",L"漢字"},{L"hiragana",L"ひらがな"},{L"katakana",L"カタカナ"},
    {L"neko",L"猫"},{L"sakura",L"桜"},{L"taberu",L"食べる"},{L"ikimasu",L"行きます"},
    {L"oishii",L"美味しい"},{L"kaigi",L"会議"},{L"shigoto",L"仕事"},{L"tomodachi",L"友達"},
    {L"shashin",L"写真"},{L"denwa",L"電話"},{L"ongaku",L"音楽"},{L"densha",L"電車"},
    {L"hayai",L"速い"},{L"kawaii",L"かわいい"},{L"tanoshii",L"楽しい"},{L"utsukushii",L"美しい"},
    {L"aisatsu",L"挨拶"},{L"daisuki",L"大好き"},{L"aishiteru",L"愛してる"},
    {L"kudasai",L"ください"},{L"dekimasu",L"できます"},{L"wakarimasu",L"分かります"}
};
constexpr Row chinese[] = {
    {L"nihao",L"你好"},{L"nihaoma",L"你好吗"},{L"nihaoshijie",L"你好世界"},
    {L"ninhao",L"您好"},{L"dajiahao",L"大家好"},{L"zaoshanghao",L"早上好"},
    {L"wanshanghao",L"晚上好"},{L"wanan",L"晚安"},{L"xiexie",L"谢谢"},{L"xiexieni",L"谢谢你"},
    {L"bukeqi",L"不客气"},{L"zaijian",L"再见"},{L"duibuqi",L"对不起"},{L"meiguanxi",L"没关系"},
    {L"qingwen",L"请问"},{L"qing",L"请"},{L"zhongwen",L"中文"},{L"zhongguo",L"中国"},
    {L"zhongguoren",L"中国人"},{L"zhongguohua",L"中国话"},{L"hanyu",L"汉语"},
    {L"yingyu",L"英语"},{L"riyu",L"日语"},{L"riben",L"日本"},{L"shijie",L"世界"},
    {L"beijing",L"北京"},{L"shanghai",L"上海"},{L"taiwan",L"台湾"},{L"xianggang",L"香港"},
    {L"shenzhen",L"深圳"},{L"guangzhou",L"广州"},{L"dongjing",L"东京"},{L"pinyin",L"拼音"},
    {L"hanzi",L"汉字"},{L"shurufa",L"输入法"},{L"zhongwenshurufa",L"中文输入法"},
    {L"woaini",L"我爱你"},{L"woshi",L"我是"},{L"women",L"我们"},{L"nimen",L"你们"},
    {L"tamen",L"他们"},{L"woxiang",L"我想"},{L"woxihuan",L"我喜欢"},{L"xihuan",L"喜欢"},
    {L"woshizhongguoren",L"我是中国人"},{L"woshixuesheng",L"我是学生"},{L"xuesheng",L"学生"},
    {L"woxiangqubeijing",L"我想去北京"},{L"nishishui",L"你是谁"},{L"jiaozi",L"饺子"},
    {L"woxihuanni",L"我喜欢你"},{L"shui",L"水"},{L"ma",L"吗"},
    {L"laoshi",L"老师"},{L"xuexiao",L"学校"},{L"xuexi",L"学习"},{L"gongzuo",L"工作"},
    {L"jintian",L"今天"},{L"mingtian",L"明天"},{L"zuotian",L"昨天"},{L"tianqi",L"天气"},
    {L"jintiantianqi",L"今天天气"},{L"jintiantianqihenhao",L"今天天气很好"},
    {L"henhao",L"很好"},{L"henhaochi",L"很好吃"},{L"haode",L"好的"},{L"keyi",L"可以"},
    {L"meiyou",L"没有"},{L"shenme",L"什么"},{L"weishenme",L"为什么"},{L"zenme",L"怎么"},
    {L"shijian",L"时间"},{L"xianzai",L"现在"},{L"shouji",L"手机"},{L"diannao",L"电脑"},
    {L"pengyou",L"朋友"},{L"kuaile",L"快乐"},{L"shengrikuaile",L"生日快乐"},
    {L"xinniankuaile",L"新年快乐"},{L"renshini",L"认识你"},{L"jiayou",L"加油"},
    {L"zai",L"在"},{L"shi",L"是"},{L"hao",L"好"},{L"wo",L"我"},{L"ni",L"你"}
};
// Unambiguous spaced forms that can be reconsidered after a literal space.
constexpr Row spaced[] = {
    {L"wo ai ni",L"我爱你"},{L"ni hao",L"你好"},{L"nin hao",L"您好"},
    {L"da jia hao",L"大家好"},{L"xie xie",L"谢谢"},{L"zao shang hao",L"早上好"},
    {L"wan shang hao",L"晚上好"},{L"zai jian",L"再见"},{L"shi jie",L"世界"},
    {L"zhong guo",L"中国"},{L"zhong wen",L"中文"},{L"ri ben",L"日本"},
    {L"wo shi",L"我是"},{L"wo xi huan",L"我喜欢"},{L"ni shi",L"你是"},
    {L"jin tian",L"今天"},{L"ming tian",L"明天"},{L"tian qi",L"天气"},
    {L"xue sheng",L"学生"},{L"lao shi",L"老师"},{L"gong zuo",L"工作"},
    {L"peng you",L"朋友"},{L"hen hao",L"很好"},{L"bei jing",L"北京"},
    {L"tou fa",L"头发"},{L"fa zhan",L"发展"},{L"huang hou",L"皇后"},{L"yi hou",L"以后"},
    {L"gan bu",L"干部"},{L"gan jing",L"干净"},{L"mian bao",L"面包"},{L"li mian",L"里面"},
    {L"gong li",L"公里"},{L"tai feng",L"台风"},{L"tai deng",L"台灯"},{L"gan bei",L"干杯"}
};
constexpr Row revisions[] = {
    {L"こんにちわ",L"こんにちは"},{L"こんばんわ",L"こんばんは"},{L"すいません",L"すみません"},
    {L"行けれる",L"行ける"},{L"美しいくない",L"美しくない"},{L"ですです",L"です"},
    {L"をを",L"を"},{L"がが",L"が"},{L"ははです",L"母です"},
    {L"跑的很快",L"跑得很快"},{L"写的很好",L"写得很好"},{L"说的很好",L"说得很好"},
    {L"跑的很慢",L"跑得很慢"},{L"唱的很好",L"唱得很好"},{L"做的不错",L"做得不错"},
    {L"寫的很好",L"寫得很好"},{L"說的很好",L"說得很好"},{L"做的不錯",L"做得不錯"},
    {L"行きましたです",L"行きました"},{L"しましたです",L"しました"},
    {L"食べるました",L"食べました"},{L"行くました",L"行きました"},
    {L"書くました",L"書きました"},{L"読むました",L"読みました"},
    {L"おいしいかった",L"おいしかった"},{L"楽しいかった",L"楽しかった"},
    {L"学校に勉強します",L"学校で勉強します"},{L"図書館に勉強します",L"図書館で勉強します"},
    {L"的的",L"的"},{L"在见",L"再见"},{L"以经",L"已经"},{L"我门",L"我们"}
};
constexpr Row fixes[] = {
    {L"teh",L"the"},{L"hte",L"the"},{L"adn",L"and"},{L"nad",L"and"},{L"taht",L"that"},
    {L"thsi",L"this"},{L"tihs",L"this"},{L"wiht",L"with"},{L"wihch",L"which"},
    {L"recieve",L"receive"},{L"recieved",L"received"},{L"beleive",L"believe"},
    {L"freind",L"friend"},{L"wierd",L"weird"},{L"becuase",L"because"},{L"becasue",L"because"},
    {L"definately",L"definitely"},{L"definatly",L"definitely"},{L"seperate",L"separate"},
    {L"occured",L"occurred"},{L"accomodate",L"accommodate"},{L"alot",L"a lot"},
    {L"tommorow",L"tomorrow"},{L"tomorow",L"tomorrow"},{L"woudl",L"would"},
    {L"coudl",L"could"},{L"shoudl",L"should"},{L"youre",L"you're"},{L"dont",L"don't"},
    {L"doesnt",L"doesn't"},{L"didnt",L"didn't"},{L"cantt",L"can't"},{L"im",L"I'm"},
    {L"ive",L"I've"},{L"havent",L"haven't"},{L"isnt",L"isn't"},{L"wasnt",L"wasn't"},
    {L"helllo",L"hello"},{L"helo",L"hello"},{L"hellp",L"hello"},{L"wrold",L"world"},
    {L"langauge",L"language"},{L"langugae",L"language"},{L"adress",L"address"},
    {L"exmaple",L"example"},{L"mispell",L"misspell"},{L"mispelled",L"misspelled"},
    {L"tahnks",L"thanks"},{L"thnaks",L"thanks"},{L"untill",L"until"},{L"realy",L"really"}
};
constexpr Row symbols[] = {
    {L"\\alpha",L"α"},{L"\\beta",L"β"},{L"\\gamma",L"γ"},{L"\\delta",L"δ"},
    {L"\\Delta",L"Δ"},{L"\\epsilon",L"ε"},{L"\\theta",L"θ"},{L"\\lambda",L"λ"},
    {L"\\mu",L"μ"},{L"\\nu",L"ν"},{L"\\pi",L"π"},{L"\\rho",L"ρ"},{L"\\sigma",L"σ"},
    {L"\\tau",L"τ"},{L"\\phi",L"φ"},{L"\\omega",L"ω"},{L"\\Omega",L"Ω"},
    {L"\\inf",L"∞"},{L"\\infty",L"∞"},{L"\\sqrt",L"√"},{L"\\sum",L"∑"},
    {L"\\int",L"∫"},{L"\\prod",L"∏"},{L"\\partial",L"∂"},{L"\\nabla",L"∇"},
    {L"\\neq",L"≠"},{L"\\ne",L"≠"},{L"\\approx",L"≈"},{L"\\le",L"≤"},
    {L"\\leq",L"≤"},{L"\\ge",L"≥"},{L"\\geq",L"≥"},{L"\\pm",L"±"},{L"\\times",L"×"},
    {L"\\div",L"÷"},{L"\\cdot",L"·"},{L"\\deg",L"°"},{L"\\to",L"→"},{L"\\gets",L"←"},
    {L"\\iff",L"⇔"},{L"\\implies",L"⇒"},{L"\\forall",L"∀"},{L"\\exists",L"∃"},
    {L"\\in",L"∈"},{L"\\notin",L"∉"},{L"\\emptyset",L"∅"},{L"\\cup",L"∪"},
    {L"\\cap",L"∩"},{L"\\subset",L"⊂"},{L"\\and",L"∧"},{L"\\or",L"∨"},
    {L"\\check",L"✓"},{L"\\star",L"★"},{L"\\heart",L"♥"},{L"\\yen",L"¥"},
    {L"\\euro",L"€"},{L"\\copyright",L"©"},{L"\\em",L"—"},{L"\\ldots",L"…"},
    {L"->",L"→"},{L"<-",L"←"},{L"=>",L"⇒"},{L"<=",L"≤"},{L">=",L"≥"},
    {L"!=",L"≠"},{L"+-",L"±"},{L"^2",L"²"},{L"^3",L"³"},{L"_2",L"₂"}
};
constexpr Row snippets[] = {
    {L";brb",L"be right back"},{L";ty",L"thank you"},{L";omw",L"on my way"},
    {L";fyi",L"for your information"},{L";imo",L"in my opinion"},
    {L";lmk",L"let me know"},{L";asap",L"as soon as possible"},{L";tysm",L"thank you so much"}
};

// Explicit search only. Named symbols are separate from boundary-triggered
// math expansions, so an ordinary word such as "heart" stays literal.
struct SymbolName {View mark, english, japanese, chinese, traditional{}, alternate{};};
constexpr SymbolName namedSymbols[]={
    {L"😊",L"smile",L"笑顔",L"微笑",{},L"happy"},
    {L"😂",L"laugh",L"爆笑",L"大笑",{},L"joy"},
    {L"😢",L"cry",L"涙",L"哭泣",{},L"sad"},
    {L"😍",L"heart eyes",L"一目惚れ",L"花痴"},
    {L"❤️",L"heart",L"ハート",L"爱心",L"愛心",L"love"},
    {L"👍",L"thumbs up",L"いいね",L"点赞",L"點讚",L"like"},
    {L"👎",L"thumbs down",L"よくない",L"踩",{},L"dislike"},
    {L"👏",L"clap",L"拍手",L"鼓掌",{},L"applause"},
    {L"🙏",L"thanks",L"感謝",L"谢谢",L"謝謝",L"pray"},
    {L"👋",L"wave",L"手を振る",L"挥手",L"揮手",L"hello"},
    {L"🎉",L"party",L"お祝い",L"庆祝",L"慶祝",L"celebrate"},
    {L"🎂",L"birthday",L"誕生日",L"生日",{},L"cake"},
    {L"🔥",L"fire",L"炎",L"火",{},L"flame"},
    {L"🚀",L"rocket",L"ロケット",L"火箭"},
    {L"🌸",L"cherry blossom",L"桜",L"樱花",L"櫻花",L"sakura"},
    {L"☕",L"coffee",L"コーヒー",L"咖啡"},
    {L"🐱",L"cat",L"猫",L"猫",L"貓"},
    {L"🐶",L"dog",L"犬",L"狗"},
    {L"🌧️",L"rain",L"雨",L"下雨"},
    {L"☀️",L"sun",L"太陽",L"太阳",L"太陽"},
    {L"⭐",L"star",L"星",L"星星"},
    {L"💡",L"idea",L"電球",L"灯泡",L"燈泡",L"bulb"},
    {L"✓",L"check",L"チェック",L"对勾",L"對勾",L"tick"},
    {L"✗",L"cross",L"バツ",L"叉号",L"叉號"},
    {L"←",L"left arrow",L"左矢印",L"左箭头",L"左箭頭",L"left"},
    {L"→",L"right arrow",L"右矢印",L"右箭头",L"右箭頭",L"right"},
    {L"↑",L"up arrow",L"上矢印",L"上箭头",L"上箭頭",L"up"},
    {L"↓",L"down arrow",L"下矢印",L"下箭头",L"下箭頭",L"down"},
    {L"∞",L"infinity",L"無限大",L"无穷大",L"無窮大"},
    {L"≠",L"not equal",L"ノットイコール",L"不等于",L"不等於"},
    {L"≈",L"approximately equal",L"ほぼ等しい",L"约等于",L"約等於"},
    {L"≤",L"less than or equal to",L"小なりイコール",L"小于等于",L"小於等於"},
    {L"≥",L"greater than or equal to",L"大なりイコール",L"大于等于",L"大於等於"},
    {L"√",L"square root",L"平方根",L"平方根",{},L"sqrt"},
    {L"∫",L"integral",L"積分",L"积分",L"積分"},
    {L"∑",L"sum",L"総和",L"求和"},
    {L"π",L"pi",L"円周率",L"圆周率",L"圓周率"},
    {L"°",L"degree",L"度",L"度数",L"度數"},
    {L"±",L"plus minus",L"プラスマイナス",L"正负",L"正負"},
    {L"©",L"copyright",L"著作権",L"版权",L"版權"}
};
template<class Visit>
void findSymbols(View key,Visit visit) {
    const bool partial=key.starts_with(L':');
    if (partial) key.remove_prefix(1);
    if (key.ends_with(L':')) key.remove_suffix(1);
    if (key.empty()) return;
    for (auto& row:namedSymbols)
        for (auto name:{row.english,row.japanese,row.chinese,row.traditional,row.alternate})
            if (key==name || (partial && name.starts_with(key))) {
                visit(row.mark,row.english);
                break;
            }
    for (auto [name,mark]:symbols) if (name.starts_with(L'\\') &&
        (key==name || key==name.substr(1))) visit(mark,name);
}
#if MORI_WITH_LLM
// These openings are usually adjectives or verb phrases in the middle
// of a clause. Keep greetings at the beginning of a line or clause.
inline bool greetingFits(View before,View key) {
    if (key!=L"best" && key!=L"happy" && key!=L"good" && key!=L"have a" && key!=L"have a nice")
        return true;
    const auto i=before.find_last_not_of(L" \t");
    return i==View::npos || View(L"\r\n.,!?;:，。！？、（(").find(before[i])!=View::npos;
}
// Conventional forms a writer can re-enter partway through. A continuation
// never changes the stem, the spelling of a name or the chosen register.
constexpr Row courtesies[] = {
    {L"let me know if",L" you have any questions."},
    {L"thank you for your",L" time and consideration."},
    {L"i look forward to",L" hearing from you."},{L"we look forward to",L" hearing from you."},
    {L"sorry for the",L" inconvenience."},{L"apologize for the",L" inconvenience."},
    {L"apologise for the",L" inconvenience."},
    {L"ご連絡いただき",L"ありがとうございます。"},{L"ご連絡をいただき",L"ありがとうございます。"},
    {L"ご確認いただき",L"ありがとうございます。"},{L"ご返信いただき",L"ありがとうございます。"},
    {L"ご協力いただき",L"ありがとうございます。"},{L"ご対応いただき",L"ありがとうございます。"},
    {L"お忙しいところ恐れ入り",L"ますが、"},{L"よろしくお願いいた",L"します。"},
    {L"如果您有任何",L"问题，请随时告诉我。"},{L"如果你有任何",L"问题，请随时告诉我。"},
    {L"如果您还有其他",L"问题，请随时告诉我。"},{L"如果你还有其他",L"问题，请随时告诉我。"},
    {L"感谢您的",L"帮助。"},{L"谢谢您的",L"帮助。"},{L"期待您的",L"回复。"}
};
#endif
constexpr Row phrases[] = {
    {L"thank you for",L" your help"},{L"thank you",L" for your time"},{L"thank",L" you"},
    {L"thanks for",L" getting back to me"},{L"please let",L" me know"},
    {L"let me",L" know"},{L"looking forward",L" to hearing from you"},
    {L"i look",L" forward to hearing from you"},{L"i am",L" happy to help"},
    {L"i will",L" get back to you"},{L"have a",L" great day"},{L"see you",L" tomorrow"},
    {L"as soon",L" as possible"},{L"good",L" morning"},{L"how are",L" you?"},
    {L"お疲れ様",L"です"},{L"ありがとう",L"ございます"},{L"よろしく",L"お願いします"},
    {L"おはよう",L"ございます"},{L"初めまして",L"、よろしくお願いします。"},
    {L"谢谢",L"你的帮助"},{L"很高兴",L"认识你"},{L"你好",L"，很高兴认识你！"},
    {L"祝你",L"一切顺利"},{L"明天",L"见"}
};
struct Concept { View en, ja, zh, other, taiwan{}; };
constexpr Concept concepts[] = {
    {L"hello",L"こんにちは",L"你好",L"hi|greetings|hey"},
    {L"goodbye",L"さようなら",L"再见",L"farewell|bye"},
    {L"thanks",L"ありがとう",L"谢谢",L"thank you|much appreciated"},
    {L"good morning",L"おはよう",L"早上好",L"morning"},
    {L"good night",L"おやすみ",L"晚安",L"sleep well"},
    {L"world",L"世界",L"世界",L"globe|earth"},
    {L"language",L"言語",L"语言",L"tongue|speech"},
    {L"English",L"英語",L"英语",L""},{L"Japanese",L"日本語",L"日语",L""},
    {L"Chinese",L"中国語",L"中文",L"Mandarin"},
    {L"Japan",L"日本",L"日本",L""},{L"China",L"中国",L"中国",L""},
    {L"Tokyo",L"東京",L"东京",L""},{L"Beijing",L"北京",L"北京",L""},
    {L"today",L"今日",L"今天",L""},{L"tomorrow",L"明日",L"明天",L""},
    {L"yesterday",L"昨日",L"昨天",L""},{L"weather",L"天気",L"天气",L"conditions"},
    {L"water",L"水",L"水",L""},{L"coffee",L"コーヒー",L"咖啡",L""},
    {L"tea",L"お茶",L"茶",L""},{L"rice",L"ご飯",L"米饭",L""},
    {L"cat",L"猫",L"猫",L"feline|kitty"},{L"dog",L"犬",L"狗",L"canine|pup"},
    {L"book",L"本",L"书",L"volume|publication"},{L"tree",L"木",L"树",L""},
    {L"flower",L"花",L"花",L"blossom|bloom"},{L"rain",L"雨",L"雨",L"rainfall|shower"},
    {L"school",L"学校",L"学校",L"academy"},{L"student",L"学生",L"学生",L"pupil|learner"},
    {L"teacher",L"先生",L"老师",L"educator|instructor"},
    {L"friend",L"友達",L"朋友",L"companion|pal"},{L"love",L"愛",L"爱",L"affection|fondness"},
    {L"computer",L"パソコン",L"电脑",L"PC|machine"},{L"phone",L"電話",L"电话",L"telephone"},
    {L"work",L"仕事",L"工作",L"job|task"},{L"meeting",L"会議",L"会议",L"discussion|conference"},
    {L"music",L"音楽",L"音乐",L""},{L"train",L"電車",L"火车",L""},
    {L"station",L"駅",L"车站",L"stop"},{L"time",L"時間",L"时间",L""},
    {L"fast",L"速い",L"快",L"quick|rapid|swift|speedy"},
    {L"slow",L"遅い",L"慢",L"gradual|sluggish"},{L"happy",L"嬉しい",L"开心",L"glad|joyful|delighted"},
    {L"beautiful",L"美しい",L"美丽",L"lovely|elegant|gorgeous"},
    {L"good",L"良い",L"好",L"great|excellent|fine"},{L"bad",L"悪い",L"坏",L"poor|terrible"},
    {L"big",L"大きい",L"大",L"large|huge|substantial"},
    {L"small",L"小さい",L"小",L"little|tiny|compact"},
    {L"important",L"重要",L"重要",L"essential|crucial|significant"},
    {L"help",L"助ける",L"帮助",L"assist|support|aid"},{L"start",L"始める",L"开始",L"begin|launch"},
    {L"finish",L"終わる",L"结束",L"complete|end"},{L"eat",L"食べる",L"吃",L"dine"},
    {L"write",L"書く",L"写",L"compose|draft"},{L"read",L"読む",L"读",L"review|study"},
    {L"bridge",L"橋",L"桥",L"crossing"},{L"chopsticks",L"箸",L"筷子",L""},
    {L"bank",L"銀行",L"银行",L"financial institution"},{L"river",L"川",L"河",L"stream"},
    // Programming
    {L"algorithm",L"アルゴリズム",L"算法",L"",L"演算法"},
    {L"source code",L"ソースコード",L"源代码",L"source",L"原始碼"},
    {L"compiler",L"コンパイラ",L"编译器",L""},
    {L"database",L"データベース",L"数据库",L"DB",L"資料庫"},
    {L"debugger",L"デバッガ",L"调试器",L"",L"除錯器"},
    {L"repository",L"リポジトリ",L"代码仓库",L"repo",L"程式碼儲存庫"},
    {L"variable",L"変数",L"变量",L"",L"變數"},
    {L"function",L"関数",L"函数",L"",L"函式"},
    {L"recursion",L"再帰",L"递归",L"",L"遞迴"},
    {L"application programming interface",L"アプリケーションプログラミングインターフェース",L"应用程序接口",L"API",L"應用程式介面"},
    // Medicine
    {L"diagnosis",L"診断",L"诊断",L""},
    {L"prescription",L"処方箋",L"处方",L""},
    {L"blood pressure",L"血圧",L"血压",L"BP"},
    {L"heart rate",L"心拍数",L"心率",L""},
    {L"hypertension",L"高血圧",L"高血压",L"high blood pressure"},
    {L"diabetes",L"糖尿病",L"糖尿病",L""},
    {L"pharmacy",L"薬局",L"药房",L""},
    {L"symptom",L"症状",L"症状",L""},
    {L"allergy",L"アレルギー",L"过敏",L""},
    {L"medical record",L"診療記録",L"病历",L""},
    // Engineering
    {L"voltage",L"電圧",L"电压",L"potential difference"},
    {L"resistance",L"抵抗",L"电阻",L""},
    {L"electric current",L"電流",L"电流",L""},
    {L"circuit board",L"回路基板",L"电路板",L"PCB"},
    {L"capacitor",L"コンデンサ",L"电容器",L""},
    {L"torque",L"トルク",L"扭矩",L""},
    {L"tensile strength",L"引張強度",L"抗拉强度",L""},
    {L"tolerance",L"公差",L"公差",L""},
    {L"sensor",L"センサー",L"传感器",L"",L"感測器"},
    {L"prototype",L"試作品",L"原型",L""},
    // Gaming
    {L"cooldown",L"クールダウン",L"冷却时间",L""},
    {L"respawn",L"リスポーン",L"重生",L""},
    {L"matchmaking",L"マッチング",L"匹配机制",L"",L"配對機制"},
    {L"leaderboard",L"ランキング",L"排行榜",L""},
    {L"hit points",L"体力",L"生命值",L"HP|health points"},
    {L"multiplayer",L"マルチプレイ",L"多人游戏",L""},
    {L"level up",L"レベルアップ",L"升级",L""},
    {L"game controller",L"コントローラー",L"游戏手柄",L"gamepad",L"遊戲控制器"},
    {L"frame rate",L"フレームレート",L"帧率",L"frames per second",L"影格率"},
    {L"teammate",L"チームメイト",L"队友",L""},
    // Academic writing
    {L"hypothesis",L"仮説",L"假设",L""},
    {L"citation",L"引用",L"引用",L""},
    {L"abstract",L"要旨",L"摘要",L""},
    {L"literature review",L"先行研究のレビュー",L"文献综述",L""},
    {L"methodology",L"方法論",L"方法论",L""},
    {L"peer review",L"査読",L"同行评审",L""},
    {L"bibliography",L"参考文献",L"参考文献",L"references"},
    {L"dissertation",L"学位論文",L"学位论文",L"thesis"},
    {L"sample size",L"標本サイズ",L"样本量",L""},
    {L"statistical significance",L"統計的有意性",L"统计显著性",L""}
};
} // namespace mori::words
