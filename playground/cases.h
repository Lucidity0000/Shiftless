#pragma once
#include "mori.h"

namespace mori::play {
// Data here always describes a synthetic replay. Never copy a live protected
// field into a Case. left, selected and right specify the initial caret span.
struct Case {
    Text group, title, hint, left, selected, right, keys, expected;
    Options options{};
    Policy policy{};
    bool redacted() const;
};
// Offsets count UTF-16 units in the full document, with one unit per line break.
struct Span {
    size_t start{}, length{};
    bool operator==(const Span&) const = default;
    bool valid(View document) const;
};
enum class Op { key, rank, blur, pick, word, caret, select, insert, expect, at, choice, ghost, noPanel };
struct Action {
    Event event{};
    Text label;
    Op op=Op::key;
    Text argument{};
    std::optional<Span> range() const;
    bool matches(const Panel&) const;
    bool checkpoint() const;
};
struct Step {
    Text key, action, text;
    double us{};
    std::optional<Span> selection{};
    Text preview{};
};
struct Result {
    bool passed{};
    Text actual, detail;
    std::vector<Step> steps;
    size_t failedStep{}; // One-based. Zero for a completed script, even if its output differs.
};

const std::vector<Case>& cases();
// Unrecognized {...} sequences type literally. Double the opening brace to
// type a recognized token as normal text, e.g. {{F6} produces {F6}.
std::vector<Action> actions(View keys);
Text preview(const Panel&);
Result run(const Lexicon&,const Case&,bool trace=false);
} // namespace mori::play
