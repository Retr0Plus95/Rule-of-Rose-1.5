#pragma once

#include <imgui.h>

namespace ror15
{
/* The button that says yes, drawn, its middle at c (buttons.cpp). u: a point of a picture 720 high. */
void drawGoOn(ImDrawList *draw, ImVec2 c, float u, float alpha);
/* Any button (controls::Button), its right end at that place, in the middle of the line. */
void drawButton(ImDrawList *draw, ImVec2 right, float u, int button, float alpha);
} // namespace ror15
