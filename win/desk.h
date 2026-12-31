#pragma once
#ifdef MORI_DESK_RESOURCE
#define IDD_ACTIONS 4020
#define IDD_STYLE 4021
#define IDC_TASK 4101
#define IDC_SCOPE 4102
#define IDC_TARGET 4103
#define IDC_TONE 4104
#define IDC_SCRIPT 4105
#define IDC_INSTRUCTION 4106
#define IDC_LITERAL 4107
#define IDC_MODEL 4108
#define IDC_CONTEXT 4109
#define IDC_ORIGINAL 4110
#define IDC_PROPOSED 4111
#define IDC_ALTERNATIVE 4112
#define IDC_INFO 4113
#define IDC_EDITS 4114
#define IDC_ALL 4115
#define IDC_PARTIAL 4116
#define IDC_ANOTHER 4117
#define IDC_KEEP 4118
#define IDC_APPLY 4119
#define IDC_PROGRESS 4120
#define IDC_REMEMBER 4121
#define IDC_EDITS_LABEL 4122
#define IDC_EDITS_HINT 4123
#define IDC_DICTATE 4124
#define IDC_MASTER 4200
#define IDC_MANUAL 4201
#define IDC_ORDER 4202
#define IDC_COMPLETE 4203
#define IDC_REVIEW 4204
#define IDC_REWRITE 4205
#define IDC_TRANSLATE 4206
#define IDC_PAUSE 4207
#define IDC_ENTRIES 4208
#define IDC_KIND 4209
#define IDC_KEY 4210
#define IDC_VALUE 4211
#define IDC_LANGUAGE 4212
#define IDC_PIN_TERM 4213
#define IDC_APP 4214
#define IDC_ADD 4215
#define IDC_SAVE 4216
#define IDC_REMOVE 4217
#define IDC_STATUS 4218
#define IDC_WIPE 4219
#define IDC_HELPER 4220
#define IDC_CORRECTION 4221
#define IDC_PROOFREADING 4222
#define IDC_PARAGRAPH 4223
#define IDC_SPACE 4224
#define IDC_PUNCTUATION 4225
#define IDC_TRUSTED 4226
#define IDC_CONFIDENCE 4227
#define IDC_LENGTH 4228
#endif
#ifndef RC_INVOKED
#include "host.h"
#include "assist.h"
#include "boundary.h"
#include "voice_client.h"
#include <functional>

namespace mori::win {
// One modeless window per host. The host must close it on selection,
// document, focus (outside the owner and desk), mode or policy changes.
// Only an explicit Apply calls the writer, which must recheck eligibility
// and the exact snapshot immediately before editing.
class Desk {
    struct State;
    std::shared_ptr<State> state_;
    assist::Engine engine_; // starts lazily, never joined from a typing event
public:
    using Writer = std::function<void(const Edit&)>;
    using Changed = std::function<void()>;
    using Expand = std::function<bool(WindowText&)>;
    // Only Pad supplies this capability. A preview request targets a
    // specific voice draft and can never use the document writer.
    struct Dictation {
        std::function<bool()> eligible,start;
        std::function<void()> stop,cancel;
        std::function<std::optional<voice::Result>()> poll;
        std::function<Text(const voice::Result&,Context)> format;
        std::function<bool()> preview;
        std::vector<Text> preserve;
        bool modelTrial;
    };
    Desk();
    ~Desk();
    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;
    // Key::cancel opens settings. Key::tab opens completion. The other
    // entry points are reparse, synonyms, translate and review (F6-F9).
    bool open(HWND owner, Session&, WindowText snapshot, Key, Writer, Changed = {}, Expand = {},
              std::optional<assist::Action> initial = {},std::optional<assist::ReviewPreview> marker = {},
              Dictation dictation = {});
    void close();
    HWND hwnd() const;
    bool owns(HWND) const;
    bool dialogMessage(MSG&);

    // RichEdit helpers for explicitly requested scopes. Call after the
    // host has checked its field and mode policy.
    static bool snapshot(HWND richEdit, WindowText&);
    static bool expanded(HWND richEdit, WindowText&);
    static bool replace(HWND richEdit, const WindowText&, const Edit&);
};
} // namespace mori::win
#endif
