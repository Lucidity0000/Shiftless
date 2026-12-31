#pragma once
#include "assist.h"

namespace mori::assist {
// Returns a complete spelling, never a multiword edit. The session checks
// the dictionary, permissions, previous rejections and the live caret.
std::optional<Text> trustedWord(View left);

// A review can consult both neighbors, but only the line is editable.
Text proofreadLine(const Job&,Text line,View left,View right);
// A style change is always distinct from a grammar correction.
Text consistentStyle(const Job&,Text passage,Tone tone=Tone::neutral);
}
