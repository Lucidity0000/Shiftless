# Shiftless Voice model packs

The provisional developer default is **Cohere Transcribe 2 Nano on CPU**. It had the lowest mixed error on synthetic switches, tied Whisper on joined public recordings and offered the fastest paced results of the three installed CPU packs. It missed three marked Mandarin technical terms and often produced the wrong regional spelling. For natural Mandarin–English switches, **Qwen3-ASR 1.7B** produced the lowest error on 40 spontaneous clips (11.55% compared with Nano's 24.07%). It took longer to finalize. Qwen3-ASR 0.6B used less memory than 1.7B and gave the best conversational English result of the six tested multilingual models, still above the target. See the [measurements and limitations](performance.md#shiftless-voice).

One active multilingual pack allows a speaker to switch languages mid-sentence. Install additional packs to choose the best fit for the machine and workload. Shiftless does not load two models in parallel or route speech by language. SenseVoice used the least memory. Parakeet V2 is an English control only. Further tests with independent speakers, Japanese switches, terminology and corrected drafts are needed before a release decision.

## Install or replace a pack

After a [Windows x64 source build](../README.md#build-and-verify), close any active dictation. Use PowerShell with the UCRT64 compiler, CMake, MinGW Make, curl and tar on PATH.

```powershell
.\tools\setup-voice.ps1 -List
.\tools\setup-voice.ps1 -Package
.\tools\setup-voice.ps1 -Model qwen3-asr-0.6b -Alongside -Package
.\tools\setup-voice.ps1 -Model qwen3-asr-1.7b -Alongside -Package
.\tools\setup-voice.ps1 -Edition Both -Offline
```

The first setup fetches the pinned runtime source, speech detector, requested GGUF and any required license file. It checks SHA-256 before use. `-Offline` requires every input in the local cache or source tree. The last command restores the default pack in both trees and keeps other packs. Ordinary builds and dictation do not download anything. Setup refuses to replace an unknown `model.gguf`. Back up a custom pack separately before switching.

With `-Alongside`, the archive and installation put all files under `voice\<model-id>`. Without it, the destination is `voice`. **Shift+F2** lets you select an installed pack. The Playground keeps separate preferences. If a selected subdirectory disappears and the default is available, Pad and the Playground label the fallback and require review before insertion. TSF reports a missing pack. Reinstall the selected pack or choose another. There is no retry with another model after capture starts.

`-Package` also writes a standalone ZIP and prints its checksum. `-Edition PackOnly` creates just the ZIP. Extract the trusted archive in the directory containing `ShiftlessPad.exe`. The `voice` directory should contain the helper, `model.gguf`, `vad.gguf` and the accompanying notices. Use a local drive without directory junctions or symlinks. Move that directory out of the app folder to disable the pack. The speech executable runs with the user's privileges. Verify the archive against a trusted checksum before extraction. These are unsigned development builds. No voice release has been published.

## Models and redistribution

All seven [catalog entries](../tools/voice/models.json) were downloaded and exercised on Windows x64 through the same adapter. Each entry records the original model, handy-computer conversion repository, revision, Q8_0 file, byte size and hash. Sizes below cover the recognition weights alone. Keep the model and runtime notices with every copy.

| Original model | Speech coverage used here | MiB | Weight terms |
| --- | --- | ---: | --- |
| [Cohere Transcribe 2 Nano](https://huggingface.co/CohereLabs/cohere-transcribe-2.0-nano) | English, Mandarin, Japanese, mixed | 503 | Apache 2.0 |
| [Cohere Transcribe 2](https://huggingface.co/CohereLabs/cohere-transcribe-2.0) | English, Mandarin, Japanese, mixed | 2,243 | Apache 2.0 |
| [Qwen3-ASR 0.6B](https://huggingface.co/Qwen/Qwen3-ASR-0.6B) | English, Mandarin, Japanese, mixed | 811 | Apache 2.0 |
| [Qwen3-ASR 1.7B](https://huggingface.co/Qwen/Qwen3-ASR-1.7B) | English, Mandarin, Japanese, mixed | 2,084 | Apache 2.0 |
| [SenseVoice Small](https://huggingface.co/FunAudioLLM/SenseVoiceSmall) | English, Mandarin, Japanese, mixed | 241 | FunASR model agreement v1.1 |
| [Whisper Large v3 Turbo](https://huggingface.co/openai/whisper-large-v3-turbo) | English, Mandarin, Japanese, mixed | 845 | MIT |
| [NVIDIA Parakeet TDT 0.6B V2](https://huggingface.co/nvidia/parakeet-tdt-0.6b-v2) | English | 696 | CC BY 4.0 |

- For [Apache 2.0](https://www.apache.org/licenses/LICENSE-2.0), include the license, retain applicable copyright and attribution notices including any upstream NOTICE, and identify changes. The pack identifies the original source and GGUF quantization.
- For SenseVoiceSmall, preserve the name and credit FunAudioLLM / FunASR, Alibaba Group. Its [model license and clarification](https://github.com/QwenAudio/SenseVoice/blob/995f3f014d60436dd3f0272b1cad4daa6a46d35c/MODEL_LICENSE.md) expressly cover redistribution of converted weights and commercial use subject to the agreement.
- For Whisper, include the [copyright and MIT permission notice](https://github.com/openai/whisper/blob/main/LICENSE).
- For Parakeet, credit NVIDIA, link the source and [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), identify conversion and avoid additional restrictions on the licensed material.

Check the upstream terms and any new notices again when changing a revision. Pack notices also cover the pinned runtime, ggml, miniz and [Silero VAD](https://github.com/snakers4/silero-vad). Public recordings used for [benchmarking](voice-bench.md) stay outside the pack.

## Native runtimes

[transcribe.cpp](https://github.com/handy-computer/transcribe.cpp/tree/fcdf11ce393741db1bf7a84c9d3b6d74c6684866) is the first adapter. Its MIT-licensed C API covers all seven candidates and a separate [speech detector](https://huggingface.co/handy-computer/silero-vad-v6.2-gguf). The [upstream Windows instructions](https://github.com/handy-computer/transcribe.cpp/blob/fcdf11ce393741db1bf7a84c9d3b6d74c6684866/docs/build-windows.md) describe MSVC. We built with GCC 14.2 UCRT64. This CPU build uses SSE4.2, AVX2, F16C, BMI2 and FMA. Older x64 processors need a compatible rebuild. The [Cohere adapter](https://github.com/handy-computer/transcribe.cpp/blob/fcdf11ce393741db1bf7a84c9d3b6d74c6684866/docs/models/cohere-v2.md) handles language implicitly. A missing language tag is expected. Pad uses conservative formatting cues and leaves uncertain characters editable.

For optional GPU support pass `-VulkanSdk` pointing at a UCRT64 prefix with Vulkan headers, `lib/libvulkan-1.dll.a`, `bin/glslc.exe` and SPIR-V headers with CMake metadata. The smoke build used the MSYS2 UCRT64 vulkan-headers, vulkan-loader, shaderc and spirv-headers packages. Windows needs a Vulkan loader and compatible driver. A running helper can retry on CPU after a device initialization or decode failure. If the loader is missing, reinstall the CPU pack. Vulkan was substantially slower for fresh requests on the test machine.

Use matching helper and host versions. The current protocol carries optional uncertain ranges. Setup adds a [local observer](../tools/voice/cohere_scores.h) to the pinned Cohere decoder to collect competing token scores during final CPU recognition. They guide review and do not change decoding. Other packs may return no scores. Known homophones and manual editing remain available.

[speech.cpp](https://github.com/nyosegawa/speech.cpp) is a second MIT-licensed native option with Windows x64 CPU and Vulkan support, including Cohere and Qwen models. We reviewed its documentation. We have not verified that the same seven files work there or benchmarked it. Another option is [sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx) with separate ONNX conversions. New adapters implement [Recognizer](../tools/voice/speech.h) inside the helper. Pad, the keyboard DLL and the editor protocol have no dependency on a specific inference library.
