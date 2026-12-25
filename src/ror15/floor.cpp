/* Floor under her feet: a jump into a room takes any place with a camera, and some of those are off the floor or walled in. */
#include "ror15/ror15.h"
#include "ror15/feel.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ror15
{
namespace
{
int   s_blocked;                    /* when the game last let her not move at all, and how long that step was */
float s_length;

} // namespace

int freeSteps(const float *at)
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    int        free = 0;
    for (int i = 0; i < 8; i++)
    {
        const float a = (float)i * 0.785398f, step[4] = { std::sin(a) * 8.0f, 0.0f, std::cos(a) * 8.0f, 1.0f };
        free += pc.sweepMove(pc.m_sweep_range, pc.m_sweep_radius, at, step, NULL) < 0.0f;
    }
    return free;
}

namespace
{
/* From here she can walk that far, at least two ways. */
bool canWalkFrom(const float *at, float way = 200.0f)
{
    if (g_gamMan.pickSectaCell(at, 0) == NULL)
        return false;
    int ways = 0;
    for (int i = 0; i < 8; i++)
    {
        const float a = (float)i * 0.785398f;
        const float to[4] = { at[0] + std::sin(a) * way, at[1], at[2] + std::cos(a) * way, 1.0f };
        ways += emyCanReach(at, to) != 0 && !wallBetween(at, to);
    }
    return ways >= 2 && freeSteps(at) >= 4;
}
} // namespace

namespace
{
void putHer(const float *at, const float *to)
{
    g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, to);
    std::fprintf(stderr, "ror15floor %d %d from %.0f %.0f to %.0f %.0f\n", g_gamMan.m_chapter, g_gamMan.m_wrdNo, at[0], at[2], to[0], to[2]);
}

/* A place on a ring around her, on the floor. */
void onRing(const float *at, float far, int i, float *to)
{
    const float a = (float)i * 0.261799f;
    to[0] = at[0] + std::sin(a) * far;
    to[1] = at[1];
    to[2] = at[2] + std::cos(a) * far;
    to[3] = 1.0f;
    to[1] = g_gamMan.getFloorY(to);
}
} // namespace

bool standOnFloor()
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she == nullptr || g_gamMan.m_pcPtr == NULL)
        return false;
    const float at[4] = { she->m_trans[0], she->m_trans[1], she->m_trans[2], 1.0f };
    const bool  mapped = g_gamMan.pickSectaCell(at, 0) != NULL;
    if (mapped && canWalkFrom(at))
        return false;
    float to[4];
    if (const Place *p = placeNear(at); p != nullptr)
    {
        std::copy_n(p->at, 3, to);
        to[3] = 1.0f;
        putHer(at, to);
        return true;
    }
    if (!mapped && freeSteps(at) >= 6)              /* the room has no floor map: any free place will do */
        return false;
    for (const float way : { 200.0f, 90.0f, 0.0f })     /* a small room has no two metres; 0: a room without a map, any free place */
        for (float far = 15.0f; far < 1500.0f; far += far < 120.0f ? 15.0f : 40.0f)
            for (int i = 0; i < 24; i++)
            {
                onRing(at, far, i, to);
                if (way > 0.0f ? !canWalkFrom(to, way) : freeSteps(to) < 6)
                    continue;
                putHer(at, to);
                return true;
            }
    std::fprintf(stderr, "ror15floor %d %d no place to walk near %.0f %.0f\n", g_gamMan.m_chapter, g_gamMan.m_wrdNo, at[0], at[2]);
    return false;
}

bool slipPast(MagLifePC *pc, const float *from, const float *move, float *out)
{
    s_blocked = g_magSystem.m_frame;
    s_length = std::hypot(move[0], move[2]);
    static float s_side = 1.0f;                     /* the side that worked last, so she doesn't tremble between two */
    if (feel().slip == 0.0f)
        return false;
    for (const float turn : { 0.45f, 0.9f, 1.3f })
        for (const float side : { s_side, -s_side })
        {
            const float a = turn * side, slow = std::cos(a) * 0.6f + 0.4f;
            const float step[4] = { (move[0] * std::cos(a) + move[2] * std::sin(a)) * slow, move[1],
                                    (move[2] * std::cos(a) - move[0] * std::sin(a)) * slow, 1.0f };
            if (pc->sweepMove(pc->m_sweep_range, pc->m_sweep_radius, from, step, NULL) >= 0.0f)
                continue;
            s_side = side;
            std::copy_n(step, 4, out);
            return true;
        }
    return false;
}

void unstick(MagLifePC *pc)
{
    static float s_at[2];
    static int   s_pushed;                          /* frames without getting anywhere */
    const float *at = pc->m_actor->m_trans;
    if (std::hypot(at[0] - s_at[0], at[2] - s_at[1]) > 5.0f)
    {
        s_at[0] = at[0];
        s_at[1] = at[2];
        s_pushed = 0;
    }
    if (feel().slip == 0.0f || pc->m_stick_mag <= 0.0f || pc->m_state > 4 || ++s_pushed % 10 != 0)
        return;
    const float from[4] = { at[0], at[1], at[2], 1.0f };
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (s_log)
    {
        char ways[9] = "........";
        for (int i = 0; i < 8; i++)
        {
            const float a = (float)i * 0.785398f, step[4] = { std::sin(a) * 8.0f, 0.0f, std::cos(a) * 8.0f, 1.0f };
            const float to[4] = { at[0] + step[0], at[1], at[2] + step[2], 1.0f };
            unsigned    oid = 0;
            if (pc->testObjHit(to, &oid))
                ways[i] = 'o';
            else if (pc->sweepMove(pc->m_sweep_range, pc->m_sweep_radius, from, step, NULL) >= 0.0f)
                ways[i] = '#';
        }
        std::fprintf(stderr, "ror15stuck %d at %.0f %.0f ways %s blocked %d frames ago by %.1f, health %d motion %d %s frame %.1f speed %.4f mode %d level %d before %d\n", g_magSystem.m_frame, at[0], at[2], ways,
                     g_magSystem.m_frame - s_blocked, s_length, pc->m_health,
                     pc->m_actor->getMotionNo(), pc->m_actor->m_motion_data[std::max(pc->m_actor->getMotionNo(), 0)].m_name, pc->m_actor->getMotionFrame(),
                     pc->m_actor->getMotionSpeed(), pc->m_actor->getModeArg(), pc->m_move_level, pc->m_move_level_prev);
    }
    if (freeSteps(from) > 0)                        /* one way out is no trap: a narrow stall has only one */
        return;
    float to[4];
    for (float far = 4.0f; far <= 60.0f; far += 4.0f)       /* as little as possible, never through a wall or to another floor */
        for (int i = 0; i < 24; i++)
        {
            onRing(from, far, i, to);
            if (std::fabs(to[1] - from[1]) > 30.0f || wallBetween(from, to) || freeSteps(to) < 3)
                continue;
            putHer(from, to);
            return;
        }
}
} // namespace ror15
