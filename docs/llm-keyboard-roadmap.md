# Shiftless LLM keyboard roadmap

Shiftless should help writers complete and correct English, Mandarin Chinese and Japanese in the same field. The first priority is to catch mistakes at natural typing boundaries while keeping the writer in control of committed text.

This checklist covers new features and improvements to existing ones. An unchecked item means the full behavior still needs implementation or verification across the relevant languages and editors.

### Implementation status

The checked behaviors have coverage in the local Windows build for the tested patterns. See the [typing guide](assistance.md), [boundary replay](../tests/boundary.cpp), [proofreading examples](../tests/proofread.cpp) and [measured results](performance.md). Language rules have limited coverage. Open items include broader style and language adaptation and verification across installed applications.

* **Scope.** Automatic paragraph review is opt-in and limited to the previous 96 UTF-16 units. Explicit paragraph requests support up to 4,096 units.
* **Editors.** Shiftless Pad and the Playground underline corrections. TSF uses a caret popup. The RichEdit tests cover grouped undo and the caret and formatting outside the changed range. Undo and formatting inside a group in third-party hosts need further checks.
* **Learning.** The session can reuse a repeated accepted ending, learn word combinations and preselect a frequently accepted rewrite style. These are in-memory preferences. The model weights stay unchanged.

## Recommended implementation order

| Priority | Work |
| --- | --- |
| **P0** | Context-aware word completion and correction |
| **P0** | Space and punctuation triggers |
| **P0** | Background proofreading of the previous sentence |
| **P0** | Contextual reconversion of Chinese and Japanese text |
| **P1** | Completion inside a word using both sides of the caret |
| **P1** | Next-sentence prediction |
| **P1** | Paragraph-level context |
| **P1** | Multilingual prediction |
| **P2** | Adaptive personalization |
| **P2** | Advanced configuration and performance optimization |

The [Shiftless Voice milestones](#10-shiftless-voice) cover optional multilingual dictation for Classic and LLM. The LLM edition adds assisted review, rewriting and reply drafts.

## 1. Context-aware autocomplete

- [x] Fill gaps inside a word using both sides of the caret. For example, insert only `ti` at `ques|ons` to form `questions`.
- [x] Complete a partially typed word using sentence context. Offer `tion` after `Can I ask you a ques` and `tions` after `If you have any ques`.
- [x] Detect a missing word and offer to insert it without replacing neighboring text.
- [x] Predict the next word.
- [x] Predict the next phrase.
- [x] Predict the next sentence.
- [x] Offer multiple completions ranked by confidence.
- [x] Use permitted paragraph context, including matching sentence openings within the active window.
- [x] Match the writer’s vocabulary, tone and language for supported preferences and completion patterns.

## 2. Automatic completion and correction triggers

The [keyboard specification](../spec.md#2-keyboard-and-editing) requires deliberate acceptance of generated edits. The separate trusted word option uses synchronous dictionary rules. It is off by default.

| Trigger | Proposed behavior |
| --- | --- |
| Typing | Update predictions as the writer types. |
| Pause | Generate a contextual suggestion if confidence is high enough. |
| Space | Optionally finish or correct the preceding word and preserve the intended space. |
| `,` `;` `:` | Check the preceding clause and predict a continuation. |
| `.` `!` `?` | Proofread the completed sentence and predict the next one. |
| `，` `、` `；` `：` | Check the preceding Chinese or Japanese clause and suggest a continuation without requiring a space. |
| `。` `！` `？` | Proofread the completed Chinese or Japanese sentence and predict the next one. |
| Enter | Review the completed paragraph in the background. Preserve the application’s normal Enter behavior, including submission. |
| Backspace | Immediately undo the most recent automatic correction and restore the original input. |

## 3. Context-aware autocorrection

- [x] Correct real words used in the wrong context, such as `Please meat me` → `Please meet me`.
- [x] Detect missing, duplicated and misplaced words.
- [x] Correct supported grammar, sentence structure and word-sense errors.
- [x] Correct capitalization, spacing and punctuation.
- [x] Repair accidentally joined or separated words.
- [x] Guard explicit spellings, names and recognized technical terms.
- [x] Reconsider earlier words when later context clarifies their meaning.

## 4. Previous-sentence proofreading

- [x] Start a background review after sentence-ending punctuation.
- [x] Let the writer type the next sentence while the review runs.
- [x] Use subsequent sentences within the permitted scope to reconsider earlier mistakes.
- [ ] Highlight suspected errors directly in the editor.
- [x] Show the original text alongside each proposed correction.
- [x] Let the writer accept individual corrections or the whole group.
- [x] Offer an opt-in setting for trusted, high-confidence automatic corrections. Keep generated sentence rewrites in preview by default.
- [ ] Undo an entire accepted group in one action.
- [x] Remember rejected corrections for the session and suppress repeat suggestions for the same text.

## 5. Mandarin Chinese

- [x] Use context to rank Pinyin and Zhuyin conversions while respecting explicit tones.
- [x] Predict incomplete Pinyin and Zhuyin sequences.
- [x] Resolve homophones using sentence meaning.
- [x] Offer to reconvert previously committed Chinese characters when later words clarify the intended reading.
- [x] Correct classifiers, particles and word order, such as `我買了一張書。` → `我買了一本書。`.
- [x] Predict continuations without requiring spaces.
- [x] Respect Simplified Chinese, Traditional Chinese (Taiwan) and Traditional Chinese (Hong Kong) preferences.
- [x] Recognize directly typed full-width punctuation as a conversion boundary, including `nihao，` → `你好，`.

## 6. Japanese

- [x] Use context to rank romaji, kana and kanji conversions.
- [x] Predict incomplete readings.
- [x] Resolve kanji homophones using sentence meaning.
- [x] Offer to reconvert previously committed kanji when later context changes the likely interpretation.
- [x] Correct particles, conjugations and verb endings, such as `学校に勉強します。` → `学校で勉強します。`.
- [x] Offer optional style edits for supported changes in politeness and formality.
- [x] Improve natural phrase and sentence completions, especially after `、`.
- [x] Recognize directly typed Japanese punctuation as a conversion boundary, including `konnichiwa、` → `こんにちは、`.

## 7. Multilingual prediction

- [x] Account for language changes and embedded product names in the latest clause.
- [x] Preserve English names and technical terms inside Chinese or Japanese text.
- [ ] Correct accidental input in the wrong language or keyboard layout.
- [x] Use the latest clause and explicit language cues to choose the next prediction language.
- [x] Normalize spacing and punctuation at language boundaries.

## 8. Personalization and controls

- [x] Learn from frequently accepted completions when learning is enabled.
- [x] Adapt to recurring words and accepted rewrite styles while respecting private modes.
- [x] Let writers set prediction length and confidence thresholds.
- [x] Provide separate switches for automatic correction and autocomplete.
- [x] Configure Space and punctuation behavior independently.
- [x] Give previous-sentence proofreading its own switch.
- [x] Support per-application preferences.
- [x] Provide a shortcut to suppress predictions temporarily.

## 9. Performance and reliability

- [x] Reduce prediction latency and avoid unnecessary model calls.
- [x] Adapt inference timing to typing speed.
- [ ] Cancel obsolete predictions immediately when text, selection, focus or permissions change.
- [ ] Prevent suggestions from duplicating or overwriting existing text.
- [ ] Preserve formatting and caret position when correcting an earlier passage.
- [x] Keep inference offline and preserve restricted-field protections.
- [x] Benchmark accuracy, false corrections, latency and keystrokes saved in all three languages.

## 10. Shiftless Voice

Follow the [voice specification](../spec.md#11-shiftless-voice) and [host integration design](../DESIGN.md#proposed-voice-input). English, Mandarin Chinese, Japanese and mixed-language speech are core 0.4.0 requirements. English is the first usability priority. Preserve original languages and technical terms through formatting and editing. Translation requires an explicit request.

### P0 · Dictate into Shiftless Pad

- [x] Cover the keyboard side of dictation with six [Dictation edits](playground.md#editing-after-dictation) in both editions. Verify fixed transcripts in the reference buffer and native RichEdit control.
- [x] Implement [separate pack archives](voice-models.md), a native speech helper, concurrent WinMM capture and local decoding, hold and toggle, cancellation, editable previews and one RichEdit undo group. Test partial, duplicate, late and failed results in the hidden Pad.
- [x] Compare Cohere Transcribe 2 and Nano, Qwen3-ASR 1.7B and 0.6B, SenseVoice Small, Whisper Large v3 Turbo and the English Parakeet V2 baseline on [small public and synthetic sets](performance.md#shiftless-voice). Select a provisional developer pack.
- [x] Exercise capture with a simulated WinMM driver, including a partial trailing buffer, a stalled or disconnected device, revocation during startup, recording and stopping, recovery and the duration cap. Compare real accented English, conversation and spontaneous Mandarin–English speech in the [extended audio benchmark](performance.md#spontaneous-speech-and-accented-english).
- [ ] Verify microphone startup, visible latency, physical disconnect, operating system permission changes and recovery with a consenting speaker. Expand the evaluation with spontaneous Japanese switches and independent technical dictation.
- [x] Replay 15 Voice sessions in the Playground, including partial and duplicate results, cancellation and stale replies. Keep 1–2,750 unchanged.

### P1 · Alternate between speech and keys

- [x] Replay 20 [Voice formatting](playground.md#editing-after-dictation) cases in the reference buffer and RichEdit. Preserve the first 2,730 IDs. Include the four mixed-language examples, Simplified, Taiwan, Hong Kong, Japanese kanji, F2 spelling, Tab and manual review.
- [x] Navigate known homophones in Pad with F4 and Shift+F4. Recompute positions after an edit and offer numbered choices. Test local ranking for meet/meat, 權利/權力, 权利/权力 and 橋/箸 without automatic replacement.
- [x] Apply region-aware formatting to likely Mandarin spans without requiring a language tag. Protect Japanese titles and names in mixed input. Run the multilingual packs on common natural speech samples.
- [ ] Improve natural switching, conversational English and technical vocabulary. Check selected languages and scripts by human review, including regional variants and Japanese names that share Han characters.

- [x] Add live capture to the Playground and [TSF processor](windows.md#optional-voice-typing), configurable hold/toggle, an editable preview, selection checks and opt-in insertion for plain dictation. Verify the return to keyboard tools and completion in the Playground. Exercise the hidden TSF store through the fixture helper.
- [x] Discard stale and duplicate results after changes to the document, selection, editor, active application, preview revision or permission state in the automated hosts. Check that an edit and its reversal cannot restore an old request.
- [ ] Verify original styles, caret and undo grouping in compatible installed editors. Undo subsequent typing separately from the dictated insertion. Test Code, Private, passthrough and unlisted applications.

#### Voice controls in both editions

Pad and Playground expose the following controls. TSF reads the saved per-edition settings and uses a separate preview. The checks cover the source builds and test fixtures. Installed editors and live recognition still require the checks above.

Use fixed recognition results to test the [preview rules](../DESIGN.md#resolving-a-voice-preview) independently of microphone quality. Then repeat with live speech. Keep these checks separate from the existing six post-insertion replays.

- [x] **B · Uncertain words.** Collect competing decoder tokens on the CPU Cohere path, validate offsets, offer numbered choices and navigate both ways. Drop hints overlapping a manual edit. Retain manual alternatives for packs without usable scores.
- [x] **C · Spoken aliases.** Add, scope and remove literal aliases with Shift+F2. Test local priority, fallback and isolation from typed snippets.
- [x] **E · Programming identifiers.** Rank camelCase, snake_case and PascalCase by nearby examples. Keep literal text until the user explicitly chooses.
- [x] **G · Spelling mode.** Dictate letters or spell a preview selection. Cancel a second request without losing the first preview.
- [x] **H · Application and context.** Exercise Writing, Chat and Code, regional spelling, context on and off, and local ranking of homophones. Enforce restricted-field rules.
- [x] **J · Adaptive recognition.** Verify opt-in local ranking, scoped recovery after restart, undo, deletion, session-only use and isolated Playground preferences. Adapt choices without updating model weights.

### P2 · Use the existing LLM writing tools

- [x] Let Pad dictate directly into the Rewrite or Draft a reply instruction field. Keep generation and insertion separate. Verify the document stays unchanged during instruction capture. Exercise existing post-commit proofreading in Pad.
- [x] Add optional proofreading, rewriting and explicit translation of a voice preview. Check script changes, negation, identifiers and protected words. Applying a suggestion changes only the draft preview.

- [x] Compare manual F9 and automatic previous-sentence review on the [Maya and Grace trials](playground.md#people). Offer an explicit weekday self-correction as an optional edit.
- [x] Use a fixed spoken intent for Jo’s Saturday request. Verify the local model proposes a question without making a commitment, preserves the incoming message and signature and allows one undo.
- [ ] Measure time to a correct final message, unintended translations and manual corrections with real writers in all three languages. Validate assistance quality beyond the fixed scenarios.

### Voice acceptance targets

Use the same consented multilingual clips for each eligible local model. Include varied accents, short commands spoken as text, technical names and self-corrections. Score the transcript before optional cleanup. Compare time to a correct final message against keyboard-only entry, including manual corrections in both runs.

| Measure | Proposed target or check |
| --- | --- |
| English word error rate | At most 5% on clean speech and 10% on conversational speech. Report names, numbers and negation errors separately. |
| Mandarin, Japanese and mixed speech | [Provisional evaluation goals](performance.md#spontaneous-speech-and-accented-english) are ≤10% Mandarin CER, ≤5% Japanese CER, ≤15% spontaneous Mandarin–English MER, ≥90% retention per language, ≥95% correct marked spellings and zero flagged translations. Validate them on independent recordings. Measure manual effort and time separately. |
| Interactive latency | On a warm model, target a first visible partial within 500 ms of speech onset. From stop to final transcript, target a median of 500 ms or less and p95 of 1.5 s or less. Time optional rewriting separately. |
| Keyboard responsiveness | Repeat the [typing latency checks](../spec.md#10-release-checks) while the helper is busy. Report CPU and GPU runs, cold start, peak memory and idle use after unloading. |
| Privacy and recovery | No audio or live transcript in logs, traces or exports. Run the existing typing suite with voice disabled. Test microphone loss, helper failure and cancellation during recognition. |

## Verification

Use the [Playground](playground.md) to compare assistance on and off with the same synthetic inputs. Check [release criteria](../spec.md#10-release-checks) and record results alongside the [performance measurements](performance.md).

The [People scenarios](playground.md#people) include everyday messages, changes of recipient, clean replies and follow-up questions in all three languages. Check the sender, time, signature and intended meaning when inspecting each draft.

For each automatic edit, verify that the writer can immediately restore the original input. For a delayed correction, move the caret or edit the target before the result arrives and confirm that Shiftless leaves the document unchanged.
