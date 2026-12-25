#pragma once

#include <vector>

namespace ror15::ui
{
/* The same picture in crayon, four bytes a point; clear where the paper shows (drawn.cpp). */
std::vector<unsigned char> drawn(const unsigned char *rgba, int w, int h, int seed);
} // namespace ror15::ui
