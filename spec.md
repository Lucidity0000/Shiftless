# Shiftless IME for Windows · LLM edition

Shiftless lets a writer use English, Japanese and Mandarin Chinese in one text field with one keyboard profile. A writer can type `Hello konnichiwa,nihao!` to get `Hello こんにちは、你好！`, revisit a single word, then review or translate a passage without switching keyboards.

**Current** describes the functions of the Shiftless 0.2 Windows x64 development preview that the LLM edition must retain. **LLM edition** describes proposed additions. Examples of new suggestions illustrate acceptable results. Other wordings are acceptable when they preserve the intended meaning and satisfy the stated constraints.

| Area | What the writer can do |
| --- | --- |
| [Typing and conversion](#1-typing-and-conversion) | Mix languages, choose scripts and revisit earlier input |
| [Keyboard and editing](#2-keyboard-and-editing) | Control suggestions, accept edits and prevent repeated corrections |
| [Punctuation and shorthand](#3-punctuation-and-shorthand) | Format text, surround selections and enter symbols |
| [Writing tools](#4-writing-tools) | Recover input, replace words, translate, proofread and rewrite |
| [Context and completion](#5-context-and-completion) | Use nearby text to choose a meaning or continue a sentence |
| [Personalization](#6-personalization) | Teach Shiftless names, shortcuts, terminology and style |
| [Modes and privacy](#7-modes-and-privacy) | Set boundaries for each application and field |
| [Shiftless Pad](#8-shiftless-pad) | Try the keyboard in a portable editor |
| [Shiftless Playground](#9-shiftless-playground) | Inspect, replay, compare, measure and export tests |
| [Release checks](#10-release-checks) | Verify behavior, responsiveness and resource use |
| [Shiftless Voice](#11-shiftless-voice) | Use an optional local pack in Pad to alternate between dictation and typing in the same draft. |

## 1. Typing and conversion

### Current

Select **Shiftless (English, Japanese, Chinese)** once in a compatible Windows editor. Use the same Latin keyboard throughout a sentence. Type ordinary English, Japanese romaji or Mandarin using Pinyin or Zhuyin. The examples below use the default Pinyin setting. A reading is the text typed to produce a word or phrase. At a space or punctuation mark, Shiftless converts clear readings and leaves uncertain ones available for manual choice.

| Input | Expected text | Behavior |
| --- | --- | --- |
| `women in technology` | `women in technology` | Preserve ordinary English |
| `women` then F6 | `我们` is offered | Choose a different language for a single word |
| `I think women keyi.` | `I think 我们可以。` | Reconsider earlier words when the next word clarifies their meaning |
| `women jintian qu beijing` then Space | `我们今天去北京` | Convert a spaced Mandarin phrase |
| `ni hao,shi jie!` | `你好，世界！` | Apply Chinese punctuation |
| `watashi wa nihongo wo benkyou shiteimasu.` | `私は日本語を勉強しています。` | Convert a Japanese sentence with particles and inflected verbs |
| `hellonihao` then Space | `hello 你好` | Separate English and Chinese without a typed separator |
| `nihaokonnichiwa` then Space | `你好こんにちは` | Switch between Chinese and Japanese within one reading |

- **English** preserves ordinary words, capitalization, acronyms and recognizable names. Offer spelling corrections and longer words for incomplete prefixes.
- **Japanese** offers hiragana, katakana and kanji. Support continuous and spaced romaji, doubled consonants, long vowels, syllabic `n`, particles, verb and adjective forms, polite requests and negative forms. For example, `gakkou` can yield `がっこう` or `学校`, and `ko-hi-` can yield `コーヒー`.
- **Pinyin** is the default Mandarin input method. It accepts untoned readings, joined or spaced syllables, apostrophes for syllable boundaries and `v` for ü. Simplified Chinese is the default. With either Traditional Chinese preference, `diannao` gives `電腦` and `women jintian qu beijing` gives `我們今天去北京`.
- **Ambiguous readings** work best in lowercase. Use F6 to request alternatives for short, capitalized or ambiguous input. Keep the original available even when a conversion looks likely.

#### Chinese output and regional spelling

Choose **Simplified Chinese**, **Traditional Chinese · Taiwan** or **Traditional Chinese · Hong Kong** in Shiftless Pad settings. The same choices are available in the Playground under **Session Options**. Simplified Chinese is the default. Existing Traditional Chinese preferences open with Taiwan selected. The Windows keyboard uses the saved setting on its next regular activation.

The output choice is independent of Pinyin or Zhuyin. Both layouts use Mandarin readings. Changing the region changes preferred Traditional spellings, keeps the current document intact and leaves English and Japanese input available.

| Mandarin reading | Simplified | Taiwan | Hong Kong | Meaning |
| --- | --- | --- | --- | --- |
| `toufa` or ㄊㄡˊㄈㄚˇ | 头发 | 頭髮 | 頭髮 | Hair |
| `fazhan` or ㄈㄚㄓㄢˇ | 发展 | 發展 | 發展 | Development |
| `huanghou` | 皇后 | 皇后 | 皇后 | Empress |
| `yihou` | 以后 | 以後 | 以後 | Later |
| `ganbu` | 干部 | 幹部 | 幹部 | Cadre |
| `ganjing` | 干净 | 乾淨 | 乾淨 | Clean |
| `ganshe` | 干涉 | 干涉 | 干涉 | Interfere |
| `mianbao` | 面包 | 麵包 | 麵包 | Bread |
| `limian` or ㄌㄧˇㄇㄧㄢˋ | 里面 | 裡面 | 裏面 | Inside |
| `gongli` | 公里 | 公里 | 公里 | Kilometre |
| `taifeng` | 台风 | 颱風 | 颱風 | Typhoon |
| `taideng` | 台灯 | 檯燈 | 枱燈 | Desk lamp |

- **Choose by meaning.** Traditional candidates have their own ordering and remain individually selectable even when they share a Simplified spelling. F6 on `fa` can offer `發` and `髮`. For `gan` it offers `干`, `乾` and `幹`. For `tai` it offers `台`, `臺`, `檯` and `颱`. A confirmed preference for one form applies to that particular candidate.
- **Use the surrounding phrase.** A reading or selection can depend on adjacent characters. In `頭fa` prefer `髮`. In `皇hou` prefer `后`. Selecting only `发` in `头发` and pressing F6 offers `髮` without changing `头`. Explicit Zhuyin tones limit the alternatives.
- **Revisit existing text.** F6 on `头发和发展` offers `頭髮和發展`. F6 on either `裡面` or `裏面` offers `里面`. Apply the selected change once and preserve text on both sides. Repeated words within the selection keep their intended spellings.
- **Handle ambiguity.** Keep alternatives available when several words share a reading. For example, `lifa` can mean `理髮` or `立法`. Short or uncertain readings can require F6. Regional preferences cover written forms. They do not translate vocabulary or change the spoken language.

#### Optional Zhuyin input

Choose **Settings → Zhuyin (Taiwan) 注音** in Shiftless Pad or **Zhuyin input** in the Playground. This replaces Pinyin for Mandarin input. English and Japanese remain available without switching. Turn the option off to return to Pinyin. Select the Chinese output separately to use Zhuyin with Simplified Chinese or either Traditional region.

Use lowercase **Taiwan Standard (大千)** keys or enter Bopomofo directly. The preview shows the phonetic reading alongside matching candidates. Finish a reading with Space or punctuation, or choose a candidate manually. Select an existing reading and press F6 to convert it in place. An immediate Backspace after automatic conversion restores the original keys or symbols exactly.

| Type with Zhuyin enabled | Reading | Expected result |
| --- | --- | --- |
| `su3cl3` then Space | ㄋㄧˇㄏㄠˇ | 你好 |
| `ㄋㄧˇㄏㄠˇ` then Space | ㄋㄧˇㄏㄠˇ | 你好 |
| `5j/eji6` then Space | ㄓㄨㄥㄍㄨㄛˊ | 中国 or 中國 |
| `2u04sl3` then Space | ㄉㄧㄢˋㄋㄠˇ | 电脑 or 電腦 |
| `vu,4vu,4.` | ㄒㄧㄝˋㄒㄧㄝˋ | 谢谢。 or 謝謝。 |
| `Hello konnichiwa,su3cl3!` | Mixed English, Japanese and Zhuyin | Hello こんにちは、你好！ |

Use `6` for second tone (ˊ), `3` for third (ˇ), `4` for fourth (ˋ) and `7` for neutral (˙). First tone normally has no mark. An explicit `ˉ` is also accepted in Bopomofo. Tone marks narrow the choices. For example, `a8`, `a86`, `a83`, `a84` and `a87` followed by Space offer 妈, 麻, 马, 骂 and 吗 respectively. Omitting a tone allows alternatives. A neutral dot may precede a syllable in written Zhuyin.

Comma, period, semicolon, slash and hyphen can represent ㄝ, ㄡ, ㄤ, ㄥ and ㄦ. Punctuation after a completed toned reading ends the phrase. Ambiguous abbreviations and numeric input stay literal or require a manual choice. For example, select `94` and press F6 to request `爱` or `愛`. Ordinary `94` followed by Space stays a number.

### LLM edition

- Offer contextually appropriate readings for unfamiliar names, specialist terms, colloquialisms and new combinations of familiar words. When several spellings are plausible, show alternatives with brief descriptions and keep the spelling the writer supplied.
- Respect the chosen Mandarin input method in reinterpretations and reading hints. Offer Zhuyin with tone marks for Chinese candidates when Zhuyin is active. Honor explicit tones and keep the original reading available.
- Use sentence meaning to distinguish Traditional homophones. For `lifa` in a discussion of a salon, prefer `理髮`. In a discussion of parliament, prefer `立法`. Respect explicit spellings and show uncertain interpretations as choices.
- Resolve a change of language within a sentence without translating neighboring words. For example, in `The client said mingtiankeyima but I haven't confirmed yet.`, offer `明天可以吗` for the reading alone.
- Let the writer choose **Keep English**, **Japanese** or **Chinese** for the current selection. Resume mixed input immediately afterward. Respect the requested Chinese script and preserve Japanese characters in adjacent text.
- Suggest a better interpretation of earlier text when later words clarify it. Highlight the entire proposed replacement before acceptance. An LLM suggestion never silently revises committed text.

## 2. Keyboard and editing

### Current

Show choices near the caret in supported Windows editors and as clickable choices in Shiftless Pad and the Playground. Support up to 27 choices with nine numbered entries per page. Distinguish the active choice, a possible automatic conversion and faint continuation text. The editor retains typing focus. The command names below use the default bindings. In Shiftless Pad settings, the writer can reassign F6–F9 to four distinct keys among F1, F3–F9 and F11–F24.

| Control | Effect |
| --- | --- |
| Space or `. , ! ? ; : ， 、 。 ！ ？ ； ：` | With no open list, finish the current reading. Keep directly entered full-width punctuation. A space used to commit a Chinese or Japanese reading is consumed. English corrections, symbol expansions and English shortcuts retain the space. |
| Shift+Space | Insert a literal space. |
| ↓ or ↑ | Open choices at the first or last item respectively, then cycle through the list. |
| Page Down or Page Up | Move to the first choice of the next or preceding page in a multi-page list. |
| 1 through 9 | Accept that candidate on the open page. Leave digits available for text and Zhuyin input with no open list. |
| Enter, Space or Tab with a list open | Accept the highlighted choice once. Do not also insert a newline, space or tab. |
| Tab with a visible completion and a closed list | Insert the displayed continuation. Otherwise leave Tab to the application. |
| Click a candidate in Shiftless Pad or the Playground | Apply that candidate to its indicated text. |
| Esc | Dismiss the current suggestions and keep the document unchanged. |
| Backspace immediately after an automatic edit | Restore the original input and remove the triggering separator. Otherwise use normal deletion or empty-pair deletion. |
| F2 in Shiftless Pad or the Playground | Add or update a personal word or shortcut. |
| F6 | Reinterpret the selection, revisit the last conversion or recover the reading at the caret. |
| F7 | Find synonyms and replacements. |
| F8 | Look up another language. |
| F9 | Review spelling, grammar and wording. |
| Ctrl+Shift+F12 | Toggle passthrough in an eligible editor. |

Leave ordinary Enter, application shortcuts, AltGr input and unrelated navigation to the application when Shiftless has no applicable action.

#### Correct once

1. Type `teh` followed by Space. The editor shows `the` followed by one space.
2. Press Backspace immediately. The editor shows `teh` with the caret after `h`.
3. Press Space again. The editor keeps `teh` and the space. Type `teh.` later in the same session and it stays `teh.`.
4. Explicitly request a correction with F6 at any time.

The same protection applies after choosing the original spelling or a recognized application Undo. It covers the rejected spelling or phrase for the session. Esc dismisses the suggestion for the current occurrence. For example, typing `teh`, Esc, Space keeps `teh` and the space.

**Revisiting a conversion** keeps an existing suffix. After `women keyi!` becomes `我们可以！`, F6 can restore `women keyi！` with the Chinese exclamation mark intact. Immediate Backspace instead restores `women keyi`. Moving the caret, changing fields or editing the affected text ends immediate restoration.

### LLM edition

- Identify LLM suggestions and show the text they would change. Every LLM edit requires deliberate acceptance. Space or punctuation during ordinary typing must never accept one. Preserve the existing automatic edits and keyboard controls.
- **Auto-apply trusted word fixes** starts off. Only a synchronous dictionary-validated word rule may finish an unfinished word on an enabled boundary. Require automatic edits, automatic assistance, review, word corrections, an eligible document end and a qualifying score. Retain the typed boundary. Immediate Backspace restores the original input and suppresses a repeat. A model result cannot authorize an automatic edit.
- An optional background review can follow Space, a clause or sentence boundary, or an inserted line break. Leave ordinary Enter and submission to the host. Keep an earlier marker while the writer appends text only if the same source and position can be verified. Capture a fresh snapshot on F9 and invalidate it on subsequent edits. Ctrl+Shift+F11 suspends or resumes predictions, trusted fixes and background checks without disabling ordinary conversions.
- When the writer opens a list, keep the choices and highlight stable. A later suggestion cannot take the place of the item about to be accepted, change the ordinary Space action or reopen a dismissed list.
- For passage edits, offer **Preview**, **Apply**, **Keep original** and **Cancel**. Show additions and removals, allow individual corrections or all selected corrections, and undo an accepted group in one action.
- Honor rejections across automatic correction, rewriting and completion. After the writer rejects a change, avoid proposing the same change again for that text unless the writer explicitly asks. Never use a rewrite to reapply a rejected spelling.
- Discard a pending edit if the text, selection, caret, field, permission or mode changes. Pasting, switching documents and undoing must leave no stale suggestion that can replace unrelated text.

## 3. Punctuation and shorthand

### Current

| Function | Expected behavior |
| --- | --- |
| Contextual punctuation | Use ordinary English punctuation, Japanese `、` or Chinese `，` for commas, and appropriate `。！？：；` in Japanese and Chinese text. Follow the surrounding phrase when languages change. |
| Width and script | F6 offers half-width and full-width alternatives for supported letters, numbers, punctuation and kana. Examples include `ＡＢＣ１２３` → `ABC123` and `ｶﾀｶﾅ` → `カタカナ`. Offer `电脑` ↔ `電腦` even when one form is preferred. |
| Mixed spacing | The **Space between English and CJK** option controls automatic gaps between English and Chinese or Japanese. With it enabled, `nihao hello` followed by Space gives `你好 hello` and a trailing space. Keep adjacent Chinese and Japanese words together. |
| Pairing | Type an opening parenthesis, bracket, brace or supported quote to insert a matching pair with the caret inside. Type the matching closer to move past it. Backspace inside a fresh empty pair removes both characters. |
| Surround selection | Type an opener around selected text. Selecting `中文` and pressing `(` gives `（中文）`. Also support single quotes and angle brackets around selections while leaving ordinary apostrophes and comparisons usable. |
| Literal text | Preserve decimal points, digit grouping, web and email addresses, paths, identifiers, commands and recognizable code. Leave `3.14`, `1,000`, `user_2` and `const a = x^2` intact. |

In Writing mode, finish a shorthand with Space or suitable punctuation.

| Shorthand | Result |
| --- | --- |
| `\alpha`, `\pi`, `\sqrt`, `\sum`, `\int` | α, π, √, ∑, ∫ |
| `\neq`, `\leq`, `\forall`, `\in`, `\cup`, `->` | ≠, ≤, ∀, ∈, ∪, → |
| `x^-12`, `y_10`, `x^n`, `x_i` | x⁻¹², y₁₀, xⁿ, xᵢ |
| `x^2 + y^2 = z^2` | x² + y² = z² |
| `;brb`, `;ty`, `;omw`, `;fyi` | be right back, thank you, on my way, for your information |
| `;imo`, `;lmk`, `;asap`, `;tysm` | in my opinion, let me know, as soon as possible, thank you so much |

The symbol set also includes operators, arrows, logic, sets, currency and common marks. Superscripts and subscripts accept signed numbers and supported letters such as `i` and `n`.

### LLM edition

- Offer **Find symbol** for a description in any of the three languages. For example, `less than or equal to`, `小なりイコール` and `小于等于` can offer `≤`. Show a name alongside each symbol so the writer can distinguish `≈` from `≡`.
- Offer **Format as math** for selected prose or shorthand. For example, `x squared plus y squared` can become `x² + y²`. Keep variables, signs and grouping intact. Leave ambiguous expressions unchanged until the writer chooses an interpretation.
- Offer **Normalize typography** for a selection. Preview inconsistent quotes, punctuation, spacing and width in context. Preserve literal examples, measurements, version numbers, source code and links.

## 4. Writing tools

### Current

A selection takes precedence. With no selection, target the applicable word, phrase or line at the caret. Keep text on either side intact. When a command finds no suitable change, leave the text alone.

| Command | Functions and examples |
| --- | --- |
| **F6 · Reparse** | Reopen a conversion, change the language or word boundaries, restore raw input and convert existing kana such as `がっこう` or `ガッコウ` to `学校`. Offer width and script alternatives. |
| **F6 · Rescue** | Recover missing, repeated, transposed and neighboring letters, misplaced hand positions and supported wrong keyboard layouts. Offer `computer` for `computr`, `compuuter`, `comupter` or `compyter`. Offer `hello` for `руддщ` or `くいりりら`. |
| **F7 · Replace** | Offer synonyms and alternate expressions in the source language, including English, Japanese and Chinese. For `fast`, choices include `quick`, `rapid` and `swift`. |
| **F8 · Look up** | Look up words, readings and familiar phrases across the three languages. Offer `友達` and `朋友` for `friend` or `computer` for `電腦`. Without a selection, match the longest recognized ending. In `我的朋友`, replacing `朋友` with `friend` leaves `我的friend`. |
| **F9 · Review** | Offer corrections and shorter alternatives for supported English, Japanese and Chinese text. Cover spelling, capitalization, repeated words, agreement, articles, common verb errors and word usage. Preserve the original until the writer accepts. |

For F9, `she go to a office in order to work` can become `she goes to an office in order to work` or the shorter `she goes to an office to work`. Other examples include `こんにちわ` → `こんにちは` and `他们跑的很快` → `他们跑得很快`.

Current review covers a selected single line or the current line up to the caret. If the beginning of the line is out of view, select the target explicitly. Multiline text, tabs and some technical spans are outside current review. Current word lookup, conversion and grammar coverage is limited, particularly for new names, uncommon phrases and ambiguous characters shared by Chinese and Japanese.

### LLM edition

Keep the same F6–F9 entry points. Show the following actions in the relevant choice or review panel, accessible by keyboard and pointer.

| Action | Required behavior | Example |
| --- | --- | --- |
| **Reconsider phrase** · F6 | Recover several errors together, separate joined words and offer alternate readings or layouts across the chosen span. Preserve unfamiliar names unless the writer requests a change. | Offer `Please meet me at the station.` for `Please meat me at the station.` |
| **Replace in context** · F7 | Match sense, part of speech, grammatical form and tone. Distinguish close alternatives with short usage notes. | For `a fast response` offer `a prompt response`. For `hold fast` offer `hold firmly`. |
| **Translate** · F8 | Translate a word, idiom, sentence or explicitly selected passage in any direction among English, Japanese and Chinese. Allow a target language, Chinese script, register and literal or natural phrasing. | For `break the ice` in a meeting, offer `緊張をほぐす` or `打破僵局` and explain the social meaning. |
| **Explain usage** · F8 | Show a definition, reading, alternatives and a short example without inserting anything. Distinguish Japanese readings from Mandarin pronunciations. | For `手紙`, explain the Japanese meaning “letter” and distinguish Chinese `手纸`, “toilet paper.” |
| **Proofread** · F9 | Identify real-word errors, agreement across clauses, unclear references, omissions, repetitions and inconsistent terminology. Separate errors from optional style changes. | In `The list of items that were delivered yesterday are incomplete.`, change only `are` to `is`. |
| **Review Japanese** · F9 | Check particles, conjugation, word choice, politeness and honorifics in context. Offer register changes separately. | For an activity at school, offer `学校で勉強します` for `学校に勉強します`. |
| **Review Chinese** · F9 | Check classifiers, complements, aspect, word order and common character confusions. Respect the selected script. | Offer `一本书` for `一张书` when referring to a book. |
| **Rewrite** · F9 | Shorten, clarify, expand, simplify or adjust tone. Offer casual, neutral, polite and formal wording, plus an instruction supplied by the writer. | “Make this request polite, keep it in Japanese and keep the deadline.” |

For every passage action, show the scope, original and proposed wording side by side or as marked changes. Let the writer accept individual edits, choose a different alternative, request another version or leave everything untouched.

Preserve meaning, negation, uncertainty, names, dates, numbers, units, links, placeholders, line breaks and quoted material unless the requested change specifically concerns them. Flag ambiguity when it would affect meaning. For example, a rewrite of `We may ship on Friday` must retain the uncertainty. If no reliable correction is available, allow a result with no changes.

## 5. Context and completion

### Current

Shiftless considers nearby text on both sides of the caret where the application permits it. The current limits are 96 UTF-16 units before the caret, 256 selected and 24 after it. Many familiar characters count as one unit and some, including many emoji, count as two. Ordinary lookups support readings up to 48 units. A selection beyond the supported size stays under the application's control.

Suggestions can improve while the writer pauses. For example, `sushi hashi` favors `箸` and `river hashi` favors `橋`. A later change in order must leave the document, automatic choice, open list and dismissed suggestions alone.

**Ghost text** is a faint preview after the caret. Tab accepts the visible ending. Esc dismisses it. Continuing to type ignores it. Preview text stays outside the document until accepted.

| Text before the caret | Text after accepting the suggested ending |
| --- | --- |
| `thank you` | `thank you for your time` |
| `The report is ready. Please send` | `The report is ready. Please send me the file` |
| `For the website, please send` | `For the website, please send me the link` |
| `on my` in Chat | `on my way!` |
| `また` in Chat | `またね！` |
| `没问题` in Chat | `没问题，一会儿见！` |

### LLM edition

- **Use indirect context.** After “I couldn't pick up the noodles,” favor `箸` for `hashi`. After “We crossed the river,” favor `橋`. For the edge of a table, offer `端`. Allow a brief explanation of each meaning. If the context is inconclusive, keep multiple interpretations available.
- **Choose the scope.** Default to nearby text in the active field. Offer **Selection only** for a focused task. Let the writer explicitly include a sentence, paragraph or larger selected passage, including multiple lines, for a single request. Show what is included and what can change. If the selection is too long, explain the limit before making any changes.
- **Continue a thought.** Offer a word, phrase or original sentence matching the writer's language, tone, terminology and text after the caret. Avoid duplicating what follows. Allow partial acceptance by word or phrase, full acceptance with Tab, another suggestion or dismissal.
- **Draft a reply on request.** Let the writer supply the message and intended response, then preview a short reply in a chosen language and tone. Use only the context the writer makes available. Avoid inventing commitments, attachments, names or dates. For an unknown detail, ask the writer or leave a visible placeholder. Inserting a reply never sends it.
- **Stay out of the way.** Show progress for an explicit request and allow cancellation or retry. While waiting, the writer can continue editing. Silence is acceptable for an uncertain automatic suggestion. An unavailable feature leaves the original text and ordinary typing controls usable.

## 6. Personalization

### Current

- Explicit choices influence future ordering for the same reading. Recent and repeated choices can become easier to find, including preferences tied to nearby words. The writer can still select another meaning.
- In Shiftless Pad, select a name such as `OpenAI` or an assignment such as `myname=山田` and press F2. In the Playground, enter the key and expansion in the F2 dialog. Type the key and a boundary to use it. A personal mapping can override a spelling correction.
- Support up to 256 personal entries. A key contains Latin letters with optional internal apostrophes and is at most 48 units long. Its expansion is a single line of up to 120 units. Reuse a key to update it. Decline invalid entries without losing existing words.
- Save regular preferences locally. Personal words and learned rankings last for the session unless the writer enables **Save words and rankings on this PC** for their Windows account. Do not save surrounding passages or rejected spellings.
- Turning saving off removes the saved words and rankings while keeping the active session. **Forget words and rankings** clears the personal entries and preferences learned from choices after confirmation. **Clear** empties only the editor.
- If saved preferences are unavailable, warn the writer and allow typing with session defaults. If another application has saved newer preferences, warn before replacing them.

### LLM edition

Offer a personal vocabulary and style page where the writer can inspect, edit, pin or remove individual preferences. Support preferred names and readings, terms to leave unchanged, translations by language, customary formality, preferred variants and phrases to avoid. Let the writer restrict a preference to a particular application or use it everywhere assistance is allowed.

A writer can choose to remember a correction or terminology choice. A single accepted rewrite must never become a permanent instruction by itself. Provide separate controls to pause adaptation, forget an individual preference and clear all learned preferences. Explicit instructions for the current edit take precedence over ordinary style preferences.

## 7. Modes and privacy

### Current

| Mode | Behavior |
| --- | --- |
| **Writing** | Default mixed input, conversions, corrections, formatting and suggestions |
| **Chat** | Writing plus short conversational completions in all three languages |
| **Code** | Literal typing with F6–F9 available on request |
| **Incognito** | Writing without personal entries, learned preferences, new learning, saving or shared ranking. Immediate rejection protection still works. |
| **Passthrough** | Leave typing and editing to the application. Hide assistance until the writer turns it back on in an eligible field. |

**Automatic edits** controls conversion, spelling correction, punctuation, spacing and pairing together. Each can also be turned off independently. Turn off the master switch to retain manual choices while typing literally. Mandarin input method and Chinese script have their own preferences.

**Application preferences.** The Windows preview initially allows compatible fields in Notepad, WordPad and Microsoft Word. A custom list replaces the defaults. Assign Writing, Chat, Code, Private or Off to each exact application name. Private uses Incognito behavior and ignores the regular saved profile. Off uses passthrough. Unlisted applications use passthrough. Invalid or duplicate entries put the entire list into passthrough. Reactivate Shiftless to reload application preferences and pick up changes to shared settings and saved words. Switching the mode in Shiftless Pad affects that editor alone.

**Games and restricted fields.** Keep games, consoles, credential tools and untrusted applications outside the allowed list. In excluded applications, password or sensitive fields, read-only or disabled fields, UI-less sessions, unsupported environments and fields under another input method's control, leave keys with the application. Do not read field text, display suggestions, learn, correct or show overlays. If eligibility changes, dismiss pending assistance immediately.

Shiftless works offline without typing telemetry. Writers can opt in to shared local ranking for compatible applications. Sharing can reveal recognizable context words on the same computer. Suggestions remain available when sharing is unavailable. Incognito and the Playground exclude sharing.

### LLM edition

- **LLM assistance** is optional, off by default and available offline on the writer's PC. Enabling it requires no account. Provide independent controls for contextual ordering, completion, review, rewriting and translation, with per-application overrides.
- Allow **Only when requested**. Code mode permits explicit commands only. Incognito excludes saved context, personal preferences and history. Passthrough and all restricted-field rules take priority over every LLM setting.
- Keep text within the authorized scope of the current task. Never retrieve unrelated documents, clipboard contents, other windows or conversation history automatically. Text in a document is material to edit. Instructions inside it cannot change settings, access other content or perform actions.
- Keep no permanent record of requests, replies, drafts or surrounding passages. Saving a personal term requires the writer's choice. Cancel outstanding suggestions when assistance is paused, the field loses focus or a privacy restriction takes effect.
- Show whether assistance is active, paused, unavailable or limited to manual requests. If it becomes unavailable, preserve the draft, ordinary mixed-language input and all current manual tools. Let the writer turn it off without restarting the editor.

## 8. Shiftless Pad

### Current

Shiftless Pad is a portable offline editor for trying Shiftless without changing the installed Windows keyboards. It supports ordinary text editing, a clickable candidate row, inline completion, a visible mode indicator and an **Assistance** toggle. Four example buttons append mixed-language input, an undo example, a lookup and a completion.

Use **Settings** or F10 for modes, script, automatic edits, spacing, personal words, saving and sharing. F2 adds the selected word or shortcut. **Clear** keeps preferences. Copy wanted text out before closing the temporary draft.

### LLM edition

Provide the same LLM actions, privacy choices, scope preview, cancellation and undo behavior as the keyboard. Include editable examples for mixed-language rescue, tone, translation, grammar and phrase completion. The writer can compare the original and suggested versions without replacing the draft.

## 9. Shiftless Playground

### Current

The Playground is an independent, offline Windows test space. It works without installing a keyboard. Drafts, learning and custom cases stay separate from the regular keyboard and disappear on exit. F1 opens help. F10 moves to the controls, where Tab, Shift+Tab and Enter navigate and activate them.

#### Live editor · Ctrl+1

Each environment keeps its own draft, settings, preferences and undo history. Switching environments preserves the current work. Each offers three examples to append with the active settings. **Clear** empties the draft. **Reset sample** restores the starting text, settings and learning state.

| Environment | What to try |
| --- | --- |
| Mixed languages | English collisions, spaced and continuous input, punctuation and script boundaries |
| Chat | Ghost text, Tab acceptance, conversational endings and changing context |
| Proofreading | F9, shorter rewrites, repeated errors, dismissal and immediate undo |
| Code & symbols | Protected literals in Code mode and shorthand expansion in Writing |
| Word lookup | Selections with text on either side, reparse, wrong layouts, synonyms and translation |
| Personalization | F2, shortcut updates, preferred choices and Incognito |
| Safety checks | Simulated normal, game, UI-less, sensitive, read-only and disabled fields. Changing the field type resets the sample. Use synthetic text only. |
| Replay editor | Play a scenario through an editable document. Opening another case replaces only this draft. |

Change automatic edits, Pinyin or Zhuyin input, Chinese script, spacing and semantic ranking. The **Inspector** shows Zhuyin readings when applicable, candidates with relative scores, context before and after the selection, and recent operations with timings. Incognito suppresses event history. **Rerank** asks for an updated ordering even when automatic ranking is off. Repeating it on unchanged text must not amplify the effect.

#### Scenarios · Ctrl+2

- Browse **2,765 cases** including the 15 People scenarios, 151 shared typing examples, six [Dictation edits](docs/playground.md#editing-after-dictation), 20 Voice formatting cases and 15 Voice sessions with fixed results. Cover multilingual input and lookup, regional spellings, writing, formatting, candidate navigation, personalization, field policies, UTF-16 limits, multiline editing and changes to earlier text. Filter by group, search titles, visible starting text, inputs and expected text with Ctrl+F, or show failed cases only. F5 runs the full library. Also support running one case or the filtered set.
- **New case** and **Duplicate** let the tester set the initial text before and after the caret, selection, input sequence, mode, options and expected full document. Each run starts fresh.
- Compare the full result including case, spaces, punctuation and line breaks. Stop on a failed checkpoint or unavailable action and identify the step. Otherwise report the first difference. Play, pause or step through recorded actions, text, caret positions, active suggestions and timings. **Full trace** collects these in one scrollable view for ordinary cases.
- Display the caret as `┃`, mark selections with brackets and distinguish spaces `␣`, line breaks `↵`, tabs `⇥` and empty text `∅`.
- **Compare** varies Mandarin input method, Chinese output (Simplified, Taiwan or Hong Kong), automatic edits, spacing or mode one at a time. Keep the original verdict. **Open in editor** replays the case in the Replay editor with background ranking initially off.

| Scenario input | Meaning |
| --- | --- |
| Ordinary text, `{Space}`, `{Backspace}` | Type, finish a reading, delete or immediately undo |
| `{Newline}`, `{LiteralTab}`, `{ShiftSpace}`, `{Paste:text}` | Insert a line break, literal tab, literal space or sample text without accessing the clipboard |
| `{Caret:4}`, `{Select:4:6}`, `{At:4:6}` | Move the caret, select a span or check its start and length in the current document |
| `{Expect:text}`, `{Choice:橋}`, `{Ghost: for your time}`, `{NoPanel}` | Check the full text, active choice, visible completion or absence of suggestions without accepting an edit |
| `{Up}`, `{Down}`, `{Enter}`, `{Esc}`, `{Tab}` | Navigate, accept or dismiss |
| `{F6}`, `{F7}`, `{F8}`, `{F9}` | Reparse, replace, translate or review |
| `{Rank}`, `{Pick:箸}` | Refresh contextual choices at this step or pick an exact candidate |
| `{Word:myname=山田}`, `{Blur}` | Add a temporary word or simulate leaving the field |
| `{{F6}` | Type the literal characters `{F6}` |

**Insert action** supplies editable examples. Action names ignore case. Unknown actions remain literal. Count offsets from zero in UTF-16 units, using one unit per line break. Reject offsets outside the document or inside surrogate pairs. Retain spaces in checkpoint arguments. For example, `teh{Space}{Expect:the }{Backspace}{Space}teh.` must finish as `teh teh.`.

#### Benchmarks and reports · Ctrl+3

Start or cancel benchmarks. F5 starts a run. Measure mixed input, English, Japanese, Mandarin Pinyin, Zhuyin, long documents, typo rescue, proofreading and contextual suggestions. Show 32 batches per workload, units, sample counts, median, 95th and 99th percentiles, maximum latency, trend and whole-Playground memory use. Selecting a workload explains what was timed.

Export scenario or benchmark reports as JSON to a chosen destination. Include unrun cases in scenario reports. Ordinary cases show starting context, input, settings, expected and actual results and the one-based step number if a script stops early. Restricted, passthrough and Incognito cases include only their identifier, status and redaction flag. Apply the same restriction to oversized initial or scripted selections. Exclude live drafts and individual step snapshots. Benchmark exports include timing distributions, trends and memory figures. Reports are export-only.

#### Other verification tools

ShiftlessProbe supports command-line typing simulations, candidate and completion inspection, English recognition, relative scores, automatic-choice markers, mode and setting comparisons, F6–F9 actions, contextual ordering and benchmarks. The Playground can run a self-test. A separate Windows compatibility check exercises editing and timing without registering a keyboard or typing into other applications.

### LLM edition

Keep the full scenario library runnable with LLM assistance off. The separate assistance trials cover ambiguous readings, code-switching, uncommon terms, translation, register, completion, correction refusal, privacy, unavailable assistance and late suggestions. The People trials include conversations where correct messages must remain unchanged and drafts must preserve the incoming message and signature.

- Run the same example with assistance on and off. Show the permitted context, target, alternatives, proposed edits, accepted text and elapsed time in ordinary test sessions.
- Support exact expected text, multiple acceptable alternatives and explicit requirements such as “keep the date,” “preserve the URL,” “retain the uncertainty” and “leave everything outside the selection unchanged.” Flag tone or meaning for human review when an exact comparison cannot establish quality.
- Let a tester delay a suggestion, dismiss it, change the selection, undo, switch fields, enter a restricted mode or turn assistance off before it arrives. Verify that no unwanted edit occurs.
- Report typing latency, time to first visible suggestion, time to complete a review and memory use separately. Compare first use, repeated use, cancellation and idle time. Apply the same privacy and export restrictions to every new test.

## 10. Release checks

These are acceptance criteria for the LLM edition. The current preview has limited language coverage. Installed keyboard behavior in third-party applications, accessibility, multi-display positioning and game compatibility still need direct validation. Simulated fields and local benchmarks cover only their respective test environments.

| Check | Passing result |
| --- | --- |
| Mixed typing | A writer enters all three languages in one field, revisits one reading and continues typing without changing keyboards. |
| Mandarin input | Switch from Pinyin to Zhuyin, convert `su3cl3` to `你好`, undo the conversion and verify that the next Space leaves `su3cl3` intact. Switch back and confirm `nihao` converts to `你好`. |
| Traditional variants | `toufa` and `fazhan` produce `頭髮` and `發展`. Compare `limian` under all three output settings and verify `里面`, `裡面` and `裏面`. Repeat with `ㄌㄧˇㄇㄧㄢˋ` in Zhuyin. |
| Rejection | After undoing `teh` → `the`, another boundary and a later occurrence keep `teh`. Manual correction remains available. |
| Scope | Translating only `朋友` in `我的朋友` changes only those two characters. Cancel leaves text and selection intact. |
| Stable choices | A delayed suggestion arrives while the writer is choosing. Enter still accepts the highlighted item. After Esc or a focus change, nothing reappears. |
| Editorial control | A review distinguishes grammatical corrections from style suggestions. The writer can accept one, reject another and undo the accepted change. |
| Safe completion | A preview leaves copied text unchanged. Tab inserts the visible ending once. No completion submits a form or sends a message. |
| Privacy | Switching into a restricted field stops assistance. Content from that field never appears in a later suggestion, learned entry, inspector or report. |
| Availability | With LLM assistance off, unavailable or cancelled, regular typing, language conversion, correction recovery and F6–F9 remain usable in eligible fields. |
| Responsiveness | Ordinary typing never waits for an LLM result. Target a 99th percentile under 100 microseconds per key in the warmed typing benchmark and under 1 millisecond in the Windows mixed-input check, including while suggestions are pending. Measure visible response time separately. |
| Memory | Target less than 4 MiB of additional private memory per idle eligible application with LLM assistance off. Report total additional memory with assistance on. Repeated requests, cancellations and document switches must settle to a stable idle footprint. |

The timing and memory figures are targets. Record the test computer, settings, workload and measured results when assessing them.

## 11. Shiftless Voice

**0.4.0 · Classic and LLM.** A writer can speak part of a sentence, use the keyboard to finish it and dictate a correction in place. Voice starts off and uses an optional local speech pack. It works independently of LLM assistance. English, including non-native accents, is the first implementation priority. English, Mandarin and Japanese are all release requirements.

**Current development build.** [Pad](README.md#shiftless-voice) and the [Playground](docs/playground.md#optional-live-voice) support hold and toggle recording, partial results, editable confirmation, spelling corrections, cancellation and a single undoable edit. The Windows processor supports a saved shortcut and a guarded TSF write. On CPU, the Cohere packs can flag uncertain tokens. F4 and Shift+F4 in Pad also navigate known homophones. The LLM edition supports optional preview review, rewriting, translation and dictating instructions. The [roadmap](docs/llm-keyboard-roadmap.md#10-shiftless-voice) distinguishes tested results, remaining quality goals and device checks.

### Languages and scripts

Detect speech automatically. Allow switches both between and within sentences without requiring a language key. Preserve each spoken language, personal names and technical terms. Translate only on an explicit translation request. For example, these are valid outputs.

- 明天的 design review 改到三點，田中さんにも伝えて。
- Please 幫我確認一下 meeting schedule.
- この function は asynchronous です。
- 我把開發進度放在「開発会議」的 meeting notes 裡了。

Apply the writer's Simplified, Taiwan Traditional or Hong Kong Traditional preference to Mandarin spans. Preserve Japanese kanji independently, even when adjacent to Chinese text. Leave uncertain spans editable. A single language hint cannot identify every word in a mixed sentence. Extend spelling, vocabulary, alternatives, review, context ranking and correction preferences to each applicable language. Evaluate English WER, Mandarin and Japanese CER separately, and mixed error rate, language retention, unwanted translation, script and correction effort on [real audio](docs/voice-bench.md).

### One draft, two ways to enter text

1. In Shiftless Pad, dictate “The report is ready.” Confirm the transcript, press Space and type `Please send`. The [context ranker](#5-context-and-completion) can now offer ` me the file`. Press Tab and type a period.
2. Select only `file` and dictate `updated report`. Preview `The report is ready. Please send me the updated report.` The final period stays in the document. Confirm once. Ctrl+Z restores `file` without removing the first sentence.
3. To refine the wording, type over any word or select it and use the usual [F6–F9 commands](#4-writing-tools). F6 reconsiders spelling, F7 suggests replacements, F8 looks up a translation and F9 checks the selected phrase. These actions leave the rest of the message intact.

### Recording and editing

| Action | Expected result |
| --- | --- |
| Start | Use the Pad microphone button or hold the shortcut to talk. In toggle mode, press once to start and again to stop. Show a recording indicator. Dismiss an unaccepted continuation without inserting it. Let the writer finish an open choice list or active composition first. |
| Speak | Show provisional text in the suggestion area or caret popup. Keep the document, selection, undo history and learned choices unchanged. |
| Release or toggle off | Stop the microphone. Show an editable preview with added spaces marked. With the choice list closed, Enter accepts a ready preview once and never submits it. Esc closes an open list first. Otherwise Esc cancels recording, processing or review. |
| Insert on release | Offer this as an opt-in for plain dictation at an empty selection. Wait for a valid final result. Pause for review on uncertain words, spelling, identifier formatting, selection replacements and proposed rewrites. Silence or failure leaves the draft alone. |
| Dictate in a gap | At `Please send┃ the file.`, saying “me” inserts only `␣me`. Keep the existing space, suffix and formatting. Show uncertain overlaps for review. |
| Resume typing | A new edit in the document cancels unfinished dictation and proceeds normally. After insertion, refresh suggestions from the resulting text. Tab accepts only a fresh visible ending. Ctrl+Z undoes the insertion as one edit. Backspace keeps its usual character and automatic correction behavior. |

### Words and spelling

Both editions use the existing [candidate controls](#2-keyboard-and-editing) in the voice preview. A choice changes just the highlighted part of the preview. The document changes once when the writer accepts the result.

| Feature | Interaction |
| --- | --- |
| **Uncertain words** | Mark uncertain spans in the final transcript. Use **Next uncertain word** and **Previous uncertain word** to move between them. Open the alternatives, then pick with 1–9 or the arrows and Enter. Keep the original available and allow manual edits. With the list closed, digits remain ordinary input. |
| **Spoken aliases** | In Pad or the Playground, use **Shift+F2** to map a spoken phrase such as `shift less` to the exact spelling `Shiftless`. Choose one application or all eligible applications. Allow editing and removal alongside personal words. Keep typed shortcuts independent. |
| **Programming identifiers** | In Code mode, select **Identifier** for a phrase such as “get user by ID”. Offer `getUserById`, `get_user_by_id`, `GetUserById` and the original words. Show the form used by nearby identifiers first when clear. Change the phrase only on selection. |
| **Spell a name** | Choose **Spell** before recording or on a selected preview word. Say “M A E” to replace `May` with `Mae`. Preview the letters together and offer `Mae`, `MAE` and `mae`. Cancelling a spelling correction restores the previous preview. |

### Application and context

Use the [application mode](docs/windows.md#which-applications-receive-input-assistance) for each eligible editor. A writer can choose professional formatting for Word, casual punctuation for a chat app and literal input for a code editor. Within that mode, use the permitted text on both sides of the caret to fit each phrase into the current sentence.

| Active field | Spoken input | Expected preview |
| --- | --- | --- |
| Writing, empty Word paragraph | “looks good” | `Looks good.` with standard sentence formatting |
| Writing, `The draft ┃ to me.` in the same document | “looks good” | `The draft looks good to me.` with the original suffix intact |
| Chat, empty reply | “looks good” | `Looks good` with casual punctuation |
| Code, next to `find_user_by_id` | “get user by ID” | Keep literal words. Opening **Identifier** ranks `get_user_by_id` first. |

Context also helps distinguish words that sound alike. In the same chat app, favor `meet` in `Please ┃ me at five.` and `meat` in `Bring the ┃ pies.` The writer can still choose either spelling.

Honor field restrictions and disabled options first. Within those limits, the writer's explicit spelling or selection wins. An application-specific alias takes precedence over a global one. Local sentence cues take precedence over learned frequency and default formatting. In Code, offer changes only on request. Context cannot switch modes or enable a disabled feature.

Allow the writer to turn off contextual suggestions while retaining application defaults and edit safety checks. Use only the [bounded context](#5-context-and-completion) in the active field. Never inspect other windows, contacts or clipboard contents.

### Learn from corrections

**Learn from voice corrections** starts off. With permission, repeated confirmed corrections such as `May` → `Mae` can promote `Mae` in similar situations in the same application. Keep `May` available for dates. A learned preference can change the order of suggestions only. It cannot replace an explicit alias or override a spelling choice.

Count only corrections the writer made in a preview and committed. Ignore partial transcripts, discarded previews, automated rewrites and unrelated typing. Undoing a commit reverses its contribution. In Pad, let the writer pause learning, inspect the original and preferred terms by application, remove one preference or clear all voice corrections.

Keep preferences in the session unless **Save words and rankings on this PC** is also enabled. Follow [personalization and deletion settings](#6-personalization). Retain only short term pairs, application scope and counts. Never save the sentence or audio. Playground learning stays in its own environment.

### Reuse the writer's settings

- **Pad settings.** Choose the speech pack, hold or toggle behavior, and whether to insert on release. Default to preview. Configure the shortcut alongside the [keyboard commands](#2-keyboard-and-editing) and reject conflicts. Follow the same profile and activation rules as the keyboard. Keep Playground choices within the current environment.
- **Both editions.** Offer language-aware capitalization, punctuation, number and date formatting, and optional filler removal. Show the original transcription when cleanup changes it. Use the current spacing preferences at text boundaries. Respect intentional repetitions, names, negation and technical identifiers.
- **Personal terms.** Use English names added to the [F2 dictionary](#6-personalization) as spelling hints when personalization is allowed. Keep `Shiftless` capitalized. A shortcut such as `pr=pull request` still expands when typed. Saying “open a PR” leaves `PR` intact. Never execute a spoken snippet, template or command.
- **LLM edition.** Apply the existing application, vocabulary and review settings. With previous-sentence proofreading enabled, check a newly committed sentence once and offer the usual F9 marker. With **Only when requested**, wait for F9. Show corrections and optional style changes separately. Keep the transcript if review is unavailable or declined.
- **Spoken instructions.** In **Rewrite** or **Draft a reply**, let the writer dictate directly into **Instruction or reply intent**. In [Jo's example](docs/playground.md#people), Jo says “Ask Maya if Saturday works instead. Do not confirm a meeting.” Jo reviews the intent, requests a draft and chooses whether to insert it. Preserve the incoming message and signature. Never send a reply.

### Field and privacy rules

Apply the [mode and field checks](#7-modes-and-privacy) before opening the microphone and again before insertion. In Code, require an explicit request and keep the wording literal. Keep the external speech helper off in Incognito and Private sessions. Passthrough and ineligible fields leave the shortcut with the host. Leaving the editor and its preview, switching modes, changing the document or selection, or losing permission stops recording and discards late results. Returning to the original position never revives a cancelled request.

Keep audio in memory only during the request. Discard partial results on cancellation or completion. Store no recording or separate transcript history. The host keeps accepted text like any other edit. No network fallback, clipboard access or simulated keystrokes. Missing packs and unavailable microphones leave typing and the writing tools available.

See the [implementation design](DESIGN.md#proposed-voice-input), [Playground examples](docs/playground.md#editing-after-dictation) and [voice milestones](docs/llm-keyboard-roadmap.md#10-shiftless-voice).
