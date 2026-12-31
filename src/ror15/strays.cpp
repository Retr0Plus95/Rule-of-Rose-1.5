/* Whoever has got off the enemies' own floor map (no ROM counterpart).
 *
 * A room has several floor maps: she and Brown walk on the first, enemies on the second, and the second ends where 2006 wanted them to stay, at the ropes
 * round a hole for example. One who stands outside it finds no way to anybody: the search begins on no cell, he stands there and waits for good
 * (TskEnemyMove::plan). In 2006 nothing took anybody out there. Our own rules did (room 104: whoever stood too near when she came in was set back beyond the ropes),
 * so whatever of ours moves an enemy asks here first, and whoever is out there all the same walks the shortest way back, step by step, before anything else. */
#include "ror15/strays.h"

#include "ror15/dead.h"
#include "ror15/ror15.h"

#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/magsystem.h"
#include "sct/sctlayer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace ror15::strays
{
namespace
{
constexpr float STEP_HIGH = 40.0f;              /* cm: the height the game's own search allows */
constexpr float EDGE = 30.0f;                   /* cm: and so far beside a cell (TskEnemyMove::plan). At the very edge of his map all stays as in 2006, else he hangs there */
constexpr int   HANGS = 30, AGAIN = 20;         /* steps he has to hang there, and so many may lie between two of them */
constexpr int   PASSES = 75;                    /* steps he then has to get by */
constexpr float LOOKS = 500.0f;                 /* cm: so far away his floor may be */
constexpr float WITHIN = 12.0f;                 /* cm: so far inside its edge he goes */

std::map<unsigned, int> s_off;                  /* so many steps in a row each of them has been off it */

struct Squeeze
{
    int count = 0, last = -1000, until = -1000;
};
std::map<unsigned, Squeeze> s_squeezed;
const Forgets               s_forgets([] { s_off.clear(), s_squeezed.clear(); });

SctLayer &theirs()
{
    return g_magSystem.m_scene.m_8542c.m_list[1];
}
} // namespace

bool on(const float *at)
{
    SctLayer &map = theirs();
    return map.m_head == nullptr || map.m_cells == nullptr || map.findCell(at, nullptr, STEP_HIGH) != nullptr;
}

bool mayGo(const float *from, const float *to)
{
    return on(to) || !on(from);
}

bool way(const float *from, const float *to)
{
    SctLayer &map = theirs();
    if (map.m_head == nullptr || map.m_cells == nullptr)
        return emyCanReach(from, to) != 0;
    const GamSecta *a = map.findCell(from, nullptr, STEP_HIGH), *b = map.findCell(to, nullptr, STEP_HIGH);
    GamSectaPath    path;
    return a != nullptr && b != nullptr && g_gamMan.findSectaPath(1, a->m_id, b->m_id, &path) > 0 && path.m_cell[path.m_num - 1]->m_id == b->m_id;      /* it says yes, too, and ends where it gets no further */
}

bool lost(const float *at)
{
    SctLayer &map = theirs();
    return map.m_head != nullptr && map.m_cells != nullptr && map.findCellNear(at, nullptr, STEP_HIGH, EDGE) == nullptr;
}

GamSecta *home(const float *from, float *to)
{
    SctLayer &map = theirs();
    if (!lost(from))
        return nullptr;
    GamSecta *best = nullptr;
    float     least = LOOKS;
    for (int i = 0; i < map.m_head->m_cell_num; i++)
    {
        GamSecta &c = map.m_cells[i];
        if ((c.m_flags & (SCT_CELL_BLOCKED | SCT_CELL_HALF_MASK)) != 0 || std::fabs(c.m_y - from[1]) > 100.0f)      /* a whole one: half of one is a triangle, and its nearest place may be off it */
            continue;
        const float in = std::min({ WITHIN, (c.m_x1 - c.m_x0) * 0.5f, (c.m_z1 - c.m_z0) * 0.5f });
        const float x = std::clamp(from[0], c.m_x0 + in, c.m_x1 - in), z = std::clamp(from[2], c.m_z0 + in, c.m_z1 - in), far = std::hypot(x - from[0], z - from[2]);
        if (far < least)
        {
            best = &c, least = far;
            to[0] = x, to[1] = from[1], to[2] = z;
        }
    }
    return best;
}

/* A corridor, Brown in the middle of it, and an enemy who wants past him: beside him there is no room, so he walked on the spot between him and the wall for good
 * (chapter 4, room 10: the pig the story waits for). For a second he does; then Brown is no wall any more, until he is by. */
void squeezed(unsigned oid)
{
    Squeeze &s = s_squeezed[oid];
    s.count = gameStep() - s.last < AGAIN ? s.count + 1 : 1;
    s.last = gameStep();
    if (s.count < HANGS)
        return;
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (s_log && gameStep() >= s.until)
        std::fprintf(stderr, "ror15squeeze %d %x hangs, and pushes past Brown\n", gameStep(), oid);
    s.until = gameStep() + PASSES;
    s.count = 0;
}

bool past(unsigned oid, unsigned other)
{
    const auto it = s_squeezed.find(oid);
    return it != s_squeezed.end() && gameStep() < it->second.until && g_gamMan.m_dogPtr != nullptr && other == g_gamMan.m_dogPtr->m_oid;
}

void tick(const EmyMain *emy)
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    const ACHRstat   *chr = g_gamMan.getAchr(emy->m_oid);
    if (chr == nullptr)
        return;
    const float at[4] = { chr->m_pos[0], chr->m_pos[1], chr->m_pos[2], 1.0f };
    int        &steps = s_off[emy->m_oid];
    const bool  off = emy->m_state >= 3 && !storyKnows(emy) && !on(at);
    if (s_log && off != (steps > 0))
    {
        DogActor  &he = g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(emy->m_oid)];
        const int  no = he.getMotionNo();
        std::fprintf(stderr, "ror15stray %d %x %s his floor at %.0f %.0f, state %d, move %s\n", gameStep(), emy->m_oid, off ? "leaves" : "is back on", (double)at[0], (double)at[2], emy->m_state,
                     no >= 0 && he.m_motion_data != nullptr && he.m_motion_data[no].m_name != nullptr ? he.m_motion_data[no].m_name : "none");
    }
    steps = off ? steps + 1 : 0;
}

int most()
{
    int all = 0;
    std::erase_if(s_off, [](const auto &one) { return g_emyManager.findEmy(one.first) == nullptr; });
    for (const auto &[oid, steps] : s_off)
        all = std::max(all, steps);
    return all;
}
} // namespace ror15::strays
