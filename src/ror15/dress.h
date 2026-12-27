/* What she wears (design/sewing-room.md, no ROM counterpart). So far one row: her own dress out of the Sewing Room, which is her usual one in the colour of the washhouse's cloth.
 * How it is meant to look isn't decided yet, and other clothes come later: each is one more row of the table, "dress" in mods/ror15/yard/places.txt (sewing.cpp reads it). In a scene she
 * wears what 2006 gave her. */
#pragma once

#include <sstream>
#include <string>

namespace ror15::dress
{
void clears();
bool reads(std::istringstream &in);                             /* dress NAME BODY RED GREEN BLUE MATERIAL ...: body 0 is her usual one; the colour is a factor on the light; which of the body's materials are cloth */
void wears(const std::string &name);                            /* every step; empty: as in 2006 */
std::string now();

const void *of(const void *root);                               /* while a figure is written down: what colours it, or null */
extern const void *drawing;                                     /* and while it is drawn */
const float *dyes(int material);                                /* the colour of this part of it, or null */
} // namespace ror15::dress
