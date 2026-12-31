# Shiftless Playground for Windows

Extract the ZIP and open **ShiftlessPlayground.exe**. The Playground uses the same local dictionaries and context model as Shiftless Pad in a native Windows RichEdit control. It runs offline without installing a keyboard. The title identifies the edition. **Classic** includes the live editor, the full scenario library and benchmarks. **LLM** adds optional writing previews and a fourth tab for assistance trials. The executable is an unsigned x64 development build.

**F1** opens shortcut help. **F10**, then Tab or Shift+Tab and Enter, navigates the available controls. The app can verify itself using `ShiftlessPlayground.exe --self-test`. Installed keyboard routing, real external applications and anti-cheat behavior require separate testing.

## First five minutes

1. In **Mixed languages**, click the **Three languages** example. It appends `Hello konnichiwa,nihao!` one key at a time. Expect `Hello こんにちは、你好！`. Enable **Zhuyin input** to try the same example using `su3cl3` for 你好. The option replaces Pinyin for Mandarin.
2. Click **Clear**. Type `sushi hashi` and wait briefly. Look for 箸 at the top of the Inspector. Replace `sushi` with `river`, then return the caret to the end. Look for 橋. Turn off **Semantic ranking** and try again.
3. Press **Ctrl+2**, choose **Writing** and run **Reject a correction**. Use **Play** or the arrow buttons to watch `teh` change to `the` and return to `teh`. The second attempt stays literal.
4. Choose **Essentials** and **Reconsider a word**. **Compare** shows the expected text and the full output under different settings. **Open in editor** sends the sequence to a separate RichEdit field.
5. Click **Run all**. Use **Failed only** to isolate mismatches. Press **Ctrl+3** and choose **Run benchmarks** for local measurements.

## Live editor

**Ctrl+1** opens the editor. Each environment has its own draft, options, preferences and undo history. Switching between them preserves the current drafts. **Reset sample** restores the starter text, settings and learning state for the current editor. **Clear** empties the editor while keeping preferences. The three sequence buttons append to the document. They use the active settings, so results can change as you experiment.

| Environment | Things to test |
| --- | --- |
| Mixed languages | English collisions, contiguous and spaced readings, punctuation and script boundaries |
| Chat | Tab completion, short replies and context-dependent phrase endings |
| Proofreading | F9 corrections, shorter rewrites, repeated spellings and immediate Backspace |
| Code & symbols | Identifiers, URLs and literals in Code mode. Switch to Writing to expand `\alpha`, `->` or `x^2` followed by Space |
| Word lookup | Selections with text on both sides, F6 reinterpretation, spelling rescue, F7 synonyms and F8 cross-language lookup |
| Personalization | F2 shortcuts, explicit candidate selection, learned preferences and Incognito mode |
| Safety checks | Normal text, game, UI-less, sensitive, read-only and disabled simulations. Changing the field gate resets the sample |
| Replay editor | Native playback of the selected scenario. Opening another case replaces the replay draft. The other editors are unaffected |

Use **↑ / ↓** to browse suggestions, **Enter** to confirm, **Tab** to accept a completion, **Esc** to dismiss, **Shift+Space** for a literal space, and **Ctrl+Shift+F12** for passthrough. Click a candidate to insert it. F2 accepts a shortcut like `myname` with the expansion `山田`. Type the shortcut and a boundary to use it.

In the LLM edition, enable **Semantic ranking** and open **Ctrl+Shift+F10**. Enable assistance and completion, then clear **Only when requested**. Try `If you have any que` with the typing model installed. Type `sti` to shorten the preview. At the end of the document, Right Arrow accepts a word or a single unspaced Chinese or Japanese character. Tab accepts the rest.

Type `Please send the file.` and place the caret just after `send`. The preview above the Inspector shows `␣me` even on the Context and Events tabs. Click it or press **Tab** to insert one space and `me`. **Right Arrow** still moves the caret here. **Ctrl+Z** undoes the insertion. See the [writing tools guide](assistance.md) for more examples.

Under **Session Options**, choose **Simplified Chinese**, **Traditional (Taiwan)** or **Traditional (Hong Kong)**. In Mixed languages use **Regional spelling** to compare `裡面` and `裏面`. Try `toufa fazhan ` to see `頭髮發展`. Select `头发和发展` and press F6 to apply the same distinction to existing text. Each editor remembers its own output preference until reset or exit.

With **Zhuyin input** enabled, type `su3cl3` and check that the Inspector shows `ㄋㄧˇㄏㄠˇ`. Press Space for 你好. Try `2u04sl3` for 电脑 or 電腦, or select `ㄋㄧˇㄏㄠˇ` and press F6. The Taiwan Standard keys `6`, `3`, `4` and `7` add second, third, fourth and neutral tones. First tone is unmarked. Turn off **Zhuyin input** to restore Pinyin. The layout switch is separate from the Chinese script preference.

The Inspector shows candidate scores, bounded surrounding text and a recent list of operations. Scores are relative weights. The last operation time covers the local action that generated the update. Use the benchmark view for timing distributions. **Rerank** requests one local model pass even if background ranking is off. Repeating it without changing the input cannot stack the same bonus. A dismissed or open selection menu is protected from a late result.

The context view shows up to 96 UTF-16 units on the left, 256 selected and 24 on the right. Incognito hides personal entries and disables learning and event history. The field gate in Safety checks simulates host policy. It is an ordinary visible edit control. **Use synthetic text only and never type real secrets.** A blocked mode prevents Shiftless from reading the field. The playground exercises local behavior without interacting with games, security software or actual password fields.

### Optional writing tools in the LLM edition

Select **LLM off** in the live editor or press **Ctrl+Shift+F10**. Enable assistance for this environment and choose the allowed actions. The settings, vocabulary and styles stay in this session. The Playground keeps saved profiles and shared ranking disabled. **Rules only** means the local generative model is unavailable.

With assistance enabled, **F6–F9** open a preview. **Shift+F6–F9** go directly to the original tools. Use **Ctrl+Shift+Space** to request a continuation. Select a passage up to 4,096 UTF-16 units or choose a scope in the preview. Inspect the target, context and alternatives, then select the edits to apply. **Ctrl+Z** undoes the group. Editing the draft or changing the selection, field or environment closes an outstanding preview.

## Scenarios

**Ctrl+2** opens **2,724 scenarios** in either edition. Use **Ctrl+F** to search within a group by title, hint, visible starting text, keystrokes or expected result. For example, search for `shi` in **Pinyin** to compare how the same reading fits different sentences. **F5** runs the whole library. The button beneath the list runs the current filter.

| Groups to try | What to compare |
| --- | --- |
| Editing | Replace an earlier word, move the caret back and rerank the same reading. Try **Update the context** to compare 箸 and 橋. |
| Multiline | Review only the last line, replace text across paragraphs or edit a tab-separated table cell. |
| Checkpoints | Verify a preview before accepting it, a selection after dismissal or a spelling before and after undo. |
| Pinyin, Zhuyin, Bopomofo, Traditional | Type physical keys or phonetic symbols, undo a reading, or use the characters around a selection to choose a regional spelling. |
| Romaji, Conjugation, Adjectives, Kana choices | Compare tense, negation, voiced endings, doubled consonants and alternative spellings. |
| Proofreading, CJK review, Layout rescue, Reading lookup | Fix a clause, recover a word typed with another layout or translate a reading before committing it. |
| Tab endings, Chat, Ranked endings | Accept or dismiss a suggestion, then try the same phrase with text after the caret. |
| Candidate list, Personal words, Choice memory | Wrap around a menu, replace a shortcut and compare repeated choices in Writing and Incognito. |
| Code and prose, Technical text, Back to prose | Check where a path, identifier or command stops protecting text from automatic edits. |
| Field gates, Text limits | Try blocked commands, selected emoji and edits just inside or outside the context limits. |

Each run starts in a fresh reference buffer. Results use exact full-document equality, including spaces, capitalization and punctuation. A missing operation or failed checkpoint stops the script immediately, even when the text already matches. The status line reports the failing step or the first differing text position. Both count from one.

Use **Play** or the arrow buttons to follow the caret, selection and active suggestion. After a run, **Full trace** shows the input, expected and actual text, then each step with its timing, resulting document, selection offsets and suggestions. For long custom runs the trace stops saving document snapshots after 2 MiB. Full trace is unavailable for redacted cases.

### People

In either edition, press **Ctrl+2**, choose **People**, then **Run 15 cases**. Choose a case and press **Play** to follow the keystrokes. Try Sam’s username to see how Backspace protects an intentional spelling. In Mika’s name badge, check that converting the name leaves the two spaces and badge number intact.

In the LLM edition, press **Ctrl+4** and choose **Run people** for 15 additional comparisons in English, Mandarin and Japanese. Each conversation is fictional. No messages are sent or taken from your contacts.

| Example | What to check |
| --- | --- |
| Maya arranges a pickup and Grace orders dinner | Correct `meat me` and keep `meat pies`. Preserve the time and the other speaker’s message. |
| Lin chooses a gift and An buys a desk | Suggest `一本書` for a book and leave `一張書桌` intact for a desk. |
| Aoi and Ren make study plans | Distinguish studying at a library from going there to study. |
| Jo, Min and Emi ask follow-up questions | With **Local model**, inspect the draft and the stated intent under **Full details**. With **Local rules**, expect the message to stay intact without a draft. |

In a source build, run `.\build\ShiftlessPlay_cases.exe --people` for both sets using local rules. Add `--model` to include generation and print the three synthetic replies for manual review. The Classic test runner supports `--people` for the guided cases only.

### Custom cases

**New case** creates an independent test. **Duplicate** starts from a selected case. Set the document before the caret, the selection and the text after the caret. Supply the keystrokes, expected full document, mode, Mandarin input method and Chinese output. Type actions directly or use **Insert action** and replace the highlighted example argument. Ordinary characters pass through the engine.

| Token | Action |
| --- | --- |
| `{Space}`, `{Backspace}` | Commit a reading or undo an automatic edit |
| `{ShiftSpace}`, `{LiteralTab}`, `{Newline}` | Insert a literal space, tab or line break. Enter also adds a line break in the input and expected text boxes. |
| `{Caret:4}`, `{Select:4:6}` | Move to offset 4 or select six units starting there. |
| `{Paste:teh }` | Insert the sample text in one edit, bypassing conversion. This never accesses the Windows clipboard. |
| `{Expect:the }`, `{Expect:}` | Check the entire current document, including any spaces. The second example requires an empty document. |
| `{At:4:0}`, `{At:4:6}` | Check the caret or selection using start and length. |
| `{Choice:橋}`, `{Ghost: for your time}`, `{NoPanel}` | Check the active candidate, exact visible completion including its leading space, or absence of suggestions. These checks leave the text untouched. |
| `{Up}`, `{Down}`, `{Enter}`, `{Esc}` | Open, navigate, confirm or dismiss choices |
| `{PageDown}`, `{PageUp}`, `{Number:1}` | Change pages and choose by number in the open list. Try `shi{F6}{PageDown}{Number:1}` to choose the tenth candidate. |
| `{Tab}` | Accept a ghost or open choice |
| `{F6}`, `{F7}`, `{F8}`, `{F9}` | Reparse, find synonyms, translate or review |
| `{Rank}` | Request a synchronous contextual result at this point |
| `{Pick:箸}` | Choose an exact visible candidate |
| `{Word:myname=山田}` | Register a word for this case |
| `{Blur}` | Discard transient context, including immediate undo |
| `{{F6}` | Type the characters `{F6}` literally |

Action names ignore case. Unknown tokens type literally. The first `}` ends an argument. **Offsets start at zero** in the document as it stands at that step. Each line break counts as one UTF-16 unit and 🌱 counts as two. Invalid ranges, including positions inside a surrogate pair, stop playback. RichEdit preserves a final selected paragraph break on single-character input. To join two lines with a space, select the break and use `{Backspace}{ShiftSpace}`.

Try these with an empty starting document.

| Input sequence | Expected full document |
| --- | --- |
| `teh{Space}{Expect:the }{Backspace}{Expect:teh}{Space}teh.` | `teh teh.` |
| `{Paste:My friend.}{Select:3:6}{F8}{Pick:朋友}{At:5:0}` | `My 朋友.` |
| `Thank you{Ghost: for your time}{Esc}{NoPanel}{Tab}` | `Thank you` |

The start row uses **┃** for the caret and brackets for selected text. The display uses **␣** for leading, trailing or additional spaces, **↵** for a line break, **⇥** for Tab and **∅** for empty text. Enter ordinary spaces in the expected field. The Play control animates recorded steps of the reference run. Scripted replay uses explicit `{Rank}` steps for reproducibility. Open in editor starts with background ranking off. You can turn it back on after playback.

**Compare** uses a fresh session for each variation, changing the Mandarin input method, Chinese output (Simplified, Taiwan or Hong Kong), automatic edits, CJK spacing or mode one at a time. Differences from the original expectation illustrate the effect of the settings. They leave the case verdict unchanged.

## Benchmarks and exports

**Ctrl+3** opens the benchmark view. F5 measures mixed typing, English, Japanese, Mandarin Pinyin, Zhuyin, long context, typo rescue, proofreading and local INT8 inference. Each row has 32 batches. The p50, p95, p99 and maximum latency columns use microseconds. The small line graph tracks p95 across batches and scales independently per row. Click a row for its unit of work. The long-context run prepares a 65,536-unit document before timing. The benchmark excludes painting, real keyboard routing and interprocess transport. Private commit and working set include the entire playground process.

Drafts, personal words and custom cases disappear on exit. **Export** writes a UTF-8 JSON file only when you choose a destination. The scenario report covers the full library, including unrun cases. Ordinary cases include their title, initial context, input, settings, expected and actual result. If an action stopped the script, `failed_step` gives its one-based index. Restricted, passthrough and incognito cases export only their ID, status and a redaction flag. This protection also covers selections beyond 256 units, including scripted selections. Live drafts, suggestions and per-step snapshots stay out of the report. The benchmark export contains measured distributions, units, sample counts, charts and memory figures. These reports are for analysis. The playground does not import them.

## Assistance trials in the LLM edition

**Ctrl+4** opens 67 separate examples. Choose a row and **Compare** or press Enter. **F5** runs the set. **Local rules** gives a reproducible baseline. Click it to request the optional local model if available. Every comparison uses two fresh synthetic sessions. Standard writing examples accept the first ordinary tool choice with assistance off and the first available proposal with assistance on. **Full details** lists alternatives, the allowed context, expected wording or required terms, and the final document. Brackets mark the target. Cases marked for human review still need a reader to check meaning and tone.

For a live test, turn on **Semantic ranking**, **Review** and **Proofread previous sentence** and clear **Only when requested**. Type `Please meat me. Next`. The Inspector shows a correction for `meat`. Press **F9** to compare and apply it. The caret stays after `Next`. Try **Ctrl+Z** or choose **Keep original** in the preview. **Ctrl+Shift+F11** pauses and resumes automatic assistance for the current environment.

In completion examples, an empty pair of brackets marks the insertion point. The checks verify that the original text survives the preview, Right Arrow is available for navigation in the middle of a draft and Tab inserts only the visible addition, once. They also cover interrupted expressions, a duplicate ending and unrelated following text. The two **Typing model** examples expect silence under **Local rules** and check the model output when the compact helper is active.

Choose **Delay** to cycle through 0, 100, 500 or 1,500 milliseconds before delivery. The late-response tests use at least 20 ms. They submit a delayed job, type a separate mixed-language sample, interrupt the request and check that both worker cancellation and the session’s rejection of a late response succeed. Choose the interruption by selecting the matching case, such as Esc, changing the selection, undo, switching fields, restricting a field, disabling assistance or opening the candidate list.

- **First result** includes the simulated delay, the worker and polling. **Visible** measures the first on-screen proposal in the selected trial. Keep the case visible from the start. A dash or a null timing in JSON means no measurement.
- **Repeat** uses the same engine without an added delay. **Cancel** times cancellation separately. The late cases measure mixed typing p99 using 184 synthetic keystrokes. These short samples complement the larger Ctrl+3 benchmark.
- Memory figures give whole-Playground private commit before the request, with the engine running and after teardown. A separate peak reports the local model process when used. Process peaks need not coincide.

**Export** saves this set to a separate UTF-8 JSON report. Protected and Incognito comparisons export only their number, status and redaction flag. The trials never copy text from the live editor.

