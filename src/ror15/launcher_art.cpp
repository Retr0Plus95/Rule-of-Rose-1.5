/* The letters of the title, for the launcher (launcher.h). "New Game", "Load Game", "Option" and the big name are cut out of the pictures on the player's disc while the
 * game runs; the words 2006 didn't have are written here in the same hand, with a pen as wide as that one, three times each: what is chosen lives, as it did then. */
#include "ror15/launcher.h"

#include "ror15/ui/slate.h"
#include "ror15/ui/ui.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <future>
#include <string>
#include <vector>

namespace ror15::launcher
{
namespace
{
using Way = std::vector<ImVec2>;
struct Letter
{
    char             sign;
    float            wide;
    std::vector<Way> ways;                      /* x to the right, y up from the line, in pixels of 2006 */
};
const Letter HAND[] = {
    { 'W', 17.0f, { { { 1, 12 }, { 2.8f, 14 }, { 4.2f, 11.5f }, { 3.6f, 1.2f }, { 9.6f, 12.5f }, { 9.2f, 1.2f }, { 16.5f, 14.6f }, { 18.4f, 13.2f } } } },
    { 'G', 11.4f, { { { 10.4f, 12.2f }, { 9, 14.6f }, { 5.6f, 13 }, { 2.4f, 8 }, { 2.4f, 3.6f }, { 5, 2.8f }, { 8.6f, 6.6f }, { 9.6f, 8 }, { 8.4f, 2.4f }, { 5.2f, -3.4f }, { 1.6f, -3 }, { 3.4f, -0.4f }, { 11.6f, 3 } } } },
    { 'h', 9.3f, { { { -0.6f, 1.2f }, { 3.6f, 7.5f }, { 7.2f, 15.2f }, { 6.4f, 16.6f }, { 4.8f, 13 }, { 1.4f, 0.2f }, { 3.6f, 5.2f }, { 6.2f, 7.2f }, { 6.8f, 5.4f }, { 6, 1.4f }, { 7.2f, 0.3f }, { 9.6f, 2.4f } } } },
    { 'k', 9.2f, { { { -0.6f, 1.2f }, { 3.6f, 7.5f }, { 7.2f, 15.2f }, { 6.4f, 16.6f }, { 4.8f, 13 }, { 1.4f, 0.2f } }, { { 2.4f, 3.4f }, { 5.2f, 6.8f }, { 7, 6.8f }, { 6.2f, 4.8f }, { 3.4f, 3.8f }, { 5.6f, 1 }, { 7, 0.3f }, { 9.4f, 2.4f } } } },
    { 'a', 8.6f, { { { 6.8f, 6.4f }, { 4.6f, 7.2f }, { 1.8f, 5 }, { 1, 1.8f }, { 2.4f, 0.2f }, { 5, 2.6f }, { 7, 6.8f }, { 6, 2 }, { 6.6f, 0.3f }, { 8.8f, 2.4f } } } },
    { 't', 5.6f, { { { -0.4f, 1.6f }, { 2.4f, 6 }, { 4.8f, 11.6f }, { 2.4f, 3.6f }, { 2.2f, 0.8f }, { 3.4f, 0.3f }, { 5.8f, 2.4f } }, { { 1.4f, 7.6f }, { 6.6f, 8.6f } } } },
    { 'i', 4.6f, { { { -0.4f, 1.6f }, { 2.6f, 6.8f }, { 1.6f, 2 }, { 2.2f, 0.3f }, { 4.8f, 2.4f } }, { { 3.8f, 10.2f }, { 4.1f, 10.6f } } } },
    { 's', 5.6f, { { { -0.4f, 1.4f }, { 3.8f, 7.8f }, { 3.6f, 5.4f }, { 4.6f, 2.2f }, { 3, 0.2f }, { 0.8f, 1 } }, { { 3, 0.2f }, { 5.8f, 2.2f } } } },
    { 'n', 9.4f, { { { -0.2f, 4.6f }, { 1.8f, 7 }, { 2, 5 }, { 1, 0.2f }, { 3.4f, 5 }, { 6, 7 }, { 6.6f, 5.2f }, { 5.8f, 1.6f }, { 7, 0.3f }, { 9.6f, 2.4f } } } },
    { 'e', 6.0f, { { { -0.4f, 2.2f }, { 3.4f, 4 }, { 4.8f, 6.2f }, { 3.6f, 7.2f }, { 1.4f, 4.6f }, { 1.4f, 1.4f }, { 3, 0.2f }, { 6.2f, 2.6f } } } },
    { 'w', 10.8f, { { { -0.2f, 4.6f }, { 2, 7 }, { 1.8f, 3 }, { 2.4f, 0.4f }, { 5.4f, 3.4f }, { 6.4f, 6.4f }, { 5.8f, 2.4f }, { 6.6f, 0.3f }, { 9.4f, 3.6f }, { 9.6f, 6.8f }, { 11.6f, 6 } } } },
    { 'o', 6.8f, { { { 4.4f, 7 }, { 1.8f, 5.4f }, { 1, 2 }, { 2.6f, 0.2f }, { 5, 2 }, { 5.6f, 5.2f }, { 4.2f, 7.1f }, { 4, 5.6f }, { 7, 5.4f } } } },
    { 'r', 6.2f, { { { -0.2f, 4.6f }, { 1.8f, 7.2f }, { 2, 5 }, { 1, 0.2f }, { 3, 4.6f }, { 5, 7 }, { 6, 6 } } } },
    { 'p', 7.6f, { { { -0.2f, 3.6f }, { 2.6f, 7.6f }, { 0.2f, -2.6f }, { -1.4f, -6.6f }, { 2.4f, 3.4f }, { 5, 7 }, { 6.4f, 5.4f }, { 5, 1.4f }, { 2.6f, 0.4f } } } },
    { 'S', 9.8f, { { { 9.8f, 12 }, { 8.2f, 14.6f }, { 5.2f, 13.8f }, { 4.2f, 11 }, { 6.6f, 7.6f }, { 7, 3.6f }, { 4.4f, 0.5f }, { 1, 0.8f }, { -0.2f, 3 } } } },
    { 'C', 10.6f, { { { 9.6f, 11.4f }, { 8, 14.4f }, { 4.4f, 13.4f }, { 1.4f, 8.6f }, { 1.2f, 3.6f }, { 4, 0.4f }, { 7.4f, 1.2f }, { 10.2f, 4 } } } },
    { 'Q', 12.6f, { { { 9.2f, 13.2f }, { 5.6f, 14.6f }, { 2, 10.6f }, { 1.4f, 4.6f }, { 4.4f, 0.8f }, { 8.6f, 3 }, { 10.6f, 8.6f }, { 9.2f, 13.2f }, { 6.6f, 13.6f } }, { { 5.6f, 4.4f }, { 8.2f, 1.6f }, { 12.4f, -1 } } } },
    { 'u', 9.2f, { { { -0.2f, 4.6f }, { 1.8f, 7 }, { 1.6f, 2.4f }, { 3, 0.3f }, { 5.6f, 3 }, { 6.9f, 6.9f }, { 6.3f, 2 }, { 7.2f, 0.3f }, { 9.4f, 2.4f } } } },
    { 'g', 8.2f, { { { 6.6f, 6.4f }, { 4.4f, 7.2f }, { 1.6f, 5 }, { 1.2f, 2.2f }, { 2.8f, 0.8f }, { 5.2f, 3 }, { 6.9f, 6.8f }, { 5.6f, -1 }, { 3.4f, -5.4f }, { 1.2f, -4.6f }, { 3, -1.6f }, { 8.4f, 2.4f } } } },
};
constexpr const char *OURS[] = { "Go on", "What is new", "Workshop", "Settings", "Quit", "Chapters" };
constexpr int         WIDE = 110, HIGH = 30, FINE = 4, TURNS = 3, LINE = 20;    /* the field of a word, how much finer than 2006 it is written, how often, and its line */
constexpr float       LEFT = 6.0f, SMALL = 0.9f;                                /* as large as "New Game" */
constexpr int         OURS_W = WIDE * FINE * TURNS, OURS_H = HIGH * FINE * (int)std::size(OURS);
constexpr int         NAME_X = 84, NAME_Y = 108, NAME_W = 352, NAME_H = 190;    /* the big name in titlebg.tm2 */

struct Theirs                                   /* a word of 2006 in ti_06.tm2: its row, where it begins and ends, and its line */
{
    const char *name;
    int         top, left, right, line;
} constexpr THEIRS[] = { { "New Game", 0, 5, 68, 20 }, { "Load Game", 26, 1, 70, 18 }, { "Option", 52, 16, 57, 16 } };

struct Made
{
    std::vector<unsigned char> ours, theirs, name;
    float                      wide[std::size(OURS)] = {};
    bool                       good = false;
};
ImTextureData *s_ours, *s_theirs, *s_name;
float          s_wide[std::size(OURS)];

float chance(int x, int y, int seed)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffff) / 32767.5f - 1.0f;
}

void dot(std::vector<unsigned char> &to, int left, int top, float x, float y, float r)
{
    for (int j = std::max(0, (int)(y - r - 3)); j <= std::min(HIGH * FINE - 1, (int)(y + r + 3)); j++)
        for (int i = std::max(0, (int)(x - r - 3)); i <= std::min(WIDE * FINE - 1, (int)(x + r + 3)); i++)
        {
            const float    ink = std::clamp((r + 1.7f - std::hypot((float)i - x, (float)j - y)) / 3.4f, 0.0f, 1.0f);
            unsigned char &p = to[(std::size_t)((top + j) * OURS_W + left + i) * 4 + 3];
            p = std::max(p, (unsigned char)(ink * 238.0f));
        }
}

float write(std::vector<unsigned char> &to, int row, int turn)
{
    float x = LEFT;
    int   n = 0;
    for (const char *c = OURS[row]; *c != '\0'; c++, n++)
    {
        const auto l = std::find_if(std::begin(HAND), std::end(HAND), [&](const Letter &one) { return one.sign == *c; });
        if (l == std::end(HAND))
        {
            x += 5.0f * SMALL;
            continue;
        }
        const float up = chance(n, row, 3) * 0.4f;
        for (int w = 0; w < (int)l->ways.size(); w++)
        {
            Way p = l->ways[(std::size_t)w];
            for (int i = 0; i < (int)p.size(); i++)
                p[(std::size_t)i] = ImVec2(p[(std::size_t)i].x + chance(i, n * 8 + w, turn * 31 + row + 5) * 0.28f, p[(std::size_t)i].y + up + chance(i, n * 8 + w, turn * 31 + row + 9) * 0.28f);
            for (std::size_t i = 0; i + 1 < p.size(); i++)
                for (int k = 0; k < 16; k++)
                {
                    const ImVec2 a = p[i > 0 ? i - 1 : 0], b = p[i], d = p[i + 1], e = p[std::min(i + 2, p.size() - 1)];
                    const float  t = (float)k / 16.0f;
                    const auto   soft = [&](float q0, float q1, float q2, float q3) { return 0.5f * (2 * q1 + (q2 - q0) * t + (2 * q0 - 5 * q1 + 4 * q2 - q3) * t * t + (3 * q1 - q0 - 3 * q2 + q3) * t * t * t); };
                    const float  px = soft(a.x, b.x, d.x, e.x), py = soft(a.y, b.y, d.y, e.y);
                    dot(to, turn * WIDE * FINE, row * HIGH * FINE, (x + px * SMALL) * FINE, ((float)LINE - py * SMALL) * FINE, (0.62f + 0.17f * std::sin(px * 1.7f + py)) * FINE);
                }
        }
        x += l->wide * SMALL;
    }
    return x - LEFT;
}

Made make(slate::Pixels title, slate::Pixels words)
{
    Made out;
    if (title.w < NAME_X + NAME_W || title.h < NAME_Y + NAME_H || words.w < 128 || words.h < 256)
        return out;
    out.ours.assign((std::size_t)(OURS_W * OURS_H) * 4, 255);
    for (std::size_t i = 3; i < out.ours.size(); i += 4)
        out.ours[i] = 0;
    for (int row = 0; row < (int)std::size(OURS); row++)
        for (int turn = 0; turn < TURNS; turn++)
            out.wide[row] = write(out.ours, row, turn);
    out.theirs.assign((std::size_t)(128 * 256) * 4, 255);
    for (int y = 0; y < 256; y++)
        for (int x = 0; x < 128; x++)
            out.theirs[(std::size_t)(y * 128 + x) * 4 + 3] = x < 76 ? words.rgba[(std::size_t)(y * words.w + x) * 4 + 3] : 0;
    /* the name: what is lighter than the sky round it */
    const auto light = [&](int x, int y) {
        const unsigned char *p = &title.rgba[(std::size_t)(std::clamp(y, 0, title.h - 1) * title.w + std::clamp(x, 0, title.w - 1)) * 4];
        return ((float)p[0] + (float)p[1] + (float)p[2]) / 3.0f;
    };
    out.name.assign((std::size_t)(NAME_W * NAME_H) * 4, 255);
    for (std::size_t i = 3; i < out.name.size(); i += 4)
        out.name[i] = 0;
    for (int y = 0; y < NAME_H; y++)
        for (int x = 0; x < NAME_W; x++)
        {
            float sky = 255.0f;                 /* the darkest, softly, of what lies round it */
            for (int k = 0; k < 24; k++)
            {
                const float a = (float)k * 0.2618f, r = k % 2 == 0 ? 7.0f : 13.0f;
                const int   i = NAME_X + x + (int)(std::cos(a) * r), j = NAME_Y + y + (int)(std::sin(a) * r);
                sky = std::min(sky, (light(i, j) + light(i + 1, j) + light(i, j + 1) + light(i + 1, j + 1)) * 0.25f);
            }
            const float edge = std::min({ (float)x, (float)y, (float)(NAME_W - 1 - x), (float)(NAME_H - 1 - y), 4.0f }) / 4.0f;
            if ((y > 166 && x < 262) || (y < 68 && x > 302))    /* bits of the hill and of a cloud */
                continue;
            out.name[(std::size_t)(y * NAME_W + x) * 4 + 3] = (unsigned char)(255.0f * edge * std::clamp((light(NAME_X + x, NAME_Y + y) - sky - 16.0f) / 48.0f, 0.0f, 1.0f));
        }
    out.good = true;
    return out;
}

ImTextureData *shown(const std::vector<unsigned char> &rgba, int w, int h)
{
    ImTextureData *t = ui::textureOf(w, h);
    std::memcpy(t->GetPixels(), rgba.data(), rgba.size());
    ui::filled(t);
    return t;
}

int ours(const std::string &words)
{
    for (int i = 0; i < (int)std::size(OURS); i++)
        if (words == OURS[i])
            return i;
    return -1;
}

const Theirs *theirs(const std::string &words)
{
    for (const Theirs &t : THEIRS)
        if (words == t.name)
            return &t;
    return nullptr;
}
} // namespace

bool lettersReady()
{
    static std::future<Made> s_coming;
    static bool              s_asked;
    if (s_name != nullptr)
        return true;
    if (!s_asked)
    {
        s_asked = true;
        s_coming = std::async(std::launch::async, make, slate::fromDisc("data/mnurpk/mnutitle.rpk", "titlebg.tm2"), slate::fromDisc("data/mnurpk/mnutitle.rpk", "ti_06.tm2"));
    }
    if (!s_coming.valid() || s_coming.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return false;
    const Made m = s_coming.get();
    if (!m.good)
        return false;
    std::copy(std::begin(m.wide), std::end(m.wide), std::begin(s_wide));
    s_ours = shown(m.ours, OURS_W, OURS_H);
    s_theirs = shown(m.theirs, 128, 256);
    s_name = shown(m.name, NAME_W, NAME_H);
    return true;
}

float titleWide(const std::string &words, float u)
{
    if (const int i = ours(words); i >= 0)
        return s_wide[i] * u * slate::WIDER;
    const Theirs *t = theirs(words);
    return t != nullptr ? (float)(t->right - t->left) * u * slate::WIDER : slate::handWide(words, u);
}

void titleHand(ImDrawList *draw, ImVec2 at, float u, const std::string &words, ImU32 color, bool lives)
{
    if (!lettersReady())
        return;
    const float x = u * slate::WIDER;
    const int   turn = lives ? (int)(slate::now() * 8.0) % TURNS : 0;
    if (const int i = ours(words); i >= 0)
    {
        const ImVec2 p(at.x - LEFT * x, at.y - (float)LINE * u);
        draw->AddImage(s_ours->GetTexRef(), p, ImVec2(p.x + (float)WIDE * x, p.y + (float)HIGH * u), ImVec2((float)turn / TURNS, (float)i / (float)std::size(OURS)), ImVec2((float)(turn + 1) / TURNS, (float)(i + 1) / (float)std::size(OURS)), color);
    }
    else if (const Theirs *t = theirs(words))
    {
        const ImVec2 p(at.x - (float)t->left * x, at.y - (float)t->line * u);
        const float  top = (float)(t->top + turn * 78);
        draw->AddImage(s_theirs->GetTexRef(), p, ImVec2(p.x + 74.0f * x, p.y + 25.5f * u), ImVec2(0.0f, (top + 0.25f) / 256.0f), ImVec2(74.0f / 128.0f, (top + 25.75f) / 256.0f), color);
    }
    else
        slate::hand(draw, ImVec2(at.x, at.y - 15.0f * u), u, words, color, lives);
}

void bigName(ImDrawList *draw, ImVec2 at, float wide, ImU32 color)
{
    if (lettersReady())
        draw->AddImage(s_name->GetTexRef(), at, ImVec2(at.x + wide, at.y + wide * (float)NAME_H / ((float)NAME_W * slate::WIDER)), ImVec2(0, 0), ImVec2(1, 1), color);
}
} // namespace ror15::launcher
