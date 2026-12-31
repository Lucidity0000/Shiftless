#pragma once
#include "cases.h"
#include "metrics.h"

namespace mori::play {
// Return a UTF-8 JSON document. The caller owns the destination and save UI.
std::string exportMetrics(const Report&);
std::string exportCases(const std::vector<Case>&,const std::vector<std::optional<Result>>&);
}
