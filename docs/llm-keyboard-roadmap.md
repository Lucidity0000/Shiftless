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

## Verification

Use the [Playground](playground.md) to compare assistance on and off with the same synthetic inputs. Check [release criteria](../spec.md#10-release-checks) and record results alongside the [performance measurements](performance.md).

The [People scenarios](playground.md#people) include everyday messages, changes of recipient, clean replies and follow-up questions in all three languages. Check the sender, time, signature and intended meaning when inspecting each draft.

For each automatic edit, verify that the writer can immediately restore the original input. For a delayed correction, move the caret or edit the target before the result arrives and confirm that Shiftless leaves the document unchanged.
