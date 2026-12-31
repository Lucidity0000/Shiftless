#pragma once
#include "assist.h"

namespace mori::assist {
// Captured only when the writer opens a verified marker. The following
// text is never part of the job, or rewritten to restore the caret.
struct ReviewPreview {
    Job job;
    Alternative proposal;
    size_t trailing=0;
    Edit replacement(View value) const;
};

// Each editor owns a separate queue so short, local checks can run while
// the completion model is busy. Nothing in this class writes to a host.
class BoundaryReview {
    Engine engine_;
    Job job_;
    Alternative proposal_;
    uint64_t end_=0, stamp_=0, position_=0;
    Text left_,right_;
    bool pending_=false;
    bool matches(const Session&,Context) const;
public:
    void observe(const Session&,Context);
    void clear();
    bool pending() const {return pending_;}
    bool poll(const Session&,Context);
    bool visible() const {return !proposal_.changes.empty();}
    Text caption() const;
    std::optional<ReviewPreview> preview(const Session&,Context) const;
};
}
