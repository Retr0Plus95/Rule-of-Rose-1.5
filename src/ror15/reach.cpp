/* Can she still get everywhere? (furnish.h; no ROM counterpart) From where she stands every place she can walk to is found, by the game's own test for
 * her steps, once with the room as it was in 2006 and once with our things in it. A door, a thing that lies there or a place of the story that she got to
 * before and doesn't now: then the change is not kept. */
#include "ror15/home.h"
#include "ror15/furnish.h"

#include "ror15/ask.h"
#include "ror15/ror15.h"
#include "ror15/timed.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <functional>
#include <sstream>
#include <unordered_map>

namespace ror15::furnish
{
void withoutOurs(const std::function<void()> &what);        /* furnish.cpp: the room as in 2006 for a moment */

namespace
{
constexpr float WIDE = 12.0f;                   /* cm between two places */
constexpr int   MOST = 60000;

struct Way
{
    float                                          from[3] = {};
    std::unordered_map<unsigned long long, float>  there;           /* place -> height */
    bool                                           made = false;
} s_before;

unsigned long long key(int ix, int iz, float y)
{
    return (unsigned long long)(unsigned)(ix + 100000) << 40 | (unsigned long long)(unsigned)(iz + 100000) << 16 | (unsigned)(std::lround(y / 130.0f) + 1000);
}

/* From here on foot. */
Way walk(const float *from)
{
    const Timed timed("can she get there");
    Way         out;
    MagScene   &scene = g_magSystem.m_scene;
    MagLifePC  &pc = scene.m_pc;
    std::copy_n(from, 3, out.from);
    out.made = true;
    struct At { int ix, iz; float y; };
    std::deque<At> next = { { 0, 0, from[1] } };
    out.there[key(0, 0, from[1])] = from[1];
    while (!next.empty() && (int)out.there.size() < MOST)
    {
        const At at = next.front();
        next.pop_front();
        for (int d = 0; d < 4; d++)
        {
            const int   dx = d == 0 ? 1 : d == 1 ? -1 : 0, dz = d == 2 ? 1 : d == 3 ? -1 : 0;
            const float pos[4] = { from[0] + (float)at.ix * WIDE, at.y, from[2] + (float)at.iz * WIDE, 1.0f }, move[4] = { (float)dx * WIDE, 0.0f, (float)dz * WIDE, 1.0f };
            if (out.there.count(key(at.ix + dx, at.iz + dz, at.y)) != 0)
                continue;
            MagSceneRayHit hit = {};
            const float    high[4] = { pos[0] + move[0], at.y - 60.0f, pos[2] + move[2], 1.0f }, down[4] = { 0.0f, 130.0f, 0.0f, 1.0f };
            const float    t = scene.castRay(&hit, high, down, 0);
            const bool     floor = t >= 0.0f && t <= 1.0f;
            if (!floor && !oldGone(high[0], at.y, high[2]))
                continue;
            const float y = floor ? high[1] + t * 130.0f : at.y;
            if (out.there.count(key(at.ix + dx, at.iz + dz, y)) != 0 || pc.sweepMove(pc.m_sweep_range, pc.m_sweep_radius, pos, move, nullptr) >= 0.0f)
                continue;
            out.there[key(at.ix + dx, at.iz + dz, y)] = y;
            next.push_back({ at.ix + dx, at.iz + dz, y });
        }
    }
    return out;
}

struct Need { std::string what; float box[4], height; bool any; };

/* What the scripts of the whole chapter want from this room: tools/things.py reads them from the disc. */
std::vector<Need> needs(bool *known)
{
    static int                s_chapter = -1, s_number = -1;
    static std::vector<Need>  s_needs;
    const int                 chapter = g_gamMan.m_chapter, number = g_gamMan.getWrdNo();
    static bool               s_known;
    if (chapter == s_chapter && number == s_number)
    {
        *known = s_known;
        return s_needs;
    }
    s_chapter = chapter, s_number = number;
    s_needs.clear();
    const char   *folder = home::setting("ROR15_THINGS");
    std::ifstream in(std::string(folder != nullptr ? folder : "") + "/needs/" + std::to_string(chapter) + "-" + std::to_string(number) + ".tsv");
    *known = s_known = (bool)in;
    for (std::string line; std::getline(in, line);)
    {
        std::istringstream one(line);
        Need               n{ "", {}, 0.0f, true };
        std::string        high;                /* "-": on any floor */
        if (one >> n.box[0] >> n.box[1] >> n.box[2] >> n.box[3] >> high && std::getline(one, n.what))
        {
            n.any = high == "-";
            n.height = n.any ? 0.0f : (float)std::atof(high.c_str());
            n.what.erase(0, n.what.find_first_not_of(" \t"));
            s_needs.push_back(n);
        }
    }
    return s_needs;
}

std::vector<Need> places()
{
    bool              known = false;
    std::vector<Need> all = needs(&known);
    for (const GoPlace &p : goPlaces())
        if (!p.what.empty() || !known)          /* most of them only change the camera; the list from the disc knows which */
            all.push_back({ p.what.empty() ? "a place of the story" : p.what, { p.box[0], p.box[1], p.box[2], p.box[3] }, p.height, p.any });
    return all;
}

int inside(const Way &way, const Need &n)
{
    int count = 0;
    for (const auto &[k, y] : way.there)
    {
        const float x = way.from[0] + (float)((int)(k >> 40) - 100000) * WIDE, z = way.from[2] + (float)((int)(k >> 16 & 0xffffff) - 100000) * WIDE;
        count += x >= n.box[0] - 6.0f && x <= n.box[2] + 6.0f && z >= n.box[1] - 6.0f && z <= n.box[3] + 6.0f && (n.any || std::fabs(y - n.height) < 160.0f);
    }
    return count;
}
} // namespace

std::vector<std::array<float, 3>> everywhere()
{
    std::vector<std::array<float, 3>> out;
    const DogActor                   *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she == nullptr)
        return out;
    const Way way = walk(she->m_trans);
    for (const auto &[k, y] : way.there)
        out.push_back({ way.from[0] + (float)((int)(k >> 40) - 100000) * WIDE, y, way.from[2] + (float)((int)(k >> 16 & 0xffffff) - 100000) * WIDE });
    std::sort(out.begin(), out.end());
    return out;
}

bool among(const std::vector<std::array<float, 3>> &feet, const float *at, float near)
{
    for (auto it = std::lower_bound(feet.begin(), feet.end(), std::array<float, 3>{ at[0] - near, -1.0e9f, 0.0f }); it != feet.end() && (*it)[0] <= at[0] + near; ++it)
        if (std::hypot((*it)[0] - at[0], (*it)[2] - at[2]) <= near && std::fabs((*it)[1] - at[1]) < 60.0f)
            return true;
    return false;
}

void reachComes()
{
    s_before = Way();
}

std::vector<Place> lost()
{
    std::vector<Place> out;
    const DogActor    *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she == nullptr || !ready())
        return out;
    const float *at = she->m_trans;
    /* the room as it was, once; from a new place when she couldn't get here before */
    if (!s_before.made)
        withoutOurs([&] { s_before = walk(at); });
    if (room().empty())
        return out;
    float from[3] = { at[0], at[1], at[2] };
    const Way now = walk(from);
    if (now.there.size() < 12 || now.there.size() * 5 < s_before.there.size())              /* a ring of furniture round her */
    {
        Place p;
        p.what = "most of the room";
        p.there = false;
        out.push_back(p);
    }
    for (const Need &n : places())
    {
        const int before = inside(s_before, n);
        if (before == 0)
            continue;
        const int after = inside(now, n);
        if (after < std::max(1, before * 3 / 10))
        {
            Place p;
            p.what = n.what;
            std::copy_n(n.box, 4, p.box);
            p.height = n.height;
            p.there = false;
            if (std::none_of(out.begin(), out.end(), [&](const Place &o) { return std::equal(o.box, o.box + 4, p.box, [](float a, float b) { return std::fabs(a - b) < 5.0f; }); }))
                out.push_back(p);
        }
    }
    if (std::getenv("ROR15_LOG") != nullptr)
        std::fprintf(stderr, "ror15reach %zu places on foot before, %zu now, %zu lost\n", s_before.there.size(), now.there.size(), out.size());
    return out;
}

/* What the story needs a piece of 2006 for: she looks at it, something lies on it, a scene uses it. Such a piece stays, and what carries it too. */
void storyHolds(std::vector<Piece> *pieces)
{
    const auto over = [](const Piece &p, float x, float z, float by) { return x > p.low[0] - by && x < p.high[0] + by && z > p.low[2] - by && z < p.high[2] + by; };
    for (const Need &n : places())
    {
        const bool lies = n.what == "a thing that lies here", looks = n.what.compare(0, 9, "something") == 0;
        if (!lies && !looks && n.what != "where she finds something" && n.what != "where something is used" && n.what != "where the game is saved")
            continue;
        const float x = (n.box[0] + n.box[2]) * 0.5f, z = (n.box[1] + n.box[3]) * 0.5f;
        if (std::max(n.box[2] - n.box[0], n.box[3] - n.box[1]) > 260.0f)                    /* a wide place: nothing single is meant */
            continue;
        Piece *best = nullptr;
        float  far = lies ? 1.0f : 45.0f;                                                   /* what she looks at may lie a step behind its place */
        for (Piece &p : *pieces)
        {
            if (lies && (n.height < p.low[1] - 20.0f || n.height > p.high[1] - 25.0f))      /* not on it, or it lies on the floor beside */
                continue;
            if (!lies && !n.any && (p.low[1] > n.height + 60.0f || p.high[1] < n.height - 260.0f))       /* another floor */
                continue;
            const float dx = std::max({ p.low[0] - x, 0.0f, x - p.high[0] }), dz = std::max({ p.low[2] - z, 0.0f, z - p.high[2] }), d = std::hypot(dx, dz);
            if (d < far || (d == far && best != nullptr && (p.high[0] - p.low[0]) * (p.high[2] - p.low[2]) > (best->high[0] - best->low[0]) * (best->high[2] - best->low[2])))
                far = d, best = &p;
            if (d == 0.0f && !lies)                                                         /* a shelf of many parts: all of it */
                p.why = "She can look at it, and it tells her something. It belongs to the story, so it stays.";
        }
        if (best != nullptr && best->why.empty())
            best->why = lies    ? "Something she needs lies on it. It belongs to the story, so it stays."
                        : looks ? "She can look at it, and it tells her something. It belongs to the story, so it stays."
                                : "The story uses it: this is " + n.what + ". So it stays.";
    }
    for (bool more = true; more;)
    {
        more = false;
        for (Piece &p : *pieces)
            if (p.why.empty() && std::any_of(pieces->begin(), pieces->end(), [&](const Piece &o) {
                    return !o.why.empty() && std::fabs(o.high[1] - p.low[1]) < 12.0f && over(p, (o.low[0] + o.high[0]) * 0.5f, (o.low[2] + o.high[2]) * 0.5f, 0.0f);
                }))
            {
                p.why = "It carries something that belongs to the story, so it stays.";
                more = true;
            }
    }
}
} // namespace ror15::furnish
