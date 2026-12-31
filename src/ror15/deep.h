#pragma once
/* Heavier sounds when she hits: two deep ones under the one of 2006, once they were chosen by ear (deep.cpp; the numbers in deep.def). */

#include <map>
#include <string>

namespace ror15::deep
{
void hits(bool big);                                            /* her blow has landed on somebody. big: it kills, or was drawn back all the way */
void walls(const char *name, bool wood, float loud, float pitch);       /* her weapon has met wood or stone, and this is what one hears of it */
int  tries(const char *kind);                                   /* one hit of that kind as it is chosen now, for the page Feel: only ever at a press. How many sounds, 0: it can't be heard */
void mark();
void facts(std::map<std::string, std::string> *f);              /* what has been played since "mark", for tests */
} // namespace ror15::deep
