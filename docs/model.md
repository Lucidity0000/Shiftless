# Local context model

Shiftless uses a small trained classifier for two optional jobs. It can give a candidate already proposed by the dictionaries a context bonus, or choose a completion after a recognized opening. The model cannot invoke an edit. The session accepts results only for the matching context generation and freezes the automatic decision before inference.

| Try in the pad | Expected suggestion |
| --- | --- |
| `river hashi` | 橋 |
| `sushi hashi` | 箸 |
| `The website is down. Please send` | me the link |
| `The quarterly report is ready. Please send` | me the file |
| `お忙しいところご確認` | をお願いします。 |
| `网站打不开，请发给我` | 链接。 |

These are suggestions. Wait briefly for the background result, then use the candidate menu or Tab to accept a completion. Context can be ambiguous and the available vocabulary is deliberately small.

## Training and inference

The [supervision data](../tools/model_data.py) defines 49 semantic categories, 697 multilingual cue tokens, 49 completion openings and 64 possible suffixes. The training script creates context windows with irrelevant earlier terms, multilingual alternatives and missing cues. It trains a transformer encoder from scratch with Adam and cross-entropy. No personal input is used. The resulting [weights](../src/model_weights.h) are bundled at build time.

[Inference](../src/model.cpp) uses a learned task token and up to eight recognized context tokens, ordered outward from the caret. The encoder has one 32-wide block, two attention heads and a 48-wide ReLU feed-forward layer. It computes K and V for all valid tokens and only the single query row used by the output classifier. Every linear projection uses signed INT8 weights, dynamic INT8 input quantization and INT32 accumulation. Per-output scales, normalization, attention probabilities, softmax and residuals use floating point. Parameters and scales total 39,320 bytes in the tested x64 build. This excludes the vocabulary, output mapping, thread stack and runtime.

Only existing candidates with a matching predicted category receive a bonus. A completion is restricted to an approved ending for the actual prefix. Scores below 0.70 leave the results alone. The model scores are uncalibrated. This is a narrow classifier that cannot invent new sentences, reason generally about unseen vocabulary or translate arbitrary text.

## Optional desktop worker

Local in-process inference is the default. To share inference across permitted desktop applications, enable shared ranking in the application settings and run `ShiftlessWorker.exe` from the same build directory as the client. The worker waits for requests until Ctrl+C or process exit. It does not install a service, create startup entries or open network connections. If it is missing, busy, blocked, or incompatible, ranking continues locally. The small model is compiled into the client for fallback, so sharing does not guarantee lower memory usage.

The [transport](../win/rank_ipc.cpp) creates a local-only named pipe with a [logon SID access control list](https://learn.microsoft.com/en-us/windows/win32/ipc/named-pipe-security-and-access-rights). The client checks the [server process](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getnamedpipeserverprocessid) against the expected adjacent executable path and logon session before writing. The directory and the worker binary must be trusted. File location is not a signature check.

Each 24-byte request contains a model version, a task ID, up to eight vocabulary IDs and a reserved field. Each 8-byte response contains the model version, predicted label and confidence. The protocol excludes raw text, candidates, application names and document handles. Vocabulary IDs can reveal recognized context words. Enable sharing only when that is acceptable. The worker handles one request at a time, bounds client I/O waits and never learns from or logs a request.

## Verification

Run `build\ShiftlessModelTests.exe` after a Release build. It checks end-to-end examples, unknown input, rejection of invalid model IDs, a real single-request worker on a separate test endpoint, local fallback, job cancellation and timing. On the development machine the quantized C++ implementation preferred the expected candidate on 30 of 36 independently authored ranking sentences and proposed the expected ending on 24 of 24 completion sentences. The test context sentences are separate from the synthetic training generator but share its vocabulary and tasks. These small checks cannot estimate general writing accuracy.

The training script also evaluates fresh synthetic examples from its generator. That measures optimizer and export consistency within the training distribution. Manual end-to-end cases serve as the more useful test of tokenization, ambiguity and coverage. Rebuild the generated weights only when changing the model. Use Python 3.10 or newer with NumPy, then run `python -B tools/train_model.py` and rebuild all clients and the worker together. The script fixes the random seed. Different numerical libraries may yield different binary weights.
