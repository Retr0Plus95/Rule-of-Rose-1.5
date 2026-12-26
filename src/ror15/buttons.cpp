/* A button as it is drawn on a page of ours: its name on the keyboard or the controller, whichever was used last. Nothing of it lies over the game. */
#include "ror15/ajar.h"
#include "ror15/balance.h"
#include "ror15/controls.h"
#include "ror15/buttons.h"
#include "ror15/debug.h"
#include "ror15/eyes.h"
#include "ror15/dens.h"
#include "ror15/kept.h"
#include "ror15/feel.h"
#include "ror15/lost.h"
#include "ror15/fists.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/yard.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/ui.h"

#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "game/gamtrg.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/io/rosepan_paths.h"
#include "task/tsk_man.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace ror15
{
/* What is written on a button of the controller that is there; its place when that is unknown. */
std::string padName(int button)
{
    static Uint64          s_asked;
    static SDL_GamepadType s_type = SDL_GAMEPAD_TYPE_UNKNOWN;
    if (s_asked == 0 || SDL_GetTicks() - s_asked > 2000)
    {
        s_asked = SDL_GetTicks() + 1;
        int             count = 0;
        SDL_JoystickID *all = SDL_HasGamepad() ? SDL_GetGamepads(&count) : nullptr;
        s_type = all != nullptr && count > 0 ? SDL_GetGamepadTypeForID(all[0]) : SDL_GAMEPAD_TYPE_PS3;
        SDL_free(all);
    }
    switch (SDL_GetGamepadButtonLabelForType(s_type, (SDL_GamepadButton)button))
    {
    case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
    case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
    case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
    case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Cross";
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Circle";
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Square";
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
    default: return button == SDL_GAMEPAD_BUTTON_SOUTH ? "A" : button == SDL_GAMEPAD_BUTTON_EAST ? "B" : button == SDL_GAMEPAD_BUTTON_WEST ? "X" : "Y";
    }
}

/* ---- the drawing ---- */
namespace
{
/* One button, its middle at c: pressed again and again, with small rays. How wide it is comes back. */
float drawOne(ImDrawList *draw, ImVec2 c, float u, const std::string &name, float alpha, bool pressed, bool really)
{
    const int   seed = (int)(ImGui::GetTime() * 4.0) * 17 + (int)name[0];
    const float down = pressed ? 3.0f * u : 0.0f, r = 17.0f * u;
    const auto  ink = [&](ImU32 color) { return crayon::faded(color, alpha); };
    const auto  line = [&](float x, float y, float z, float w, ImU32 color, float wide) { crayon::line(draw, ImVec2(x, y), ImVec2(z, w), ink(color), wide * u, seed + (int)(x + y)); };
    float       half = r;
    if (really)
    {
        constexpr ImU32 BLUE = IM_COL32(70, 98, 150, 255), PINK = IM_COL32(178, 92, 128, 255);
        draw->AddCircleFilled(ImVec2(c.x + 1.5f * u, c.y + 4.0f * u), r, IM_COL32(43, 42, 38, (int)(90.0f * alpha)), 24);
        draw->AddCircleFilled(ImVec2(c.x, c.y + down), r, ink(IM_COL32(236, 226, 203, 255)), 24);
        for (int i = 0; i < 10; i++)
        {
            const float a = (float)i * 0.6283f, b = a + 0.68f;
            line(c.x + std::cos(a) * r, c.y + down + std::sin(a) * r, c.x + std::cos(b) * r, c.y + down + std::sin(b) * r, crayon::INK, 2.0f);
        }
        const float s = r * 0.5f, x = c.x, y = c.y + down;
        if (name == "Cross")
        {
            line(x - s, y - s, x + s, y + s, BLUE, 3.2f);
            line(x + s, y - s, x - s, y + s, BLUE, 3.2f);
        }
        else if (name == "Circle")
            for (int i = 0; i < 8; i++)
                line(x + std::cos((float)i * 0.785f) * s * 1.1f, y + std::sin((float)i * 0.785f) * s * 1.1f, x + std::cos((float)i * 0.785f + 0.85f) * s * 1.1f, y + std::sin((float)i * 0.785f + 0.85f) * s * 1.1f,
                     crayon::ROSE, 3.2f);
        else if (name == "Square")
        {
            line(x - s, y - s, x + s, y - s, PINK, 3.2f);
            line(x + s, y - s, x + s, y + s, PINK, 3.2f);
            line(x + s, y + s, x - s, y + s, PINK, 3.2f);
            line(x - s, y + s, x - s, y - s, PINK, 3.2f);
        }
        else if (name == "Triangle")
        {
            line(x, y - s * 1.2f, x + s * 1.15f, y + s * 0.8f, crayon::LEAF, 3.2f);
            line(x + s * 1.15f, y + s * 0.8f, x - s * 1.15f, y + s * 0.8f, crayon::LEAF, 3.2f);
            line(x - s * 1.15f, y + s * 0.8f, x, y - s * 1.2f, crayon::LEAF, 3.2f);
        }
        else
        {
            crayon::pushHand(26.0f * u);
            const ImVec2 words = ImGui::CalcTextSize(name.c_str());
            draw->AddText(ImVec2(x - words.x * 0.5f, y - words.y * 0.5f), ink(crayon::ROSE), name.c_str());
            crayon::popHand();
        }
    }
    else
    {
        crayon::pushHand((name.size() > 1 ? 21.0f : 25.0f) * u);
        const ImVec2 words = ImGui::CalcTextSize(name.c_str());
        half = std::max(r, words.x * 0.5f + 11.0f * u);
        const ImVec2 a(c.x - half, c.y - r + down), b(c.x + half, c.y + r * 0.8f + down);
        draw->AddRectFilled(ImVec2(a.x, a.y + 3.0f * u), ImVec2(b.x, c.y + r * 0.8f + 5.0f * u), ink(IM_COL32(172, 158, 128, 255)), 5.0f * u);      /* its side */
        draw->AddRectFilled(a, b, ink(IM_COL32(236, 226, 203, 255)), 5.0f * u);
        line(a.x + 2.0f * u, a.y, b.x - 2.0f * u, a.y, crayon::INK, 2.0f);
        line(b.x, a.y + 2.0f * u, b.x, b.y, crayon::INK, 2.0f);
        line(b.x - 1.0f * u, b.y, a.x + 1.0f * u, b.y, crayon::INK, 2.0f);
        line(a.x, b.y, a.x, a.y + 2.0f * u, crayon::INK, 2.0f);
        draw->AddText(ImVec2(c.x - words.x * 0.5f, (a.y + b.y - words.y) * 0.5f), ink(crayon::INK), name.c_str());
        crayon::popHand();
    }
    if (pressed)
        for (int i = 0; i < 5; i++)
        {
            const float a = -2.5f + (float)i * 0.47f, x = std::cos(a), y = std::sin(a), wide = half + 5.0f * u;
            line(c.x + x * wide, c.y + y * (r + 4.0f * u), c.x + x * (wide + 7.0f * u), c.y + y * (r + 11.0f * u), crayon::ROSE, 2.2f);
        }
    return half * 2.0f;
}
} // namespace

void drawGoOn(ImDrawList *draw, ImVec2 c, float u, float alpha)
{
    const bool pad = look::withPad();
    drawOne(draw, c, u, controls::buttonName(controls::CROSS), alpha, std::fmod(ImGui::GetTime(), 1.15) > 0.82, pad);
}

void drawButton(ImDrawList *draw, ImVec2 right, float u, int button, float alpha)
{
    const bool        pad = look::withPad();
    const std::string name = controls::buttonName(button);
    crayon::pushHand((name.size() > 1 ? 21.0f : 25.0f) * u);
    const float half = pad ? 17.0f * u : std::max(17.0f * u, ImGui::CalcTextSize(name.c_str()).x * 0.5f + 11.0f * u);
    crayon::popHand();
    drawOne(draw, ImVec2(right.x - half, right.y), u, name, alpha, false, pad);
}
} // namespace ror15
