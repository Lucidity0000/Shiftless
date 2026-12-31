# Offline speech benchmarks

Use [the replay tool](../tools/measure-voice.mjs) from the project root with Node.js 20 or later and a local Shiftless Voice pack. It measures the speech helper's first-pass transcript before Pad formatting, personal vocabulary or optional review. It never opens a microphone or downloads data. The JSON report contains aggregate counts, timings, platform and model information. Audio and transcript text stay in memory. Keep any private source clips and references outside version control and off network drives.

## Separate checks

1. Run `node tests/voice_metrics.mjs` to check scoring, reference lengths, WAV parsing and the helper protocol. This test needs no audio or model. The [Playground dictation cases](playground.md#editing-after-dictation) separately exercise keyboard edits.
2. Run the synthetic smoke test with the installed Microsoft Desktop voices. The example uses the helper in `build/voice`. Use `--helper` to point at another pack. Give each run a public model and quantization label with `--model`. The label identifies the report only. The helper loads the model in its own directory.
3. Use a manifest for recorded speech. Compare models on the same unmodified files, reference text, CPU or GPU settings and machine. Keep synthetic, concatenated and naturally spoken results separate.
4. With a source-built pack installed, run `ctest --test-dir build -R "^voice_inference$" -V` or use `build-classic`. The integration test checks public audio through the local recognizer and hidden Pad preview. It uses one English recording with timed playback, then Mandarin, Japanese and a joined pair in batch mode for multilingual packs. This smoke check catches large regressions and loss of either language in the joined pair. Use the full replay for accuracy measurements.

```powershell
node tools/measure-voice.mjs --synthetic --helper build/voice/ShiftlessSpeech.exe --model trial-A
node tools/measure-voice.mjs --synthetic --stream --model trial-A
node tools/measure-voice.mjs --manifest D:\speech-tests\clips.json --model trial-A
```

With all four locales available, the synthetic run makes 15 requests. These include three English statements, two conversational English scripts, three Mandarin examples, two Japanese examples and five multilingual examples. Short passages are synthesized with local `en-US`, `zh-CN`, `zh-TW` and `ja-JP` voices. The Hong Kong spelling example uses a Mandarin voice from Taiwan. The tool trims silence at the edges of synthetic segments and joins them in memory. A missing voice skips each dependent clip and increments `skipped`. Check the voice list and counts before comparisons. A voice change at a language boundary is artificial. This run cannot establish performance on natural conversation, non-native accents or fluent code-switching.

### Public recordings

The [small public manifest](../tests/voice/fleurs.json) references six clips from Google FLEURS by Conneau et al., [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). It uses the [transcribe.cpp sample files](https://github.com/handy-computer/transcribe.cpp/tree/fcdf11ce393741db1bf7a84c9d3b6d74c6684866/samples) and raw references from the third column of the original test tables for [English](https://huggingface.co/datasets/google/fleurs/blob/70bb2e84b976b7e960aa89f1c648e09c59f894dd/data/en_us/test.tsv), [Mandarin](https://huggingface.co/datasets/google/fleurs/blob/70bb2e84b976b7e960aa89f1c648e09c59f894dd/data/cmn_hans_cn/test.tsv) and [Japanese](https://huggingface.co/datasets/google/fleurs/blob/70bb2e84b976b7e960aa89f1c648e09c59f894dd/data/ja_jp/test.tsv). Each recording is identified by locale, sentence ID, original filename and sample count. The fixture adds spelling and translation checks. Three further requests concatenate pairs of these recordings in memory without changing the samples. These pairs test switches between speakers and sentences.

If the pinned source tree is in `.cache`, use the following commands. The manifest's relative directory points to `transcribe.cpp-fcdf11ce393741db1bf7a84c9d3b6d74c6684866/samples`. The repo contains no copies of the audio.

```powershell
Copy-Item -LiteralPath tests/voice/fleurs.json -Destination .cache/fleurs.json
node tools/measure-voice.mjs --manifest .cache/fleurs.json --model trial-A
```

This is a smoke comparison of one English, two Mandarin and three Japanese utterances plus three joined pairs. It covers 144.32 seconds including reused audio. The 19 English words are too few to set a default model or verify the clean English target. The public fixture has no conversational English.

### Spontaneous speech and accented English

A separate [developer tool](../tools/measure-public-voice.mjs) requires an explicit `--download-public`. It requests public test rows and WAVs from Hugging Face over HTTPS with curl, feeds the same in-memory audio to local helpers, and prints aggregate reports with public row IDs. It sends no local speech, text or model results. This download is independent of the offline replay, CTest, setup and normal dictation. For fully offline comparisons supply your own local manifest instead.

- [ASCEND by Lovenia et al., CAiRE HKUST](https://huggingface.co/datasets/CAiRE/ASCEND) covers spontaneous Mandarin–English dialogue under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). See the [collection and participant consent description](https://arxiv.org/pdf/2112.06223). From the first test rows, count English entries with at least four words and entries containing both Han and Latin letters. The separate `--mixed` set takes the first 40 such mixed examples starting at row 100, searching through row 699. The two sets use different rows. Speakers can repeat.
- [speechocean762 by Zhang et al.](https://www.openslr.org/101/) contains English read by Mandarin speakers, under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Use up to 20 [test rows](https://huggingface.co/datasets/mispeech/speechocean762) with a recorded integer age of at least 18. In the reported run these were rows 20–39. The `en-clean` group on this run measures accented reading. This subset has limited speaker diversity.

Install the [CPU packs](voice-models.md#install-or-replace-a-pack) for the LLM build or both editions. `default` uses `build/voice`. Other IDs name subdirectories installed with `-Alongside`. Run the following commands separately.

```powershell
node tools/measure-public-voice.mjs --download-public --compare default qwen3-asr-0.6b qwen3-asr-1.7b
node tools/measure-public-voice.mjs --download-public --mixed default qwen3-asr-0.6b qwen3-asr-1.7b
```

Compare row IDs, clip counts and unit counts before comparing different runs. The dataset viewer can change. Each mixed clip uses the first Latin word and the first one or two consecutive Han characters as presence checks. They do not establish language retention across the entire sentence. No script or unwanted translation labels were added to these public subsets. See the [measured comparison](performance.md#spontaneous-speech-and-accented-english).

### Local manifest

Use a UTF-8 JSON array. Every entry needs a group, a path relative to the manifest's directory and an independent reference transcription. Use a local, uncompressed mono WAV with 16-bit signed PCM at 16 kHz. A request may contain up to 30 seconds. Subdirectories are allowed. Links and parent directory traversal are rejected.

```json
[
  {
    "group": "en-conversational",
    "file": "example.wav",
    "reference": "Please do not send it to Maya.",
    "names": ["Maya"],
    "negation": ["not"]
  },
  {
    "group": "mixed",
    "file": "switch.wav",
    "reference": "我把開發進度放在「開発会議」的 meeting notes 裡了。",
    "anchors": {"zh": "我把", "ja": "開発会議", "en": "meeting notes"},
    "script": ["開發", "開発会議", "裡"],
    "translated": ["會議記錄", "会议记录"]
  }
]
```

The public fixture shows the optional object form with `directory` and `clips`. To join recordings in a single request, use a `file` array with up to three paths. If each is listed separately, omit the joined reference to concatenate their references with a space. The optional `samples` count verifies the length of a single recording. Add `onsetMs` to a clip to specify the first speech onset in milliseconds measured independently from the start of its audio. For a joined clip use its own onset annotation.

## Reading the results

| Field | Meaning |
| --- | --- |
| `en-clean`, `en-conversational` | Word error rate (WER) for each speaking style. Latin letters and digits form words, including internal apostrophes. |
| `zh`, `ja` | Separate character error rates (CER). Every letter, number or combining mark counts as one Unicode code point after NFC normalization. |
| `mixed` | Mixed error rate (MER). Latin words and numbers count as words. Han, kana and remaining letters or marks count individually. |
| `errors`, `units`, `errorPercent` | Sum of edit distances divided by total reference units for that group. These measures ignore case, punctuation outside words and whitespace. Number spellings and script differences count. |
| `characterEdits` | Total raw code point edit distance, including case, punctuation and spacing. This estimates correction effort. Measure actual edits and time to a correct draft separately in the editor. |
| `languageTag` | Matching two-letter language tags across monolingual requests. Missing tags count as unmatched. |
| `enAnchor`, `zhAnchor`, `jaAnchor` | Presence of a designated source phrase per language, ignoring case. These spot checks can miss reordered text and partial translation. |
| `translationFlags` | Number of annotated clips containing a specified unwanted translation. Human review is still needed to identify other translations or false alarms. |
| `script`, `names`, `technical`, `numbers`, `negation` | Exact occurrences of annotated reference terms. Latin words must match whole words. Check Japanese kanji independently of Chinese regional spelling. |
| `loadMs`, `decodeMs`, `processMs` | Median and nearest-rank p95 across successful requests. The helper times model loading and decoding. Total process time includes launch, piping the complete clip, loading, decoding and exit. The file cache may be warm. |
| `backends` | Count of successful requests by reported backend at completion. A Vulkan build can fall back to CPU. Older helpers without backend reporting appear as unknown. |
| `hints`, `alternatives` | Total final uncertain spans and how many include an alternative supplied by the recognizer. Zero is possible when the pack exposes no usable scores. |
| `stream`, `withPartial`, `firstPartialMs` | With `--stream`, replay 20 ms blocks in real time while loading the model. Count requests with a partial and measure from playback start to the first nonempty hypothesis on those requests only. Initial silence is included. |
| `afterMarkedOnsetMs`, `withMarkedOnset` | For paced clips with a first partial and an annotated onset, first partial minus that clip's onset. Negative values indicate an early hypothesis. |
| `afterEnergyOnsetMs`, `withEnergyOnset` | For unmarked clips with a first partial, estimate the start of sound from the first two consecutive 20 ms frames at or above 5% of the highest frame RMS in the first four seconds. Report offsets only when found. Background noise, music or a quiet initial word can bias this diagnostic. Never substitute it for a labelled speech onset. |
| `finalizeMs` | In paced mode, time from the last audio block to the final result, including any pending partial cancellation. This replaces `decodeMs`. Process time includes the playback itself. |
| `peakWorkingKiB`, `peakPrivateKiB` | Maximum helper working set and peak commit counters across successful requests. GPU memory is outside these counters. `modelBytes` measures the adjacent model file on disk. |

Each clip starts a fresh process. The tool counts silence and inference failures as deletions, increments `failed`, excludes those requests from timing summaries and exits with an error after reporting. Missing models, invalid files and protocol errors stop the run. Neither timing mode measures interactive speech onset to first visible partial or microphone stop to final preview. Measure those in Pad with live capture, polling and display time. Use consented recordings with varied speakers and microphones to validate the [provisional targets](performance.md#spontaneous-speech-and-accented-english).

### Microphone diagnostic

Only with permission from people nearby, run `.\build\voice\ShiftlessSpeech.exe --test-microphone`. This explicit diagnostic requests the default input for about one second, asks it to stop after at most three seconds and reports the number of discarded samples or an error. It uses the ordinary capture path without loading the model, transcribing or saving audio. Separately test disconnect, permission revocation and recovery with Pad before release.

## Live acceptance checks

Use disposable documents and made-up names. Record only measurements and pass or fail counts. Do not retain audio, transcripts, screenshots, editor contents or participant identifiers.

1. In each edition, start with learning and LLM assistance off. Check hold and toggle with a short request and one close to 30 seconds. Time speech onset to the first visible words, stop to the editable preview, and the full task to an accepted correct draft. Include requests without a partial in the failure counts. Repeat with the keyboard benchmark running in the background so the editor keeps focus.
2. Dictate the [mixed examples](../spec.md#11-shiftless-voice) with fluent speakers. Include switches within sentences and at pauses. Review retained language spans, unwanted translations, technical terms, Japanese names and each Chinese region independently. Include self-correction and negation. Score the initial preview before assistance.
3. Alternate typing first and dictation first across comparable tasks. Count manual replacements, spelling retries, accepted alternatives and undo operations until the message is correct. Report the median and p95 time for each input method and language, including correction time. Time optional review separately.
4. Check cancellation during capture, finalization and preview. Repeat after changing selection, switching windows, unplugging the input and revoking permission. No late text should appear. After restoring access, start a fresh request and check that the helper exits after use.
5. In an eligible installed editor use a styled selection between distinct prefixes and suffixes. Accept the preview, type a character, then undo twice. Check the typed character, dictated replacement, restored styling and caret after each edit. Verify that private, unlisted and blocked fields never start capture. Check shortcut conflicts with voice off.
