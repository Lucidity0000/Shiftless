# How Shiftless decides what to type

## Build editions

The CMake option `SHIFTLESS_WITH_LLM` selects the edition at compile time. Both share the typing engine, embedded dictionaries, small INT8 ranker and Windows allowlist. Classic leaves the generation client, editorial code, writing dialogs and trials out of the link. Its session and background ranking requests have no fields for style storage or generative options. Each edition uses its own encrypted settings file and pipe name for the optional INT8 worker. The keyboard DLLs implement the same Windows profile and are alternatives for registration.

## Optional local assistance in the LLM edition

The [local model settings](win/models.cpp) select the packaged compact helpers, Qwen, automatic routing or built-in tools only. Both automatic ranking and explicit writing requests snapshot that choice. [The launcher](win/local.cpp) attaches a Windows job object with the requested CPU ceiling before starting a helper. Qwen receives the smaller of the action limit and the configured token limit. A helper that cannot run under that policy contributes no proposal.

The synchronous engine owns every automatic edit. With automatic assistance enabled, the [ranker](src/ranker.cpp) normally waits 12 ms for unresolved readings and phrase boundaries, 100 ms for a three-letter English prefix and 60 ms for a longer word in progress. If typing cancels active inference, new requests wait 120 ms until 400 ms have passed without another interruption. Qwen-only installations retain a 480 ms pause for readings and phrases. Missing model files skip these waits. A generated ordering can only promote a supplied candidate. The session freezes its automatic choice, rejects stale generations and declines changes to an open or dismissed list. Code mode skips background work.

The [writing tools](win/desk.cpp) capture an eligible selection and a host bookmark. [Scope preparation](src/assist.cpp) removes unauthorized surroundings, applies size limits and filters vocabulary by application. One replaceable job and result slot belong to each active engine. An epoch invalidates a superseded result even if the writer returns to the same characters. An early rule preview can be accepted while inference runs. Later alternatives append without rebuilding the selected corrections.

Before queuing a ranking request, the session checks borrowed text against the INT8 model's candidate and phrase tables and the enabled assistance rules. The ranker starts its thread on the first useful request. For explicit reviews, a single rule pass produces grammar and concision alternatives. The engine can publish an early snapshot while generation extends the same result.

Automatic predictions use only the current line. They take up to 48 UTF-16 units before the active reading, the reading itself and up to 24 following units. Paragraph context extends the prefix within the 96-unit left window. The full bounded editor snapshot still guards the response. Only an existing preview can survive one matching keystroke or an explicit partial acceptance. The session verifies the prior caret position and a stamp of the remaining context, including the text on the right. Right Arrow takes a word only at a verified document end. The untyped suffix remains available for Tab without running a new model. Blur, changed context, a different selection or a dismissed preview invalidates this path.

[Boundary review](src/boundary.cpp) uses a second, lazily started engine. A local grammar pass checks the completed text up to the latest permitted Space, punctuation or paragraph break. Only the target goes to this worker. The host checks the position, selection, right context and retained prefix before extending a marker over subsequent typing. No automatic review job can write. F9 transfers a verified marker into the regular comparison window. Applying a selected group trims the unchanged edges and preserves the distance to the caret. RichEdit draws dotted lines without applying character formats. TSF shows the first change in the existing popup and checks the host again on Apply.

[Incomplete readings](src/readings.cpp) enter the manual list below any pinned automatic choice. English word gaps require a unique dictionary match between two lowercase fragments. The separately enabled trusted word rule checks the live raw spelling against a short list of contextual cues. It runs before an ordinary boundary and uses the existing reversible commit record. The model never supplies that spelling.

The [phrase index](src/model.cpp) builds a table of intermediate stops at compile time. Last-character buckets narrow the search. Full case-folded comparisons check the stem and already typed part. A later match can recover the untyped portion of an expression after a caret move. When several endings fit the typed part, the small context model scores the original topic and the worker verifies the predicted ending against the typed part.

The [continuation checks](src/continuation.cpp) compare proposals with the following text on the client. Before existing prose, an automatic phrase must overlap it at a boundary. An unspaced kana or Han join needs at least two matching units. A unique matching alternative can fill a gap if the highest-ranked ending does not fit. Existing punctuation takes precedence. No part of the following text belongs to the replacement range. Word suffixes have a separate spelling and repetition check. Insertion previews use a visible space marker at either edge when needed.

On inline acceptance the session can store three in-memory fingerprints covering the before and after snapshots and the exact proposed ending at that anchor. The host must confirm the expected result before a return to the starting snapshot counts as undo. That mutes the proposal in the existing session-only rejection filter. Blur clears the pending undo check. When adaptation is allowed, the session also holds up to 32 accepted endings keyed by a fingerprint of the current line. A repeat acceptance can bypass inference on the same prefix. The profile codec never saves these endings. Explicit requests stay available. RichEdit and TSF collapse a passage insertion to the end of the verified selection so the original styled runs stay intact.

For partial English words the editor follows a single compressed dictionary path and defers inference until a pause. The compact helper scores tokens that match the typed prefix in context. At three letters the first token must extend the spelling, carry at least 90% of the compatible token mass and have projected probability of at least 0.001. The suffix needs at least two letters. For longer prefixes the decoder can consume a shorter piece and constrain the next token with the remaining letters. The host checks the finished word in its dictionary before showing a suffix. Explicit requests snapshot possible suffixes with a bounded dictionary walk. The host checks for newly formed terms the writer marked to avoid, including matches across the insertion. These checks honor application scope and Incognito.

The [local runner](win/local.cpp) starts a one-request CPU helper in a Windows job. Each helper accepts a single bounded anonymous mapping and maps quantized weights directly. The text service never links a model runtime. Neither helper has a tool interface. The editor treats output solely as proposed text.

The [typing helper](tools/inference/typing.h) runs a causal language model directly on the permitted prefix. The host selects MiniMind for a Chinese ending without kana in the current sentence, otherwise LLM-jp. It normalizes Mandarin lookup text to Simplified and restores regional spelling for display. Character-based language detection can misclassify mixed scripts. A first plain explicit completion can take this path for a short target, including a gap with a suitable right boundary. The compact continuation helper receives only the prefix. Candidate ordering can use both sides. Other explicit tools use Qwen.

The [packer](tools/inference/pack_typing.mjs) builds read-only tokenizer tables and symmetric per-row INT8 matrices. The [decoder](tools/inference/typing_decoder.h) uses dynamic INT8 activations, AVX2 dot products, up to six CPU threads and batches of up to eight prompt tokens. It allocates attention state for the prompt and output budget, capped at 32 positions. It keeps the latest tokens when the input exceeds that window. The last layer needs keys and values for every position but only the final query and hidden state for prediction.

The tokenizer indexes contiguous output blocks by script while validating the vocabulary. English and Japanese generation score the corresponding blocks, including shared byte and stop tokens. Mandarin retains the full smaller vocabulary. Each thread accumulates a running maximum and softmax mass. The combined confidence helps decide when to stop. It estimates probability within the projected vocabulary and cannot establish factual correctness. Short previews use budgets of seven English tokens, six Japanese tokens or ten Mandarin tokens, with an extra boundary check for English. Ordering follows the highest-scoring token among surviving candidates until a single candidate remains. An unresolved prefix tie receives no bonus.

For longer requests, ShiftlessInference uses up to 12 threads for the Qwen prompt and eight for generation, capped at half the logical processors with a minimum of one.

During model setup, the [prefix compiler](tools/inference/compile_prefixes.cpp) evaluates the fixed instructions for the 14 actions and the extra reading-list variant. The helper embeds their token IDs and FP16 attention state as a read-only resource. For each request it tokenizes the full prompt, restores a state only on an exact token-prefix match and evaluates the remaining input. A mismatch processes the full prompt. All document text, candidate lists, preferences and writer instructions are evaluated in a fresh process. No request can update the resource. The helper exits after completion or cancellation.

The [b6800 patch](tools/inference/b6800.patch) applies only to build-local copies for this single-sequence CPU helper. The tokenizer uses an open-addressed table of token IDs. Qwen merge number `i` yields token `256+i`. The loader validates every merge and stores the split offset so a different split of the same text cannot match. Output pieces are decoded on demand through the caller-buffer API. The decoder uses one logical prompt batch with at most 64 tokens per physical batch. It reserves one row of logits and takes the first maximum directly. Revisiting the model, device backend, number of sequences or sampling strategy requires checking these assumptions and rebuilding the prefix resource. See [model setup and limits](docs/assistance.md).

The [edit comparison](src/changes.cpp) walks word and UTF-16 boundaries with a bounded lookahead. Larger changes stay grouped. A partial selection of corrections goes through the same preservation checks as a whole proposal. RichEdit and TSF validate the snapshot again before writing once. Host policy, edits, selection changes and loss of focus invalidate pending requests.

A Windows keyboard profile activates one engine for English, Japanese and Mandarin. Each candidate describes **which span to replace**, **what to insert** and **whether a boundary may commit it**. Automatic edits are conservative because an English word, a name and a valid Pinyin reading can be spelled identically.

## A typical decision

1. Type `I think women`. The literal is valid English. Shiftless can offer 我们, but a space alone keeps `women `.
2. Add `keyi`. The [phrase decoder](src/lattice.cpp) can join a Chinese pronoun and modal across that space. The English prefix has no reason to move. The replacement span covers `women keyi`.
3. Type a period. The winning path qualifies for an automatic commit. The [session](src/session.cpp) emits a single replacement with Chinese punctuation. The document now reads `I think 我们可以。`.
4. Press Backspace immediately. A matching undo anchor restores `women keyi`. The session remembers the rejection. Another period keeps the literal reading. F6 remains available.
5. In `women are beautiful` the English path wins. The same keystrokes can have different interpretations without changing a language setting.

## Execution path

```text
Native TSF processor                        RichEdit pad
    host, focus and field checks               selection checks
                     \                        /
                      bounded UTF-16 snapshot
                                |
       literal English, spelling, special commands, grammar
           romaji → kana → Japanese     Pinyin → Chinese
                                |
          incremental search over compatible reading spans
                                |
          personal scores, script mapping and commit rules
                     /                         \
         candidate list and ghost           one pending job
                     |                     local INT8 inference
                     |                            |
                     +---- matching generation only
                     |
               host range edit
                     |
           undo anchor and feedback
```

A host supplies borrowed text views and an event. The result either passes the event through, consumes a UI action, replaces a bounded range or steps over a closing delimiter. Hosts own their documents. The background model has no editing interface.

| Limit | Reason |
| --- | --- |
| 96 units before and 24 after the caret | Fixed context cost on long documents |
| 256 UTF-16 units selected | Larger selections stay with the application |
| 48 units in a phonetic reading, up to six typed tokens in normal search | Bounds retroactive changes |
| Eight paths per column and up to 27 choices in pages of nine | Number keys address the open page. The compact ranking helper receives at most nine choices. |
| One pending ranking job and one result | A newer context supersedes older work |
| 128 preference slots, 32 recent context slots, 256 personal entries | Limits per-session growth |
| 8,192 rejection bits per history | Two positions per rejected spelling, with no eviction during the session |

## Reading and ranking

[Context cues](src/senses.h) rank ambiguous Japanese and Mandarin words using nearby text. The Zhuyin path can only promote a candidate that matches the supplied tones. Explicit F6 rescue can explore a pronunciation substitution and a bounded two-edit English dictionary walk. Neither search authorizes automatic replacement. The five subject glossaries and multilingual emoji names live in [words.h](src/words.h).

[The first decode pass](src/decode.cpp) recognizes mathematical shorthand, snippets, reviewed corrections and commands. It examines the immediate span, checks English membership, then retrieves Japanese and Chinese alternatives. Mixed case, known collisions, names, surrounding Latin characters, identifiers, URLs, paths, numbers and common command forms restrict automatic edits. These heuristics cannot determine the purpose of every text field. Code mode leaves automatic edits disabled.

**English.** A membership set protects 117,493 spellings from CMUdict. A compact [deletion index and radix trie](src/english.cpp) support insertion, deletion, substitution, adjacent transposition and prefix completion. Single-deletion hashes narrow the search. The scorer verifies complete edits, rewards neighboring QWERTY keys and caps traversal. Russian QWERTY, Japanese kana keyboard and one-key hand offsets supply rescue suggestions. Only reviewed mistakes such as `teh` receive automatic spelling correction. Explicit personal names and aliases can override the ordinary proposal.

**Japanese.** The [lexicon](src/lexicon.cpp) handles doubled consonants, syllabic n, contracted sounds, alternate spellings and kana conversion. Readings yield dictionary candidates, hiragana and katakana. The [morphology table](src/morphology.h) adds particles, nouns, verb stems, adjective stems and permissible endings. A stem cannot end a complete path. For example, `tabemasen` combines 食べ and ません. The productive stem set is small.

**Mandarin.** Pinyin supports untoned syllables, apostrophe separators and `v` for ü. Multi-syllable words, short grammatical entries and common spaced forms compete in the search. Pronoun, time, motion and destination transitions provide evidence for `women jintian qu beijing`. The alternative Taiwan Standard layout accepts Zhuyin keys and Bopomofo, with optional tone constraints. Either layout can produce Simplified, Traditional (Taiwan) or Traditional (Hong Kong) output.

The [Traditional dictionary builder](tools/traditional.mjs) compiles [McBopomofo readings and counts](https://github.com/openvanilla/McBopomofo/tree/be42b296b2c1b1b88af8d5cc16592ea4b02a35c7/Source/Data). Its Pinyin index points to the same Traditional word records as its tone-aware Zhuyin index. Alternatives such as 發 and 髮 have distinct rankings. The [phrase tables](tools/chinese.mjs) adapt [OpenCC](https://github.com/BYVoid/OpenCC/tree/85cd9bb77114a9457f16e9cfddc2cb2cce7d96d9/data/dictionary) for reconversion, script fallback and regional spelling. Matching can include adjacent characters while replacing only the chosen span.

**Phrase search.** The single-reading lexicon retains a bounded fallback segmentation for less common words. The incremental beam combines literal words, selected English terms within mixed tokens, dictionary entries and a reverse trie of reviewed words and morphology. Each step stores a dictionary offset or table index, parent, start, length, language, grammatical tag and integer score. Its score adds the local weight, a part-of-speech bigram and selected trigram rewards to the preceding path. Language transitions carry a small cost. A space can act as an internal syllable boundary. Double spaces and technical boundaries isolate earlier input.

The engine caches the common reading prefix for the same lexicon and preceding grammatical class. An append extends the last column. Backspacing or changing a suffix reuses the unchanged columns. Only finalist paths become strings. Longer spans must be supported by word coverage and compatible transitions. English collisions, short forms, isolated particles, untrusted splits, ambiguous inflections, explicit commands and rejected words restrict automatic conversion. These integer weights and gates are tuned against regression examples. They are not calibrated probabilities.

## Editing, review and learning

Each edition learns recurring combinations in a session-only cache of up to 64 prefix fingerprints and following words. The English path checks that a single space was appended at the same position and learns lowercase dictionary words after two preceding words. The CJK path observes a confirmed Chinese or Japanese conversion after two to four Han or kana characters. A matching entry needs two observations before it can supply a Tab preview. The cache excludes code and private modes. Copies used for TSF preflight cannot update the active session.

The encrypted [profile](win/settings.cpp) stores the automatic edit switches and four distinct function keys even when saving personal data is off. Readers accept earlier profiles and default the new controls. The [dictionary manager](win/manage.cpp) stages edits and imports in a session copy. A TSV export is a deliberate, unencrypted copy of the list. Snippets expand their date, time and caret placeholders in the candidate preview. Immediate Backspace can restore a caret-positioned expansion when the changed span fits within the verified left and right windows.

[Session](src/session.cpp) keeps the original reading, committed output, punctuation, position and neighboring fingerprints for the last reversible edit. A changed selection, position, right context or nearby left context invalidates that anchor. Immediate Backspace and an observed host undo both suppress another automatic edit for that normalized spelling. The rejection filter can suppress an unrelated automatic edit on a hash collision. Explicit commands still work.

- F6 tries the last matching conversion, a selection, or the reading near the caret. It preserves the original as a choice. F7 and F8 use a curated three-language glossary. F9 runs [explicit review](src/writing.cpp) with agreement, articles, repetitions, common replacement errors and shorter rewrites. Suggestions never apply themselves.
- Width and punctuation follow the proposed language and nearby script. The engine can pair delimiters, surround a selection, skip a matching closer and remove a freshly created empty pair. Spacing assists at English and CJK boundaries. Code expressions, decimals, contractions and quotation style still have ambiguous cases.
- Explicit choices update bounded frequency and recency counters. One or two preceding Latin words or CJK characters form short-lived contextual preferences. Their scores decay over 16 subsequent choices. The session holds fingerprints for these contexts. Personal entries are sorted and shared between trial sessions until changed.
- [Settings](win/settings.cpp) uses [Windows DPAPI](https://learn.microsoft.com/en-us/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata) for a local user profile. Regular option changes save flags. Enabling persistence also saves explicit entries, preference fingerprints, counts and recency. Rejections and predecessor features remain in memory. The file is capped at 128 KiB. A lock and ciphertext snapshot prevent silently replacing a concurrently changed profile. Conflicting edits are not merged. The profile is read on activation, and preferences can be saved on settings changes or shutdown. The keystroke path performs no settings I/O.
- Incognito ignores the regular history and disables persistence and shared ranking. Its temporary rejection filter still honors undo. The active host always sees its own document. Privacy settings in Shiftless cannot prevent an editor from storing text.

## Background suggestions

A one-slot [ranker](src/ranker.cpp) accepts the most recent bounded request. The [quantized context model](docs/model.md) can boost existing candidates or supply an approved ending. A local thread runs inference by default. An optional adjacent worker uses a local named pipe and numeric context features. A stalled or missing worker falls back locally. A generation check discards stale results. Navigation freezes the menu and automatic candidates stay pinned. The model cannot commit a change. Tab accepts a ghost only while it is current.

## Dictionaries and Windows integration

[The pack builder](tools/lexicon.mjs) compiles [CMUdict](https://github.com/cmusphinx/cmudict), [Mozc data](https://github.com/google/mozc/tree/master/src/data/dictionary_oss) and [Pinyin Pro data](https://github.com/chinese-data/pinyin-pro-data). The 4,858,670-byte pack uses a 65,537-offset directory, single-byte reading symbols and UTF-16LE output. It includes 105,000 Japanese outputs across 76,408 readings and 95,000 Chinese outputs across 72,658 readings. The [English index](tools/english.mjs) adds 4,466,555 bytes and reuses the original strings with 24-bit offsets. Clients access both as read-only resources. No startup pass allocates an object for each word. See [notices](data/NOTICES.txt).

The [Windows processor](win/processor.cpp) implements `ITfTextInputProcessorEx`, key, edit, thread and composition sinks, plus a TSF UI element. It checks activation flags, focus, keyboard compartments, host ownership and input scopes before extracting the selection and surrounding ranges. An absent input scope is permitted only on recognized native Edit or RichEdit controls without password or read-only styles. An application that misreports a field can defeat those checks.

`OnTestKeyDown` uses a read-only [edit session](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfcontext-requesteditsession) with trial state. `OnKeyDown` revalidates the document under a write lock before changing text. English letters generally go directly to the host. A qualifying Latin reading can acquire an ongoing composition. If the host declines a longer composition, the service retains an accepted character and continues at word boundaries. Successful writes consume the event even if cursor placement fails. `OnEndEdit` observes the new snapshot. A short-lived timer polls the ranker and requests a fresh read lock before updating the popup. Host cancellation, context loss and passthrough discard pending UI state.

The [Windows guide](docs/windows.md) describes deployment, per-app profiles and the remaining installed-host checks. See [performance](docs/performance.md) for measured costs and coverage.
