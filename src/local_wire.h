#pragma once
#include <cstdint>

namespace mori::local {
// Anonymous, page-file backed, single-use mapping. Only the handle number
// travels on the command line. No prompt, model output or path is logged.
struct Packet {
    uint32_t version;
    uint32_t limit;
    uint32_t inputBytes;
    uint32_t outputBytes;
    char input[32768];
    char output[24576];
};
constexpr uint32_t Version=1;
// ShiftlessTyping uses the same one-shot transport. The input is the UTF-8
// prefix for completion, or NUL-separated left, right and existing choices
// for ordering. limit is zero or the number of choices, respectively.
constexpr uint32_t TypingVersion=2, MandarinVersion=3;
// A partial English word needs a suffix with no leading space. A helper
// predating this request type declines it instead of inserting a new word.
constexpr uint32_t WordVersion=4;
}
