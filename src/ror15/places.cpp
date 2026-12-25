/* Good standing places of a room: on its floor map, in its biggest connected part, with space around. For a start in the room, and for
 * tests: "her at place 1", "enemy 2 imp at place 3". Place 1 has the most space around it, each next one is far from those before. */
#include "ror15/ror15.h"

#include "emy/emy_main.h"
#include "game/gamman.h"
#include "mag/magsystem.h"
#include "sct/sctlayer.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace ror15
{
namespace
{
SctLayer &ground()
{
    return g_magSystem.m_scene.m_8542c.m_list[0];          /* layer 0: what she and Brown walk on */
}

struct Room
{
    int                chapter = -1, room = -1, cells = 0;
    std::vector<Place> places;
};

/* Which cells hang together: the cells she can step from one to the other. */
std::vector<int> parts(const SctLayer &floor, int count)
{
    std::vector<int> root((std::size_t)count);
    std::iota(root.begin(), root.end(), 0);
    const auto top = [&](int n) {
        while (root[(std::size_t)n] != n)
            n = root[(std::size_t)n] = root[(std::size_t)root[(std::size_t)n]];
        return n;
    };
    for (int n = 0; n < count; n++)
        for (const int next : floor.m_cells[n].m_next)
            if (next >= 0 && next < count && ((floor.m_cells[n].m_flags | floor.m_cells[next].m_flags) & SCT_CELL_BLOCKED) == 0)
                root[(std::size_t)top(n)] = top(next);
    for (int n = 0; n < count; n++)
        root[(std::size_t)n] = top(n);
    return root;
}

/* How far she can go from here in the direction where it is narrowest but one: a wall at her back is fine. */
float space(const float *at)
{
    float far[8];
    for (int i = 0; i < 8; i++)
    {
        const float a = (float)i * 0.785398f;
        far[i] = 0.0f;
        for (const float way : { 50.0f, 100.0f, 160.0f, 240.0f, 340.0f })
        {
            const float to[4] = { at[0] + std::sin(a) * way, at[1], at[2] + std::cos(a) * way, 1.0f };
            if (emyCanReach(at, to) == 0 || wallBetween(at, to))
                break;
            far[i] = way;
        }
    }
    std::sort(far, far + 8);
    return far[1] + 0.1f * std::accumulate(far, far + 8, 0.0f) / 8.0f;
}

void look(Room *r)
{
    const SctLayer &floor = ground();
    r->places.clear();
    if (r->cells == 0)
        return;
    const std::vector<int> part = parts(floor, r->cells);
    std::vector<float>     size((std::size_t)r->cells);
    for (int n = 0; n < r->cells; n++)
    {
        const GamSecta &c = floor.m_cells[n];
        size[(std::size_t)part[(std::size_t)n]] += std::fabs((c.m_x1 - c.m_x0) * (c.m_z1 - c.m_z0)) * ((c.m_flags & SCT_CELL_HALF_MASK) != 0 ? 0.5f : 1.0f);
    }
    const int big = (int)(std::max_element(size.begin(), size.end()) - size.begin());
    std::vector<Place> all;
    for (int n = 0; n < r->cells; n++)
    {
        const GamSecta &c = floor.m_cells[n];
        if (part[(std::size_t)n] != big || (c.m_flags & SCT_CELL_BLOCKED) != 0)
            continue;
        const float at[4] = { c.m_pos[0], c.m_pos[1], c.m_pos[2], 1.0f };
        if (g_gamMan.pickSectaCell(at, 0) == nullptr)
            continue;
        const float y = g_gamMan.getFloorY(at);
        const float on[4] = { at[0], y, at[2], 1.0f };
        if (freeSteps(on) >= 6)
            all.push_back({ { on[0], y, on[2] }, space(on) });
    }
    /* the roomiest first, then always the one farthest from those already taken; narrow ones count less */
    while (!all.empty())
    {
        std::size_t best = 0;
        float       most = -1.0f;
        for (std::size_t n = 0; n < all.size(); n++)
        {
            float away = 1.0f;
            if (!r->places.empty())
            {
                away = 1.0e9f;
                for (const Place &p : r->places)
                    away = std::min(away, std::hypot(all[n].at[0] - p.at[0], all[n].at[2] - p.at[2]));
            }
            const float worth = away * (std::min(all[n].space, 160.0f) + (r->places.empty() ? all[n].space : 20.0f));
            if (worth > most)
            {
                most = worth;
                best = n;
            }
        }
        r->places.push_back(all[best]);
        all.erase(all.begin() + (std::ptrdiff_t)best);
        if (r->places.size() >= 60)                 /* enough to choose from; the rest only by nearness */
        {
            r->places.insert(r->places.end(), all.begin(), all.end());
            break;
        }
    }
}
} // namespace

const std::vector<Place> &places()
{
    static Room     s_room;
    const SctLayer &floor = ground();
    const int       cells = floor.m_head != nullptr && floor.m_cells != nullptr ? floor.m_head->m_cell_num : 0;
    if (s_room.chapter != g_gamMan.m_chapter || s_room.room != g_gamMan.m_wrdNo || s_room.cells != cells || s_room.places.empty())
    {
        s_room.chapter = g_gamMan.m_chapter;
        s_room.room = g_gamMan.m_wrdNo;
        s_room.cells = cells;
        look(&s_room);
    }
    return s_room.places;
}

const Place *placeNear(const float *at)
{
    const Place *best = nullptr;
    float        least = 0.0f;
    for (const Place &p : places())
        if (const float far = std::hypot(p.at[0] - at[0], p.at[2] - at[2], 2.0f * (p.at[1] - at[1])) - 0.5f * std::min(p.space, 160.0f); best == nullptr || far < least)
        {
            best = &p;
            least = far;
        }
    return best;
}
} // namespace ror15
