#pragma once
#include "case_builder.h"

namespace mori::play {
inline void appendJapaneseCases(std::vector<Case>& all) {
    CaseBuilder b{all,L"Conjugation"};
    struct Example { View keys, expected; };

    // A stem can take several endings. Check the whole word at the boundary
    // with its object or topic already present, including irregular stems.
    struct Stem { View left, keys, written; };
    const auto conjugate=[&](const auto& stems,const auto& endings,View hint) {
        for (auto [left,keys,written]:stems) {
            for (auto [suffix,ending]:endings) {
                const auto input=Text(keys)+Text(suffix);
                b.add(input,hint,input,Text(left)+Text(written)+Text(ending),left);
            }
        }
    };
    constexpr Stem polite[]={
        {L"お弁当を",L"tabe",L"食べ"},{L"映画を",L"mi",L"見"},
        {L"本を",L"yomi",L"読み"},{L"お茶を",L"nomi",L"飲み"},
        {L"大阪に",L"iki",L"行き"},{L"手紙を",L"kaki",L"書き"},
        {L"音楽を",L"kiki",L"聞き"},{L"駅まで",L"aruki",L"歩き"},
        {L"日本語で",L"hanashi",L"話し"},{L"公園で",L"asobi",L"遊び"},
        {L"プールで",L"oyogi",L"泳ぎ"},{L"北海道で",L"hataraki",L"働き"},
        {L"家に",L"kaeri",L"帰り"},{L"英語を",L"oshie",L"教え"},
        {L"ここで",L"machi",L"待ち"},{L"試合を",L"hajime",L"始め"}
    };
    constexpr Example politeEndings[]={
        {L"mashita.",L"ました。"},{L"masen?",L"ません？"},{L"masendeshita.",L"ませんでした。"},
        {L"mashou!",L"ましょう！"},{L"tai{Space}",L"たい"},{L"takunai.",L"たくない。"}
    };
    conjugate(polite,politeEndings,L"Complete the verb after the existing phrase. Check its ending and the final punctuation.");
    constexpr Stem te[]={
        {L"先に",L"it",L"行っ"},{L"切符を",L"kat",L"買っ"},{L"少し",L"mat",L"待っ"},
        {L"名前を",L"kai",L"書い"},{L"よく",L"kii",L"聞い"},{L"箸を",L"tsukat",L"使っ"},
        {L"もう一度",L"hanashi",L"話し"},{L"ゆっくり",L"arui",L"歩い"},
        {L"こちらを",L"mi",L"見"},{L"方法を",L"oshie",L"教え"}
    };
    constexpr Example teEndings[]={
        {L"teita.",L"ていた。"},{L"teimasu.",L"ています。"},{L"tehoshii.",L"てほしい。"},
        {L"tekudasai.",L"てください。"}
    };
    conjugate(te,teEndings,L"Check the verb stem before て. Leave the opening words untouched.");
    constexpr Stem de[]={
        {L"水を",L"non",L"飲ん"},{L"新聞を",L"yon",L"読ん"},{L"一緒に",L"ason",L"遊ん"}
    };
    constexpr Example deEndings[]={
        {L"da.",L"だ。"},{L"deiru?",L"でいる？"},{L"deita.",L"でいた。"},
        {L"deimasu.",L"でいます。"},{L"dekudasai!",L"でください！"},{L"dehoshii.",L"でほしい。"}
    };
    conjugate(de,deEndings,L"Use a voiced ending after ん. The result should contain だ or で.");

    b.group=L"Adjectives";
    constexpr Stem adjectives[]={
        {L"旅行は",L"tanoshi",L"楽し"},{L"朝ご飯は",L"oishi",L"美味し"},
        {L"試験は",L"muzukashi",L"難し"},{L"実は",L"ureshi",L"嬉し"},
        {L"景色は",L"utsukushi",L"美し"},{L"昨日は",L"atataka",L"暖か"},
        {L"花火は",L"sugo",L"すご"},{L"電車は",L"haya",L"速"},
        {L"この店は",L"yasu",L"安"},{L"家賃は",L"taka",L"高"},
        {L"夏は",L"atsu",L"暑"},{L"冬は",L"samu",L"寒"},
        {L"校舎は",L"atarashi",L"新し"},{L"その本は",L"omoshiro",L"面白"},
        {L"先週は",L"isogashi",L"忙し"},{L"あの猫は",L"kawai",L"かわい"}
    };
    constexpr Example adjectiveEndings[]={
        {L"katta.",L"かった。"},{L"kunai?",L"くない？"},{L"kunakatta.",L"くなかった。"}
    };
    conjugate(adjectives,adjectiveEndings,L"Check the adjective ending. Drop the dictionary form’s final い before inflecting.");

    b.group=L"Romaji";
    constexpr Example sentences[]={
        {L"konnichiha,ogenkidesuka?",L"こんにちは、お元気ですか？"},
        {L"konbanwa,otsukaresamadesu.",L"こんばんは、お疲れ様です。"},
        {L"ohayougozaimasu!",L"おはようございます！"},
        {L"gomennasai,daijoubu desu ka?",L"ごめんなさい、大丈夫ですか？"},
        {L"sumimasen,eki wa doko desu ka?",L"すみません、駅はどこですか？"},
        {L"arigatogozaimasu!",L"ありがとうございます！"},
        {L"yoroshikuonegaishimasu.",L"よろしくお願いします。"},
        {L"oyasumi,mata ashita!",L"おやすみ、また明日！"},
        {L"sayonara,tomodachi!",L"さよなら、友達！"},
        {L"watashiha nihonjin desu.",L"私は日本人です。"},
        {L"watashi wa kaishain desu.",L"私は会社員です。"},
        {L"boku wa gakusei desu.",L"僕は学生です。"},
        {L"bokuhagakuseidesu.",L"僕は学生です。"},
        {L"anata wa sensei desuka?",L"あなたは先生ですか？"},
        {L"kanojo wa tomodachi desu.",L"彼女は友達です。"},
        {L"watashitachi wa nihongo wo benkyou shimasu.",L"私たちは日本語を勉強します。"},
        {L"watashi wa eigo wo hanashimasu.",L"私は英語を話します。"},
        {L"nihongo ga suki desu.",L"日本語が好きです。"},
        {L"eigo ga wakarimasu ka?",L"英語が分かりますか？"},
        {L"watashi wa ongaku ga daisuki desu.",L"私は音楽が大好きです。"},
        {L"ashita wa nanyoubi desu ka?",L"明日は何曜日ですか？"},
        {L"imananji desu ka?",L"今何時ですか？"},
        {L"ashita wa kaigi desu.",L"明日は会議です。"},
        {L"kyou wa shigoto desu.",L"今日は仕事です。"},
        {L"kyou mo ii tenki desu ne.",L"今日もいい天気ですね。"},
        {L"kinou wa tanoshikatta desu.",L"昨日は楽しかったです。"},
        {L"gakkou wa doko desu ka?",L"学校はどこですか？"},
        {L"ashita toukyou ni ikimasu.",L"明日東京に行きます。"},
        {L"gakkouniitta.",L"学校に行った。"},
        {L"kyouto ni ikitai desu.",L"京都に行きたいです。"},
        {L"densha de ikimasu.",L"電車で行きます。"},
        {L"uchi ni kaerimasu.",L"家に帰ります。"},
        {L"eki made arukimashita.",L"駅まで歩きました。"},
        {L"tomodachi ni aimashita.",L"友達に会いました。"},
        {L"watashiwasushiwotabemasu.",L"私は寿司を食べます。"},
        {L"ra-men wo tabetai desu.",L"ラーメンを食べたいです。"},
        {L"mizu wo nomimashita.",L"水を飲みました。"},
        {L"ocha wo kudasai.",L"お茶をください。"},
        {L"koohii wo nomimasu.",L"コーヒーを飲みます。"},
        {L"gohan wa oishii desu.",L"ご飯は美味しいです。"},
        {L"neko ga kawaii desu.",L"猫がかわいいです。"},
        {L"sakura wa utsukushii desu.",L"桜は美しいです。"},
        {L"kore wa hon desu.",L"これは本です。"},
        {L"sore wa nan desu ka?",L"それは何ですか？"},
        {L"eiga wo mimashita.",L"映画を見ました。"},
        {L"ongaku wo kiiteimasu.",L"音楽を聞いています。"},
        {L"denwa shitekudasai.",L"電話してください。"},
        {L"hon wo yondeimasu.",L"本を読んでいます。"}
    };
    for (auto [keys,expected]:sentences)
        b.add(keys,L"Read the whole sentence. Check the joins between words, particles and punctuation.",keys,expected);
    b.add(L"Reading yesterday",L"Choose the past progressive reading after the time expression.",
          L"yondeimashita{F6}{Pick:読んでいました}",L"昨日、本を読んでいました。",L"昨日、本を",{},L"。");
    b.add(L"Walking yesterday",L"Choose the past progressive reading after the time expression.",
          L"aruiteimashita{F6}{Pick:歩いていました}",L"昨日、公園を歩いていました。",L"昨日、公園を",{},L"。");

    b.group=L"Script changes";
    constexpr Example changes[]={
        {L"konnichiwanihao{Space}",L"こんにちは你好"},{L"nihaokonnichiwa{Space}",L"你好こんにちは"},
        {L"arigatou xiexie!",L"ありがとう谢谢！"},{L"xiexie arigatou!",L"谢谢ありがとう！"},
        {L"zaijian,sayounara!",L"再见，さようなら！"},{L"sayounara,zaijian!",L"さようなら、再见！"},
        {L"ohayou,zaoshanghao.",L"おはよう、早上好。"},{L"wanan,oyasumi.",L"晚安，おやすみ。"},
        {L"sumimasen,duibuqi.",L"すみません、对不起。"},{L"nihongo,zhongwen,eigo.",L"日本語、中文，英語。"},
        {L"dongjing,toukyou.",L"东京，東京。"},{L"toukyou,dongjing.",L"東京、东京。"},
        {L"Hello,konbanwa!",L"Hello,こんばんは！"},{L"Good morning,ohayou!",L"Good morning,おはよう！"},
        {L"Say arigatou again.",L"Say ありがとう again."},{L"Teach me nihongo please.",L"Teach me 日本語 please."},
        {L"I like ongaku and shashin.",L"I like 音楽 and 写真。"},
        {L"Today:kaigi,shigoto.",L"Today:会議、仕事。"},
        {L"Thanks,arigatou,xiexie!",L"Thanks,ありがとう、谢谢！"},
        {L"nihao,hello,konnichiwa!",L"你好，hello,こんにちは！"},
        {L"Good night,oyasumi,wanan!",L"Good night,おやすみ、晚安！"},
        {L"私のcomputer.",L"私の computer."},{L"先生のemail?",L"先生の email?"},
        {L"日本語keyboard{Space}",L"日本語 keyboard "},{L"写真album!",L"写真 album!"},
        {L"猫とdog.",L"猫と dog."},{L"こんにちは!",L"こんにちは！"},{L"ありがとう?",L"ありがとう？"},
        {L"こんにちは,",L"こんにちは、"},{L"おはよう;",L"おはよう；"},{L"こんばんは:",L"こんばんは："},
        {L"arigatou，",L"ありがとう，"},{L"nihongo、",L"日本語、"},{L"shashin。",L"写真。"}
    };
    for (auto [keys,expected]:changes)
        b.add(keys,L"Check spacing and punctuation in context. Keep any full-width marks as entered.",keys,expected);

    // Kana choices test the syllable parser independently of the highest
    // ranked kanji, especially around doubled consonants and syllabic n.
    b.group=L"Kana choices";
    constexpr Example kana[]={
        {L"gakkou",L"がっこう"},{L"matcha",L"まっちゃ"},{L"kippu",L"きっぷ"},
        {L"yatta",L"やった"},{L"zasshi",L"ざっし"},{L"chotto",L"ちょっと"},
        {L"yukkuri",L"ゆっくり"},{L"issho",L"いっしょ"},{L"shuppatsu",L"しゅっぱつ"},
        {L"gattsu",L"ガッツ"},{L"rokkaku",L"ろっかく"},{L"beddo",L"ベッド"},
        {L"gakusei",L"がくせい"},{L"konnichiha",L"こんにちは"},{L"konbanha",L"こんばんは"},
        {L"shinkansen",L"しんかんせん"},{L"shin'you",L"しんよう"},{L"shin'ya",L"しんや"},
        {L"kan'i",L"かんい"},{L"tan'i",L"たんい"},{L"kin'en",L"きんえん"},
        {L"hon'ya",L"ほんや"},{L"sen'en",L"せんえん"},{L"onnanoko",L"おんなのこ"},
        {L"annai",L"あんない"},{L"minna",L"みんな"},{L"pan",L"パン"},
        {L"ra-menn",L"ラーメン"},{L"sakana",L"さかな"},{L"ryokou",L"りょこう"},
        {L"ryuugaku",L"りゅうがく"},{L"gyuunyuu",L"ぎゅうにゅう"},{L"kyoushitsu",L"きょうしつ"},
        {L"shashin",L"しゃしん"},{L"syashin",L"しゃしん"},{L"shuukan",L"しゅうかん"},
        {L"syuukan",L"しゅうかん"},{L"shokudou",L"しょくどう"},{L"syokudou",L"しょくどう"},
        {L"jikan",L"じかん"},{L"zikan",L"じかん"},{L"chizu",L"ちず"},{L"tizu",L"ちず"},
        {L"tsuki",L"つき"},{L"tuki",L"つき"},{L"jyuugatsu",L"じゅうがつ"},
        {L"zyuugatsu",L"じゅうがつ"},{L"byouin",L"びょういん"},{L"hyaku",L"ひゃく"},
        {L"konnyaku",L"こんにゃく"},{L"nyuugaku",L"にゅうがく"},{L"myouji",L"みょうじ"},
        {L"kippu",L"キップ"},{L"kaxtsupu",L"カップ"},{L"kaltsupu",L"カップ"},
        {L"kaxtupu",L"カップ"},{L"kaltupu",L"カップ"},{L"ko-hi-",L"コーヒー"},
        {L"ra-men",L"ラーメン"},{L"su-pa-",L"スーパー"},{L"ke-ki",L"ケーキ"},
        {L"ta-ki-",L"ターキー"},{L"konpyu-ta-",L"コンピューター"},{L"pasokon",L"パソコン"},
        {L"kyanpu",L"キャンプ"},{L"famiri-",L"ファミリー"},{L"firumu",L"フィルム"},
        {L"kafe",L"カフェ"},{L"fo-ku",L"フォーク"},{L"shefu",L"シェフ"},
        {L"chekku",L"チェック"},{L"jetto",L"ジェット"},{L"wisuki-",L"ウィスキー"},
        {L"webu",L"ウェブ"},{L"pa-thi-",L"パーティー"},{L"dhisuku",L"ディスク"},
        {L"vaiorin",L"ヴァイオリン"},{L"viora",L"ヴィオラ"},{L"venisu",L"ヴェニス"},
        {L"vo-karu",L"ヴォーカル"},{L"ぎゅうにゅう",L"ギュウニュウ"},{L"ニホンゴ",L"にほんご"},
        {L"ひらがな",L"ヒラガナ"},{L"カタカナ",L"かたかな"},{L"サッカー",L"さっかー"}
    };
    for (auto [reading,written]:kana)
        b.add(Text(reading)+L" → "+Text(written),L"Use F6 to choose this exact kana spelling between the Japanese quotes.",
              L"{F6}{Pick:"+Text(written)+L"}",L"「"+Text(written)+L"」",L"「",reading,L"」");

    b.group=L"Width";
    constexpr Example widths[]={
        {L"AbC",L"ＡｂＣ"},{L"00981",L"００９８１"},{L"R2-D2",L"Ｒ２－Ｄ２"},
        {L"9:45",L"９：４５"},{L"2/28",L"２／２８"},{L"19.95",L"１９．９５"},
        {L"+81",L"＋８１"},{L"75%",L"７５％"},{L"#42",L"＃４２"},
        {L"(AM)",L"（ＡＭ）"},{L"[OK]",L"［ＯＫ］"},{L"A_B",L"Ａ＿Ｂ"},
        {L"A B",L"Ａ　Ｂ"},{L" a ",L"　ａ　"},{L"x  y",L"ｘ　　ｙ"},
        {L"1+2=3",L"１＋２＝３"},{L"Q&A",L"Ｑ＆Ａ"},{L"abc@xyz",L"ａｂｃ＠ｘｙｚ"},
        {L"Hi!?",L"Ｈｉ！？"},{L"ABC,123.",L"ＡＢＣ，１２３．"},{L"ｱｲｳｴｵ",L"アイウエオ"},
        {L"ｶﾞｯｺｳ",L"ガッコウ"},{L"ｻｯｶｰ",L"サッカー"},{L"ｼｬｼﾝ",L"シャシン"},
        {L"ﾊﾟﾋﾟﾌﾟﾍﾟﾎﾟ",L"パピプペポ"},{L"ﾗｰﾒﾝ",L"ラーメン"},{L"ﾍﾞｯﾄﾞ",L"ベッド"},
        {L"ｷﾞｭｳﾆｭｳ",L"ギュウニュウ"},{L"ﾎﾃﾙ",L"ホテル"},{L"ｳﾞｨｵﾗ",L"ヴィオラ"},
        {L"ﾁｪｯｸ",L"チェック"},{L"ｺｰﾋｰ",L"コーヒー"},{L"｢ﾊｲ｣",L"「ハイ」"},
        {L"ｶﾌｪ･ﾗﾃ",L"カフェ・ラテ"},{L"ﾊﾟﾝ､ﾐﾙｸ｡",L"パン、ミルク。"},
        {L"ﾋﾞﾙ4F",L"ビル４Ｆ"},{L"参加2名",L"参加２名"},{L"東京A-3",L"東京Ａ－３"}
    };
    const auto width=[&](View from,View to,Text title) {
        b.add(title,L"Change only the selected text with F6. Preserve the spaces on both sides of the selection.",
              L"{F6}{Pick:"+Text(to)+L"}",L"ID  "+Text(to)+L"  ✓",L"ID  ",from,L"  ✓");
    };
    for (auto [half,full]:widths) {
        width(half,full,L"Widen "+Text(half));
        width(full,half,L"Narrow "+Text(full));
    }
    for (size_t size:{ReadingLimit,ReadingLimit+1,SelectionLimit-1,SelectionLimit}) {
        width(Text(size,L'x'),Text(size,L'ｘ'),L"Widen "+std::to_wstring(size)+L" letters");
        width(Text(size,L'７'),Text(size,L'7'),L"Narrow "+std::to_wstring(size)+L" digits");
    }

    b.group=L"Symbols";
    constexpr Example formulas[]={
        {L"\\alpha + \\beta + \\gamma.",L"α + β + γ."},
        {L"\\Delta and \\delta.",L"Δ and δ."},
        {L"\\Omega or \\omega?",L"Ω or ω?"},
        {L"\\epsilon, \\theta, \\phi.",L"ε, θ, φ."},
        {L"\\lambda \\approx 1",L"λ ≈ 1"},
        {L"\\mu \\pm \\sigma{Space}",L"μ ± σ "},
        {L"\\nu \\times \\tau{Space}",L"ν × τ "},
        {L"\\rho \\ne 0",L"ρ ≠ 0"},
        {L"\\pi \\approx 3.14",L"π ≈ 3.14"},
        {L"x \\to \\inf{Space}",L"x → ∞ "},
        {L"n -> \\infty.",L"n → ∞."},
        {L"\\sqrt 2",L"√ 2"},{L"\\sum x_i{Space}",L"∑ xᵢ "},
        {L"\\prod a_n{Space}",L"∏ aₙ "},{L"\\int x^2 dx",L"∫ x² dx"},
        {L"\\partial f",L"∂ f"},{L"\\nabla \\cdot F",L"∇ · F"},
        {L"x \\neq y",L"x ≠ y"},{L"0 \\le x \\leq 1",L"0 ≤ x ≤ 1"},
        {L"1 \\ge x \\geq 0",L"1 ≥ x ≥ 0"},{L"4 \\div 2",L"4 ÷ 2"},
        {L"90 \\deg{Space}",L"90 ° "},{L"x \\gets y",L"x ← y"},
        {L"P \\iff Q",L"P ⇔ Q"},{L"A \\implies B",L"A ⇒ B"},
        {L"\\forall x \\in A",L"∀ x ∈ A"},{L"\\exists y \\notin B",L"∃ y ∉ B"},
        {L"\\emptyset \\subset A",L"∅ ⊂ A"},
        {L"A \\cap B",L"A ∩ B"},{L"A \\cup B",L"A ∪ B"},
        {L"P \\and Q",L"P ∧ Q"},{L"P \\or Q",L"P ∨ Q"},
        {L"Pass \\check!",L"Pass ✓!"},{L"\\star \\star \\star{Space}",L"★ ★ ★ "},
        {L"With \\heart,",L"With ♥,"},{L"\\yen 500",L"¥ 500"},{L"\\euro 4.50",L"€ 4.50"},
        {L"\\copyright 2026",L"© 2026"},{L"Red \\em or blue?",L"Red — or blue?"},
        {L"Wait \\ldots!",L"Wait …!"},{L"Left <- Right",L"Left ← Right"},
        {L"A => B",L"A ⇒ B"},{L"2 <= 3",L"2 ≤ 3"},{L"4 >= 3",L"4 ≥ 3"},
        {L"x != 0",L"x ≠ 0"},{L"10 +- 2",L"10 ± 2"}
    };
    for (auto [keys,expected]:formulas)
        b.add(keys,L"Expand each command or operator. Preserve the typed spaces and punctuation around the symbols.",keys,expected);
    b.add(L"Keep the command",L"Dismiss the Greek letter before the space. The rest of the sentence stays editable.",
          L"\\alpha{Esc} command",L"\\alpha command");
    b.add(L"Undo one symbol",L"Undo the last symbol without undoing the earlier one.",
          L"\\pi \\Delta{Space}{Backspace}",L"π \\Delta");
    b.add(L"Unsupported case",L"Symbol names distinguish uppercase letters. Keep an unknown spelling intact.",
          L"\\ALPHA{Space}",L"\\ALPHA ");
    b.add(L"Inside a word",L"An embedded backslash should not start an expansion.",
          L"part\\alpha{Space}",L"part\\alpha ");

    b.group=L"Math scripts";
    constexpr Example powers[]={
        {L"x^0{Space}",L"x⁰ "},{L"r^2.",L"r²."},{L"m^3,",L"m³,"},
        {L"y^+4{Space}",L"y⁺⁴ "},{L"t^-5{Space}",L"t⁻⁵ "},{L"a^67{Space}",L"a⁶⁷ "},
        {L"B^89!",L"B⁸⁹!"},{L"z^0001{Space}",L"z⁰⁰⁰¹ "},{L"x^n?",L"xⁿ?"},
        {L"x^123456{Space}",L"x¹²³⁴⁵⁶ "},{L"x^-12345{Space}",L"x⁻¹²³⁴⁵ "},
        {L"x^1234567{Space}",L"x^1234567 "},{L"x^-123456{Space}",L"x^-123456 "},
        {L"b_0{Space}",L"b₀ "},{L"A_12;",L"A₁₂;"},{L"k_+3{Space}",L"k₊₃ "},
        {L"a_-4{Space}",L"a₋₄ "},{L"z_56789{Space}",L"z₅₆₇₈₉ "},
        {L"x_i + y_i{Space}",L"xᵢ + yᵢ "},{L"r_n - s_n{Space}",L"rₙ - sₙ "},
        {L"x^i{Space}",L"x^i "},{L"v_+{Space}",L"v_+ "},{L"q^-{Space}",L"q^- "},
        {L"id_2{Space}",L"id_2 "},{L"rate^3{Space}",L"rate^3 "},
        {L"y^2 + z^-10{Space}",L"y² + z⁻¹⁰ "},{L"r^2{Esc}{Space}",L"r^2 "},
        {L"m_2{Space}{Backspace}{Space}",L"m_2 "},{L"k^3{F6}{Pick:³}",L"k³"},
        {L"a_12{F6}{Pick:₁₂}",L"a₁₂"}
    };
    for (auto [keys,expected]:powers)
        b.add(keys,L"Check script placement on a single variable. Keep identifiers and unsupported suffixes literal.",keys,expected);

    b.group=L"Shorthand";
    constexpr Example notes[]={
        {L";brb!",L"be right back!"},{L";ty, Mei.",L"thank you, Mei."},
        {L";omw now.",L"on my way now."},{L";fyi: update",L"for your information: update"},
        {L";imo, yes.",L"in my opinion, yes."},{L";lmk tomorrow.",L"let me know tomorrow."},
        {L";asap?",L"as soon as possible?"},{L";tysm!",L"thank you so much!"}
    };
    for (auto [keys,expected]:notes) {
        const auto shortcut=keys.substr(0,keys.find_first_of(L" ,!:?"));
        b.add(keys,L"Check that the space or punctuation after the shortcut survives expansion.",keys,expected);
        b.add(L"Undo "+Text(shortcut),L"Press Backspace immediately after expansion. Only the raw shorthand should remain.",
              Text(shortcut)+L"{Space}{Backspace}",shortcut);
    }

    b.group=L"Pairing";
    struct Pair { View name, left, opener, closer, openMark, closeMark; };
    constexpr Pair pairs[]={
        {L"Parentheses",L"See ",L"(",L")",L"(",L")"},
        {L"Brackets",L"See ",L"[",L"]",L"[",L"]"},
        {L"Braces",L"See ",L"{{",L"}",L"{",L"}"},
        {L"Quotes",L"See ",L"\"",L"\"",L"\"",L"\""},
        {L"Japanese parentheses",L"次は",L"(",L")",L"（",L"）"},
        {L"Japanese brackets",L"次は",L"[",L"]",L"「",L"」"},
        {L"Japanese quotes",L"次は",L"\"",L"\"",L"「",L"」"},
        {L"Chinese parentheses",L"参见",L"(",L")",L"（",L"）"},
        {L"Chinese brackets",L"参见",L"[",L"]",L"【",L"】"},
        {L"Chinese quotes",L"参见",L"\"",L"\"",L"“",L"”"}
    };
    for (auto [name,left,opener,closer,openMark,closeMark]:pairs) {
        const auto start=Text(left)+Text(openMark);
        b.add(Text(name)+L" · insert",L"Create a fresh pair and type between the two marks.",
              Text(opener)+L"A",start+L"A"+Text(closeMark),left);
        b.add(Text(name)+L" · step over",L"Type the closer and then a letter. The letter should follow a single closer.",
              Text(opener)+L"A"+Text(closer)+L"B",start+L"A"+Text(closeMark)+L"B",left);
        b.add(Text(name)+L" · delete",L"Backspace in an empty pair removes both marks without disturbing the following text.",
              Text(opener)+L"{Backspace}",Text(left)+L" next",left,{},L" next");
        b.add(Text(name)+L" · blur",L"After a focus change, Backspace deletes just the opener. The existing closer stays put.",
              Text(opener)+L"{Blur}{Backspace}",Text(left)+Text(closeMark),left);
    }

    b.group=L"Wrapping";
    constexpr View openers[]={L"(",L"[",L"{{",L"\"",L"'",L"<"};
    struct Selection { View selected; View marks[std::size(openers)]; };
    constexpr Selection selections[]={
        {L"two words",{L"()",L"[]",L"{}",L"\"\"",L"''",L"<>"}},
        {L"ありがとう",{L"（）",L"「」",L"{}",L"「」",L"''",L"<>"}},
        {L"中文短语",{L"（）",L"【】",L"{}",L"“”",L"''",L"<>"}},
        {L"🌸",{L"()",L"[]",L"{}",L"\"\"",L"''",L"<>"}}
    };
    for (const auto& example:selections) {
        for (size_t i=0;i<std::size(openers);++i) {
            const auto marks=example.marks[i];
            const Text wrapped=marks[0]+Text(example.selected)+marks[1];
            b.add(Text(1,openers[i].front())+L" around "+Text(example.selected),L"Wrap the selection and type an asterisk after the closing mark.",
                  Text(openers[i])+L"*",L"Before "+wrapped+L"* after",L"Before ",example.selected,L" after");
        }
    }
    b.add(L"Comparison",L"Without a selection, leave the less-than sign alone.",L"a < b",L"a < b");
    b.add(L"Apostrophe",L"Keep a single apostrophe inside a contraction.",L"I'll go.",L"I'll go.");
    b.add(L"Before a word",L"Insert a lone opener when the caret is touching the next word.",L"(",L"See (notes",L"See ",{},L"notes");
    b.add(L"Nested pair",L"Step out of both pairs in order, then add the final mark.",L"([ok])!",L"([ok])!");
    b.add(L"Inner pair deletion",L"Unpair just the empty brackets inside the existing parentheses.",
          L"([{Backspace}x)!",L"(x)!");
}
} // namespace mori::play
