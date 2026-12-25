/* A photo as a child draws the place: few crayons, strokes all in one direction, darker where it is dark, wobbly outlines, a rim that isn't straight. */
#include "ror15/ui/drawn.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ror15::ui
{
namespace
{
using Field = std::vector<float>;

float hashed(int x, int y, int seed)
{
    unsigned n = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)seed * 2246822519u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (float)((n ^ (n >> 16)) & 0xffff) / 65535.0f;
}

/* Soft noise, 0..1, so many points from one bump to the next. */
float soft(float x, float y, float size, int seed)
{
    x /= size, y /= size;
    const int   i = (int)std::floor(x), j = (int)std::floor(y);
    const float u = x - (float)i, v = y - (float)j, s = u * u * (3.0f - 2.0f * u), t = v * v * (3.0f - 2.0f * v);
    return (hashed(i, j, seed) * (1 - s) + hashed(i + 1, j, seed) * s) * (1 - t) + (hashed(i, j + 1, seed) * (1 - s) + hashed(i + 1, j + 1, seed) * s) * t;
}

void blur(Field &f, int w, int h, int r)                        /* twice a box, along and down */
{
    Field g(f.size());
    for (int turn = 0; turn < 2; turn++)
    {
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                float sum = 0.0f;
                for (int k = -r; k <= r; k++)
                    sum += f[(size_t)(y * w + std::clamp(x + k, 0, w - 1))];
                g[(size_t)(y * w + x)] = sum / (float)(2 * r + 1);
            }
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                float sum = 0.0f;
                for (int k = -r; k <= r; k++)
                    sum += g[(size_t)(std::clamp(y + k, 0, h - 1) * w + x)];
                f[(size_t)(y * w + x)] = sum / (float)(2 * r + 1);
            }
    }
}

float share(Field f, float part)                                /* so many of all are below it */
{
    const auto at = f.begin() + (long)((float)(f.size() - 1) * part);
    std::nth_element(f.begin(), at, f.end());
    return *at;
}
} // namespace

std::vector<unsigned char> drawn(const unsigned char *rgba, int w, int h, int seed)
{
    constexpr float INK[3] = { 43, 42, 38 };
    constexpr float PENS[][3] = { { 62, 58, 54 }, { 104, 78, 58 }, { 162, 53, 64 }, { 176, 124, 40 }, { 95, 122, 58 }, { 76, 98, 140 }, { 134, 96, 62 }, { 128, 118, 104 } };
    const size_t         n = (size_t)(w * h);
    std::array<Field, 3> c;
    Field                light(n), edge(n);
    for (Field &f : c)
        f.resize(n);
    for (size_t i = 0; i < n; i++)
        light[i] = (0.3f * rgba[i * 4] + 0.59f * rgba[i * 4 + 1] + 0.11f * rgba[i * 4 + 2]) / 255.0f;
    const float low = share(light, 0.03f), high = std::max(low + 0.02f, share(light, 0.985f)), middle = std::clamp((share(light, 0.5f) - low) / (high - low), 0.03f, 0.9f);
    const float bend = std::clamp(std::log(0.45f) / std::log(middle), 0.4f, 1.3f);              /* a room by night has its shapes too */
    for (size_t i = 0; i < n; i++)
        for (int k = 0; k < 3; k++)
            c[(size_t)k][i] = std::pow(std::clamp((rgba[i * 4 + (size_t)k] / 255.0f - low) / (high - low), 0.0f, 1.0f), bend);
    for (size_t i = 0; i < n; i++)
        light[i] = 0.3f * c[0][i] + 0.59f * c[1][i] + 0.11f * c[2][i];
    for (Field &f : c)
        blur(f, w, h, 3);
    Field lines = light;
    blur(lines, w, h, 1);
    for (int y = 1; y < h - 1; y++)
        for (int x = 1; x < w - 1; x++)
        {
            const size_t i = (size_t)(y * w + x);
            edge[i] = std::hypot(lines[i + 1] - lines[i - 1], lines[i + (size_t)w] - lines[i - (size_t)w]);
        }
    const float from = std::max(share(edge, 0.86f), 0.02f), until = std::max(share(edge, 0.97f), from + 0.02f);

    std::vector<unsigned char> out(n * 4);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            const float X = (float)x, Y = (float)y;
            /* the hand trembles */
            const int    sx = std::clamp(x + (int)std::lround((soft(X, Y, 24, seed) - 0.5f) * 6.0f), 0, w - 1), sy = std::clamp(y + (int)std::lround((soft(X, Y, 24, seed + 1) - 0.5f) * 6.0f), 0, h - 1);
            const size_t i = (size_t)(sy * w + sx), o = (size_t)(y * w + x) * 4;
            const float  r = c[0][i], g = c[1][i], b = c[2][i], mean = (r + g + b) / 3.0f;
            float        color[3] = { r, g, b }, best = 1e9f;
            int          pen = 0;
            for (float &v : color)
                v = std::clamp(mean + (v - mean) * 2.8f, 0.0f, 1.0f) * 255.0f;
            for (int k = 0; k < (int)std::size(PENS); k++)
            {
                const float d = std::hypot(color[0] - PENS[k][0], color[1] - PENS[k][1], color[2] - PENS[k][2]);
                if (d < best)
                    best = d, pen = k;
            }
            const float dark = 1.0f - mean, grain = 0.55f * soft(X, Y, 2.2f, seed + 3) + 0.45f * hashed(x, y, seed + 4);
            const float hatch = 0.5f + 0.5f * std::sin((X * 0.62f + Y + (soft(X, Y, 38, seed + 5) - 0.5f) * 11.0f) * 1.2f), cross = 0.5f + 0.5f * std::sin((Y - X * 0.8f + (soft(X, Y, 30, seed + 6) - 0.5f) * 9.0f) * 1.05f);
            float       on = std::clamp(dark * 1.3f - 0.18f - hatch * 0.5f, 0.0f, 1.0f) + std::clamp(dark - 0.6f - cross * 0.35f, 0.0f, 1.0f) * 0.9f;
            on = std::min(on * 1.6f, 0.92f) * std::clamp((grain - 0.2f + on * 0.16f) * 2.4f, 0.0f, 1.0f);
            const float line = std::clamp((edge[i] - from) / (until - from), 0.0f, 1.0f) * std::clamp((grain - 0.08f) * 2.6f, 0.0f, 1.0f);
            /* not to the edge of the paper */
            const float rim = std::clamp((std::min({ X, (float)w - 1 - X, Y, (float)h - 1 - Y }) - 5.0f - soft(X, Y, 13, seed + 7) * 13.0f) / 2.5f, 0.0f, 1.0f);
            const float over = line * 0.92f, covers = over + on * (1.0f - over);
            for (int k = 0; k < 3; k++)
                out[o + (size_t)k] = (unsigned char)std::clamp(covers > 0.0f ? (INK[k] * over + PENS[pen][k] * on * (1.0f - over)) / covers : PENS[pen][k], 0.0f, 255.0f);
            out[o + 3] = (unsigned char)(255.0f * covers * rim);
        }
    return out;
}
} // namespace ror15::ui
