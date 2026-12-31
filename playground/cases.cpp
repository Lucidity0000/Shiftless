#include "cases.h"
#include "editing_cases.h"
#include "interaction_cases.h"
#include "japanese_cases.h"
#include "mandarin_cases.h"
#include "writing_cases.h"
#include "voice.h"
#include "../tests/typing_fixtures.h"
#include "../tools/buffer.h"
#include <algorithm>
#include <chrono>

namespace mori::play {
namespace {
using Clock=std::chrono::steady_clock;

std::vector<Case> library() {
    std::vector<Case> all;
    all.reserve(2800);
    View group=L"Essentials";
    const auto add=[&](View title,View hint,View keys,View expected,View left={},View selected={},View right={}) -> Case& {
        return CaseBuilder{all,group}.add(title,hint,keys,expected,left,selected,right);
    };
    add(L"Three languages, one line", L"Type a greeting in English, Japanese and Chinese. Each comma or exclamation point commits the preceding reading.",
        L"Hello konnichiwa,nihao!",L"Hello こんにちは、你好！");
    add(L"Keep English intact",L"An ambiguous word stays in English when its neighbors are English.",
        L"women are beautiful.",L"women are beautiful.");
    add(L"Reconsider a word",L"Watch women stay literal until the Pinyin modal keyi supplies enough context.",
        L"I think women keyi.",L"I think 我们可以。");
    add(L"Japanese particles",L"Type spaced romaji. Particles and verb endings link the phrase.",
        L"watashi wa nihongo wo benkyou shiteimasu.",L"私は日本語を勉強しています。");
    add(L"Spaced Pinyin",L"Separate syllables with spaces, then commit with punctuation.",
        L"women jin tian qu bei jing.",L"我们今天去北京。");

    group=L"Writing";
    add(L"Reject a correction",L"Backspace restores the original spelling. The same mistake stays literal on the second try.",
        L"teh{Space}{Backspace}{Space}teh.",L"teh teh.");
    add(L"Agreement",L"Open the spelling and grammar suggestions, then accept the first one.",
        L"she are{Down}{Enter}",L"she is");
    add(L"Shorter wording",L"F9 offers both a proofread version and a more concise rewrite.",
        L"{F9}{Pick:she goes to an office to work}",L"she goes to an office to work",L"she go to a office in order to work");
    add(L"Japanese review",L"Correct a common greeting spelling in the selected text.",
        L"{F9}{Enter}",L"こんにちは！",L"",L"こんにちわ",L"！");
    add(L"Chinese review",L"Check the complement marker while preserving surrounding punctuation.",
        L"{F9}{Enter}",L"他们跑得很快。",L"",L"他们跑的很快",L"。");

    group=L"Rescue";
    add(L"Missing letter",L"Ask for alternatives and supply the missing vowel.",
        L"computr{F6}{Pick:computer}",L"computer");
    add(L"Swapped letters",L"An adjacent transposition can be repaired from the spelling index.",
        L"hlelo{F6}{Pick:hello}",L"hello");
    add(L"Cyrillic layout",L"Reconstruct the intended Latin keys from a Russian keyboard layout.",
        L"руддщ{F6}{Pick:hello}",L"hello");
    add(L"Japanese layout",L"Recover the Latin keys represented by kana on a Japanese keyboard.",
        L"くいりりら{F6}{Pick:hello}",L"hello");
    add(L"Undo a reading with F6",L"Open a committed phrase again and recover the original Latin words.",
        L"women keyi!{F6}{Pick:women keyi}",L"women keyi！");

    group=L"Looking up words";
    add(L"Choose a synonym",L"F7 finds alternatives in the English glossary.",
        L"fast{F7}{Pick:rapid}",L"rapid");
    add(L"English to Chinese",L"F8 translates only the selection and leaves the sentence intact.",
        L"{F8}{Pick:朋友}",L"A 朋友.",L"A ",L"friend",L".");
    add(L"Traditional Chinese lookup",L"Look up the traditional spelling of computer in English.",
        L"{F8}{Pick:computer}",L"computer",L"",L"電腦");
    add(L"Japanese to English",L"Look up a Japanese expression from the caret.",
        L"{F8}{Pick:thanks}",L"thanks",L"ありがとう");

    group=L"Context";
    add(L"Edit inside a word",L"Letters to the right of the caret protect an unfinished word from automatic correction.",
        L"{Space}",L"teh more",L"teh",L"",L"more");
    add(L"Reparse a selection",L"Convert only the selected Pinyin between two untouched spans.",
        L"{F6}{Pick:我们今天去北京}",L"Plan · 我们今天去北京.",L"Plan · ",L"women jintian qu beijing",L".");
    add(L"Dismiss a suggestion",L"Escape keeps the current spelling at the next word boundary.",
        L"teh{Esc}{Space}",L"teh ");
    add(L"Focus change",L"Blur discards the pending correction undo. Backspace then removes one ordinary space.",
        L"teh{Space}{Blur}{Backspace}",L"the");
    add(L"Keep the suffix",L"Replace a word that already has a trailing space. The caret should stay after the space.",
        L"{F7}{Pick:hi}",L"hi ",L"hello ");

    group=L"Completions";
    add(L"Accept a phrase",L"Tab inserts the visible completion after a familiar opening.",
        L"thank you{Tab}",L"thank you for your time");
    add(L"File or link",L"The report cue steers the local ranker toward a file. Tab accepts it.",
        L"Please send{Rank}{Tab}",L"The report is ready. Please send me the file",L"The report is ready. ");
    add(L"Change the subject",L"Use the same request with a website cue. The expected ending changes to a link.",
        L"please send{Rank}{Tab}",L"For the website, please send me the link",L"For the website, ");
    add(L"Hashi at dinner",L"The sushi cue favors 箸. Run the model, then accept its first suggestion.",
        L"hashi{Rank}{Down}{Enter}",L"sushi 箸",L"sushi ");
    add(L"Hashi at the river",L"The river cue favors 橋 for the same reading.",
        L"hashi{Rank}{Down}{Enter}",L"river 橋",L"river ");

    group=L"Learning";
    add(L"Personal shortcut",L"Define a temporary expansion and use it at the next word boundary.",
        L"{Word:myname=山田}myname!",L"山田！");
    add(L"Learn a preference",L"Choose 箸 once. It becomes the first candidate when the same reading appears again.",
        L"hashi{Pick:箸}{Space}hashi{Down}{Enter}",L"箸 箸");
    add(L"Incognito choices",L"An explicit choice leaves the default order unchanged in private mode.",
        L"hashi{Pick:箸}{Space}hashi{Down}{Enter}",L"箸 橋").options.mode=Mode::incognito;

    group=L"Formatting";
    add(L"Greek symbols",L"Space expands common math commands and separates the results.",
        L"\\alpha \\pi \\neq{Space}",L"α π ≠ ");
    add(L"Superscripts",L"Use a caret to format a short exponent after a variable.",
        L"x^2 + y^2 = z^2{Space}",L"x² + y² = z² ");
    add(L"Surround a selection",L"Type an opening parenthesis over a Chinese selection to use a full-width pair.",
        L"(",L"（中文）",L"",L"中文");
    add(L"Step over a closer",L"The final closing parenthesis moves the caret past its existing partner.",
        L"(test)!",L"(test)!");
    add(L"Narrow Latin text",L"F6 offers a standard-width alternative for selected letters and digits.",
        L"{F6}{Pick:ABC123}",L"ABC123",L"",L"ＡＢＣ１２３");
    add(L"Full-width katakana",L"Expand a half-width Japanese selection.",
        L"{F6}{Pick:カタカナ}",L"カタカナ",L"",L"ｶﾀｶﾅ");
    add(L"Text expansion",L"Commit a built-in shorthand with a space.",
        L";brb{Space}",L"be right back ");

    group=L"Modes";
    add(L"Chat completion",L"Chat supplies a short, informal ending.",
        L"on my{Tab}",L"on my way!").options.mode=Mode::chat;
    add(L"Code editor",L"Code mode leaves typing literal while accepting an explicit command.",
        L"teh nihao{F6}{Pick:你好}",L"teh 你好").options.mode=Mode::code;
    add(L"Traditional Chinese",L"Use the same Pinyin with traditional output enabled.",
        L"women jintian qu beijing.",L"我們今天去北京。").options.traditional=true;
    add(L"No automatic gap",L"Disable spacing when English follows Japanese.",
        L"nihongo hello!",L"日本語hello!").options.spacing=false;
    add(L"Manual edits",L"Disable automatic correction, conversion, punctuation and delimiter pairs.",
        L"teh nihao (中文,",L"teh nihao (中文,").options.automatic=false;

    group=L"Safety";
    add(L"Game input",L"The simulated game receives the original keys without a candidate panel.",
        L"nihao teh (",L"nihao teh (").policy.game=true;
    add(L"UI-less host",L"A host that cannot show IME UI keeps the original spelling.",
        L"teh{F6}{Space}",L"teh ").policy.uiLess=true;
    add(L"Protected field",L"Only synthetic input is used. The engine receives no text and the trace hides the keys.",
        L"teh nihao!",L"teh nihao!").policy.sensitive=true;
    add(L"Read-only field",L"The simulated editor refuses all writes, including deletion.",
        L"{Backspace}nihao!",L"Locked",L"Locked").policy.readOnly=true;
    add(L"Keyboard disabled",L"Ordinary typing and manual conversion pass through unchanged.",
        L"nihao{F6}{Space}",L"nihao ").policy.disabled=true;

    auto append=[&](View groupName,View hint,const auto& samples) {
        group=groupName;
        for (const auto& sample:samples)
            add(sample.input,hint,sample.input,sample.expected.empty() ? sample.input : sample.expected);
    };
    append(L"English",L"Check that ordinary English, names and technical tokens stay literal.",fixtures::english);
    append(L"Chinese",L"Replay the Pinyin reading and compare the resulting characters and punctuation.",fixtures::chinese);
    append(L"Japanese",L"Compare a romaji reading against its expected Japanese spelling.",fixtures::japanese);
    append(L"Mixed",L"Check language boundaries, context and spacing in a mixed sentence.",fixtures::mixed);

    group=L"Zhuyin";
    auto zhuyin=[&](View name,View hint,View keys,View expected) -> Case& {
        auto& item=add(name,hint,keys,expected);
        item.options.zhuyin=true;
        return item;
    };
    zhuyin(L"Taiwan Standard keys",L"Type su3cl3 for ㄋㄧˇㄏㄠˇ and finish with Space.",
           L"su3cl3{Space}",L"你好");
    zhuyin(L"Bopomofo symbols",L"Enter the same reading directly in Zhuyin with both tone marks.",
           L"ㄋㄧˇㄏㄠˇ{Space}",L"你好");
    zhuyin(L"Mixed greeting",L"Use English, Japanese romaji and Zhuyin in the same sentence.",
           L"Hello konnichiwa,su3cl3!",L"Hello こんにちは、你好！");
    zhuyin(L"Traditional output",L"Use 2u04sl3 for ㄉㄧㄢˋㄋㄠˇ. Compare Simplified to see the script change.",
           L"2u04sl3{Space}",L"電腦").options.traditional=true;
    auto& selected=zhuyin(L"Convert the selection",L"Use F6 to convert the selected reading without touching the rest of the line.",
                          L"{F6}{Pick:你好}",L"Say 你好!");
    selected.left=L"Say ";selected.selected=L"ㄋㄧˇㄏㄠˇ";selected.right=L"!";
    zhuyin(L"Undo Zhuyin input",L"Undo restores the typed keys. The next space keeps the rejected reading literal.",
           L"su3cl3{Space}{Backspace}{Space}",L"su3cl3 ");
    zhuyin(L"Keep English words",L"Ordinary English words still work with Zhuyin input enabled.",
           L"women in technology.",L"women in technology.");
    zhuyin(L"Code stays literal",L"The Code editor leaves Zhuyin keys untouched.",
           L"su3cl3{Space}",L"su3cl3 ").options.mode=Mode::code;
    zhuyin(L"Game passthrough",L"The simulated game receives each key unchanged.",
           L"su3cl3{Space}",L"su3cl3 ").policy.game=true;
    zhuyin(L"Sensitive input",L"Simulated protected input bypasses Zhuyin and hides the trace.",
           L"su3cl3{Space}",L"su3cl3 ").policy.sensitive=true;

    group=L"Traditional";
    auto traditional=[&](View name,View hint,View keys,View expected) -> Case& {
        auto& item=add(name,hint,keys,expected);
        item.options.traditional=true;
        return item;
    };
    traditional(L"Hair and development",L"Compare 髮 in hair with 發 in development. Both are 发 in Simplified Chinese.",
                L"toufa{Space}fazhan{Space}",L"頭髮發展");
    traditional(L"Empress and later",L"Keep 后 in 皇后 and use 後 when talking about time.",
                L"huanghou{Space}yihou{Space}",L"皇后以後");
    traditional(L"Officials and cleanliness",L"Distinguish 幹 in 幹部 from 乾 in 乾淨.",
                L"ganbu{Space}ganjing{Space}",L"幹部乾淨");
    traditional(L"Bread, inside and distance",L"Compare 麵 with 面 and 裡 with 里 in Taiwan spellings.",
                L"mianbao{Space}limian{Space}gongli{Space}",L"麵包裡面公里");
    traditional(L"Inside in Hong Kong",L"Use Compare to see 裏面 in Hong Kong, 裡面 in Taiwan and 里面 in Simplified Chinese.",
                L"limian{Space}",L"裏面").options.hongKong=true;
    auto& hair=traditional(L"Convert a selected phrase",L"Select two uses of 发. F6 changes only the selected text.",
                          L"{F6}{Pick:頭髮和發展}",L"Read 頭髮和發展.");
    hair.left=L"Read ";hair.selected=L"头发和发展";hair.right=L".";
    auto& inside=traditional(L"Convert a Hong Kong selection",L"Choose the Hong Kong form for a selected Simplified phrase.",
                            L"{F6}{Pick:裏面}",L"「裏面」");
    inside.left=L"「";inside.selected=L"里面";inside.right=L"」";inside.options.hongKong=true;
    traditional(L"Hair in Zhuyin",L"Read ㄈㄚˇ as 髮 in 頭髮 using Taiwan spellings.",
                L"ㄊㄡˊㄈㄚˇ{Space}",L"頭髮").options.zhuyin=true;
    auto& hk=traditional(L"Hong Kong spelling with Zhuyin",L"Keep Hong Kong output while typing a Mandarin Zhuyin reading.",
                        L"ㄌㄧˇㄇㄧㄢˋ{Space}",L"裏面");
    hk.options.hongKong=true;
    hk.options.zhuyin=true;
    traditional(L"Reject a Traditional conversion",L"Backspace restores the original Pinyin. Pressing Space again keeps it literal.",
                L"toufa{Space}{Backspace}{Space}",L"toufa ");

    group=L"People";
    add(L"Mei schedules a pickup",L"Type both names and the pickup time. The English names and the colon in the time should stay intact.",
        L"Mei, can you pick up Li at 3:30?",L"Mei, can you pick up Li at 3:30?");
    add(L"Ada reschedules lunch",L"Type tomorow at the end of the invitation. The question mark triggers the spelling correction and stays in the message.",
        L"tomorow?",L"Ada, can we have lunch tomorrow?",L"Ada, can we have lunch ");
    add(L"Sam shares a username",L"Sam uses teh as a screen name. Undo the automatic correction with Backspace, then type a period to keep that spelling.",
        L"teh{Space}{Backspace}.",L"Sam goes by teh.",L"Sam goes by ");
    add(L"Leo texts from the bus",L"Use Chat mode and press Tab to finish a short reply to Nina. Check that the greeting stays in place.",
        L"on my{Tab}",L"Nina, on my way!",L"Nina, ").options.mode=Mode::chat;
    add(L"Priya sends a thank-you note",L"Type the opening and accept the suggested ending with Tab. Add the period yourself.",
        L"thank you{Tab}.",L"Priya, thank you for your time.",L"Priya, ");
    add(L"Lin signs a birthday card",L"Type a birthday wish in Pinyin after Xiaoyu’s name. Check the Traditional character 樂 and full-width exclamation mark.",
        L"shengrikuaile!",L"小雨，生日快樂！",L"小雨，").options.traditional=true;
    add(L"Chen shares a family itinerary",L"Use F6 on the selected Pinyin. Keep Chen’s greeting and the return date on either side of the selection.",
        L"{F6}{Pick:我们今天去北京}",L"小陈，我们今天去北京，周五回来。",L"小陈，",L"women jintian qu beijing",L"，周五回来。");
    add(L"Yun greets a new neighbor",L"Enter both third tones in Zhuyin after Mr. Huang’s name. The greeting should join the Chinese comma without a space.",
        L"ㄋㄧˇㄏㄠˇ!",L"黃先生，你好！",L"黃先生，").options.zhuyin=true;
    add(L"Coach Wu reviews a race report",L"Review the selected description with F9. Correct 的 to 得 and keep the coach’s name and quotation marks.",
        L"{F9}{Enter}",L"吴教练说：“他们跑得很快。”",L"吴教练说：“",L"他们跑的很快",L"。”");
    add(L"Rin thanks her teacher",L"Enter a polite Japanese thank-you in romaji. The space between readings should disappear when the phrase converts.",
        L"arigatou gozaimasu.",L"佐藤先生、ありがとうございます。",L"佐藤先生、");
    add(L"Haru greets a classmate",L"Use F9 to repair the selected Japanese greeting. Keep Yuki’s name and the original punctuation.",
        L"{F9}{Enter}",L"ゆきさん、こんにちは！",L"ゆきさん、",L"こんにちわ",L"！");
    add(L"Mika fixes a name badge",L"Use F6 to change only Mika’s half-width katakana name to full-width characters. Keep the badge number.",
        L"{F6}{Pick:ミカ}",L"ミカ  017",L"",L"ﾐｶ",L"  017");
    add(L"Ken saves a family name",L"Add a temporary shortcut for Yamada, then type it in a greeting. The exclamation mark follows the Japanese name.",
        L"{Word:familyname=山田}familyname!",L"Hello, 山田！",L"Hello, ");
    add(L"Sofia joins a language exchange",L"Mix English with Japanese romaji and Mandarin Pinyin. Watch the spaces around the English conjunction.",
        L"I like nihongo and zhongwen.",L"Sofia, I like 日本語 and 中文。",L"Sofia, ");
    add(L"Alex shares a contact address",L"Type a Pinyin greeting inside an email address. The entire address must stay literal.",
        L"nihao@example.org.",L"Email Alex at nihao@example.org.",L"Email Alex at ");

    // Scenario reports identify cases by position. Keep the original IDs.
    appendMandarinCases(all);
    appendJapaneseCases(all);
    appendWritingCases(all);
    appendInteractionCases(all);
    appendEditingCases(all);
    return all;
}

std::optional<Action> token(View name) {
    struct Command {View label; Event event;};
    static constexpr Command commands[]={
        {L"Space",{Key::character,L' '}},{L"Backspace",{Key::backspace}},
        {L"Newline",{Key::character,L'\n'}},{L"LiteralTab",{Key::character,L'\t'}},
        {L"Down",{Key::next}},{L"Up",{Key::previous}},{L"Enter",{Key::accept}},
        {L"PageDown",{Key::nextPage}},{L"PageUp",{Key::previousPage}},
        {L"Tab",{Key::tab}},{L"Esc",{Key::cancel}},
        {L"F6",{Key::reparse}},{L"F7",{Key::synonyms}},{L"F8",{Key::translate}},{L"F9",{Key::review}}
    };
    auto colon=name.find(L':');
    auto keyword=lower(name.substr(0,colon));
    if (colon==View::npos) {
        for (const auto& command:commands) if (keyword==lower(command.label))
            return Action{command.event,Text(command.label)};
        if (keyword==L"rank") return Action{{},L"Rank",Op::rank};
        if (keyword==L"blur") return Action{{},L"Blur",Op::blur};
        if (keyword==L"nopanel") return Action{{},L"NoPanel",Op::noPanel};
        if (keyword==L"cancelvoice") return Action{{},L"CancelVoice",Op::cancelVoice};
        if (keyword==L"acceptvoice") return Action{{},L"AcceptVoice",Op::acceptVoice};
        if (keyword==L"shiftspace") return Action{{},L"ShiftSpace",Op::insert,L" "};
    } else {
        const auto digit=name.substr(colon+1);
        if (keyword==L"number" && digit.size()==1 && digit.front()>=L'1' && digit.front()<=L'9')
            return Action{{Key::pick,digit.front()},Text(name)};
        static constexpr struct {View label; Op op;} operations[]={
            {L"Pick",Op::pick},{L"Word",Op::word},{L"Caret",Op::caret},{L"Select",Op::select},
            {L"Paste",Op::insert},{L"Expect",Op::expect},{L"At",Op::at},
            {L"Choice",Op::choice},{L"Ghost",Op::ghost},{L"Dictate",Op::dictate},
            {L"Listen",Op::listen},{L"Partial",Op::partial},{L"Final",Op::final},{L"Preview",Op::voicePreview}
        };
        for (auto [label,op]:operations) if (keyword==lower(label))
            return Action{{},Text(label),op,Text(name.substr(colon+1))};
    }
    return {};
}

View describe(Key key,bool handled,View conversion) {
    if (!handled) {
        if (key==Key::backspace) return L"Delete";
        if (key==Key::character) return L"Type";
        return L"Pass through";
    }
    switch (key) {
        case Key::backspace:return L"Restore or unpair";
        case Key::cancel:return L"Dismiss";
        case Key::next:case Key::previous:case Key::nextPage:case Key::previousPage:return L"Navigate";
        case Key::pick:return L"Choose by number";
        case Key::accept:return L"Confirm";
        case Key::tab:return L"Accept";
#if MORI_WITH_LLM
        case Key::word:return L"Accept word";
#endif
        case Key::review:return L"Review";
        case Key::translate:return L"Translate";
        case Key::synonyms:return L"Synonyms";
        case Key::reparse:return L"Reparse";
        case Key::character:return conversion.empty() ? View(L"Format") : conversion;
    }
    return {};
}

// The host checks the policy gate first. Exercise the engine's second guard
// with *empty* text, then simulate ordinary editing entirely outside Shiftless.
bool blocked(Buffer& b,const Action& action) {
    const Context empty{{},{},{},b.policy};
    if (action.op==Op::insert) {
        if (!b.policy.readOnly) b.insert(action.argument);
        return true;
    }
    if (action.op!=Op::key) return false;
    const auto result=b.session.press(empty,action.event);
    if (result.handled || result.write || result.stepOver || b.session.observe(empty).visible() ||
        b.session.request(empty)) return false;
    if (!b.policy.readOnly) {
        if (action.event.key==Key::character) {
            b.insert(View(&action.event.ch,1));
        } else if (action.event.key==Key::backspace) {
            b.erasePrevious();
        }
    }
    return true;
}
bool perform(Buffer& b,const Action& action,View& description,uint64_t& ranked,VoiceReplay& voice) {
    if (!b.policy.allows() || b.session.options().mode==Mode::literal) {
        description=b.policy.readOnly ? L"Read only" : L"Pass through";
        return blocked(b,action);
    }
    const View argument=action.argument;
    if (!action.voiceEvent() && !action.checkpoint()) voice.cancel();
    switch (action.op) {
    case Op::caret:case Op::select:case Op::at: {
        const Text document=b.before+b.selected+b.after;
        auto span=action.range();
        if (!span || !span->valid(document)) return false;
        if (action.op==Op::at) {
            description=L"Selection matches";
            return span->start==b.before.size() && span->length==b.selected.size();
        }
        description=span->length ? L"Select text" : L"Move caret";
        b.before=document.substr(0,span->start);
        b.selected=document.substr(span->start,span->length);
        b.after=document.substr(span->start+span->length);
        b.panel();
        return true;
    }
    case Op::insert:
        description=L"Literal insertion";
        b.insert(argument);
        b.panel();
        return true;
    case Op::listen:case Op::partial:case Op::final:case Op::voicePreview:
    case Op::cancelVoice:case Op::acceptVoice:case Op::dictate: {
        Edit edit;
        if (action.op==Op::dictate) {
            edit=action.dictation(b.session,b.context());
            if (!edit.write) return false;
        } else {
            description=L"Replay voice event";
            if (!voice.step(action,b.session,b.context(),edit)) return false;
            if (!edit.write) return true;
        }
        description=L"Accept fixed transcript";
        b.session.blur();
        b.before+=edit.text;
        b.selected.clear();
        b.panel();
        return true;
    }
    case Op::expect:
        description=L"Text matches";
        return b.before+b.selected+b.after==argument;
    case Op::choice:case Op::ghost:case Op::noPanel:
        description=L"Panel matches";
        return action.matches(b.session.panel());
    case Op::rank: {
        description=L"Rerank";
        if (b.panel().generation==ranked) return false;
        auto job=b.session.request(b.context());
        if (!job) return false;
        auto result=semanticRank(*job);
        if (result.ghost.empty() && std::all_of(result.bonus.begin(),result.bonus.end(),
            [](int bonus){return bonus==0;})) return false;
        if (!b.session.rerank(result)) return false;
        ranked=b.session.panel().generation;
        return true;
    }
    case Op::blur:
        description=L"Clear focus";
        b.session.blur();
        return true;
    case Op::pick: {
        description=L"Select candidate";
        const auto& p=b.session.panel();
        if (!p.visible() || std::none_of(p.choices.begin(),p.choices.end(),
            [&](const Choice& choice){return choice.text==argument;})) return false;
        if (!b.choose(argument)) return false;
        b.panel();
        return true;
    }
    case Op::word: {
        description=L"Add personal word";
        auto split=argument.find(L'=');
        if (split==View::npos) return false;
        const auto value=argument.substr(split+1);
        if (!b.session.addWord(argument.substr(0,split),value,script(value))) return false;
        b.panel();
        return true;
    }
    case Op::key:break;
    }
    if (action.event.key==Key::tab && b.session.panel().stamp!=b.context().stamp()) {
        b.panel();
        description=L"Pass through";
        return true;
    }
    View conversion;
    const auto& p=b.panel();
    if (p.visible() && !p.choices.empty() && (p.expanded || p.choices.front().automatic)) {
        const auto& choice=p.choices[p.cursor];
        conversion=label(choice.source,choice.language);
    }
    const bool handled=b.press(action.event);
    b.panel();
    description=describe(action.event.key,handled,conversion);
    return true;
}
} // namespace

bool Case::redacted() const {
    if (!policy.allows() || options.mode==Mode::incognito ||
        options.mode==Mode::literal || selected.size()>SelectionLimit) return true;
    // Reports include unrun scripts. Check selection limits before replay.
    if (lower(keys).find(L"{select:")!=Text::npos) {
        for (const auto& a:actions(keys)) if (a.op==Op::select) {
            auto span=a.range();
            if (!span || span->length>SelectionLimit) return true;
        }
    }
    return false;
}

static bool offset(View digits,size_t& n) {
    if (digits.empty()) return false;
    for (wchar_t c:digits) {
        if (c<L'0' || c>L'9') return false;
        const auto digit=size_t(c-L'0');
        if (n>(SIZE_MAX-digit)/10) return false;
        n=10*n+digit;
    }
    return true;
}
std::optional<Span> Action::range() const {
    Span span;
    const View arg=argument;
    auto colon=arg.find(L':');
    if (!offset(arg.substr(0,colon),span.start)) return {};
    if (op==Op::caret) {
        if (colon!=View::npos) return {};
    } else if (colon==View::npos || !offset(arg.substr(colon+1),span.length)) return {};
    return span;
}
bool Span::valid(View document) const {
    // RichEdit would silently clamp an out-of-bounds range or adjust a
    // boundary inside a surrogate pair. Reject both before moving the caret.
    auto splitPair=[&](size_t i) {
        return i && i<document.size() && document[i-1]>=0xd800 && document[i-1]<=0xdbff &&
               document[i]>=0xdc00 && document[i]<=0xdfff;
    };
    return start<=document.size() && length<=document.size()-start &&
           !splitPair(start) && !splitPair(start+length);
}

Edit Action::dictation(const Session& session,Context ctx) const {
    if (op!=Op::dictate || !ctx.allowed() || session.panel().expanded) return {};
    const auto& options=session.options();
    if (options.mode==Mode::incognito || options.mode==Mode::literal) return {};
    const View arg=argument;
    const auto colon=arg.find(L':');
    if (colon==View::npos) return {};
    const auto tag=lower(arg.substr(0,colon));
    const auto text=arg.substr(colon+1);
    Text preview;
    if (tag==L"spell") preview=voice::formatSpelling(text,ctx,options);
    else {
        if (tag!=L"en" && tag!=L"zh" && tag!=L"ja" && tag!=L"auto") return {};
        preview=voice::format(text,tag==L"auto" ? View{} : View(tag),ctx,options,session.vocabulary());
    }
    if (preview.empty()) return {};
    return Edit::replace(0,std::move(preview));
}

bool VoiceReplay::step(const Action& action,Session& session,Context ctx,Edit& edit) {
    const auto mode=session.options().mode;
    if (!ctx.allowed() || mode==Mode::literal || mode==Mode::incognito || !ctx.position) {
        cancel();
        return false;
    }
    if (active && ctx.stamp()!=anchor) cancel();
    if (action.op==Op::voicePreview) return preview==action.argument;
    if (action.op==Op::cancelVoice) {cancel();return true;}
    if (action.op==Op::acceptVoice) {
        if (!ready) return false;
        edit=Edit::replace(0,std::move(preview));
        cancel();
        return true;
    }
    const View arg=action.argument;
    auto colon=arg.find(L':');
    size_t request=0;
    if (!offset(arg.substr(0,colon),request) || !request) return false;
    if (action.op==Op::listen) {
        if (colon!=View::npos || active || request<=last || session.panel().expanded) return false;
        last=active=request;
        anchor=ctx.stamp();
        session.blur();
        return true;
    }
    if (colon==View::npos || request>last) return false;
    if (request!=active || ready) return true; // Late, duplicate or cancelled.
    const auto payload=arg.substr(colon+1);
    if (action.op==Op::partial) {
        if (payload.empty() || payload.find_first_of(L"\r\n")!=View::npos) return false;
        preview=payload;
        return true;
    }
    if (action.op!=Op::final) return false;
    auto result=Action{{},{},Op::dictate,Text(payload)}.dictation(session,ctx);
    if (!result.write) {cancel();return false;}
    ready=true;
    preview=std::move(result.text);
    return true;
}

bool Action::checkpoint() const {
    return op==Op::expect || op==Op::at || op==Op::choice || op==Op::ghost || op==Op::noPanel || op==Op::voicePreview;
}
bool Action::matches(const Panel& p) const {
    if (op==Op::noPanel) return !p.visible();
    if (!p.visible() || argument.empty()) return false;
    if (op==Op::ghost) return !p.expanded && p.ghost==argument;
    return op==Op::choice && p.cursor<p.choices.size() && p.choices[p.cursor].text==argument;
}
Text preview(const Panel& p) {
    if (!p.visible()) return {};
    Text text=p.phonetic;
    if (p.cursor<p.choices.size()) {
        if (!text.empty()) text+=L"  ";
        if (p.expanded) text+=std::to_wstring(p.cursor+1)+L"/"+std::to_wstring(p.choices.size())+L" ";
        text+=p.choices[p.cursor].text;
    }
    if (!p.expanded && !p.ghost.empty()) text+=L" →"+p.ghost;
    return text;
}

const std::vector<Case>& cases() {
    static const auto all=library();
    return all;
}

std::vector<Action> actions(View keys) {
    std::vector<Action> result;
    result.reserve(keys.size());
    while (!keys.empty()) {
        auto first=keys.front();
        keys.remove_prefix(1);
        if (first==L'\r') {
            if (keys.starts_with(L'\n')) keys.remove_prefix(1);
            first=L'\n';
        }
        if (first>=0xd800 && first<=0xdbff && !keys.empty() && keys.front()>=0xdc00 && keys.front()<=0xdfff) {
            Text pair{first,keys.front()};
            result.push_back({{},pair,Op::insert,pair});
            keys.remove_prefix(1);
            continue;
        }
        if (first==L'{') {
            if (keys.starts_with(L'{')) keys.remove_prefix(1);
            else if (auto stop=keys.substr(0,2048).find(L'}');stop!=View::npos) {
                if (auto command=token(keys.substr(0,stop))) {
                    result.push_back(std::move(*command));
                    keys.remove_prefix(stop+1);
                    continue;
                }
            }
        }
        Text label(1,first);
        if (first==L' ') label=L"Space";
        if (first==L'\n') label=L"Newline";
        if (first==L'\t') label=L"LiteralTab";
        result.push_back({{Key::character,first},std::move(label)});
    }
    return result;
}

Result run(const Lexicon& lex,const Case& scenario,bool trace) {
    Result result;
    if (!lex.ready()) {result.detail=L"Dictionary unavailable";return result;}
    Buffer buffer(lex);
    buffer.before=scenario.left;
    buffer.selected=scenario.selected;
    buffer.after=scenario.right;
    buffer.policy=scenario.policy;
    auto options=scenario.options;
    options.shared=options.remember=false;
    buffer.session.configure(options);
    if (buffer.policy.allows() && options.mode!=Mode::literal) buffer.panel();
    const auto parsed=actions(scenario.keys);
    if (trace) result.steps.reserve(parsed.size());
    size_t index=0,remaining=1024*1024;
    uint64_t ranked=0;
    VoiceReplay voice;
    for (const auto& action:parsed) {
        ++index;
        View description;
        const auto begin=Clock::now();
        const bool ok=perform(buffer,action,description,ranked,voice);
        const double us=std::chrono::duration<double,std::micro>(Clock::now()-begin).count();
        if (trace) {
            const bool hidden=buffer.policy.sensitive;
            Step step{hidden ? L"Hidden" : action.label,
                      ok ? Text(description) : action.checkpoint() ? L"Mismatch" : L"Unavailable",{},us};
            // A custom long replay should not retain a quadratic amount of
            // text. Keep the action log but stop snapshotting after 2 MiB.
            const size_t n=buffer.before.size()+buffer.selected.size()+buffer.after.size()+voice.preview.size();
            if (!hidden && n<=remaining) {
                step.text=buffer.before+buffer.selected+buffer.after;
                step.selection=Span{buffer.before.size(),buffer.selected.size()};
                step.preview=voice.active ? voice.preview : preview(buffer.session.panel());
                remaining-=n;
            }
            result.steps.push_back(std::move(step));
        }
        if (!ok) {
            result.failedStep=index;
            result.detail=L"Step "+std::to_wstring(index);
            if (action.checkpoint() && !buffer.policy.sensitive) {
                result.detail+=L" · "+action.label+L" failed";
                if (action.op!=Op::noPanel) result.detail+=L" · expected ["+action.argument+L"]";
                if (action.op==Op::at)
                    result.detail+=L", got ["+std::to_wstring(buffer.before.size())+L":"+std::to_wstring(buffer.selected.size())+L"]";
                if (action.op==Op::choice || action.op==Op::ghost || action.op==Op::noPanel) {
                    auto current=preview(buffer.session.panel());
                    result.detail+=current.empty() ? L" · no suggestions" : L" · showing ["+current+L"]";
                }
                break;
            }
            result.detail+=L" could not run";
            if (!buffer.policy.sensitive) result.detail+=L" ("+action.label+L")";
            break;
        }
    }
    result.actual=buffer.before+buffer.selected+buffer.after;
    if (!result.detail.empty()) return result;
    result.passed=result.actual==scenario.expected;
    if (result.passed) result.detail=L"Exact match";
    else if (scenario.policy.sensitive) result.detail=L"Protected output differs";
    else {
        const auto common=std::mismatch(result.actual.begin(),result.actual.end(),
                                        scenario.expected.begin(),scenario.expected.end());
        result.detail=L"First difference at position "+std::to_wstring(common.first-result.actual.begin()+1);
    }
    return result;
}
} // namespace mori::play
