#pragma once
#include "mori.h"

namespace mori::model {
inline constexpr size_t slots = 9;
using Tokens = std::array<uint16_t,slots>;
struct Prediction {
    uint16_t label=0xffff, confidence=0; // per mille
    bool operator==(const Prediction&) const = default;
};
template<size_t Rows,size_t Cols>
struct Matrix {
    struct Row { float scale; int8_t q[Cols]; };
    Row rows[Rows];
};

uint32_t revision();
size_t parameterBytes();
#if MORI_WITH_LLM
// Allocation-free preflight for the bounded left context including the reading.
bool canSuggest(View text,View right,const Panel& panel);
// An interrupted phrase can resume at a later word or character boundary.
// Checking availability never runs inference or copies the input.
bool canResume(View text);
View resumeEnding(View text);
// Alternatives for matching the end of a known phrase already in the draft.
std::vector<View> knownEndings(View text);
#endif
Tokens encode(const RankRequest& request);
Prediction infer(const Tokens& tokens);
Ranking rank(const RankRequest& request,bool shared);

// The wire format contains only short token IDs and predicted class IDs.
// Keep all text, choice mappings and generation tracking inside the editor.
std::optional<Prediction> remote(const Tokens& tokens, uint32_t testId=0);
int serve(uint32_t testId=0);
} // namespace mori::model
