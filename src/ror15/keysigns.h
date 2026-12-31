/* The game's own button signs as keys, for whoever plays with the keyboard (keysigns.cpp). */
#pragma once

#include <map>
#include <string>

#include "sdk/eetypes.h"

struct SprMan;
struct SprSprite;

namespace ror15::keysigns
{
/* What is painted in the place of a sign of 2006: a picture of our own. Everything in 1/16 of a pixel, as the sprites have it. */
struct Sign
{
    u_long *regs;                               /* the picture, for i3dPktRefTexRegs */
    int     w, h;                               /* so much of it, from its upper left corner */
    int     right;                              /* so far the place moves to the right, below 0 to the left */
};
/* A sprite with this picture of the menus is about to be painted: false, and it stays as it is; no regs: it goes off. */
bool        of(const char *picture, const SprMan &all, const SprSprite &one, Sign *out);

const char *words(const char *text);            /* a text of the game that names a button: with the key's name, or as it was */

void        facts(std::map<std::string, std::string> *f);
} // namespace ror15::keysigns
