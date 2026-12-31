# Shiftless local writing tools

Use **Ctrl+Shift+F10** to enable assistance and choose which features are allowed. The keyboard and both editors start with generation off. Enabling it defaults to explicit requests. In Shiftless Pad the regular choices are saved for subsequent regular keyboard activations. The installed processor can override the choices for its current activation. The Playground has isolated in-memory settings for each editor.

## Try a passage

**F9 → Rewrite** offers Concise, Professional, Friendly and Natural styles. Try `Please send the file.`. A full rewrite that you accept contributes one vote for its style. A unique favorite with at least two votes can become the initial style for the next rewrite. Voting stays in memory, stops when adaptation is paused and clears on a mode or assistance change. Your chosen tone for a request takes priority.

**F9 → Review** checks sentence structure, word sense and terminology. For example, `This will effect the outcome.` can become `This will affect the outcome.`. Look for optional style changes when Japanese sentences switch between plain and polite forms. **F8** uses nearby words to disambiguate translations when you include that context. Product names, identifiers and version numbers have extra preservation checks. Verify proper names and technical terms in the proposed text.

1. Select `The list of items that were delivered yesterday are incomplete.` and press **F9**. The proposal changes the final `are` to `is`. The earlier `were` refers to the items.
2. Select individual corrections or all of them. Compare the original and proposed wording. **Apply** makes one replacement. **Keep original** records a rejection for this session. **Cancel** discards the preview. Use the host's Undo command to undo a replacement.
3. Select `hashi` in a sentence about eating noodles. Press **F6**, select **Nearby**, then **Preview**. Compare 箸, 橋 and 端. Use **Shift+F6** for the original direct choices.
4. Press **F8** on a word or selected passage. Change the target, Chinese region, register or literal phrasing and preview again. **Explain usage** cannot insert text.
5. For a reply, select a message and enter the intended reply in the instruction box. Preview the wording. **Insert** puts a draft after the selected message. It never submits a form or sends a message.

An explicit selection defaults to **Selection only**. **Nearby** can include 96 UTF-16 units on the left and 24 on the right. With no selection, a lookup uses the ending at the caret and a review uses the available line. **Sentence** or **Paragraph** can expand the editable target on both sides. Sentence boundaries use punctuation, so check abbreviations and decimals in the displayed scope. The explicit passage limit is 4,096 units. Very long token sequences can exceed the model budget.

## Check words and completed sentences

Open **Ctrl+Shift+F10**, enable assistance and **Review**, and clear **Only when requested**. Enable **Semantic ranking** in the Playground. Previously saved automatic profiles need to opt into the new checks. The two review switches serve different purposes.

* **Word corrections** checks text after a space. Try `Can I ask you a ques ` with the trailing space. Shiftless can offer `question` and retain the space.
* **Proofread previous sentence** checks a clause after `, ; : ， 、 ； ：` and a sentence after `. ! ? 。 ！ ？`. Enter stays with the application. If the editor inserts a line break, Shiftless can check the text before it. Submitting a message never waits for review.
* **After Space** and **After punctuation** independently enable the corresponding checks and predictions. Ordinary dictionary conversions remain governed by **Automatic edits**. Full-width punctuation can close readings directly, including `nihao，` → `你好，` and `konnichiwa、` → `こんにちは、`.

Type `Please meat me. Next`, `我買了一張書。` or `学校に勉強します。`. Shiftless Pad and the Playground underline suspected errors. The keyboard uses an F9 hint near the caret in compatible applications. You can continue typing while the local rules run. Press **F9** on a hint for the original, proposal and selectable changes. **Apply** changes the marked passage in one edit and keeps later text in place. **Keep original** suppresses rejected corrections for this session. **Esc** dismisses the current hint. Choose **Preview** in the dialog to run an explicit review of the current scope, including the optional local model.

**Use paragraph context** lets the checker reconsider earlier sentences in the current paragraph. Try `橋を取った。ラーメンを食べるためだ。` and inspect the suggestion for `橋`. Automatic checks stay within the 96 UTF-16 units before the caret. Longer passages need an explicit selection or **Paragraph** request. The check expires when the marked passage leaves that window. A caret move, changed source, selection or loss of access invalidates the old preview.

**Auto-apply trusted word fixes** is a separate opt-in and also needs **Automatic edits**. A short list of local rules can finish a lowercase noun at the end of a document, for example `If you have any ques` followed by Space or `Can you send an attachm` followed by a question mark. An immediate **Backspace** restores the keys before the boundary and suppresses another automatic fix for that spelling. Model-generated endings and sentence changes always need deliberate acceptance.

**Ctrl+Shift+F11** pauses predictions, checks and trusted word fixes until pressed again. It leaves ordinary dictionary conversion and explicit tools available. **Ctrl+Shift+F12** toggles passthrough.

## Continue typing

With **Use paragraph context**, try `When it starts, check the logs. When it starts, `. A matching earlier sentence in the permitted paragraph can supply `check the logs.`. If earlier endings disagree, the repetition rule abstains. For a change of language, try `Thank you. 日本語：` to get `ありがとうございます`. Shiftless also uses the latest clause and any applicable language or formality preferences when choosing an ending. Automatic context stays inside the 96-unit left window. For longer text, explicitly choose Paragraph.

Use **Ctrl+Shift+Space** to preview an ending on request. Choose the full ending, the first phrase or the first word. **Insert** adds it at the caret or after the selection, preserving the selected formatting. **Sentence** and **Paragraph** can include text that follows the caret without moving the insertion point. **Selection only** excludes both neighbors. Choose **Nearby** if Shiftless should check for words already present after the selection. **Shift+F6** through **Shift+F9** open ordinary tools even when generation is enabled.

For inline previews, enable **Completion** and clear **Only when requested** in **Ctrl+Shift+F10**. In the Playground also enable **Semantic ranking**. Try these examples with the current typing pack.

| Pause after | Example preview | What to try |
| --- | --- | --- |
| `Can I ask you a ques` | `tion` | Compare with the plural below. |
| `The report is ready.` | ` Please let me know if you have any questions.` | Use Ctrl+Shift+Space to compare ranked alternatives. |
| `你好，` | `很高兴认识你！` | Compare with the more formal `您好，`. |
| `こんにちは、` | `よろしくお願いします。` | Try the sentence ending `。` as well. |
| `If you have any que` | `stions` | With the compact model, try a pause after just three letters. |
| `If you have any ques` | `tions` | Type `ti`. The preview shrinks to `ons`. Press Tab to finish the word. |
| `After the rain, the sky ` including the final space | `was clear.` | Press Right Arrow at the end of the document to insert `was`. Press Tab for the rest. |
| `ご連絡いただき` | `ありがとうございます。` | Type the first character or press Right Arrow for it. |
| `網站打不開，請發給我` | `連結。` | Select Traditional Chinese · Taiwan. Compare the result with `附件沒收到，請發給我`. |

**Tab** accepts the visible continuation and **Esc** dismisses it. Right Arrow takes one English word or a single unspaced Chinese or Japanese character, including any leading separator. It works only at a verified document end. Common joined emoji, kana voicing marks and number separators stay together. With text or another line to the right, the arrow keeps its navigation function. A different character, changed selection or focus switch drops the remaining preview. Opening a candidate list freezes its order. Space and punctuation never accept a generated edit.

### Fill a gap

In Shiftless Pad, open **Writing tools → Append an editable example** and choose one of the three **Fill a gap** examples. With assistance enabled, the preview opens at the gap. **Proposed text** contains the exact insertion. For short completions, **After insertion** shows it together with the nearby words. Switch between **First word** and **Full completion** to compare the result.

In this table `▏` marks the caret and `␣` represents a space. Type the draft without the marker and move the caret back to the indicated position. Shiftless Pad shows the insertion in the suggestion strip. The Playground shows it above the active Inspector tab. Click the preview or press **Tab**. The original text on the right stays in place.

| Draft | Preview | After Tab |
| --- | --- | --- |
| `ques▏ons` | `ti` | questions |
| `Please send▏ the file.` | `␣me` | Please send me the file. |
| `I look forward to ▏from you.` | `hearing␣` | I look forward to hearing from you. |
| `If you have any que▏, please ask.` | `stions` | If you have any questions, please ask. |
| `いつもお世話になって▏ます。` | `おり` | いつもお世話になっております。 |
| `如果您有任何▏，請隨時告訴我。` | `問題` | 如果您有任何問題，請隨時告訴我。 |

Use Taiwan or Hong Kong output for the Traditional example. Returning to a partly typed expression can recover its remaining words. Try `The website is down. Please send me the ` and compare it with `About our meeting, please send me the `. With unrelated text already present Shiftless can leave the gap alone.

In Shiftless Pad and the Playground, **Ctrl+Z** immediately after accepting an inline suggestion undoes that insertion as one group. When the host confirms the original caret and text have returned, automatic assistance suppresses the same ending there for this session. You can still ask explicitly. Undo behavior depends on the host editor.

### Timing and model choice

**Maximum prediction length** limits inline suggestions to the chosen number of UTF-16 units. Overlong suggestions are withheld whole. **Minimum confidence** filters relative scores on a 0–100 scale. These scores combine model outputs and rule priorities. They do not measure the probability of correctness. A unique spelling gap or strongly cued word ending scores 95, a local review scores 90, and compact phrase and word suggestions score 80 and 85 respectively. Explicit requests can show other options.

For partial readings, try `niha`, `konnich` or, with Zhuyin enabled, `su3c`. Use the arrow keys and Enter to select a suggested longer reading. An explicit tone must agree with the proposed reading. Pressing a boundary without opening the list keeps ordinary conversion behavior.

When learning is enabled, Shiftless can reuse an inline ending accepted twice at the same line prefix. This cache holds at most 32 endings and prefix fingerprints in memory. It is cleared on mode and assistance setting changes. Pausing adaptation, Incognito and passthrough exclude this cache. **Forget words and rankings** clears it immediately.

Word completion looks for 3–16 lowercase English letters after at least two words and checks the finished spelling in the dictionary. Three letters require higher confidence and at least two more letters. Strong competing readings can suppress word completion. Before inference the compact helper normally waits 100 ms for three letters, 60 ms for longer prefixes and 12 ms for phrases or readings. During a burst of typing that interrupts inference the wait can rise to 120 ms. These delays allow the next keystroke to cancel work.

Automatic suggestions use a small local model when the dictionaries and context ranker have no answer. A first plain explicit continuation can use this path with up to 48 UTF-16 units of prefix. For a gap, Shiftless checks the following text locally and sends only the prefix to the compact completion helper. A word ending can also use the current line between line breaks and respect terms to avoid. The models can pick the wrong language, invent details or stop early. Choose **Another version** to request a different continuation from Qwen. Longer or customized requests, translation, review and rewriting still use Qwen.

## Local model files

**Shiftless Pad → Settings → Local models and resources** shows which local helpers are available. Select Automatic, Compact only, Qwen only or Built-in rules only. This setting controls which helpers may run. **Ctrl+Shift+F10** still controls whether assistance is enabled and what it may do. Rules and dictionaries work in all four configurations.

The CPU setting limits each helper process to 10%, 25%, 50%, 75% or 100% of total processor capacity. The output setting caps each Qwen response at 64–4,096 tokens. Individual actions can use a smaller limit. Shiftless discards a response cut off by its token limit. A CPU limit that Windows cannot apply leaves the built-in tools available.

The full **Shiftless-LLM-x64.zip** already includes the model. For the smaller LLM downloads, extract **ShiftlessModel-x64.zip** into the directory containing the host. Classic has no generative backend. The LLM edition uses this layout.

```text
ShiftlessPad.exe, ShiftlessPlayground.exe or Shiftless.dll
model/
    ShiftlessTyping.exe
    typing.bin
    mandarin.bin
    TYPING-NOTICE.txt
    ShiftlessInference.exe
    qwen.gguf
    llama-license.txt
    QWEN-LICENSE.txt
```

ShiftlessTyping maps one INT8 model per request. It uses [LLM-jp-3-150m](https://huggingface.co/llm-jp/llm-jp-3-150m/tree/b112feef602fff752e4dac4c30af6a2c2fa41c7a) for English and Japanese and [MiniMind2-Small](https://huggingface.co/jingyaogong/MiniMind2-Small/tree/8c0c0de640cd532fee03d329b95a58c56591b5bc) for Mandarin. The packed files add about 173 MiB on disk. Install the matching updated typing helper for partial words. Earlier installations with only Qwen retain the 480 ms pause for phrases and readings.

ShiftlessInference maps [Qwen2.5 1.5B Instruct Q4_K_M](https://huggingface.co/Qwen/Qwen2.5-1.5B-Instruct-GGUF/tree/91cad51170dc346986eccefdc2dd33a9da36ead9) with [llama.cpp b6800](https://github.com/ggml-org/llama.cpp/tree/b6800). Both helpers require a local drive without reparse points in the installation path, x64, OS AVX support, SSE4.2, AVX2, BMI2, F16C and FMA. Keep only trusted binaries and weights beside the host. If a helper cannot run, dictionary and built-in previews remain usable.

The source distribution contains `tools/setup-model.ps1`. Run it in a Windows developer shell with Git, CMake, Node.js and MSYS2 UCRT64 GCC on PATH. It fetches pinned source files, weights and tokenizers, verifies SHA-256, builds both helpers and checks generation. Run it again to upgrade the helpers or change the built-in prompts. It reuses verified downloads. The ordinary CMake build and all typing operate offline. The Qwen file occupies 1,117,320,736 bytes. The script uses a hard link to avoid a second copy when possible.

Setup runs Qwen on the built-in instructions and embeds the results in ShiftlessInference. Only the fixed instructions are reused. Each model request starts a fresh process. Neither helper saves editor text.

## Privacy and limits

The automatic typing helper sees only the current line within the bounded context. The editor checks new suggestions against applicable terms to avoid, including words split at the caret. Those terms stay out of the typing helper. Explicit writing tasks can include relevant preferences. Shiftless gives the model no clipboard, tool or document retrieval interface. The helper starts with one anonymous memory mapping. The command line contains a handle number. It runs without a network client or prompt log. The helper exits after a request and discards its model context. Cancel invalidates the request immediately and signals the worker to stop the helper. The optional shared INT8 ranker is a separate feature.

Regular settings use the existing Windows account profile. Enabling **Save words and rankings on this PC** also saves explicitly entered style terms. Up to 128 style entries can be edited, pinned or removed alongside 256 personal shortcuts. A blank application applies a style term wherever personalization is allowed. Use an executable name such as `notepad.exe` to scope it. Pausing adaptation stops new ranking updates. Incognito excludes personal entries and shared ranking.

Shiftless shows a built-in result as soon as one is available for common actions. A later model result can add alternatives without moving the selection. The generator can make factual, grammatical and semantic mistakes. Automated checks on numbers, protected phrases, script and other features are incomplete. A failed check may withhold an otherwise useful suggestion. Read every changed passage, particularly names, obligations, negation, quantities and quotations. Built-in alternatives have limited coverage. The TSF passage window requires a visible eligible editor with absolute character positions. Third-party focus handling and undo behavior can vary.
