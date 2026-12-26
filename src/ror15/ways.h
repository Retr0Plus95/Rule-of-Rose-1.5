/* Over the floor of the room she is in, along its cells and round its walls (goes.cpp). */
#pragma once

#include <array>
#include <vector>

namespace ror15::ways
{
bool open(const float *a, const float *b);                      /* room for a body all along this line */
std::vector<std::array<float, 3>> over(const float *from, const float *to);        /* the corners of the shortest way, the last one is `to`; empty: there is none */
} // namespace ror15::ways
