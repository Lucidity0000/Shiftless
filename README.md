# Shiftless IME

Shiftless lets you type English, Japanese and Mandarin in the same sentence without switching keyboards. On Windows x64, use romaji for Japanese and Pinyin or Zhuyin for Mandarin. Shiftless uses nearby words to decide what you mean. `women are beautiful` stays in English. `women jintian qu beijing` followed by Space becomes **我们今天去北京**.

## Choose an edition

| Windows x64 | Included features | Portable download |
| --- | --- | --- |
| **Classic** | Multilingual typing, dictionaries and context ranking | [Download Classic · 47 MiB](https://github.com/Lucidity0000/Shiftless/releases/download/v0.3.0/Shiftless-Classic-x64.zip) |
| **LLM** | Everything in Classic plus optional local writing tools and models | [Download LLM · 1.29 GiB](https://github.com/Lucidity0000/Shiftless/releases/download/v0.3.0/Shiftless-LLM-x64.zip) |

Extract each package to its own folder. Open **ShiftlessPad.exe** to type offline without installation. Copy your text out before closing. Both packages include **ShiftlessPlayground.exe**, the unsigned Windows keyboard DLL and a [test host](docs/windows.md). The portable apps can run side by side. The two keyboard DLLs share one Windows keyboard identity, so register at most one.

**Classic** keeps the original English, Japanese and Chinese input, F6–F9 tools, learned choices and small INT8 context ranker. The build omits generation, its launcher and the writing preview dialogs. Adding model files cannot enable those features.

**LLM** adds optional local writing tools, style preferences and 67 assistance trials. Generation starts off. Press **Ctrl+Shift+F10** to enable it. The [slim edition](https://github.com/Lucidity0000/Shiftless/releases/download/v0.3.0/Shiftless-LLM-slim-x64.zip), [Pad](https://github.com/Lucidity0000/Shiftless/releases/download/v0.3.0/ShiftlessPreview-x64.zip), [Playground](https://github.com/Lucidity0000/Shiftless/releases/download/v0.3.0/ShiftlessPlayground-x64.zip) and [developer kit](https://github.com/Lucidity0000/Shiftless/releases/download/v0.3.0/ShiftlessIME-dev-x64.zip) use the same LLM build. For generation with these smaller downloads, extract the [local model pack](https://github.com/Lucidity0000/Shiftless/releases/download/v0.3.0/ShiftlessModel-x64.zip) alongside the executable or DLL.

See the [v0.3.0 release](https://github.com/Lucidity0000/Shiftless/releases/tag/v0.3.0) for checksums and source archives, or [build from source](#build-and-verify). Local builds put the apps in `build-classic\` and `build\`.

![Shiftless Pad showing English, Chinese and Japanese with Japanese and Chinese alternatives for friend](docs/shiftless.png)

## Shiftless Playground

Open **ShiftlessPlayground.exe** in either edition. It works offline without registering a keyboard. Each live editor has its own session, separate from Shiftless Pad and the installed profile.

![Shiftless Playground live editor with mixed text and a ranked Japanese candidate list](docs/playground.png)

In the v0.3.0 download, use **Ctrl+1** to inspect suggestions while typing, **Ctrl+2** to [replay 2,724 cases](docs/playground.md#scenarios) or design a custom test, and **Ctrl+3** to [measure local latency and memory](docs/benchmarks.png). Try [People](docs/playground.md#people) for everyday conversations. In **Editing**, run **Update the context** and open **Full trace** to see why changing `sushi` to `river` changes the first suggestion for `hashi` from 箸 to 橋.

Current source builds have 2,765 cases. The six [Dictation edits](docs/playground.md#editing-after-dictation), 20 **Voice formatting** and 15 **Voice sessions** cases use fixed transcripts and run without audio or a model. Try [live dictation](docs/playground.md#optional-live-voice) separately in an eligible Playground editor.

## Typing guide

### Shiftless Voice

**v0.4.0 development builds of Pad, Classic and LLM.** Voice is optional and starts only on request. The v0.3.0 downloads above predate this feature. Extract a trusted speech pack beside `ShiftlessPad.exe` so that `voice\ShiftlessSpeech.exe`, `voice\model.gguf` and `voice\vad.gguf` sit together. To create a pack from source, run the following from a UCRT64 developer shell in PowerShell.

```powershell
.\tools\build-editions.ps1
.\tools\setup-voice.ps1 -List
.\tools\setup-voice.ps1 -Model cohere-transcribe-2.0-nano -Package
.\build-classic\ShiftlessPad.exe
```

Setup verifies downloaded files on first use and installs the same CPU pack into both build trees. Use `-Offline` to require cached files, `-Edition Classic` or `-Edition LLM` to target one tree, or `-Edition PackOnly` to create just a separate archive in `out`. For frequent Mandarin–English switching, add `.\tools\setup-voice.ps1 -Model qwen3-asr-1.7b -Alongside` and choose it with **Shift+F2**. It gave the [lowest error on spontaneous switches](docs/performance.md#spontaneous-speech-and-accented-english) and took longer to finalize than Nano. A smaller `qwen3-asr-0.6b` pack is also available. Move the entire `voice` folder away to disable all packs. Keep the [license files](docs/voice-models.md) with each pack. Ordinary builds and dictation work offline.

1. Click **Voice**, speak for up to 30 seconds, then click **Stop**. For push-to-talk, enable **Settings → Voice → Hold Ctrl+Shift+D to talk**. Release D to stop. **Shift+F2** lets you pick hold or toggle, a shortcut letter and whether plain dictation can insert directly. The default is preview. Windows must allow desktop microphone access.
2. Check the editable preview. **F4** and **Shift+F4** select uncertain words and known homophones. **Choices** or **Alt+Down** offers numbered alternatives, personal suggestions, identifier formats, spelling variants and the original transcript. To dictate letters, use **Settings → Voice → Spell now** or select a word in the preview and choose **Spell selection by voice**. Esc cancels a spelling correction and restores the preview.
3. Press **Enter** or **Insert** to replace the selection or insert at the caret. **Ctrl+Z** undoes that edit. **Esc** cancels. Switching away or changing the draft discards the request. Type normally after insertion, including Tab completion and F6–F9.
4. Use **Shift+F2** for spoken aliases, for example `shift less` → `Shiftless`. Choose a mode and optionally an application such as `notepad.exe`. Optional correction learning starts off. After two matching committed word corrections in Writing or Chat, select the word and open **Choices** to see the preferred spelling. Use the dialog to pause learning or remove preferences. Aliases and corrections stay in memory unless you enable **Save words and rankings on this PC**. Playground settings are isolated.

English, Mandarin and Japanese can share an utterance. Ordinary dictation never requests translation. Check technical terms, language changes and regional characters before committing. Chinese output uses conservative cues to protect Japanese kanji. Code keeps literal wording. Incognito and passthrough disable capture. With LLM assistance enabled, **F7** rewrites, **F8** translates and **F9** proofreads the selection or preview. Applying an assisted edit still leaves the voice preview open for confirmation. **Rewrite** and **Draft a reply** can also take spoken instructions. Nothing is sent.

The optional helper keeps audio in memory and runs outside the keyboard DLL. Dictation uses no clipboard, simulated keys, uploads or recording history. The [Windows keyboard](docs/windows.md#optional-voice-typing) uses the saved shortcut on activation in eligible applications. Its installed behavior still needs verification. See [measurements](docs/performance.md#shiftless-voice), [benchmarks](docs/voice-bench.md) and [remaining milestones](docs/llm-keyboard-roadmap.md#10-shiftless-voice).

### Keyboard input

Start with **`Hello konnichiwa,nihao!`**. It becomes **Hello こんにちは、你好！**. The first four buttons below the editor append examples. Space or punctuation commits a confident reading. Conversion consumes a Space. **Shift+Space** inserts a literal space.

| Try this | Expected behavior |
| --- | --- |
| `women in technology` | Keeps the English words. |
| `I think women keyi` then Space | Reinterprets the last two words as 我们可以. |
| `watashi wa nihongo wo benkyou shiteimasu.` | 私は日本語を勉強しています。 |
| `ni hao,shi jie!` | 你好，世界！ |
| `teh` then Space, Backspace, Space | Restores `teh` and keeps it the next time. The rejection lasts for the session. |
| `women` then F6 | Offers 我们. F6 also revisits your last conversion or selected reading. |
| Select `ＡＢＣ１２３` or `ｶﾀｶﾅ` and press F6 | Offers ABC123 or カタカナ. F6 also converts Chinese script variants. |
| `computr`, `руддщ` or `くいりりら` then F6 | Offers `computer` or recovers `hello` from the other layout. |
| `fast` then F7 | Offers replacements such as `quick`, `rapid` and `swift`. |
| `friend` then F8 | Offers 友達 and 朋友. Select 電腦 to look up `computer`. |
| `she go to a office in order to work` then F9 | Review the correction and the shorter alternative `she goes to an office to work`. |
| `sushi hashi` or `river hashi` | Wait briefly for context to favor 箸 or 橋. |
| `thank you` then Tab | Completes `thank you for your time`. |
| `The report is ready. Please send` | Suggests ` me the file`. Tab accepts. Keep typing to ignore. |
| `\alpha`, `\sqrt`, `->`, `x^-12` or `;brb` followed by Space | Expands to α, √, →, x⁻¹² or `be right back`. |
| Select 中文 and press `(` | Produces （中文）. Paired delimiters support Backspace and typing over a closer. |

**↑ / ↓** open and cycle choices. **Enter**, **Space** or **Tab** accepts an open choice. Click a suggestion in the pad to insert it. **Esc** dismisses suggestions. **Backspace** immediately after an automatic conversion restores its raw spelling. Use **Ctrl+Z** for long templates. **Ctrl+Shift+F12** or the assistance button toggles passthrough. **Clear** clears the editor and keeps learned words.

Pinyin is the default. Use lowercase readings, `v` for Pinyin ü, or an apostrophe to separate syllables. F6 helps with short, capitalized and ambiguous readings. F7 to F9 work on a selection. Without a selection F9 reviews the current line up to the caret, within the 96-unit context window. Select longer passages of up to 256 UTF-16 units. Suggestions require confirmation.

### Choosing candidates and looking up terms

Open a list with **↓**, **↑** or a dictionary command. Press **1–9** to insert a numbered choice on the current page. **Page Down** and **Page Up** move through up to three pages. Try `shi` followed by **F6**. Digits keep their usual meaning for numbers and Zhuyin tones while the list is closed. If LLM assistance is enabled, hold **Shift** with a writing command to open the dictionary directly.

| Try in either edition | What to look for |
| --- | --- |
| `compytre` or `tehcnolgy` then F6 | Recover `computer` or `technology` after two typing errors. |
| `zongguo` then F6, or `xu3cl3` then F6 in Zhuyin | Find 中国 or 你好 among phonetic alternatives. An explicit tone still constrains the results. |
| `printer kami` or `salon kami` | Nearby words favor 紙 or 髪. |
| `先にitteimashita.` | Get 先に行っていました。 |
| `ni shi laoshi ma?` | Get 你是老师吗？ in Simplified Chinese. |
| `:smi` then ↓ and 1 | Insert 😊. Try `:笑顔`, `:愛心`, or select `less than or equal to` and press F6. |
| Select `source code`, `blood pressure`, `voltage`, `respawn` or `peer review`, then F8 | Look up a programming, medical, engineering, gaming or academic term. These glossaries are built into both editions. |
| Select `Could she helps?` then F9 | Review `Could she help?`. A correct `Can she help?` is left alone. |

### Traditional Chinese for Taiwan and Hong Kong

In **Shiftless Pad → Settings**, choose **Simplified Chinese**, **Traditional Chinese · Taiwan** or **Traditional Chinese · Hong Kong**. The default is Simplified. The Windows keyboard picks up the saved preference on the next regular activation. In the Playground, choose the region under **Session Options**. Both Pinyin and Zhuyin work with all three choices.

| Reading followed by Space | Simplified | Taiwan | Hong Kong |
| --- | --- | --- | --- |
| `toufa` or `ㄊㄡˊㄈㄚˇ` | 头发 | 頭髮 | 頭髮 |
| `fazhan` | 发展 | 發展 | 發展 |
| `huanghou` and `yihou` | 皇后 · 以后 | 皇后 · 以後 | 皇后 · 以後 |
| `ganjing` and `ganbu` | 干净 · 干部 | 乾淨 · 幹部 | 乾淨 · 幹部 |
| `mianbao` | 面包 | 麵包 | 麵包 |
| `limian` or `ㄌㄧˇㄇㄧㄢˋ` | 里面 | 裡面 | 裏面 |
| `gongli` | 公里 | 公里 | 公里 |

Press **F6** on `fa` to choose 發 or 髮. For `lifa`, choose 理髮 or 立法. Selecting `头发和发展` and pressing F6 offers 頭髮和發展. Choosing a region changes preferred written forms while keeping Mandarin readings. Unusual names and ambiguous words can still require a manual choice.

### Zhuyin (注音)

In **Shiftless Pad → Settings**, check **Zhuyin (Taiwan) 注音** to use Taiwan Standard (大千) keys for Mandarin. Clear the check to return to Pinyin. English and Japanese stay active. Choose Taiwan or Hong Kong separately for Traditional output. The Windows keyboard picks up the saved choice on its next regular activation. The Playground has its own **Zhuyin input** switch.

| Type with Zhuyin enabled | Reading | Result |
| --- | --- | --- |
| `su3cl3` then Space | ㄋㄧˇㄏㄠˇ | 你好 |
| `5j/eji6` then Space | ㄓㄨㄥㄍㄨㄛˊ | 中国 or 中國 |
| `2u04sl3` then Space | ㄉㄧㄢˋㄋㄠˇ | 电脑 or 電腦 |
| `su3cl3,g4ru,4!` | ㄋㄧˇㄏㄠˇ and ㄕˋㄐㄧㄝˋ | 你好，世界！ |
| `Hello konnichiwa,su3cl3!` | Mixed input | Hello こんにちは、你好！ |

The table lists [Taiwan Standard keys](https://bopomofo-typing.com/en/learn/how-to-type-zhuyin) and their symbols in matching order. Use lowercase and leave first tone unmarked. `6`, `3`, `4` and `7` add second, third, fourth and neutral tones. Enter consecutive syllables and press Space to commit the phrase. Omitting tones leaves more possibilities.

| Key row | Reading in the same order |
| --- | --- |
| `1 2 3 4 5 6 7 8 9 0 -` | ㄅ ㄉ ˇ ˋ ㄓ ˊ ˙ ㄚ ㄞ ㄢ ㄦ |
| `q w e r t y u i o p` | ㄆ ㄊ ㄍ ㄐ ㄔ ㄗ ㄧ ㄛ ㄟ ㄣ |
| `a s d f g h j k l ;` | ㄇ ㄋ ㄎ ㄑ ㄕ ㄘ ㄨ ㄜ ㄠ ㄤ |
| `z x c v b n m , . /` | ㄈ ㄌ ㄏ ㄒ ㄖ ㄙ ㄩ ㄝ ㄡ ㄥ |

You can also enter `ㄋㄧˇㄏㄠˇ` directly or select an existing reading and press F6. Use F6 for ambiguous short readings and all-digit sequences such as `94` (ㄞˋ, 爱). Numbers stay literal during ordinary typing. Backspace immediately after an automatic edit restores the original keystrokes or symbols.

### Settings and personal words

- Choose **Settings** for Writing, Chat, Code or Incognito. Chat adds short completions. Code leaves edits to manual commands. Incognito ignores personal entries, disables learning and uses only in-process inference. Passthrough leaves all text alone.
- **Automatic edits** is the master switch. In **Automatic edit options**, independently enable reading conversion, spelling, localized punctuation, English/CJK spacing and bracket or quote pairing. Manual choices remain available.
- **Keyboard shortcuts** lets you reassign the four F6–F9 commands to distinct function keys. F2 and F10 stay reserved. **Restore defaults** returns to the original assignments. These settings apply immediately in Shiftless Pad and on the next regular activation of the Windows keyboard. The Playground uses its own defaults.
- **Learn phrase suggestions this session** learns recurring word combinations. Type `project status update ` twice, including the space after `update`, then type `project status `. Press Tab to insert the suggested `update`. This also works with repeated Chinese and Japanese conversions. The cache stays in memory and clears when you switch modes, turn off learning or forget your words.
- In the pad, select a name like `OpenAI` or a shortcut like `myname=山田` and press **F2**. The key accepts Latin letters and internal apostrophes. Up to 256 entries fit. Reuse a key to update it. Type the key and a boundary to expand it.
- Open **Settings → Personal dictionary and snippets** to add, rename, edit or remove entries. Try the key `greet` with the expansion `Hello {cursor}!`. The caret lands before the exclamation mark. Use `{date}` for the local date in YYYY-MM-DD format and `{time}` for 24-hour HH:MM. Each template can contain up to 120 UTF-16 units on a single line.
- **Save entry** or choosing another row stores valid edits in the draft list. **Revert entry** discards the current unsaved edits. **Apply list** activates the changes. **Cancel** discards the draft.
- In Shiftless Pad, **Ctrl+Z** undoes a template expansion as one edit. Immediate **Backspace** can also restore the key when the entire insertion fits within 96 UTF-16 units before the caret and 24 after it. This keeps the keyboard from deleting text it cannot verify.
- **Import** merges a UTF-8 TSV file up to 256 KiB. Use one key and expansion per line, separated by a tab, optionally followed by a tab and `en`, `ja` or `zh`. Omit column headings. Invalid rows and duplicate keys within the file cancel the merge. Conflicts with existing keys require confirmation. **Export** writes the list as plain text, including all three columns. Store exported files privately.
- Changes to regular checkboxes are saved locally. Words and learned rankings last for the session unless you enable **Save words and rankings on this PC**. Windows DPAPI protects each edition’s profile. Classic uses `classic.dat` and LLM uses `profile.dat`. Both share the application allowlist in `apps.ini`. Profiles store no surrounding text or rejected spellings. **Forget words and rankings** removes the entries and learned rankings. Turning saving off removes them from the stored profile while keeping the current session.
- Shiftless looks for each file in `%LOCALAPPDATA%\Shiftless`. If that file is missing and you have a copy in `%LOCALAPPDATA%\Mori`, Shiftless continues to use it there. New files go in the Shiftless folder.
- The optional **Use local ShiftlessWorker when running** setting lets compatible applications share a local inference process. Start `ShiftlessWorker.exe` from the same trusted directory. Stop it with Ctrl+C. The worker receives model feature IDs that can reveal recognized context words. Raw document text stays in the client. Inference falls back locally when the worker is unavailable.

### Local writing tools in the LLM edition

In **Settings → Local models and resources**, check which helpers are available. **Automatic** uses compact typing models and Qwen for longer requests. **Compact only** keeps generation to supported typing tasks. **Qwen only** disables compact word endings. **Built-in rules only** keeps the writing tools available without starting a generation helper. Choose a CPU cap per helper and an output ceiling of 64–4,096 tokens per Qwen request. Very low limits can leave a request with only built-in results.

**Ctrl+Shift+F10** opens assistance and personal vocabulary. LLM assistance starts off. Enable it and leave **Only when requested** checked to keep generation on explicit commands. You can separately allow contextual ordering, completion, review, rewriting and translation. Code mode always requires a request.

| Control with assistance enabled | What to try |
| --- | --- |
| F6 | Select a reading, then reconsider it or choose English, Japanese or Chinese. Use Nearby to let the surrounding words clarify the meaning. |
| F7 | Select `a fast response` and compare synonyms in context. |
| F8 | Translate a word or passage. Choose the target language, phrasing and register. Explain usage is read-only. |
| F9 | Review grammar and optional style edits. Choose Rewrite to give an instruction or adjust tone. |
| Ctrl+Shift+Space | Continue writing. Try `If you have any ques` and preview just `tions`. Choose a word, phrase or full continuation. |
| Ctrl+Shift+F11 | Pause or resume predictions and background checks. Ordinary conversion and explicit tools stay available. |
| Shift+F6 through Shift+F9 | Open the original dictionary and correction tools directly. |

Try **F9 → Rewrite** on `Please send the file.` to compare **Concise**, **Professional**, **Friendly** and **Natural** versions. After you accept a full rewrite in the same style twice, Shiftless can preselect that tone for later requests in the session. **F9** also checks for inconsistent terminology, mixed Japanese levels of politeness and errors such as `This will effect the outcome.`. Inspect each proposed edit before applying it.

For contextual translation, select `bank` in `They sat on the river bank.`, press **F8**, choose **Nearby** and Japanese, then **Preview**. Look for 川岸. In `Please update Python.`, the product name should remain unchanged.

In Shiftless Pad, **Writing tools** also offers symbol search, math formatting, typography, a reply draft and eight editable examples. Choose **Append an editable example** and try **Fill a gap** in English, Japanese or Chinese. The preview shows the insertion and the resulting sentence. A reply requires your stated intent. Insert adds text to the editor and never sends it. Review generated content for errors before using it.

Select up to 4,096 UTF-16 units. The first request for a selection uses Selection only. Choose Nearby, Sentence or Paragraph and press Preview to change the scope. Compare the original and proposed text, select individual edits and use Apply. Ctrl+Z undoes the group in Shiftless Pad. Keep original rejects a change. Cancel leaves the draft alone.

**Ctrl+4 in the Playground** opens 67 assistance trials. Choose Local rules or Local model, then Compare or F5. Choose **Run people** for just the 15 conversations. Use Full details for the alternatives, retained terms, context and timing.

**Check the previous sentence.** Enable **Review** and **Proofread previous sentence**, then clear **Only when requested**. Try `Please meat me.`, `我買了一張書。` or `学校に勉強します。`. Keep typing while Shiftless checks the text. Press **F9** to inspect a marked correction and choose which changes to apply. **Auto-apply trusted word fixes** is off by default and covers only a small set of local word endings. Backspace immediately restores the original spelling.

To see suggestions as you type, enable **Completion** and clear **Only when requested**. In the Playground also enable **Semantic ranking**. Pause after `If you have any que`. The local typing model can offer `stions` as early as the third letter. Type more of the word to shorten the preview. At the end of the document **Right Arrow** takes one word or one unspaced Chinese or Japanese character. **Tab** inserts the rest and **Esc** dismisses it.

**Try an insertion inside a draft.** Type `quesons` and place the caret after `ques`. Tab inserts just `ti`, leaving `ons` intact. In `Please send the file.`, place the caret after `send`. Shiftless shows `␣me` in the suggestion strip. Press **Tab** or click the preview in Shiftless Pad to get `Please send me the file.` The marker stands for one space. Right Arrow still moves the caret. **Ctrl+Z** undoes the insertion and quiets the same preview at that position for this session. See the [writing tools guide](docs/assistance.md) for Japanese, Chinese and partial acceptance.

Automatic typing and short, plain **Ctrl+Shift+Space** requests use compact offline models. A continuation can be wrong. Use **Another version** for a new version from Qwen. Qwen also handles longer passages, instructions, review and translation. See the [typing benchmarks](docs/performance.md).

Keep the entire `model` folder under the host directory on a local drive without junctions. The helpers need a [compatible x64 CPU](docs/assistance.md). With no model, dictionary and rule-based tools remain available. Personal vocabulary, style and ranking data are session-only unless saving is enabled. Individual style entries can be pinned, edited, limited to one executable or removed.

## Scope

**ShiftlessPad.exe** uses native RichEdit, inline completion text and a clickable candidate row. **Shiftless.dll** is the unsigned x64 Windows Text Services Framework keyboard processor. It can maintain a live composition in a compatible host. It shows a compact caret popup for choices and completions. It defaults to a short desktop allowlist and declines assistance for unsupported or protected contexts. The build and tests leave Windows input profiles unchanged. Read the [Windows guide](docs/windows.md) for testing, per-app configuration and deployment limits.

**Language coverage is bounded.** The dictionary, reviewed rules and [INT8 model](docs/model.md) continue to work without generation. The [local model](docs/assistance.md) can add new wording. It can miss nuances, introduce inaccurate details or give an unsuitable translation. Check the preview, especially for names, technical terms, dates and negation. No network service or typing telemetry is used.

## Build and verify

The tested build uses Windows x64, CMake, MSYS2 UCRT64 MinGW GCC 14.2 and the bundled data. Put the compiler, windres and mingw32-make on PATH. To build and test both editions offline, run `.\tools\build-editions.ps1`. Add `-Edition Classic` or `-Edition LLM` for just one. Add `-Package` to create portable archives in `out`.

The same source tree builds both. Keep the build directories separate. CMake's `SHIFTLESS_WITH_LLM` option defaults to ON for existing builds. Classic works without any model setup.

To repeat one part of the suite, run `ctest --test-dir build-classic -L playground --output-on-failure`. Both editions have `core`, `cli`, `playground` and `native` labels. The LLM build adds `assistance` and `inference`. Use `-LE inference` to exclude model-dependent checks. To include all 67 assistance trials with the installed local model, run `.\tools\build-editions.ps1 -Edition LLM -ModelTrials` or configure with `-DSHIFTLESS_TEST_MODEL_TRIALS=ON`. The extra test reports a skip if the model is absent. No test downloads it.

**Upgrading local generation** — Run `.\tools\setup-model.ps1` again with Git and Node.js on PATH. Setup reuses verified downloads, builds both helpers, packs the typing models and checks their predictions. It also tests Qwen's [CPU optimizations](tools/inference/b6800.patch) and saved instructions against full prompt processing. The portable LLM and model packages include both helpers.

```powershell
cmake -S . -B build-classic -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DSHIFTLESS_WITH_LLM=OFF
cmake --build build-classic --parallel
ctest --test-dir build-classic --output-on-failure
.\build-classic\ShiftlessProbe.exe --edition
.\build-classic\ShiftlessProbe.exe type 'Hello konnichiwa,nihao!'

cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DSHIFTLESS_WITH_LLM=ON
cmake --build build --parallel
# Optional local generation setup. Requires Git and internet access on first use.
.\tools\setup-model.ps1
ctest --test-dir build --output-on-failure
.\build\ShiftlessProbe.exe type 'Hello konnichiwa,nihao!'
.\build\ShiftlessProbe.exe --traditional type 'women jintian qu beijing '
.\build\ShiftlessProbe.exe --traditional type 'toufa fazhan ganjing ganbu limian '
.\build\ShiftlessProbe.exe --hong-kong type 'limian gongli '
.\build\ShiftlessProbe.exe --zhuyin --hong-kong type 'ㄌㄧˇㄇㄧㄢˋ '
.\build\ShiftlessProbe.exe --zhuyin type 'su3cl3,g4ru,4!'
.\build\ShiftlessProbe.exe --zhuyin --traditional type '2u04sl3 '
.\build\ShiftlessProbe.exe --semantic 'river hashi' 'sushi hashi'
.\build\ShiftlessProbe.exe --review 'she go to a office in order to work'
.\build\ShiftlessProbe.exe bench
.\build\ShiftlessProbe.exe assist review '一张书' --rules
.\build\ShiftlessProbe.exe assist translate 'Please close the door.' --ja
.\build\ShiftlessPlay_cases.exe --model
.\build\ShiftlessProbe.exe bench-typing
.\build\ShiftlessProbe.exe --suggest 'If you have any ques' '今日は朝からずっと雨が降って' '期待您的'
.\build\ShiftlessProbe.exe --suggest-at 'Please send| the file.' 'お世話になって|ます。'
.\build\ShiftlessProbe.exe --traditional --suggest-at '如果您有任何|，請隨時告訴我。'
.\tools\measure-words.ps1
.\tools\measure-words.ps1 -Early
.\build\ShiftlessTsfTests.exe (Resolve-Path .\build\Shiftless.dll).Path bench
.\build\ShiftlessTsfTests.exe (Resolve-Path .\build\Shiftless.dll).Path modelbench
.\tools\package.ps1
.\build\ShiftlessPad.exe
.\build\ShiftlessPlayground.exe
```

Packaging includes the local model when it is present. Without it, the script produces `Shiftless-LLM-slim-x64.zip` and the inference test reports a skip. Use `.\tools\package.ps1 -SplitModel` to package the model separately for the smaller downloads. The source ZIP includes both editions and omits the weights.

ShiftlessProbe prints UTF-8. A star marks a proposed automatic change. Run it with no arguments to see the flags. The probe uses isolated, in-memory sessions. Tests include a local single-request worker and disposable profile data.

A normal build is offline. `node tools/lexicon.mjs` regenerates the dictionaries from pinned sources. You can rebuild individual resources with `node tools/english.mjs`, `node tools/zhuyin.mjs`, `node tools/traditional.mjs` or `node tools/chinese.mjs`. Use `python -B tools/train_model.py` with NumPy for the model.

Native Traditional Mandarin readings and frequencies come from [McBopomofo](https://github.com/openvanilla/McBopomofo/tree/be42b296b2c1b1b88af8d5cc16592ea4b02a35c7/Source/Data). Phrase and regional spelling data are adapted from [OpenCC](https://github.com/BYVoid/OpenCC/tree/85cd9bb77114a9457f16e9cfddc2cb2cce7d96d9/data/dictionary). Keep [general dictionary notices](data/NOTICES.txt), the [McBopomofo notice](data/MCBOPOMOFO-NOTICE.txt) and the [OpenCC notice](data/OPENCC-NOTICE.txt) with the binaries.

See [design and implementation](DESIGN.md) and [performance and verification](docs/performance.md) for the algorithms, measurements and remaining limits.
