/* A sound of another chapter (no ROM counterpart). The game has one chapter's pack of sounds in its memory at a time, a third of a megabyte, and no room for a
 * second one. Of one single sound out of such a pack a small pack is made, and that has room (cuts.cpp). */
#pragma once

namespace ror15::cuts
{
int  plays(const char *name, int left, int right, float pitch);         /* by its name in the game's table; loudness 0 to 127. Its number, or -1: it isn't there */
void forgets();                                                 /* she goes to another room: the memory is the game's again, as soon as they have faded */
void step();                                                    /* every step, also when nobody plays */
} // namespace ror15::cuts
