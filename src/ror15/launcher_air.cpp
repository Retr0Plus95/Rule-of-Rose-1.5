/* What lives on the start page besides her: a candle's light that follows the choice, dust in it, and the red string with the rose (launcher.h). Drawn, nothing of it from the disc. */
#include "ror15/launcher.h"

#include "ror15/ui/crayon.h"
#include "ror15/ui/slate.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace ror15::launcher
{
namespace
{
constexpr float TAU = 6.28318f;

/* Light that ends softly: one middle, two rings. */
void glow(ImDrawList *draw, ImVec2 m, float rx, float ry, ImU32 color)
{
    constexpr int  N = 40;
    const ImU32    none = color & ~IM_COL32_A_MASK, half = crayon::faded(color, 0.42f);
    const ImVec2   uv = ImGui::GetFontTexUvWhitePixel();
    const unsigned first = draw->_VtxCurrentIdx;
    draw->PrimReserve(N * 9, 1 + N * 2);
    draw->PrimWriteVtx(m, uv, color);
    for (int i = 0; i < N; i++)
    {
        const float w = TAU * (float)i / N, c = std::cos(w), s = std::sin(w);
        draw->PrimWriteVtx(ImVec2(m.x + c * rx * 0.45f, m.y + s * ry * 0.45f), uv, half);
        draw->PrimWriteVtx(ImVec2(m.x + c * rx, m.y + s * ry), uv, none);
    }
    for (int i = 0; i < N; i++)
    {
        const unsigned a = first + 1 + (unsigned)i * 2, b = first + 1 + (unsigned)((i + 1) % N) * 2;
        for (const unsigned k : { first, a, b, a, a + 1, b + 1, a, b + 1, b })
            draw->PrimWriteIdx((ImDrawIdx)k);
    }
}

float flicker(float t)
{
    return 1.0f + 0.07f * std::sin(t * 7.1f) + 0.05f * std::sin(t * 12.7f + 1.0f) + 0.04f * std::sin(t * 23.3f + 2.0f) + 0.07f * std::sin(t * 2.3f);
}

void flower(ImDrawList *draw, ImVec2 at, float r, float t)
{
    const float a0 = 0.25f * std::sin(t * 1.3f);
    draw->AddCircleFilled(ImVec2(at.x + r * 0.2f, at.y + r * 0.35f), r * 1.15f, IM_COL32(0, 0, 0, 90), 20);
    for (int k = 0; k < 5; k++)
    {
        const ImVec2 p(at.x + std::cos(a0 + (float)k * TAU / 5.0f) * r * 0.6f, at.y + std::sin(a0 + (float)k * TAU / 5.0f) * r * 0.6f);
        draw->AddCircleFilled(p, r * 0.6f, IM_COL32(128, 22, 32, 255), 16);
        draw->AddCircle(p, r * 0.6f, IM_COL32(70, 8, 16, 220), 16, r * 0.1f);
    }
    draw->AddCircleFilled(at, r * 0.7f, IM_COL32(160, 34, 44, 255), 18);
    ImVec2 way[28];
    for (int q = 0; q < 28; q++)
        way[q] = ImVec2(at.x + std::cos(a0 + (float)q * 0.45f) * r * 0.7f * (float)q / 27.0f, at.y + std::sin(a0 + (float)q * 0.45f) * r * 0.7f * (float)q / 27.0f);
    draw->AddPolyline(way, 28, IM_COL32(232, 120, 118, 255), 0, std::max(1.0f, r * 0.13f));
}
} // namespace

void candle(ImDrawList *draw, ImVec2 at, float wide, float u, float there)
{
    const float f = flicker((float)slate::now());
    glow(draw, at, (wide + 170.0f * u) * f, 96.0f * u * f, IM_COL32(255, 158, 74, (int)(34.0f * there)));
    glow(draw, at, (wide * 0.6f + 60.0f * u) * f, 34.0f * u * f, IM_COL32(255, 196, 120, (int)(26.0f * there)));
}

void dust(ImDrawList *draw, ImVec2 a, ImVec2 b, ImVec2 light, float u, float there)
{
    const float t = (float)slate::now(), W = b.x - a.x, H = b.y - a.y;
    for (int i = 0; i < 44; i++)
    {
        const float one = crayon::wobble(900, i) * 0.5f + 0.5f, two = crayon::wobble(901, i) * 0.5f + 0.5f, three = crayon::wobble(902, i) * 0.5f + 0.5f;
        const float x = std::fmod(std::fabs(one) * 7.3f + (three - 0.5f) * t * 0.006f + 0.01f * std::sin(t * 0.7f + three * 9.0f) + 4.0f, 1.0f), y = std::fmod(std::fabs(two) * 5.9f + 400.0f - t * (0.006f + 0.010f * three), 1.0f);
        const ImVec2 p(a.x + x * W, a.y + y * H);
        const float  far = std::hypot((p.x - light.x) / (360.0f * u), (p.y - light.y) / (220.0f * u)), lit = 0.22f + 0.78f * std::exp(-far * far);
        draw->AddCircleFilled(p, (0.5f + 0.7f * three) * u, IM_COL32(255, 222, 170, (int)(120.0f * there * lit * (0.5f + 0.5f * std::sin(t * 0.9f + one * 20.0f)))), 8);
    }
}

/* From the left edge of the picture down to the chosen word, under it, once round itself, and the rose. drawn: 0 to 1, how much of it is there yet. */
void redString(ImDrawList *draw, ImVec2 a, float left, float y, float wide, float u, float drawn, float there, float swings)
{
    const float t = (float)slate::now(), end = left + wide + 16.0f * u, top = a.y + 118.0f * u;
    const auto  moves = [&](float much, float at) { return much * u * std::sin(t * 1.7f + at); };
    std::vector<ImVec2> p = { ImVec2(a.x - 6.0f * u, top - 6.0f * u), ImVec2(a.x + 13.0f * u, top + moves(1.0f, 0.0f)), ImVec2(a.x + 24.0f * u, top + (y - top) * 0.3f + moves(0.6f, 1.0f)),
                              ImVec2(a.x + 20.0f * u + moves(1.6f, 2.0f), top + (y - top) * 0.66f), ImVec2(a.x + 26.0f * u + moves(1.0f, 1.0f), y - 12.0f * u), ImVec2(left - 3.0f * u, y + 1.5f * u) };
    for (int k = 1; k < 5; k++)
        p.emplace_back(left + (end - left) * (float)k / 5.0f, y + (k % 2 != 0 ? 1.6f : -1.0f) * u + moves(0.5f, (float)k));
    p.emplace_back(end - 6.0f * u, y - 5.5f * u - swings * 5.0f * u);
    p.emplace_back(end - 14.0f * u, y - 2.0f * u);
    p.emplace_back(end - 5.0f * u, y + 3.5f * u);
    p.emplace_back(end + 4.0f * u, y - 1.0f * u);
    std::vector<ImVec2> way;
    const int           last = (int)p.size() - 1;
    for (int i = 0; i < last; i++)
    {
        const ImVec2 q0 = p[(std::size_t)std::max(i - 1, 0)], q1 = p[(std::size_t)i], q2 = p[(std::size_t)i + 1], q3 = p[(std::size_t)std::min(i + 2, last)];
        for (int k = 0; k < 14; k++)
        {
            const float s = (float)k / 14.0f, s2 = s * s, s3 = s2 * s;
            const auto  at = [&](float v0, float v1, float v2, float v3) { return 0.5f * (2.0f * v1 + (v2 - v0) * s + (2.0f * v0 - 5.0f * v1 + 4.0f * v2 - v3) * s2 + (3.0f * v1 - v0 - 3.0f * v2 + v3) * s3); };
            way.emplace_back(at(q0.x, q1.x, q2.x, q3.x), at(q0.y, q1.y, q2.y, q3.y));
        }
    }
    way.push_back(p.back());
    const int many = (int)((float)way.size() * std::clamp(drawn, 0.0f, 1.0f));
    if (many < 2)
        return;
    std::vector<ImVec2> under(way.begin(), way.begin() + many);
    for (ImVec2 &one : under)
        one = ImVec2(one.x + 0.9f * u, one.y + 1.9f * u);
    draw->AddPolyline(under.data(), many, IM_COL32(0, 0, 0, (int)(130.0f * there)), 0, 1.5f * u);
    draw->AddPolyline(way.data(), many, IM_COL32(150, 27, 37, (int)(255.0f * there)), 0, 1.5f * u);
    float gone = 0.0f;                          /* it is twisted: small light strokes across it */
    for (int i = 1; i < many; i++)
    {
        const ImVec2 q = way[(std::size_t)i];
        gone += std::hypot(q.x - way[(std::size_t)i - 1].x, q.y - way[(std::size_t)i - 1].y);
        if (gone < 2.6f * u)
            continue;
        gone = 0.0f;
        draw->AddLine(ImVec2(q.x - 0.5f * u, q.y + 0.6f * u), ImVec2(q.x + 0.5f * u, q.y - 0.6f * u), IM_COL32(228, 100, 96, (int)(230.0f * there)), std::max(1.0f, 0.5f * u));
    }
    if (drawn >= 1.0f && there > 0.6f)
        flower(draw, ImVec2(end + 8.0f * u, y - 1.5f * u), 4.6f * u, t);
}
} // namespace ror15::launcher
