/* A skipped scene is told by a storybook (no ROM counterpart): its pages fly, and each has a picture of what is skipped, in crayon. The red thread marks the place, and pulls
 * the last picture open when she can move again. The paper is mods/ror15/storybook (art/storybook.py), the pictures are made while it runs and kept nowhere. */
#pragma once

struct ImDrawList;
struct ImVec2;

namespace ror15::storybook
{
void opens();                                               /* the pages begin to turn */
void closes();                                              /* she can move again */
bool shows();                                               /* something of it is still to be drawn: for a moment after closes() too */
void draws(ImDrawList *draw, const ImVec2 &a, const ImVec2 &b);     /* a, b: the picture of the game */
bool waits();                                               /* its next photo is due: whoever films the game lets it go first */
int  pages();                                               /* for tests: how many pictures came */
} // namespace ror15::storybook
