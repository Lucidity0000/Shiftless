# Performance and verification

The older timing measurements predate the rename from Mori to Shiftless. The commands use the current executable names.

## Playground scenario coverage

Both editions passed all **2,765 scenarios** across **61 groups**. The first 2,750 report IDs are unchanged, including all 2,730 pre-Voice cases. Two of the original guided demonstrations repeat shared typing fixtures, leaving 2,763 distinct combinations of starting document, actions, settings and field policy. The [catalog test](../tests/play_cases.cpp) compares parsed actions and ignores read-only checkpoints, so adding an assertion or spelling a space as `{Space}` cannot inflate the count.

| New cases | Coverage |
| ---: | --- |
| [670](../playground/mandarin_cases.h) | Pinyin, Taiwan Standard keys, phonetic symbols, tone errors, Traditional spellings and conversion in both directions |
| [620](../playground/japanese_cases.h) | Romaji, conjugation, script changes, kana, text width, symbols and paired punctuation |
| [626](../playground/writing_cases.h) | Corrections, proofreading, layout recovery, synonyms and multilingual lookup |
| [529](../playground/interaction_cases.h) | Completions, menu navigation, vocabulary, field policies, technical text, modes and UTF-16 limits |
| [44](../playground/editing_cases.h) | Editing earlier text, changing context, pasting, moving between lines, checking suggestions and tracking the caret through edits |
| [6](playground.md#editing-after-dictation) | Fixed English transcripts with keyboard completion, selection replacement, spacing, shortcuts, synonyms and review |
| [20](../playground/editing_cases.h) | Fixed multilingual results through voice formatting, script choice, mode, context, spelling, vocabulary and further edits |
| [15](playground.md#editing-after-dictation) | Voice sessions with partial results, preview edits, cancellation, stale and duplicate results and keyboard handoff |

The [native RichEdit test](../tests/play_live.cpp) replayed **22,221 steps** in each edition. In ordinary fields it compares the document, caret, selection and suggestion preview after each action against the reference trace. In 85 restricted or passthrough scenarios it checks for attempted reads and visible suggestions while typing. Only the test host reads the final synthetic document. Additional checks cover malformed offsets, surrogate pairs, unavailable choices, repeated ranking and failed checkpoints that leave the expected text intact.

Two multiline scenarios exercise a RichEdit detail. In **Keep a paragraph break**, a single space typed over a selected paragraph mark leaves the mark in place. In **Join two lines**, Backspace first removes the selected mark and a literal space takes its place.

### Additional probes

These five exploratory checks exposed errors in the earlier preview. Both editions now have regression tests for them in [engine](../tests/engine.cpp), [features](../tests/features.cpp) and [Traditional Chinese](../tests/traditional.cpp). Reproduce them in **Ctrl+2 → New case** with default settings unless indicated. Brackets mark a selection and are not part of the text.

| Starting document | Input | Current result | Earlier result |
| --- | --- | --- | --- |
| `Can she help?` | `{F9}{Enter}` | `Can she help?` | `Can she helps?` |
| `先に` | `itteimashita.` | `先に行っていました。` | `先に行って今した。` |
| Empty | `ni shi laoshi ma?` | `你是老师吗？` | `你是老师ma?` |
| `請開[台]燈` with Taiwan output | `{F6}{Enter}` | `請開檯燈` | `請開臺燈` |
| `[China]` with Taiwan output | `{F8}{Pick:中國}` | `中國` | The list offers `中国` and the requested choice is unavailable. |

## Shiftless Voice

The Windows x64 development builds passed **20 Classic and 24 LLM CTest targets** with the optional packs installed and no skips. The [audio integration test](../tests/voice_inference.mjs) uses paced English speech and batch Mandarin, Japanese and joined English–Mandarin recordings. It checks each result in an editable hidden Pad preview, including selection replacement, duplicate acceptance and native undo. It skips when the pack or fixture is absent.

Separate tests cover the anonymous transport, [282 preview checks](../tests/voice.cpp), [112 simulated WinMM checks](../tests/voice_capture.cpp), silence, malformed audio, cancellation, revocation, stale results, restricted fields and scoring. The [hidden TSF host](../tests/tsf.cpp) uses a fixture helper for partials, focus loss, policy enforcement, a single edit and the caret. The LLM suite exercises a local reply to Jo with a fixed spoken intent. No automated test opens a microphone. A format query accepted 16 kHz mono PCM on the default mapper and three reported inputs. This does not establish live capture or permission.

### First-pass recognition

We ran the [seven Q8_0 packs](voice-models.md) with transcribe.cpp, Silero VAD and automatic language choice on Windows build 26300, AMD Ryzen 9 8940HX, UCRT64 GCC 14.2 Release, up to eight inference threads. Each clip started a fresh CPU helper with the OS cache enabled. These are exploratory single passes. Other builds, transfers or model tests overlapped some runs. See [replay instructions and scoring](voice-bench.md).

The six public FLEURS recordings contain 19 English words in one clip, 47 Mandarin characters across two and 182 Japanese characters across three. Joining three pairs in memory adds 174 mixed units. The nine requests cover 144.32 s including reused speech. Error rates are percentages before Pad formatting. Lower is better. The last two columns count exact marked terms retained in the original language.

| CPU model | English WER | Mandarin CER | Japanese CER | Joined MER | Mandarin technical terms | Japanese names |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Cohere Transcribe 2 Nano | 5.26 | 8.51 | 2.20 | 3.45 | 0/3 | 3/3 |
| Cohere Transcribe 2 | 5.26 | 6.38 | 2.20 | 5.17 | 1/3 | 3/3 |
| Qwen3-ASR 0.6B | 21.05 | 2.13 | 10.99 | 8.62 | 2/3 | 1/3 |
| Qwen3-ASR 1.7B | 21.05 | 2.13 | 10.99 | 10.92 | 2/3 | 2/3 |
| SenseVoice Small | 10.53 | 4.26 | 3.30 | 4.60 | 2/3 | 2/3 |
| Whisper Large v3 Turbo | 5.26 | 6.38 | 6.04 | 3.45 | 1/3 | 1/3 |
| Parakeet TDT V2 | 21.05 | — | — | — | — | — |

The 15 synthetic requests use Microsoft David, Huihui, Hanhan and Haruka Desktop voices for 45.992 s in total. They cover 24 clean English words, 15 words in scripted conversational English, 36 Mandarin characters, 25 Japanese characters and 71 mixed units. The five mixed inputs include the four [specification examples](../spec.md#11-shiftless-voice). Numbers and regional script differences count as errors. A dash means the language lies outside the English baseline's scope.

| CPU model | Clean WER | Scripted WER | Mandarin CER | Japanese CER | Mixed MER | Batch decode median / p95 (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Cohere Transcribe 2 Nano | 4.17 | 0 | 22.22 | 4.00 | 18.31 | 173 / 234 |
| Cohere Transcribe 2 | 4.17 | 0 | 22.22 | 4.00 | 32.39 | 767 / 1,270 |
| Qwen3-ASR 0.6B | 0 | 0 | 22.22 | 0 | 29.58 | 546 / 781 |
| Qwen3-ASR 1.7B | 0 | 0 | 22.22 | 0 | 40.85 | 1,625 / 2,051 |
| SenseVoice Small | 4.17 | 0 | 25.00 | 4.00 | 39.44 | 178 / 269 |
| Whisper Large v3 Turbo | 4.17 | 0 | 22.22 | 4.00 | 42.25 | 8,367 / 12,447 |
| Parakeet TDT V2 | 4.17 | 0 | — | — | — | 196 / 356 |

**Nano is the provisional CPU choice.** It retained all six language anchors and six script checks on the joined recordings. On synthetic switches it retained 5/5 English, 4/4 Mandarin and 3/4 Japanese anchors but only 1/6 exact script checks. It retained Maya, Python, asynchronous and the marked negation but missed the exact spelling of “five”. No annotated unwanted translation fired in either mixed set. These phrase checks cannot detect every translation. Raw character edit distance totaled 40 on joined speech and 28 on synthetic switches. Actual correction effort and time remain unmeasured.

Changing speakers at a boundary makes switching artificial. A single error changes the public English result by 5.26 points. These small samples cannot establish the English targets or show how well a single speaker changes languages within a sentence.

### Spontaneous speech and accented English

The [public replay](voice-bench.md#spontaneous-speech-and-accented-english) evaluated six multilingual CPU packs on identical recordings, without editor cleanup. The first 51 clips (163.567 s) included 20 adult Mandarin-accented English readings from speechocean762 (146 words), 22 spontaneous English excerpts from ASCEND (183 words) and nine Mandarin–English excerpts (70 mixed units). The second set used 40 other mixed ASCEND clips (141.03 s, 511 mixed units). All 546 requests completed. Errors below are percentages. Decode times exclude helper launch and model load.

| CPU model | Accented read WER | Conversation WER | First 9 MER | Next 40 MER | English / Mandarin anchors in next 40 | Next 40 decode median / p95 (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Cohere Transcribe 2 Nano | 2.05 | 22.40 | 50.00 | 24.07 | 28 / 22 | 194 / 301 |
| Cohere Transcribe 2 | 2.05 | 22.40 | 37.14 | 17.42 | 32 / 27 | 634 / 1,122 |
| Qwen3-ASR 0.6B | 3.42 | 19.13 | 31.43 | 19.18 | 29 / 28 | 559 / 992 |
| Qwen3-ASR 1.7B | 2.05 | 21.31 | 31.43 | 11.55 | 33 / 27 | 1,642 / 2,451 |
| SenseVoice Small | 2.74 | 28.42 | 38.57 | 19.18 | 16 / 24 | 137 / 274 |
| Whisper Large v3 Turbo | 4.79 | 33.88 | 40.00 | 29.75 | 28 / 20 | 5,974 / 9,198 |

**Choose Qwen3-ASR 1.7B for spontaneous Mandarin–English dictation** when the added latency and memory are acceptable. On the 40 clips it made 59 mixed-unit errors against Nano's 123. Raw character edit distance including formatting was 218 for Qwen 1.7B, 216 for full Cohere and 296 for Nano. Qwen 0.6B gave the lowest conversational WER, still above the 10% goal. The read sample is narrow and cannot establish coverage of non-native accents. Comparison runs used the same recognition settings. Some helpers predate the addition of optional confidence reporting.

For the next independent evaluation, aim for Mandarin CER ≤10%, Japanese CER ≤5%, spontaneous Mandarin–English MER ≤15% and ≥90% retention of each language's marked phrases. Check ≥95% exact marked regional spellings and zero unintended translations on annotated examples. These are provisional development goals informed by the spread above. Neither anchor matching nor edit distance measures human correction effort. The ASCEND subsets lack manual translation and script labels. Natural three-language switching, Japanese switches, regional spelling, names and time to a correct draft still need broader evaluation.

### Latency and memory

Batch results for the nine public requests appear below. Decode excludes model load. Working set includes mapped files and private commit can include reserved backing for pages outside the working set. Each column reports the largest observed process peak, rounded to MiB. One Parakeet request on unsupported speech failed. Timing excludes that request and includes the other non-English trials.

| CPU model | Median load (ms) | Batch decode median / p95 (ms) | Peak working set (MiB) | Peak private commit (MiB) |
| --- | ---: | ---: | ---: | ---: |
| Cohere Transcribe 2 Nano | 90 | 417 / 849 | 664 | 896 |
| Cohere Transcribe 2 | 313 | 2,405 / 4,568 | 2,393 | 918 |
| Qwen3-ASR 0.6B | 267 | 1,407 / 2,951 | 1,392 | 919 |
| Qwen3-ASR 1.7B | 456 | 4,329 / 9,289 | 2,666 | 923 |
| SenseVoice Small | 47 | 358 / 966 | 352 | 278 |
| Whisper Large v3 Turbo | 106 | 9,309 / 11,759 | 998 | 487 |
| Parakeet TDT V2 | 669 | 1,301 / 10,848 | 1,200 | 667 |

The optional Vulkan Nano build reported Vulkan0 for all 15 synthetic clips. Median load was 744 ms and batch decode was 8,894 / 13,250 ms median / p95. Fresh-process Vulkan was slower on this machine. GPU memory was outside the process counters.

Paced CPU replay fed 20 ms blocks through the live decoding schedule. Timings include overlapping model load and cancellation of any outstanding partial. They exclude process launch, microphone buffering, Pad polling and paint. The earlier Nano baseline preceded the change to check for speech after 200 ms and collect final CPU token alternatives.

| Paced set | Requests with partial | First partial median / p95 (ms) | Last block to final median / p95 (ms) |
| --- | ---: | ---: | ---: |
| Nano, synthetic baseline | 15/15 | 420 / 620 | 197 / 466 |
| Nano, FLEURS baseline with joined pairs | 9/9 | 2,159 / 3,100 | 309 / 965 |
| Nano, synthetic | 15/15 | 353 / 437 | 165 / 370 |
| Nano, FLEURS under concurrent load | 9/9 | 2,114 / 3,188 | 546 / 1,881 |
| Nano, FLEURS with no concurrent build | 9/9 | 2,069 / 3,168 | 429 / 743 |
| Nano, FLEURS repeat with onset estimates | 9/9 | 2,113 / 3,148 | 386 / 748 |
| Qwen 0.6B, synthetic | 15/15 | 707 / 949 | 897 / 1,531 |
| Qwen 1.7B, synthetic | 15/15 | 975 / 1,866 | 1,757 / 2,371 |

First partial in the table is timed from playback start, including leading silence. In the repeat each of the nine clips had a detectable [energy onset](voice-bench.md#reading-the-results). Subtracting that offset **per clip** gave 254 ms median and 2,082 ms p95 to the first hypothesis. A loud breath can precede speech and a quiet word can precede the threshold. The 500 ms goal from speech onset to a visible partial remains unverified. Nano met both finalization targets on trimmed synthetic speech and in both FLEURS replays without a build. It missed both under concurrent load.

The final Nano CPU pass reported nine uncertain spans including five alternatives on synthetic speech, and three spans including two alternatives on FLEURS. Both Qwen packs returned zero scored spans on synthetic speech. Token margins are uncalibrated.

In the final hidden TSF host benchmark, 13,000 mixed keys with assistance off took 88.7 µs p99 Classic and 52.4 µs p99 LLM. Space preflight took 14.7 and 19.4 µs p99 across 10,000 samples each. With delayed LLM review the mixed run took 47.0 µs p99. These tests used a local store without registering a keyboard.

One warm `ShiftlessProbe.exe bench` run per edition replayed 183,500 keys each. Classic measured 13.4 µs p99 alone and 15.4 µs while Nano replayed the 28.2 s Japanese clip. LLM measured 13.2 and 15.9 µs respectively. The concurrent replay produced its first partial at 1,448 ms from playback start and finalized in 964 ms. These are engine timings. Hardware capture, visible latency and installed TSF performance still need validation. No speech helper remained after replay.

## People scenarios

The [People group](playground.md#people) adds 15 guided cases to the original 220 and 15 assistance trials to the previous 52. All 15 guided cases passed in both editions, including the native RichEdit replay. All 15 new assistance comparisons passed with local rules and with the local models. The full Windows test suites passed 15 LLM and 12 Classic targets.

The new [conversation tests](../tests/boundary.cpp) cover three delayed corrections, the corrected versions and three other clean replies. They also change the addressee while a proposal is pending. The [two-editor tests](../tests/play_live.cpp) check that accepting, dismissing or undoing a completion in one draft leaves the other draft intact.

The local model initially offered the previous speaker’s words in two correct replies. Review and rewrite now reject a replacement that exactly copies the adjacent line across a line break. The reply trials also check that the model asks a question, includes a required term and leaves the incoming message and signature in place. Local rules must leave the message alone. The three generated questions were inspected for intent. The examples informed development and give no general estimate of reply quality.

Run `.\build\ShiftlessPlay_cases.exe --people` for the focused comparison, then add `--model` to inspect the draft text. Omit `--people` to run the full catalog.

## Keyboard roadmap checks

The Windows x64 Release build passed all 15 LLM and 12 Classic CTest targets. The Playground matched 220 standard scenarios and 52 assistance comparisons with the local models enabled and again with the built-in rules alone. The hidden RichEdit tests include group undo, caret restoration after typing more text, and bold text outside the correction. The unregistered TSF store exercised the temporary pause shortcut, a trusted Space ending and immediate Backspace.

The [boundary replay](../tests/boundary.cpp) checks three errors and three clean controls per language. It then repeats each example ten times to measure the warm local review queue, including validation and polling. Each savings example compares typing the indicated keys in an unassisted session against accepting the same text with one Tab. The common prefix is excluded.

| Language | Correct previews | False previews | Median / p95 review time | Keys replaced by Tab | Net keys saved |
| --- | ---: | ---: | ---: | --- | ---: |
| English | 3/3 | 0/3 | 12.7 / 36.6 µs | `tions` after `If you have any ques` | 4 |
| Mandarin | 3/3 | 0/3 | 8.3 / 14.6 µs | `hengaoxingrenshini!` after `你好，` | 18 |
| Japanese | 3/3 | 0/3 | 9.0 / 19.5 µs | `yoroshikuonegaishimasu.` after `こんにちは、` | 22 |

These small synthetic sets informed development. They measure specific rules and exclude UI timers, rendering and generation. The warm engine replay measured 11.5 µs per key at p99 across 183,500 events. During the separate local inference test, p99 was 8.3 µs over 36,400 keys with 12,000 submissions. Installed keyboards and third-party undo and formatting behavior still need direct testing.

On the same Windows x64 machine described below, the native [TSF harness](../tests/tsf.cpp) measured 86.0 µs per key at p99 with assistance off and 81.5 µs during a local model review. Each run used 13,000 synthetic keys. Space preflight measured 23.0 µs at p99 across 10,000 samples. The review took 1,656 ms in a separate helper that peaked at 39.1 MiB private commit and 978 MiB working set, including mapped weights.

Native host private commit above the pre-load baseline was 664 KiB on activation, 736 KiB after 501 cycles with assistance off and 760 KiB after review. The same harness inside the development sandbox measured 11,308 KiB and 7,784 KiB at the two warm checkpoints. The sandbox result exceeds the 4 MiB assistance-off target. The native result falls within it. Both include the test store and timing buffers.

Reproduce with `.\build\ShiftlessBoundaryTests.exe`, `.\build\ShiftlessProbe.exe bench`, `.\build\ShiftlessPlay_cases.exe --model`, `.\build\ShiftlessTsfTests.exe (Resolve-Path .\build\Shiftless.dll).Path modelbench` and `ctest --test-dir build --output-on-failure`.

## Earlier measurements of word endings and insertions

The following comparison predates the roadmap changes. Both Windows x64 Release builds used GCC 14.2 with UCRT64 on an AMD Ryzen 9 8940HX. The [word replay](../tools/measure-words.ps1) ran in the development sandbox with the same packed weights, one fresh helper per request and the Windows file cache enabled. After a short warm-up we alternated which build ran first in three pairs. The measurements include the idle delay, process startup, inference, cleanup and polling. They end before painting.

| English replay | Before | Current |
| --- | ---: | ---: |
| Exact endings per run at the original 40 pauses | 39 | 40 |
| Other endings per run | 0 | 0 |
| Finished phrases extended per run | 0 of 50 | 0 of 50 |
| Median of the three run medians for offered endings | 204.76 ms | 147.80 ms |
| Range of run medians | 199.72–209.05 ms | 133.59–148.34 ms |
| Potential keystrokes saved after counting Tab | 98 | 99 |

The median wait fell by 27.8%. The usual idle delay for four or more letters fell from 120 to 60 ms. The new build also offered `ow` after `Please find the details bel`. With `-Early` we moved all 40 pauses to the third letter. In one run the earlier build offered no suffixes. The current build offered 25 exact endings, stayed quiet at the other 15 pauses, and made no suggestions in a separate set of 50 completed three-letter words. The 25 offers had a median wait of 185.21 ms and could save 90 keystrokes including Tab. Both sets informed development. They show behavior on these synthetic examples and provide no general accuracy or typing-speed estimate.

### Responsiveness and memory

| Current workload | Sample count | 99th percentile per key |
| --- | ---: | ---: |
| Warm mixed-language engine replay | 183,500 | 20.5 µs |
| Mixed typing while a local translation ran | 184,000 | 9.3 µs |
| Rapid typing with 11,600 background submissions, cancellations and polling | 36,400 | 8.5 µs |
| Native unregistered Windows text service, assistance off | 13,000 | 82.2 µs |
| Native unregistered Windows text service during a model review | 13,000 | 59.9 µs |

The first three runs used the development sandbox and different input sequences. The [rapid typing test](../tests/inference.cpp) alternates four synthetic drafts without waits between keys, verifies the text after each burst and accepts the last result once. The [text service harness](../tests/tsf.cpp) uses real TSF calls, a synthetic store and a test profile. The native measurements are independent samples and scheduling varies. A lower percentile during review does not imply that generation speeds up typing.

Native private commit above the pre-load baseline measured 640 KiB at activation and 764 KiB both after 501 typing cycles with assistance off and after the review. The earlier release measured 780 KiB warm with assistance off. The figures include store and timing buffers. The separate review helper peaked at 39.1 MiB private commit and 978 MiB working set including mapped weights. In the development sandbox, warm host increments were much larger for both editions and the earlier release, roughly 11 MiB with assistance off. These results describe the test process. Installed third-party editors still need direct measurement.

The seven automatic typing samples returned five continuations and two readings, with a median wait of 92.17 ms. One incomplete expression (`as soon as `) resumed from the phrase table in 14.59 ms without starting a helper. The compact helper for `After the rain, the sky ` peaked at 2,172 KiB private commit and 74,936 KiB working set. The phrase index and context model recovered the expected ending at 65 intermediate stops across the existing completion examples.

All 13 LLM, 12 Classic and two model-runtime test targets passed. The Playground passed 220 standard cases and 40 assistance comparisons with local generation enabled and with rules alone. Separate checks ran with no model files, the previous compact helper and Qwen alone. The previous typing helper declined three-letter requests and still completed a four-letter prefix. The hidden editor tests include mouse-down before a draft switch, undo after a gap insertion and preservation of mixed bold and plain text in a selection.

Run the following from the project root with synthetic input. The vertical bar marks the caret. The probe prints each sample and its offered insertion.

```powershell
.\tools\measure-words.ps1
.\tools\measure-words.ps1 -Early
.\build\ShiftlessProbe.exe --suggest-at 'Please send| the file.' 'I look forward to |from you.' 'お世話になって|ます。'
.\build\ShiftlessProbe.exe --traditional --suggest-at '如果您有任何|，請隨時告訴我。'
.\build\ShiftlessProbe.exe bench
.\build\ShiftlessProbe.exe bench-typing
.\build\ShiftlessInferenceTests.exe
.\build\ShiftlessTsfTests.exe (Resolve-Path .\build\Shiftless.dll).Path modelbench
.\build\ShiftlessPlay_cases.exe --model
```

## Earlier automatic LLM typing measurements

### Updated compact helper

We compared the previous compact build and the updated build on the same Windows x64 PC with an AMD Ryzen 9 8940HX and GCC 14.2 UCRT64 Release. After one discarded warm-up per build, we alternated which build ran first in five pairs of [ShiftlessProbe](../tools/probe.cpp) runs. Each run used five completion prefixes across English, Japanese and Mandarin plus two ambiguous readings. All 35 requests in each build returned a suggestion. The same packed weights stayed on disk and the OS file cache remained enabled. Each request launched a fresh helper.

| Native Windows, 35 requests per build | Previous compact | Updated compact | Reduction |
| --- | ---: | ---: | ---: |
| Median wait for a suggestion | 131.16 ms | 96.74 ms | 26.2% |
| 95th percentile wait | 157.48 ms | 110.12 ms | 30.1% |
| Median helper peak private commit | 3.05 MiB | 2.13 MiB | 30.3% |
| Median helper peak working set including mapped weights | 105.81 MiB | 73.68 MiB | 30.4% |

The timer covers submission, idle delay, startup, inference, cleanup and polling. Display and third-party editor latency are outside the measurement. The five run medians ranged from 125–140 ms before and 93–103 ms after. Median completion time fell from 139.34 to 97.01 ms. Median reading time fell from 120.77 to 91.74 ms. Reading requests already scored only the supplied candidates, so their median peak working set stayed near 57 MiB. A separate sandboxed comparison using the same protocol measured overall medians of 133.48 and 106.97 ms.

The compact idle delay for phrases and readings fell from 40 to 12 ms. The decoder scores fewer vocabulary rows for English and Japanese, sizes its attention storage for the current request and skips unused final-layer work. Shorter previews also affect timing. For `The concert was cancelled because `, the earlier build suggested `of the coronavirus.` and the updated build suggested only `of`. A cause still requires the writer's input. Both builds produced the same other four continuations and the same two top readings in these runs.

### Finishing an English word

The [word replay](../tools/measure-words.ps1) marks the intended split in 40 hand-written English examples. Its second set contains 50 phrases intended to be complete. We used the same probe reporting code against each engine. The earlier engine supplied no inline word suffixes. The updated engine matched 39 intended endings and made no suggestion on `Please find the details bel`. The minimum prefix is four letters. The updated build added no inline suggestions to the 50 finished phrases, down from one. Ordinary reading candidates do not count as inline completions.

For the 39 offered suffixes the native median was **210.49 ms**, including the 120 ms pause that allows the next keystroke to cancel inference. Accepting all 39 with Tab would save 98 keystrokes. These examples informed development and exercise specific behavior. They are too small and selective to establish general accuracy or real-world typing speed.

### Verification

The runtime tests compared batched and token-by-token scores at the last prompt position and after one more token in all three languages. Both model runtime tests passed, along with 13 LLM and 12 Classic CTest targets. The offline assistance suite passed 523 checks. The Playground matched 220 standard examples and passed 28 additional comparisons with local generation enabled. Separate runs verified operation with no models, Qwen alone and the previous compact helper. The old helper declined the new partial-word request.

In the development sandbox, the warmed mixed typing benchmark measured 19.4 µs p99 over 183,500 keys. A separate 184,000-key test while generation was pending measured 7.6 µs p99. The unregistered Windows text service harness measured 162.7 µs p99 across 13,000 keys during a local model review. A final native Windows run measured 73.1 µs p99 on the same review workload. These tests measure work on the input path. The asynchronous suggestion times appear separately above.

Use synthetic text for command-line examples. The probe prints the inputs and suggestions, and a shell may retain command history.

```powershell
.\build\ShiftlessProbe.exe bench-typing
.\tools\measure-words.ps1
.\build\ShiftlessProbe.exe --suggest 'If you have any ques' '今日は朝からずっと雨が降って'
.\build\ShiftlessProbe.exe --traditional --suggest '網站打不開，請發給我' '附件沒收到，請發給我'
.\build\ShiftlessInferenceTests.exe
.\build\ShiftlessPlay_cases.exe --model
ctest --test-dir build-local --output-on-failure
```

## Earlier comparison with Qwen-only typing

On Windows x64 build 26300, AMD Ryzen 9 8940HX, GCC 14.2 UCRT64 Release, we ran [ShiftlessProbe](../tools/probe.cpp) three times per build, alternating which build ran first. Each run submitted the same five English, Japanese and Mandarin completion prefixes and two ambiguous readings. The baseline used the previous Qwen-only ranker with the same new timing and memory counters. Each request started a fresh helper. Windows file caching stayed enabled. These are medians across all 21 automatic requests per build, including the idle delay, process launch, inference, cleanup and polling, before screen painting.

| Per automatic request | Qwen-only | Compact typing | Improvement |
| --- | ---: | ---: | ---: |
| Suggestion ready | 1,523.07 ms | 118.54 ms | 12.8× faster |
| Helper peak private commit | 30.71 MiB | 3.05 MiB | 90.1% less |
| Helper peak working set, including mapped weights | 969.29 MiB | 105.82 MiB | 89.1% less |

Both builds returned 21 suggestions. The 15 continuations took 1,506.02 ms versus 124.52 ms at the median. The six reading requests took 1,527.50 ms versus 106.70 ms. Per-run medians across the seven cases ranged from 1,504 to 1,537 ms before and 104 to 133 ms after. The new probe host ended at 1,148–1,176 KiB of private commit, up 88–112 KiB. Helper peaks are separate from the host. The two compact model files add 173 MiB on disk.

In a separate short manual completion on “After the rain, the sky ”, median time fell from 1,082.80 ms to 60.67 ms over three runs per build. That request has no idle delay. The new model offered “was clear.” The previous model offered “clears up, revealing a bright blue expanse.” Shorter suggestions and different model choices contribute to the speedup. These trials test coverage and acceptance behavior, not general accuracy. For example, the new model guessed a specific cause for a concert cancellation without supporting context. Verify suggestions before pressing Tab.

The first typing pack shortened the automatic pause from 480 to 40 ms and ran one small INT8 model per request. Long or customized completions, alternate versions, explicit review and translation still use Qwen. In a separate check, two Japanese translations took 815 and 851 ms. During the first translation, p99 across 184,000 mixed keystrokes was 7.5 µs. The test host used 2,780 KiB after twelve Qwen cancellations and 2,788 KiB after further compact requests, six cancellations and document switches. Third-party editor timing, first use after a reboot and display latency can vary.

To repeat the comparison, run the same probe from two local directories, one with the full model folder and one containing just the previous `ShiftlessInference.exe`, `qwen.gguf` and license files under `model`. The latter exercises the Qwen fallback. Run each command three times. The typing benchmark prints all results and includes empty suggestions in the median. Check coverage and helper counters before interpreting times.

```powershell
.\build\ShiftlessProbe.exe bench-typing
.\build\ShiftlessProbe.exe assist complete 'After the rain, the sky '
.\build\ShiftlessInferenceTests.exe
ctest --test-dir build-local --output-on-failure
```

## Earlier Qwen runtime redesign

The comparison used the same Qwen2.5 1.5B Q4_K_M file and Windows x64 Release builds on an AMD Ryzen 9 8940HX with GCC 14.2 UCRT64. The previous release and the new build each translated “Please close the door.” into Japanese five times outside the development sandbox. The order alternated between pairs. Each `ShiftlessProbe` request launched a fresh helper with the OS file cache left intact. All ten returned ドアを閉めてください。

| Median per translation | Previous | Redesigned | Reduction |
| --- | ---: | ---: | ---: |
| Result ready | 1,572 ms | 894 ms | 43% |
| Helper peak private commit | 155.8 MiB | 33.4 MiB | 79% |
| Helper peak working set, including mapped weights | 1,012.1 MiB | 971.8 MiB | 4% |

The translation times ranged from 1,435 to 1,855 ms before and 782 to 994 ms after. Most of the working set is still the mapped model. The helper grew from 4.2 to 31.4 MiB on disk to store read-only instruction prefixes. The new runtime keeps the original quantized weights, FP16 attention state, request limits and greedy token selection. Longer prompts and larger output budgets require more memory.

In one separate hidden TSF run per build, a review finished in 2,485 ms before and 1,500 ms after. During the new review, the helper peaked at 39.1 MiB private commit. The warm test host was 784 KiB over baseline with assistance off and 856 KiB over baseline after generation. Overall additional private commit was approximately 40 MiB during this test, estimated from separate counters. The previous host increments were 776 and 780 KiB. With generation running, p99 across 13,000 mixed keystrokes was 92.2 µs before and 71.5 µs after. The redesigned warm reference test recorded 17.5 µs p99 across 183,500 keys.

In the inference test the host returned a built-in Chinese review preview in 9.3 ms and the helper completed generation in 794 ms. The host used 2,752 KiB after the second translation and the same amount after twelve cancellations and simulated document switches. The longest cancel call took 2.0 µs. These figures measure result availability. Visible paint time and other applications can differ.

Model setup now tests tokenizer output, all 15 fixed prefixes, mismatched and truncated records, and generation with and without prefix reuse for a short translation and a multi-batch review. Run `ctest --test-dir build-local --output-on-failure` after setup to repeat those checks. For the translation comparison, run `.\build\ShiftlessProbe.exe assist translate 'Please close the door.' --ja` with each build. The keyboard and typing commands are below.

## Earlier edition comparison

One additional Windows x64 Release run per edition on the machine described below used the default typing settings and the hidden, unregistered TSF test host. Warm private memory is the increase over the host before loading the DLL, including the synthetic document and timing buffers after 501 cycles. These single runs illustrate scale. Timings vary with system load.

| Edition | Session bytes | Warm typing p99, 183,500 keys | TSF mixed p99, 13,000 keys | Warm private increase |
| --- | ---: | ---: | ---: | ---: |
| Classic | 9,016 | 12.5 µs | 56.5 µs | 708 KiB |
| LLM, generation off | 9,040 | 16.5 µs | 75.6 µs | 768 KiB |

In a separate LLM run, mixed TSF p99 was 51.2 µs before review and 51.4 µs while the model processed a review. The helper peaked at 159,536 KiB private commit and 1,035,784 KiB working set. The host returned to the same 836 KiB increase after the helper exited. Classic has no generation helper.

## Earlier Shiftless 0.3 LLM Release measurements

Tested on Windows x64 build 26300, AMD Ryzen 9 8940HX, GCC 14.2 UCRT64 and CMake Release. The table gives the median of three runs outside the development sandbox. The mixed keyboard tests used the default Pinyin and Simplified Chinese settings, first with generation off, then with a real offline review on the same computer. All listed times are microseconds per key.

| Workload | Keys per run | p50 | p95 | p99 | p99 range | Worst sample |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Warm reference buffer, 33 inputs | 183,500 | 2.4 | 8.9 | 11.4 | 10.9–11.4 | 2,222.8 |
| TSF Space preflight | 10,000 | 6.1 | 9.0 | 14.1 | 10.3–14.4 | 1,802.1 |
| TSF mixed input, off | 13,000 | 12.3 | 25.0 | 37.4 | 35.2–57.2 | 896.7 |
| TSF mixed input, review running | 13,000 | 12.5 | 25.9 | 45.3 | 38.2–59.2 | 905.6 |

Both p99 targets were met in the respective test environments. The unregistered service test dispatches queued Windows notifications between keys, outside the timed interval. The concurrent review uses a separate synthetic passage and the same worker implementation as the editors. The hidden harness measures the text service, host writes and callbacks. It excludes key routing in third-party applications and visible painting.

**Memory.** The session object decreased from 12,592 to 9,040 bytes by allocating private-mode rejection state only when needed. The warm reference probe used 996–1,040 KiB of private commit, before reserving the timing vector. In the TSF harness, relative to the process before loading the DLL, the increment was 640–660 KiB after activation and 764–868 KiB after 501 mixed-input cycles with generation off. The latter includes the synthetic store, COM objects and timing buffer. After generating a review and releasing the helper, the increment was 836–880 KiB.

During review, the helper peaked at 159,512–159,724 KiB of private commit and 1,035,696–1,035,808 KiB working set, including mapped weights. The helper plus warm host increment was about 157 MiB of extra private commit, estimated by adding the separate counters. Peaks need not coincide. Windows may retain mapped pages in the file cache. A separate run inside the development sandbox reported a much larger whole-process private increment, about 11 MiB after repeated TSF edits. That result varied with execution environment, so these measurements do not establish an installed application's footprint.

**First response.** In one `ShiftlessInferenceTests` run, translating “Please close the door.” into Japanese took 1,255 ms and then 1,236 ms on repeat. While generation was pending, 184,000 keys from a short mixed sentence had 4.9 µs p99. An early built-in Chinese grammar preview was ready after 11 ms and generation finished after 1,145 ms. These are result-ready times. Ctrl+4 in the Playground can separately measure time to paint the selected trial. The longer TSF review took 1,813–1,859 ms.

After 12 model cancellations and simulated document switches the test host used 2,688 KiB, the same as after its second translation. Worker teardown left 2,644 KiB compared with 2,548 KiB at the start, including the timing vector. The longest call to cancel took 2.3 µs. The worker releases the child asynchronously.

**Verification.** Classic passed 12 CTest targets, including checks for disabled generation and absent controls. LLM passed 13 with the model installed, including 307 offline assistance checks, native hidden-window tests, the original 220 Playground scenarios and 28 additional assistance trials. `ShiftlessPlay_cases.exe --model` also passed the 28 comparisons with local generation enabled. These compare the first preview from the combined system, which can come from a dictionary or rule. They measure specific examples, safety and invariants. They do not score the accuracy of all generated alternatives, which can be incorrect. In particular, second versions have copied context or mistranslated short phrases. Tone, meaning and installed-editor behavior need human review.

Run the current checks from the project root after building and running the optional model setup.

```powershell
ctest --test-dir build --output-on-failure -V
.\build\ShiftlessPlay_cases.exe --model
$dll = (Resolve-Path .\build\Shiftless.dll).Path
foreach ($run in 1..3) {
    .\build\ShiftlessProbe.exe bench
    .\build\ShiftlessTsfTests.exe $dll modelbench
}
```

## Historical Shiftless 0.2 measurements

Shiftless 0.2 was measured locally on Windows x64 build 26300 with an AMD Ryzen 9 8940HX, GCC 14.2, MinGW UCRT64 and CMake Release. Each percentile below is the median of three runs. All timings are **microseconds**. Higher tail values include scheduling delays.

| Workload | Samples per run | p50 | p95 | p99 | p99 range | Worst sample |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Engine and reference buffer, per key | 183,500 | 4.3 | 16.7 | 21.3 | 19.9–25.0 | 1,442.7 |
| TSF read-only Space preflight | 10,000 | 11.5 | 15.8 | 24.0 | 19.2–49.8 | 1,037.1 |
| TSF mixed typing, per key | 13,000 | 24.0 | 51.1 | 98.1 | 96.2–104.6 | 2,216.0 |
| Local INT8 ranking, per request | 7,200 | 4.3 | 7.0 | 9.3 | 7.3–9.5 | — |

The warm engine met the 100 µs p99 goal in this workload. The hidden TSF harness was below the 1 ms p99 goal. These workloads overlap and should be interpreted separately. They exclude key-to-pixel latency in an installed third-party application.

## What was measured

- [ShiftlessProbe](../tools/probe.cpp) warms 33 inputs, then replays each 500 times. Each key includes the synchronous engine decision, a reference buffer update and observation of the new context. Session construction and background inference are outside the timing. Inputs cover English typing, spelling, symbols, ambiguous readings, spaced phrases, continuous readings and mixed scripts.
- [The TSF harness](../tests/tsf.cpp) loads the unregistered DLL and supplies keystroke routing. The first benchmark repeats the same read-only Space decision. The mixed benchmark replays `hello nihao nihongo world ` after a warm-up and checks `hello 你好日本語 world ` and the caret on every cycle. It measures preflight, the service or host write, and synchronous edit callbacks. The service handled 4,500 keys and the test editor handled 8,500. Document resets, physical keyboard routing, popup painting and asynchronous work are outside this workload.
- [Model tests](../tests/model.cpp) measure local ranking calls. Thread dispatch, rendering and optional pipe transport add separate costs. The [model notes](model.md) describe the hand-authored evaluation and the training data.

## Memory and size

The following table records the original Pinyin build. Later releases add an embedded Simplified Zhuyin dictionary (1,733,915 bytes and 106,701 entries), a Traditional Mandarin dictionary (3,456,252 bytes and 126,319 entries shared by both layouts) and phrase and regional spelling tables (833,047 bytes). The Playground measures Zhuyin separately using Taiwan Standard keystrokes and direct Bopomofo input. These resource sizes describe packaged data. They do not measure per-application private memory.

| Item | Measurement |
| --- | ---: |
| Read-only dictionary resource | 4,858,670 bytes |
| English index, including 841,237 deletion postings | 4,466,555 bytes |
| INT8 weights and scales | 39,320 bytes |
| Session object before dynamic storage | 12,560 bytes |
| Warm probe private commit | 1,000–1,036 KiB |
| Warm probe working set | 12,272–12,288 KiB |
| Windows x64 TSF DLL | 10,113,536 bytes |
| Windows x64 typing pad | 10,093,568 bytes |
| Optional local worker | 343,040 bytes |

The probe samples process counters after warming the dictionaries and before reserving the timing array. Private commit includes the CLI runtime. The working set can include shareable dictionary and code pages. The session size excludes heap-backed text, candidate vectors, optional vocabulary and worker thread resources. A 4 MiB target for incremental private commit per idle installed host remains unverified. An external worker adds a process and both clients retain local fallback weights.

## Correctness

An earlier Windows Release verification passed 13 Classic and 17 LLM tests, including the optional model trials. See [Shiftless Voice](#shiftless-voice) for the current results. The original performance figures above cover the engine, probe and TSF host. The separate [Playground](playground.md) measures its own process and provides a fresh set of timings on demand.

| Suite | Coverage |
| --- | --- |
| Engine | 367 checks covering both layouts, regional spelling, character selection, undo, English and Japanese input, plus phrase comparisons and 10,000 randomized caret snapshots |
| Features | Width, grammar, math, spacing, privacy, adaptation, encrypted profile round-trips, stale writers and invalid profiles |
| Command line | [ShiftlessProbe integration](../tests/probe.cmake) checks UTF-8 output, regional choices, whitespace, dictionary commands, contextual ordering, invalid arguments and edition differences |
| LLM assistance | Offline tools, proofreading, sentence boundaries, local inference and 67 Playground comparisons with local rules or the optional model |
| Replay | 75 English, 30 Mandarin, 32 Japanese and 14 mixed inputs matched their expected text |
| Model | 30 of 36 preferred rankings and 24 of 24 expected completions, plus worker equivalence, cancellation and fallback |
| RichEdit | Hidden pad, editing, undo, commands, passthrough, personal word creation and private mode |
| TSF | Hidden TSF text store, compositions, host cancellation, focus and field gates, protected spans, policy parsing, edits and DLL unloading |
| Playground cases | Full catalog replayed with and without tracing, including negative tests for malformed actions and mismatched checkpoints |
| Playground live host | Full native RichEdit replay plus focused checks for protected fields, context, editing, learning, cancellation and local ranking |
| Playground metrics | Nine workloads, cancellation, progress, Unicode JSON encoding and restricted case redaction |
| Playground UI | Hidden main window, dialog resources, navigation, live draft isolation, scenario execution, failure filtering, comparisons, playback and benchmark results |

The 151 replay inputs are regression fixtures. Development included fixing their misses. They do not estimate accuracy on natural writing. The model's separate example sentences still share vocabulary and tasks with the training generator. Six ranking examples did not receive the preferred result.

## Reproduce

From the project root after a Release build, run

```powershell
ctest --test-dir build --output-on-failure -V
$dll = (Resolve-Path .\build\Shiftless.dll).Path
foreach ($run in 1..3) {
    .\build\ShiftlessProbe.exe bench
    .\build\ShiftlessTsfTests.exe $dll bench
    .\build\ShiftlessModelTests.exe
}
```

Future measurements should include installed host private memory, cold start, visible key-to-paint latency, long editing sessions, false corrections on independent multilingual writing, screen readers and host-specific undo behavior.
