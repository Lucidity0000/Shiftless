#pragma once
#include "mori.h"

namespace mori::assist {
// Add selectable conversions to a localized typing panel. Predictions
// must never change the candidate committed by a normal boundary key.
void predictReadings(const Session&,Context,Panel&);
}
