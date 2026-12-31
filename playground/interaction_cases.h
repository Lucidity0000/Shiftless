#pragma once
#include "case_builder.h"

namespace mori::play {
namespace {
void completionCases(CaseBuilder b) {
    // Give the same opening three different outcomes. A space already
    // provided by the writer belongs to the document, even after Escape.
    struct Phrase { View start, ending; Mode mode=Mode::writing; };
    constexpr Phrase phrases[]={
        {L"Thank you for",L" your help"}, {L"Mom, thank you",L" for your time"},
        {L"Thank",L" you"}, {L"Thanks for",L" getting back to me"},
        {L"Please let",L" me know"}, {L"Jo, let me",L" know"},
        {L"Looking forward",L" to hearing from you"}, {L"I look",L" forward to hearing from you"},
        {L"I am",L" happy to help"}, {L"I will",L" get back to you"},
        {L"Have a",L" great day"}, {L"See you",L" tomorrow"},
        {L"As soon",L" as possible"}, {L"Good",L" morning"}, {L"How are",L" you?"},
        {L"先生、お疲れ様",L"です"}, {L"どうもありがとう",L"ございます"},
        {L"今後ともよろしく",L"お願いします"}, {L"皆さん、おはよう",L"ございます"},
        {L"初めまして",L"、よろしくお願いします。"},
        {L"小王，谢谢",L"你的帮助"}, {L"很高兴",L"认识你"},
        {L"小林，你好",L"，很高兴认识你！"}, {L"祝你",L"一切顺利"}, {L"明天",L"见"},
        {L"On my",L" way!",Mode::chat}, {L"Be right",L" back",Mode::chat},
        {L"See you",L" soon!",Mode::chat}, {L"没问题",L"，一会儿见！",Mode::chat},
        {L"じゃあ、また",L"ね！",Mode::chat}
    };
    for (auto [start,ending,mode]:phrases) {
        const Text stem(start),full=stem+Text(ending);
        b.group=mode==Mode::chat ? L"Chat" : L"Tab endings";
        b.add(L"Finish · "+stem,L"Tab should insert the suggested ending once and preserve the opening.",
              stem+L"{Tab}",full).options.mode=mode;
        b.add(L"Dismiss · "+stem,L"Dismiss the preview and press Tab. The opening should stand on its own.",
              L"{Esc}{Tab}",stem,stem).options.mode=mode;
        b.add(L"Mid-line · "+stem,L"Tab should leave an existing ending to the right of the caret intact.",
              L"{Tab}",full,stem,{},ending).options.mode=mode;
        if (ending.starts_with(L' ') && mode==Mode::writing)
            b.add(L"After Space · "+stem,L"Type a separator first. The completion must supply only the remaining text.",
                  L"{Space}{Tab}",full,stem);
    }
    b.group=L"Tab endings";
    b.add(L"Accept twice",L"Use two successive previews, first for the next word and then for the rest of the sentence.",
          L"Thank{Tab}{Tab}.",L"Thank you for your time.");
    b.add(L"Change the preview",L"Typing another word should replace the previous ending with a shorter one.",
          L"Thank you for{Tab}!",L"Thank you for your help!");
    b.add(L"Finish a converted greeting",L"Commit the reading before asking for a polite ending.",
          L"ohayou{Space}{Tab}!",L"おはようございます！");
    b.add(L"Continue after Pinyin",L"The Pinyin space commits the reading. Tab adds the greeting without a gap.",
          L"nihao{Space}{Tab}",L"你好，很高兴认识你！");
    b.add(L"Type past the suggestion",L"Once another word starts, Tab must not insert the old phrase.",
          L"Thank you kindly{Tab}.",L"Thank you kindly.");
    b.add(L"Leave a selection intact",L"Tab should not replace selected text with a predicted ending.",
          L"{Tab}",L"I will call tomorrow.",L"I will",L" call",L" tomorrow.");
    b.add(L"Partial word match",L"Matching the last few letters inside a word must not trigger a greeting.",
          L"feelgood{Tab}",L"feelgood");
    b.add(L"Keep the extra space",L"Two spaces after the trigger interrupt the phrase.",
          L"Good  {Tab}",L"Good  ");

    b.group=L"Ranked endings";
    struct Suggestion {View cue,opening,ending;};
    constexpr Suggestion requests[]={
        {L"About the staff meeting, ",L"please send",L" me the agenda"},
        {L"We moved the website. ",L"Please send",L" me the link"},
        {L"I finished reading the report. ",L"Please send",L" me the file"},
        {L"I need to register. ",L"Please send",L" me the details"},
        {L"The attachment was missing. ",L"Could you send",L" me the attachment?"},
        {L"The website moved again. ",L"Could you send",L" me the link?"},
        {L"My train arrives at eight. ",L"Can we meet",L" at the station?"},
        {L"I am free today. ",L"Can we meet",L" this afternoon?"},
        {L"About the next meeting, ",L"can we meet",L" tomorrow?"},
        {L"The webpage is ready. ",L"I'll send",L" you the link"},
        {L"I have the report. ",L"I'll send",L" you the report"},
        {L"Dear Sam, ",L"I hope",L" you're doing well"},
        {L"Any questions? ",L"Feel free",L" to reach out"},
        {L"Bye! ",L"Have a nice ",L"day!"},
        {L"資料の",L"ご確認",L"をお願いします。"},
        {L"昨日の件で",L"ご連絡",L"ありがとうございます。"},
        {L"いつも",L"お世話に",L"なっております。"},
        {L"明日は会社で。",L"また",L"明日！"},
        {L"花子さん、",L"お誕生日",L"おめでとうございます！"},
        {L"网站在哪？",L"请发给我",L"链接。"},
        {L"我没收到附件，",L"请发给我",L"文件。"},
        {L"申请需要什么？",L"请发给我",L"详细信息。"},
        {L"关于下次合作，",L"期待",L"你的回复。"},
        {L"辛苦了，",L"非常感谢",L"你的帮助。"}
    };
    for (auto [cue,opening,ending]:requests) {
        const Text prompt=Text(cue)+Text(opening);
        const Text title=Text(opening)+Text(ending);
        b.add(L"Accept · "+title,L"Use the preceding message to choose a continuation. Tab appends it after the opening.",
              Text(opening)+L"{Rank}{Tab}",prompt+Text(ending),cue);
        b.add(L"Decline · "+title,L"After ranking, dismiss the proposed ending. A later Tab should have no effect.",
              L"{Rank}{Esc}{Tab}",prompt,prompt);
    }
}

void guardCases(CaseBuilder b) {
    // Exercise host editing as well as the absence of IME edits. Read-only
    // fields reject even host writes. All other gates should pass them on.
    struct Gate {View name; Policy policy; Mode mode=Mode::writing;};
    constexpr Gate gates[]={
        {L"Game",{.game=true}}, {L"UI-less",{.uiLess=true}}, {L"Protected",{.sensitive=true}},
        {L"Read-only",{.readOnly=true}}, {L"Disabled",{.disabled=true}}, {L"Passthrough",{},Mode::literal}
    };
    struct Operation {View name,left,selected,right,keys,edited; bool zhuyin=false;};
    constexpr Operation edits[]={
        {L"correct spelling",L"Ask ",L"",L"",L"teh{Space}team.",L"Ask teh team."},
        {L"commit a reading",L"Type ",L"",L"",L"konnichiwa,nihao!",L"Type konnichiwa,nihao!"},
        {L"browse choices",L"hashi",L"",L"",L"{Down}{Down}{Up}{Enter}",L"hashi"},
        {L"accept an ending",L"Thank you",L"",L"",L"{Tab}",L"Thank you"},
        {L"reparse",L"Name ",L"ＡＢＣ",L" 21",L"{F6}{Enter}",L"Name ＡＢＣ 21"},
        {L"find a synonym",L"Run ",L"fast",L"!",L"{F7}{Enter}",L"Run fast!"},
        {L"translate",L"My ",L"friend",L".",L"{F8}{Tab}",L"My friend."},
        {L"review",L"Test · ",L"she go",L" now",L"{F9}{Enter}",L"Test · she go now"},
        {L"replace selection",L"A ",L"中文",L" Z",L"(",L"A ( Z"},
        {L"erase a selection",L"left",L" — ",L"right",L"{Backspace}",L"leftright"},
        {L"delete then insert",L"ID X",L"",L"!",L"{Backspace}Y",L"ID Y!"},
        {L"expand a symbol",L"",L"",L"",L"\\pi{Space}",L"\\pi "},
        {L"enter tones",L"",L"",L"",L"2u04sl3{Space}",L"2u04sl3 ",true}
    };
    for (auto [name,policy,mode]:gates) {
        for (auto [action,left,selection,right,keys,edited,zhuyin]:edits) {
            const Text original=Text(left)+Text(selection)+Text(right);
            auto& c=b.add(Text(name)+L" · "+Text(action),
                policy.readOnly ? L"Neither typing nor commands may change the starting document." :
                                  L"Send ordinary editing keys to the host while Shiftless stays inactive.",
                keys,policy.readOnly ? View(original) : edited,left,selection,right);
            c.policy=policy;
            c.options.mode=mode;
            c.options.zhuyin=zhuyin;
        }
    }
}

void literalCases(CaseBuilder b) {
    // These all run in ordinary Writing mode. Many contain tokens that
    // would change if typed in isolation at the same word boundary.
    constexpr View technical[]={
        L"Write to support+teh@example.org.", L"Forward to ann@nihao.test!",
        L"Notify dev.team@nihongo.net, please.", L"Reply to bugs@recieve.example.",
        L"To: helo@work.test", L"cc @konnichiwa and @nihao.",
        L"Search for #zhongwen!", L"Join #nihongo, please.",
        L"The handle is @tomorow.", L"Tag the photo #arigatou.",
        L"Open https://example.org/nihao?lang=zh", L"See http://teh.test/index.html.",
        L"Visit https://jp.example.org/konnichiwa!", L"Read example.org/teh/notes.",
        L"example.net/?q=shijie&sort=asc", L"localhost:8080/nihongo/",
        L"www.example.com#xiexie", L"file:///C:/books/zhongwen.pdf",
        L"C:\\drafts\\teh.txt", L"D:\\input\\nihao\\", L"\\\\server\\share\\nihongo.",
        L"/opt/zhongwen/bin/", L"~/music/arigatou!", L"../docs/recieve.md",
        L"scripts/nihao.sh", L"src\\spell\\mispell.cpp", L"./build/teh --help",
        L"docker.io/example/nihongo:latest", L"settings.ui.teh ", L"dict.nihao!",
        L"lang=zhongwen ", L"name=teh ", L"state->value = nihao ",
        L"Support my_nihao.", L"Check is_teh!", L"Keep foo_nihongo and bar_xiexie.",
        L"release_2026_nihao!", L"Version 2.0.3-helo ", L"Route 3nihao.",
        L"7teh + 2adn", L"Set db::teh ", L"Names::nihongo ",
        L"print(`teh nihao`)", L"Try `recieve helo` in the editor.", L"`git add nihao `",
        L"const char* name = teh ", L"import nihao ", L"#include nihongo ",
        L"def helo ", L"function konnichiwa ", L"let adress ", L"var zhongwen ",
        L"return teh ", L"git checkout nihao ", L"npm run langauge ",
        L"cmake --build nihongo ", L"PS Set-Location shijie ", L"$ echo recieve ",
        L"status == teh ", L"valid && nihao ", L"ready || helo ",
        L"init(); xiexie "
    };
    for (auto input:technical)
        b.add(input,L"Type this in Writing mode. The identifier, address or command should remain literal.",input,input);
    b.add(L"After an arrow",L"Preserve a member name after an existing ASCII arrow.",
          L"zhongwen ",L"input -> zhongwen ",L"input -> ");
    b.add(L"After a lambda",L"Keep the identifier literal after a lambda operator.",
          L"tomorow ",L"label => tomorow ",L"label => ");

    b.group=L"Back to prose";
    struct Resume {View before,keys,after;};
    constexpr Resume examples[]={
        {L"From @teh, ",L"nihao!",L"你好！"},
        {L"To ann@work.test ",L"xiexie!",L"谢谢！"},
        {L"See /docs/teh ",L"tomorow.",L"tomorrow."},
        {L"Run my_test ",L"adn ",L"and "},
        {L"In C:\\notes\\ ",L"recieve ",L"receive "},
        {L"Read v2.1 ",L"becuase ",L"because "},
        {L"At 8:45 ",L"konnichiwa!",L"こんにちは！"},
        {L"Find #nihongo ",L"arigatou.",L"ありがとう。"},
        {L"Use `teh` for ",L"teh ",L"the "},
        {L"a = b // ",L"teh ",L"the "},
        {L"ok && done // ",L"thsi ",L"this "},
        {L"v::start(); // ",L"nihao!",L"你好！"},
        {L"编号123，",L"zhongwen!",L"中文！"},
        {L"設定_1、",L"nihongo.",L"日本語。"}
    };
    for (auto [before,keys,after]:examples)
        b.add(Text(before)+Text(keys),L"Once the technical span ends, ordinary typing should work again.",
              keys,Text(before)+Text(after),before);

    b.group=L"Inside tokens";
    struct Split {View start,tail;};
    constexpr Split splits[]={
        {L"teh",L"ran"}, {L"recieve",L"r"}, {L"helo",L"world"}, {L"adn",L"auseam"},
        {L"nihao",L"123"}, {L"nihongo",L"_label"}, {L"shijie",L"@example.org"},
        {L"konnichiwa",L"/index.htm"}, {L"xiexie",L"Again"}, {L"arigatou",L"42"},
        {L"tomorow",L"_night"}, {L"seperate",L"@mail.test"}
    };
    for (auto [start,tail]:splits) {
        const Text left(start),right(tail);
        b.add(L"Split · "+left+right,L"Insert a space inside a token. The following characters should protect the spelling on the left.",
              L"{Space}",left+L" "+right,left,{},right);
        b.add(L"Insert · "+left+right,L"Type punctuation at the caret. Do not convert the prefix or replace the suffix.",
              L".",left+L"."+right,left,{},right);
    }

    b.group=L"English context";
    constexpr View english[]={
        L"Are the women on their way?",L"Those women made the call.",
        L"More women are joining the club.",L"Both men and women can enter.",
        L"The women he coached won.",L"We are made of stars.",
        L"Can we get sushi to go?",L"The menu has ramen and tea.",
        L"The shiitake mushrooms are on sale.",L"Learn to read kanji first.",
        L"Please write in hiragana.",L"The shop sign uses katakana.",
        L"Can you help with pinyin?",L"The train goes from tokyo to osaka.",
        L"She flew to taiwan via shanghai.",L"Flights to beijing leave at noon.",
        L"I met Shi Li at the station.",L"Wo and Ni are surnames.",
        L"Please invite Ai and Mei.",L"Yuki sent Sakura a picture.",
        L"The title is Nihongo.",L"Send the invoice to TehTech.",
        L"Open myTeh and iHelo.",L"Is NIHAO on the sign?",
        L"Did you spell it Konnichiwa?",L"Meet me at the IM office.",
        L"The recipe calls for Shiitake.",L"An AI can help with this.",
        L"I ordered sushi for two.",L"Set the time to 10:30 a.m.",
        L"We couldn't reschedule it.",L"Sara's office is on 2nd Ave.",
        L"What is the difference between C and C++?",L"Is that the U.S. or U.K. spelling?"
    };
    for (auto input:english)
        b.add(input,L"Keep the intended English wording, including names, abbreviations and reading collisions.",input,input);
}

void choiceCases(CaseBuilder b) {
    // F7 and F8 open the list themselves. For typing suggestions the
    // first Down should open it without advancing the cursor.
    struct Menu {View key,first,second;};
    constexpr Menu menus[]={
        {L"hashi",L"橋",L"箸"}, {L"shi",L"是",L"市"},
        {L"fast{F7}",L"quick",L"rapid"}, {L"friend{F8}",L"友達",L"朋友"},
        {L"book{F8}",L"本",L"书"}, {L"computer{F8}",L"パソコン",L"电脑"}
    };
    for (auto [key,first,second]:menus) {
        const Text name(key),open=name+(key.ends_with(L'}') ? L"" : L"{Down}");
        b.add(name+L" · wrap",L"Move above the first row, wrap back to it and confirm without inserting a space.",
              open+L"{Up}{Down}{Space}",first);
        b.add(name+L" · next",L"Move to the second row and confirm it with Tab.",
              open+L"{Down}{Tab}",second);
        b.add(name+L" · previous",L"Go back from the second row before pressing Enter.",
              open+L"{Down}{Up}{Enter}",first);
        const auto raw=key.substr(0,key.find(L'{'));
        b.add(name+L" · cancel",L"Dismiss the open list. Confirming afterwards should leave the word alone.",
              open+L"{Down}{Esc}{Enter}",raw);
        b.add(name+L" · blur",L"Changing focus should close the list and discard its cursor.",
              open+L"{Down}{Blur}{Enter}",raw);
    }

    b.group=L"Personal words";
    struct Shortcut {View key,expansion,mark,rendered;};
    constexpr Shortcut words[]={
        {L"mysig",L"Sam Lee",L",",L","}, {L"deskphone",L"Ext. 517",L".",L"."},
        {L"pickup",L"Main St at 6:30",L"?",L"?"}, {L"mailtag",L"demo@example.org",L" ",L" "},
        {L"trainid",L"HSR-123",L":",L":"}, {L"clause",L"x=y",L";",L";"},
        {L"teh",L"Teh",L"!",L"!"}, {L"nihao",L"Ni Hao",L" ",L" "},
        {L"mycat",L"みかん",L",",L"、"}, {L"bye",L"またね",L"!",L"！"},
        {L"team",L"開發組",L",",L"，"}, {L"area",L"九龍",L"?",L"？"},
        {L"fullname",L"田中葵",L" ",L""}, {L"thanks",L"謝謝大家",L".",L"。"},
        {L"smile",L"🌱",L"!",L"!"}, {L"cafe",L"Café",L" ",L" "}
    };
    for (auto [key,expansion,mark,rendered]:words) {
        const Text define=L"{Word:"+Text(key)+L"="+Text(expansion)+L"}";
        const Text typed=define+Text(key);
        b.add(L"Expand · "+Text(key),L"Check the exact expansion and the spacing or punctuation appropriate for its script.",
              typed+Text(mark),Text(expansion)+Text(rendered));
        b.add(L"Reject · "+Text(key),L"Backspace should restore the original key. Retyping the boundary should keep it literal.",
              typed+Text(mark)+L"{Backspace}"+Text(mark),Text(key)+Text(mark));
        b.add(L"Manual · "+Text(key),L"With automatic edits off, explicitly choose the personal entry.",
              typed+L"{Pick:"+Text(expansion)+L"}",expansion).options.automatic=false;
    }
    b.add(L"Edit the expansion",L"Replace an existing entry without rewriting its earlier use.",
          L"{Word:roomtag=East}roomtag, {Word:roomtag=West}roomtag.",L"East, West.");
    b.add(L"Case-insensitive key",L"Update the same key with different capitalization, then type it in capitals.",
          L"{Word:MyCity=Osaka}{Word:mycity=Kyoto}MYCITY!",L"Kyoto!");
    b.add(L"Short and long keys",L"Choose the complete matching key even when another shortcut is its prefix.",
          L"{Word:addr=Lane 5}{Word:addrhome=Lane 7}addrhome, addr.",L"Lane 7, Lane 5.");
    b.add(L"Three entries",L"Add keys out of order and use them in a different order.",
          L"{Word:city=Taipei}{Word:venue=Park}{Word:day=Sunday}day, venue, city.",L"Sunday, Park, Taipei.");
    b.add(L"Keep words after blur",L"Changing focus clears transient suggestions while preserving the session vocabulary.",
          L"{Word:dept=Lab}{Blur}dept.",L"Lab.");
    b.add(L"Ignore in Code",L"Register a shortcut and use its name in a line of code. Keep both occurrences literal.",
          L"{Word:user=Sam}user = user;",L"user = user;").options.mode=Mode::code;
    b.add(L"Handle or name",L"Leave the handle alone and expand the same key when it appears as a standalone name.",
          L"{Word:mori=森}@mori mori!",L"@mori 森！");
    b.add(L"Key in an address",L"A personal entry in an email domain should stay literal.",
          L"{Word:team=Staff}mail@team.test",L"mail@team.test");

    b.group=L"Choice memory";
    struct Preference {View key,choice,normal;};
    constexpr Preference choices[]={
        {L"hashi",L"端",L"橋"}, {L"shi",L"市",L"是"}, {L"shi",L"时",L"是"},
        {L"shi",L"十",L"是"}, {L"shi",L"诗",L"是"}
    };
    for (auto [key,choice,normal]:choices) {
        const Text pick=Text(key)+L"{Pick:"+Text(choice)+L"}";
        const Text repeat=pick+L"。{Blur}"+Text(key)+L"{Down}{Enter}";
        const Text output=Text(choice)+L"。";
        b.add(L"Learn · "+Text(choice),L"Pick a lower row and change focus. The next list should lead with the chosen form.",
              repeat,output+Text(choice));
        b.add(L"Incognito · "+Text(choice),L"The explicit choice should apply once without changing the next list.",
              repeat,output+Text(normal)).options.mode=Mode::incognito;
    }
}

void boundaryCases(CaseBuilder b) {
    // Count limits in UTF-16 units. A surrogate pair in each surrounding
    // span tests that edits use offsets in the original, untrimmed document.
    const Text prefix=L"📚 Notes · ",suffix=L" · done 🌱";
    for (size_t n:{SelectionLimit-1,SelectionLimit,SelectionLimit+1}) {
        const Text name=std::to_wstring(n)+L" units";
        const Text selected=Text(n-2,L'Ａ')+L"📚";
        const bool allowed=n<=SelectionLimit;
        const Text converted=allowed ? Text(n-2,L'A')+L"📚" : selected;
        b.add(L"F6 · "+name,L"Convert only selections within the limit. Preserve the emoji and both surrounding spans.",
              allowed ? L"{F6}{Pick:"+converted+L"}" : Text(L"{F6}{Enter}"),
              prefix+converted+suffix,prefix,selected,suffix);
        const Text wrapped=allowed ? L"("+selected+L")" : L"(";
        b.add(L"Wrap · "+name,L"An oversized selection should receive ordinary host typing. Shorter ones should be wrapped.",
              L"(",prefix+wrapped+suffix,prefix,selected,suffix);
    }
    for (size_t n:{LeftLimit-1,LeftLimit,LeftLimit+1}) {
        const Text name=std::to_wstring(n)+L" on left";
        const Text lead=L"📚"+Text(n-9,L'x')+L" · ";
        b.add(L"Undo · "+name,L"Restore the raw word after a correction moves the context window.",
              L"{Space}{Backspace}!",lead+L"helo!"+suffix,lead+L"helo",{},suffix);
        b.add(L"Review · "+name,L"F9 may review a complete short line. At the context limit it cannot assume the start is visible.",
              L"{F9}{Enter}",lead+(n<LeftLimit ? L"the." : L"teh.")+suffix,lead+L"teh.",{},suffix);
    }
    for (size_t n:{RightLimit-1,RightLimit,RightLimit+1}) {
        const Text name=std::to_wstring(n)+L" on right";
        const Text tail=L" "+Text(n-3,L'y')+L"🌱";
        b.add(L"Undo · "+name,L"Undo the conversion and keep the entire suffix, including text beyond the visible context.",
              L"nihao!{Backspace}",prefix+L"nihao"+tail,prefix,{},tail);
        b.add(L"Replace · "+name,L"Translate the selected word. Preserve all trailing text at the right context limit.",
              L"{F8}{Pick:朋友}",prefix+L"朋友"+tail,prefix,L"friend",tail);
    }
    b.add(L"Longest key",L"Register a shortcut at the maximum reading length and use it in a sentence.",
          L"{Word:"+Text(ReadingLimit,L'x')+L"=Long}"+Text(ReadingLimit,L'x')+L"!",L"Long!");
    b.add(L"Longest expansion",L"Insert the maximum-length personal entry between two existing spans.",
          L"{Word:line="+Text(120,L'—')+L"}line.",prefix+Text(120,L'—')+L"."+suffix,prefix,{},suffix);
    b.add(L"Combining mark",L"Change the word between decomposed and precomposed accents without normalizing either one.",
          L"{F7}{Pick:rapid}",L"Cafe\u0301 · rapid · Café",L"Cafe\u0301 · ",L"fast",L" · Café");
    b.add(L"Emoji family",L"Preserve the full joined emoji sequence to the left of the selection.",
          L"{F8}{Pick:友達}",L"👩‍👩‍👧‍👦 友達 🎉",L"👩‍👩‍👧‍👦 ",L"friend",L" 🎉");
    b.add(L"Delete a flag",L"Delete the entire selected flag before typing a replacement.",
          L"{Backspace}Taiwan",L"Visit Taiwan!",L"Visit ",L"🇹🇼",L"!");
    b.add(L"Keep tab stops",L"Only translate the middle cell of a tab-separated row.",
          L"{F8}{Pick:本}",L"7\t本\t12",L"7\t",L"book",L"\t12");
}

void modeCases(CaseBuilder b) {
    struct Contrast {View input,writing;};
    constexpr Contrast examples[]={
        {L"input -> zhongwen ",L"input → 中文"},
        {L"label => tomorow ",L"label ⇒ tomorrow "},
        {L"i != j ",L"i ≠ j "},
        {L"x^2 + b_2 ",L"x² + b₂ "},
        {L"\\alpha + \\beta ",L"α + β "},
        {L"test(",L"test()"},
        {L"array[",L"array[]"},
        {L"object {",L"object {}"},
        {L"中文,teh!",L"中文，the!"},
        {L"File nihao.",L"File 你好。"},
        {L"Use nihongo, please.",L"Use 日本語、 please."},
        {L"Plan ;omw!",L"Plan on my way!"}
    };
    for (auto [input,writing]:examples) {
        b.add(L"Writing · "+Text(input),L"Compare with Code mode. Check the automatic edits in ordinary prose.",
              input,writing);
        b.add(L"Code · "+Text(input),L"Preserve each typed character, including operators and unmatched delimiters.",
              input,input).options.mode=Mode::code;
    }
    struct Command {View tool,selected,proposal;};
    constexpr Command commands[]={
        {L"{F6}",L"konnichiwa",L"こんにちは"}, {L"{F7}",L"fast",L"quick"},
        {L"{F8}",L"book",L"本"}, {L"{F9}",L"she go",L"she goes"}
    };
    for (auto [tool,selected,proposal]:commands) {
        const Text code=L"print(\"",closing=L"\")";
        const Text script=Text(tool)+L"{Pick:"+Text(proposal)+L"}";
        b.add(L"Code · "+Text(tool),L"An explicit command may edit just the selection in a string literal.",
              script,code+Text(proposal)+closing,code,selected,closing).options.mode=Mode::code;
        b.add(L"Manual · "+Text(tool),L"With automatic edits disabled, request a change to the selected text.",
              script,L"Note · "+Text(proposal)+L".",L"Note · ",selected,L".").options.automatic=false;
    }
    b.add(L"Literal action names",L"Double each opening brace to type token names into an example.",
          L"{{F6}{{Esc}{{Space}",L"{F6}{Esc}{Space}").options.mode=Mode::code;
    b.add(L"Unknown actions",L"Unrecognized tokens and unfinished braces should be typed as ordinary characters.",
          L"{Spacebar}{F12}{Pick}{broken",L"{Spacebar}{F12}{Pick}{broken").options.mode=Mode::code;
}

void appendInteractionCases(std::vector<Case>& all) {
    completionCases({all,L"Tab endings"});
    guardCases({all,L"Field gates"});
    literalCases({all,L"Technical text"});
    choiceCases({all,L"Candidate list"});
    modeCases({all,L"Code and prose"});
    boundaryCases({all,L"Text limits"});
}
} // namespace
} // namespace mori::play
