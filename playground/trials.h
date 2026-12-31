#pragma once
#include "assist.h"
#include <atomic>
#include <chrono>
#include <span>
#include <thread>

namespace mori::play {
enum class BeforeReply {
    apply, reject, undo, dismiss, select, blur, restrict, disable, browse, unavailable, privateMode, protectedField,
    pause, compact
};
// Synthetic passages only. The live editor is never a source of trial data.
struct Trial {
    View title;
    assist::Action action;
    View left, selection, right, expected;
    BeforeReply event=BeforeReply::apply;
    Language language=Language::english;
    View alternative={}, required={}, instruction={};
    bool human=false;
    bool automatic() const {return event==BeforeReply::pause || event==BeforeReply::compact;}
    bool redacted() const {
        return event==BeforeReply::restrict || event==BeforeReply::privateMode || event==BeforeReply::protectedField;
    }
};
struct TrialResult {
    bool passed=false, modelRequested=false, generated=false;
    unsigned delayMs=0;
    Text status, context, target, proposal, accepted, baseline;
    std::vector<Text> alternatives;
    double offUs=0, firstUs=0, repeatUs=0, cancelUs=0, paintUs=0, typingP99=0;
    size_t beforeKiB=0, activeKiB=0, idleKiB=0;
    uint64_t workerKiB=0, workingSetKiB=0;
    std::chrono::steady_clock::time_point submitted{};
};
struct TrialPreview {
    std::atomic_bool ready=false;
    Text proposal;
    std::chrono::steady_clock::time_point submitted{};
    double paintUs=0;
};
std::span<const Trial> trialCases();
size_t peopleTrialStart();
View taskName(assist::Action);
TrialResult runTrial(const Lexicon&,const Trial&,unsigned delayMs,bool model,const std::atomic_bool& cancel,
                     TrialPreview* preview=nullptr);
std::string exportTrials(std::span<const std::optional<TrialResult>>);
struct TrialTask {
    int first, end;
    std::atomic_bool cancel=false, done=false;
    // The worker publishes completed elements in index order. The UI takes
    // ownership of each one after observing the increment of ready.
    std::atomic_int ready;
    int consumed;
    std::vector<TrialResult> rows;
    std::vector<TrialPreview> previews;
    std::thread worker;
    TrialTask(const Lexicon&,int first,int end,unsigned delayMs,bool model);
    ~TrialTask();
};
}
