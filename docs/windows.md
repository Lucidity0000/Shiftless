# Windows text service

Shiftless is an **unsigned x64 development build**. The portable editor works immediately. The separate Windows text service, `Shiftless.dll`, implements a single TSF keyboard profile for English, Japanese and Chinese input. It has no background installer. Unpacking and testing the kit leave your keyboard list unchanged.

Keep **Shiftless Classic** and **Shiftless LLM** in separate directories. Each edition has its own `Shiftless.dll`, test harness and preferences. Both use the same Windows keyboard identity, so register only one edition at a time. Run each harness with the DLL from its own directory.

**Upgrading from Mori.** Shiftless keeps the same Windows keyboard identity. If you registered the previous build, follow the removal steps below with the original `Mori.dll` before registering `Shiftless.dll`. The portable apps need no registration.

## Try the DLL without registering anything

Extract the entire developer package to a local directory. From PowerShell in that directory run

```powershell
.\ShiftlessTsfTests.exe (Resolve-Path .\Shiftless.dll).Path
.\ShiftlessTsfTests.exe (Resolve-Path .\Shiftless.dll).Path bench
```

The harness loads the COM class directly, creates a hidden Windows TSF text store, routes synthetic key events to the processor, verifies edits, and releases the DLL. It uses isolated settings and sends no keystrokes to other applications. Both editions time a mixed sentence without model computation or a visible overlay. Shiftless LLM repeats the test with a deliberately delayed review pending on a worker in the same process. The private memory readings include the test host, text store and timing buffers.

In Shiftless LLM, with the local model installed beside the test executable, run the following to measure typing while a separate synthetic passage is actually being proofread.

```powershell
.\ShiftlessTsfTests.exe (Resolve-Path .\Shiftless.dll).Path modelbench
```

The second pass runs up to 500 measured sentences, stopping early if the model finishes. It reports the time to a completed review and the helper process's peak memory separately. It fails if the local model cannot produce a response. The harness never displays the response or applies it to the typing test.

## Optional voice typing

In v0.4.0 source builds, install the [voice pack](voice-models.md) beside `Shiftless.dll`. In the matching edition of Pad, press **Shift+F2** and enable a hold or toggle shortcut. Reactivate the keyboard in an eligible host. The default shortcut letter is D with Ctrl+Shift. Leave the shortcut off in applications that already use it.

With hold enabled, release the letter to finish. In toggle mode, repeat the shortcut. **Esc** cancels. Review the text in the popup, edit it or inspect **Choices**, then use **Enter** or **Insert**. If the host loses its original focus, changes the document, refuses a lock or cannot supply an absolute position, Shiftless discards the pending write. The text store controls native undo grouping and formatting. Live voice is disabled for private, passthrough, unlisted and restricted fields.

The source-only `voice_tsf` test loads a separate fixture DLL and a synthetic speech child. It uses real TSF edit sessions and a hidden store without installing the keyboard or starting a microphone. Test the installed UI and undo behavior in the intended editor with a disposable document before relying on this development build.

## Which applications receive input assistance

At activation the processor looks for `%LOCALAPPDATA%\Shiftless\apps.ini`. If that file is missing, it checks `%LOCALAPPDATA%\Mori\apps.ini`. If neither exists, it allows only `notepad.exe`, `wordpad.exe` and `winword.exe`. The application still needs to expose a compatible text field.

An allowlist replaces the entire default list. Use `apps.example.ini` as a starting point. The parser accepts UTF-8, an optional BOM, a single `[applications]` section and one exact executable name per entry. The file limit is 16 KiB. Malformed files, duplicate names, unknown modes and unlisted apps result in passthrough. Reactivate the processor to reload the list.

| Value | Behavior |
| --- | --- |
| `writing` | Conversion, corrections and suggestions |
| `chat` | Writing with extra short responses |
| `code` | Manual commands F6 through F9 |
| `private` | Writing without saved preferences, learning or shared inference |
| `off` | Passthrough |

**Ctrl+Shift+F12** toggles passthrough within an active, eligible host. **Shift+Space** enters a literal space. A private app ignores the regular saved profile. Changing modes in the pad changes only the pad. Shared settings such as Traditional Chinese and saved aliases take effect on the next regular processor activation.

Configure **Keyboard shortcuts**, **Automatic edit options**, **Personal dictionary and snippets** and, in Shiftless LLM, **Local models and resources** in Shiftless Pad. Reactivate the keyboard in an allowed application to pick up saved changes. The F6–F9 references in this guide use the default bindings. Holding Shift with a remapped writing key still opens its built-in command when LLM assistance is enabled.

Expand the caret popup with ↓ or ↑. The numbers 1–9 choose within the displayed page. Use Page Up and Page Down to change pages when more than nine candidates are available. With the popup closed, number keys still enter text and Zhuyin tones.

Choose **Simplified Chinese**, **Traditional Chinese · Taiwan** or **Traditional Chinese · Hong Kong** in Shiftless Pad settings, then reactivate the keyboard. Try `limian` followed by Space. The same reading gives `里面`, `裡面` or `裏面` respectively. Previously saved Traditional profiles use Taiwan by default. Changing the region leaves existing text intact.

To use Zhuyin instead of Pinyin, enable **Zhuyin (Taiwan) 注音** in Shiftless Pad settings and reactivate the keyboard in a regular allowed application. Use `su3cl3` followed by Space for 你好. The output setting is independent of the input layout. Turn off the Zhuyin setting to restore Pinyin. Private applications ignore saved layout preferences along with the rest of the regular profile.

Secure, UI-less, console, immersive and unsupported activation modes decline input assistance. The service checks field scope, read-only status, keyboard compartments and foreign compositions before reading text. A process name is a convenience filter. A host can misrepresent a field. Leave games, consoles, credential stores and untrusted applications outside the list. This build has no global hook, simulated typing or game overlay. No anti-cheat compatibility testing was performed.

## Optional local writing tools in Shiftless LLM

Both editions validate the same `apps.ini` file. Classic uses the application mode and ignores valid LLM options. Its F6 through F9 keys always use the regular tools, and Ctrl+Shift+F10 and Ctrl+Shift+Space stay available to the host application.

Assistance starts off. In a compatible editor, press **Ctrl+Shift+F10** to adjust assistance for this activation. For shared defaults, use Shiftless Pad settings and reactivate the processor. If you installed the optional local model, keep its `model` folder beside `Shiftless.dll`. When the model is unavailable, built-in actions remain available.

With assistance enabled, **F6** reconsiders a phrase, **F7** replaces a word in context, **F8** translates and **F9** reviews. **Ctrl+Shift+Space** requests a continuation. Hold **Shift** with **F6** through **F9** for the original dictionary and correction commands. The extended tools need a visible compatible editor that supplies absolute text positions through TSF.

Select up to 4,096 UTF-16 units for a passage. Check the displayed scope and proposed changes before applying. Sentence and paragraph requests can extend the range on either side. Applying a group makes a single TSF replacement. Use the editor's Undo command to reverse it. Editing the target, switching fields or losing permission dismisses the pending proposal.

For a per-application override, add a comma and one of the following choices after the mode in `apps.ini`. A bare mode keeps the shared setting. Unlisted applications stay in passthrough.

| Example line | Effect |
| --- | --- |
| `notepad.exe=writing,llm-manual,review,rewrite,translation` | Enable only those three actions on request |
| `winword.exe=writing,llm-auto,order,completion,review` | Allow contextual ordering, completion and requested review |
| `draft.exe=writing,llm-auto,completion,correction,review,proofreading,confidence=85,length=48` | Preview corrections and check earlier text. Limit predictions to 48 UTF-16 units. |
| `wordpad.exe=writing,no-llm` | Start with all extended assistance off |

Use `llm-manual` or `llm-auto` followed by feature names. Both policies accept `order`, `completion`, `review`, `rewrite` and `translation`. Each list replaces the global feature choices for that application. Code mode always requires a request. Off accepts no extra options. Unknown or repeated features make the whole file invalid, including entries for other applications.

With `llm-auto`, choose any of these additional options.

| Option | Behavior |
| --- | --- |
| `correction` | Suggest word corrections while typing. Include `review` too. |
| `proofreading` | Check earlier text in the background. Include `review` too. |
| `no-space`, `no-punctuation` | Disable either or both assistance triggers. |
| `trusted` | Automatically apply high-confidence local word fixes. Requires `correction`, automatic edits and at least one enabled trigger. Immediate Backspace restores the original. |
| `paragraph` | Allow paragraph context while typing. |
| `confidence=80` | Set a minimum confidence score from 0 to 100. The default is 80. |
| `length=96` | Set a maximum prediction length from 1 to 96 UTF-16 units. The default is 96. |

Existing automatic profiles keep their prior permissions on upgrade. Enable **Word corrections** and **Proofread previous sentence** in **Ctrl+Shift+F10** to add these features. In a per-application list, add the corresponding options explicitly.

## Installed-profile testing

Use a disposable x64 Windows test VM for installed-profile testing. This build has no production signing, installer or validated uninstall. Registration changes machine-wide COM and TSF state. An unsigned third-party keyboard may be unavailable under Windows policy. Keep system protection and signing requirements in place.

The DLL exports `DllRegisterServer` and `DllUnregisterServer`. In a VM set up for testing, place the trusted x64 build in a fixed, administrator-controlled directory. The following are separate install and removal steps, run from an elevated 64-bit PowerShell in that directory.

1. Register with `regsvr32.exe .\Shiftless.dll`. The code registers a disabled en-US TSF keyboard profile named **Shiftless (English, Japanese, Chinese)**. It refuses to overwrite an existing COM class.
2. If Windows makes the profile available, enable and select it explicitly. Verify mixed input, undo, focus changes, dismissal and passthrough in an allowed desktop editor. The profile uses a US Latin keyboard as its baseline.
3. Switch away, remove the profile from enabled keyboards, close applications using it, then unregister the same DLL with `regsvr32.exe /u .\Shiftless.dll`. Keep the files in place until the application processes have exited. Reverting the VM snapshot also restores its prior state.

The automated tests cover the unregistered processor. Installed routing, actual third-party applications, popup positioning across displays, application-specific undo and assistive technologies still require manual validation. See Microsoft's [IME requirements](https://learn.microsoft.com/en-us/windows/apps/develop/input/input-method-editor-requirements), [profile registration](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nf-msctf-itfinputprocessorprofilemgr-registerprofile) and [UI-less mode](https://learn.microsoft.com/en-us/windows/win32/tsf/uiless-mode-overview).
