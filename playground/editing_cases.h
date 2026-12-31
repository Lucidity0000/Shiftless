#pragma once
#include "case_builder.h"

namespace mori::play {
inline void appendEditingCases(std::vector<Case>& all) {
    CaseBuilder b{all,L"Editing"};
    // Offsets refer to the document at this step, including earlier edits.
    b.add(L"Change the guest and time",L"Replace Sam with a longer name, then update the time at its new position.",
          L"{Select:3:3}{Paste:Nina}{Expect:Hi Nina, meet at 4.}{Select:17:1}5{At:18:0}",
          L"Hi Nina, meet at 5.",L"Hi Sam, meet at 4.");
    b.add(L"Two lookups in one line",L"Choose a longer synonym. Select the next word at its new offset and translate it.",
          L"{Select:0:4}{F7}{Pick:rapid}{At:5:0}{Select:8:6}{F8}{Pick:朋友}{At:10:0}",
          L"rapid / 朋友",L"fast / friend");
    b.add(L"Translate the second copy",L"Paste two identical words and translate only the second occurrence.",
          L"{Paste:book / book}{Select:7:4}{At:7:4}{F8}{Pick:本}{At:8:0}",L"book / 本");
    b.add(L"Wrap a translated word",L"Select the two characters that replaced the English word and add full-width parentheses.",
          L"{Select:3:6}{F8}{Pick:朋友}{Select:3:2}({At:7:0}",L"My （朋友）.",L"My friend.");
    b.add(L"Move away from an open list",L"Open a translation menu and change the selection. Enter must leave the new selection intact.",
          L"{Select:0:6}{F8}{Choice:友達}{Select:9:4}{NoPanel}{Enter}{At:9:4}",
          L"friend / book",L"friend / book");
    b.add(L"Move away after a correction",L"Move away and back. Backspace should now delete the space and keep the correction.",
          L"teh{Space}{Expect:the }{Caret:0}{Caret:4}{Backspace}{At:3:0}",L"the");
    b.add(L"Update the context",L"Replace sushi with river and rerank the same reading. Check both preferred meanings.",
          L"{Rank}{Choice:箸}{Select:0:5}{Paste:river}{Caret:11}{Rank}{Choice:橋}{Down}{Enter}",
          L"river 橋",L"sushi hashi");
    b.add(L"Translate between emoji",L"Count two UTF-16 units per emoji. Replace just the word between them.",
          L"{Paste:🎵 friend 🌱}{At:12:0}{Select:3:6}{F8}{Pick:友達}{At:5:0}",L"🎵 友達 🌱");
    b.add(L"Remove a flag",L"Delete the entire four-unit flag, then insert its name without disturbing the suffix.",
          L"{Select:6:4}{Backspace}{At:6:0}{Paste:Taiwan}",L"Visit Taiwan in May.",L"Visit 🇹🇼 in May.");
    b.add(L"Edit a string in Code",L"Paste a line of code. Use a manual lookup inside the quotes and preserve the syntax.",
          L"{Paste:print(\"book\");}{Select:7:4}{F8}{Pick:本}{At:8:0}",L"print(\"本\");").options.mode=Mode::code;
    b.add(L"Revisit pasted Zhuyin",L"Select only the phonetic symbols in a pasted greeting. Convert them with F6.",
          L"{Paste:Say ㄋㄧˇㄏㄠˇ!}{Select:4:6}{F6}{Pick:你好}{At:6:0}",L"Say 你好!").options.zhuyin=true;
    b.add(L"Edit a printed badge",L"Widen the katakana name, then change the last digit without removing either space.",
          L"{Select:6:2}{F6}{Pick:ミカ}{Select:12:1}8",L"Badge ミカ  018",L"Badge ﾐｶ  017");
    b.add(L"Paste before a selection",L"Collapse the selection to its start. Insert the title and leave the name in place.",
          L"{At:0:4}{Caret:0}{Paste:Mrs. }{At:5:0}",L"Mrs. Chen",L"",L"Chen");
    b.add(L"Keep an intentional spelling",L"Use a literal space to preserve the handle. A later typed typo should still be corrected.",
          L"teh{ShiftSpace}{Expect:teh }fixed teh bug.",L"teh fixed the bug.");
    b.add(L"Backspace over an emoji",L"Insert an emoji and delete it without leaving half of a surrogate pair.",
          L"🌱{At:4:0}{Backspace}{At:2:0}",L"A B",L"A ",L"",L"B");

    b.group=L"Multiline";
    b.add(L"Three greetings",L"Start a new paragraph for each language. Count one unit for each line break.",
          L"Hello{Newline}konnichiwa!{Newline}nihao!{At:16:0}",L"Hello\nこんにちは！\n你好！");
    b.add(L"Translate the middle line",L"Leave both adjacent line breaks in place when shortening the middle line.",
          L"{Paste:From Jo}{Newline}friend{Newline}Bye{Select:8:6}{F8}{Pick:朋友}{At:10:0}",
          L"From Jo\n朋友\nBye");
    b.add(L"Join two lines",L"Delete just the line break and insert one literal space.",
          L"Visit{Newline}Taiwan{Select:5:1}{Backspace}{ShiftSpace}{At:6:0}",L"Visit Taiwan");
    b.add(L"Keep a paragraph break",L"RichEdit keeps the final selected line break when typing a single character.",
          L"Visit{Newline}Taiwan{Select:5:1}{ShiftSpace}{At:6:0}",L"Visit \nTaiwan");
    b.add(L"Fill a blank line",L"Move between two consecutive breaks and insert a greeting without joining the lines.",
          L"Hi{Newline}{Newline}Bye{Caret:3}{Paste:こんにちは}{At:8:0}",L"Hi\nこんにちは\nBye");
    b.add(L"Split a heading",L"Insert a line break at the beginning of the year, then return to edit the heading.",
          L"{Caret:5}{Newline}{At:6:0}{Select:0:5}{Paste:Notes}",L"Notes\n2026",L"Draft2026");
    b.add(L"Replace across paragraphs",L"Replace the last letter of one line, the break and the first letter of the next.",
          L"{Paste:AB}{Newline}{Paste:CD}{Select:1:3}{At:1:3}{Paste: / }{At:4:0}",L"A / D");
    b.add(L"Review the last line",L"F9 should fix the current line while keeping the same error on the preceding line.",
          L"{Paste:she go}{Newline}{Paste:she go}{F9}{Pick:she goes}",L"she go\nshe goes");
    b.add(L"Keep pasted shorthand",L"Paste a raw math command on one line and type the same command on the next.",
          L"{Paste:\\alpha }{Newline}\\alpha{Space}",L"\\alpha \nα ");
    b.add(L"Edit a table cell",L"Insert real tabs between cells, then translate a single cell in the second row.",
          L"ID{LiteralTab}Item{Newline}7{LiteralTab}book{Select:10:4}{F8}{Pick:本}{At:11:0}",L"ID\tItem\n7\t本");

    b.group=L"Checkpoints";
    b.add(L"Step over a closer",L"Check the caret on both sides of the closing parenthesis. The document should stay identical.",
          L"(tea{Expect:(tea)}{At:4:0}){At:5:0}",L"(tea)");
    b.add(L"Remove an empty pair",L"Confirm both delimiters appear and Backspace removes them together.",
          L"[{Expect:[]}{At:1:0}{Backspace}{Expect:}{At:0:0}",L"");
    b.add(L"Check the rejected spelling",L"Confirm the correction actually happened before undoing and rejecting it.",
          L"teh{Space}{Expect:the }{Backspace}{Expect:teh}{Space}{At:4:0}",L"teh ");
    b.add(L"Reject a Zhuyin conversion",L"Restore the keys, keep them literal, then choose the greeting explicitly.",
          L"su3cl3{Space}{Expect:你好}{At:2:0}{Backspace}{Expect:su3cl3}{Space}{Expect:su3cl3 }{Select:0:6}{F6}{Pick:你好}",
          L"你好 ").options.zhuyin=true;
    b.add(L"Change the active row",L"Check both Japanese readings before accepting the second with Enter.",
          L"hashi{Down}{Choice:橋}{Down}{Choice:箸}{Expect:hashi}{Enter}",L"箸");
    b.add(L"Dismiss the second row",L"Inspect the second synonym, dismiss the list and confirm that Tab does nothing.",
          L"fast{F7}{Choice:quick}{Down}{Choice:rapid}{Esc}{NoPanel}{Tab}",L"fast");
    b.add(L"Cancel on a selection",L"Dismiss the translation list. The same span should remain selected for a new edit.",
          L"{F8}{Choice:友達}{Esc}{NoPanel}{At:3:6}{Paste:guest}",L"My guest.",L"My ",L"friend",L".");
    b.add(L"Manual conversion",L"Check the offered reading, then use a boundary with automatic edits off.",
          L"nihao{Down}{Choice:你好}{Esc}{NoPanel}{Space}",L"nihao ").options.automatic=false;
    b.add(L"Check a shortcut update",L"Inspect both expansions before committing. The earlier result should survive the update.",
          L"{Word:gate=East}gate{Choice:East}, {Word:gate=West}gate{Choice:West}.",L"East, West.");
    b.add(L"Remember a choice",L"Choose chopsticks, change focus and check the next first row before accepting.",
          L"hashi{Pick:箸}{Space}{Blur}hashi{Down}{Choice:箸}{Enter}",L"箸 箸");
    b.add(L"Private choice",L"Repeat the choice in Incognito. The second list should keep its original ordering.",
          L"hashi{Pick:箸}{Space}{Blur}hashi{Down}{Choice:橋}{Enter}",L"箸 橋").options.mode=Mode::incognito;
    b.add(L"Two previews in a row",L"Inspect the first word and then the longer ending. Neither preview should edit the draft.",
          L"Thank{Ghost: you}{Expect:Thank}{Tab}{Ghost: for your time}{Expect:Thank you}{Tab}",
          L"Thank you for your time");
    b.add(L"Dismiss a chat ending",L"Check the informal suggestion before dismissing it. Tab must leave the opening intact.",
          L"On my{Ghost: way!}{Esc}{NoPanel}{Tab}",L"On my").options.mode=Mode::chat;
    b.add(L"Japanese courtesy ending",L"Commit the greeting, inspect the suggested ending and press Tab twice. Accept it only once.",
          L"ohayou{Space}{Expect:おはよう}{Ghost:ございます}{Tab}{Tab}!",L"おはようございます！");
    b.add(L"Mandarin greeting preview",L"Check that the suggested phrase includes the comma and leaves the name intact.",
          L"nihao{Space}{Ghost:，很高兴认识你！}{Expect:张老师，你好}{Tab}",L"张老师，你好，很高兴认识你！",L"张老师，");
    b.add(L"Check the ranked ending",L"Confirm the suggested file, then dismiss the preview and request a link instead.",
          L"Please send{Rank}{Ghost: me the file}{Esc}{NoPanel}{Tab} the link.",
          L"The report is ready. Please send the link.",L"The report is ready. ");
    b.add(L"Keep an existing ending",L"With the ending already in the draft, no preview should appear and Tab should stay put.",
          L"{NoPanel}{Tab}{At:9:0}",L"Thank you for your time",L"Thank you",L"",L" for your time");
    b.add(L"Look up a regional spelling",L"Check the preferred Hong Kong form before conversion and the raw reading after undo.",
          L"limian{Choice:裏面}{Space}{Expect:裏面}{Backspace}{At:6:0}",L"limian").options=
          Options{.traditional=true,.hongKong=true};
    b.add(L"Tab after leaving a field",L"A focus change hides the completion. The first Tab can refresh it without inserting it.",
          L"Thank you{Ghost: for your time}{Blur}{NoPanel}{Tab}{Expect:Thank you}{Ghost: for your time}",
          L"Thank you");
}
} // namespace mori::play
