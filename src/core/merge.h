#pragma once

#include "document.h"

namespace topdo {

// Merges two edited copies of a todo file, line by line, given the version both started from.
// See docs/design/sync.md, "The merge".
//
// The lines all three share split the files into stretches. In each stretch:
// - a side that left it as in `base` takes the other side's version;
// - two sides that made the same change take it once;
// - a side that only added lines before or after the stretch of `base` takes the other side's
//   version with those lines around it;
// - two sides that changed it differently keep both: every line that either side added or
//   changed, a line both sides hold once, each in the place it had among the lines of `base`. A
//   line of `base` that one side removed or changed stays out, even where the other side kept
//   it. No edit is dropped.
Document merge3(const Document &base, const Document &local, const Document &remote);

} // namespace topdo
