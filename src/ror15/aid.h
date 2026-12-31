/* Puzzle help: early, late or never (design/chapter-one.md, 615; no ROM counterpart). One choice of the player for all the help that chapter 1 gives without a word: the clearer drawings after wrong
 * drawers, the look down at herself in the Sewing Room, children who look less far when she was caught, the doll that turns its head. Late is how each of them was made. Nothing of it is ever needed. */
#pragma once

#include "ror15/feel.h"

#include <climits>
#include <cmath>

namespace ror15::aid
{
enum How { NEVER, LATE, EARLY };
inline How how() { return feel().puzzle_help < 0.5f ? NEVER : feel().puzzle_help < 1.5f ? LATE : EARLY; }
inline int after(int early, int late) { return how() == NEVER ? INT_MAX : how() == EARLY ? early : late; }          /* so many mistakes until it helps */
inline const char *name() { return how() == NEVER ? "never" : how() == LATE ? "late" : "early"; }
} // namespace ror15::aid
