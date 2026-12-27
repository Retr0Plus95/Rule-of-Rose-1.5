/* Over the floor of the room she is in, along its cells and round its walls (goes.cpp). */
#pragma once

#include <array>
#include <string>
#include <vector>

namespace ror15::ways
{
bool open(const float *a, const float *b);                      /* room for a body all along this line */
std::vector<std::array<float, 3>> over(const float *from, const float *to);        /* the corners of the shortest way, the last one is `to`; empty: there is none */
/* What the floor is made of, as the game knows it for the sound of her steps (maglifepc.cpp, s_pcStepSe). */
enum Ground { NOTHING, WOOD, METAL, METAL_N, STONE, SOIL, GRASS, LADDER, METAL_S, CELLAR, CARPET, WATER, GROUNDS };
extern const char *const GROUND[GROUNDS];
Ground ground(const float *at);
std::string grounds();                                          /* for tests: this room's own floor, and every part of it that is something else */
} // namespace ror15::ways
