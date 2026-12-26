/* Where she may stand to open a door (no ROM counterpart). Each door has a rectangle on the floor before it, 100 cm wide and 80
 * deep, and lets her look a quarter turn to each side. Now it counts a little further out as well, when she looks at the door, the
 * floor goes on all the way and nothing else there answers to Cross. The script takes her to its spot (doorrun.cpp, spotStep). */
#include "ror15/feel.h"
#include "ror15/tuned.h"
#include "ror15/ror15.h"

#include "game/gamman.h"
#include "game/gamtrg.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <tuple>

namespace ror15
{
/* The door whose middle is nearest to a place; its distance. Of two over each other (1:171, down and up the stairs) the one on her floor. */
float nearestDoor(float x, float z, unsigned *oid)
{
    float      best = 1e9f, high = 1e9f;
    DogActor  *her = g_magSystem.m_scene.m_pc.m_actor;
    const bool here = her != nullptr && her->isAlive();
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (gamOidType(node->m_data->m_oid) != 9)
            continue;
        node->m_data->getPos(at);
        const float d = std::hypot(at[0] - x, at[2] - z), up = here ? std::fabs(at[1] - her->m_trans[1]) : 0.0f;
        if (d < best - 30.0f || (d < best + 30.0f && up < high))
            best = d, high = up, *oid = node->m_data->m_oid;
    }
    return best;
}

namespace
{
TUNED float ASIDE = 35.0f, BACK = 40.0f;                        /* so much further, cm */
TUNED float STRAIGHT = 0.6f;                                    /* she means the door, she doesn't pass it */
TUNED float LOOKS = 0.9f, BESIDE = 1.45f, SLANT = 1.2f;         /* at the middle of the door, right beside it, and along the way through it */
constexpr u_int INSIDE = 0x1, FACING = 0x8, CROSS = 0x10;           /* the trigger's conditions */

/* The doors she has been through, from both sides: chapter, room, and where it is there (a door changes its number). */
using Known = std::tuple<int, int, int, int>;
std::set<Known> s_known;
int             s_gave = -1000;                                     /* the step in which one gave way to her */
Known           s_which;                                            /* that one, until she is through */
bool            s_waits;
constexpr int   SHUT = 90;                                          /* not through after so long: the story has locked it */

Known known(int room, const float *at)
{
    return { g_gamMan.m_chapter, room, (int)std::lround(at[0] / 40.0f), (int)std::lround(at[2] / 40.0f) };
}

float off(float a, float b)
{
    return std::fabs(std::remainder(a - b, 6.2831853f));
}

bool within(const GamAreaTrg &t, const float *pos)
{
    return t.m_rect[0] <= pos[0] && pos[0] <= t.m_rect[2] && t.m_rect[1] <= pos[2] && pos[2] <= t.m_rect[3];
}
}

/* She stands outside of this trigger's rectangle. True: it is a door's, and near enough. */
bool doorReaches(const GamArea &area, const GamAreaTrg &trg, const float *pos, const float *rot)
{
    constexpr u_int DOOR = INSIDE | FACING | CROSS;
    if ((trg.m_flags & DOOR) != DOOR || feel().door_reach == 0.0f)
        return false;
    const float mid[2] = { (trg.m_rect[0] + trg.m_rect[2]) / 2.0f, (trg.m_rect[1] + trg.m_rect[3]) / 2.0f };
    const float way[2] = { std::sin(trg.m_angle), std::cos(trg.m_angle) }, x = pos[0] - mid[0], z = pos[2] - mid[1];
    const float back = -(x * way[0] + z * way[1]), aside = std::fabs(x * way[1] - z * way[0]);
    if (back < -45.0f || back > 40.0f + BACK || aside > 50.0f + ASIDE)
        return false;
    unsigned oid = 0;
    if (nearestDoor(mid[0], mid[1], &oid) > 50.0f)
        return false;                                               /* something else to look at */
    float door[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    g_gamMan.getFchr(oid)->getPos(door);
    if (std::fabs(door[1] - pos[1]) > 60.0f || off(trg.m_angle, rot[1]) > SLANT ||
        off(std::atan2(door[0] - pos[0], door[2] - pos[2]), rot[1]) > (std::hypot(door[0] - pos[0], door[2] - pos[2]) < 90.0f ? BESIDE : LOOKS))
        return false;
    for (int i = 1; i <= 4; i++)                                    /* no wall between */
    {
        float at[4] = { pos[0] - x * (float)i / 4.0f, pos[1], pos[2] - z * (float)i / 4.0f, 1.0f };
        if (g_gamMan.pickSectaCell(at, 0) == nullptr)
            return false;
    }
    for (SeqNode<GamAreaTrg> *it = const_cast<GamArea &>(area).m_active.m_used.begin(); it != const_cast<GamArea &>(area).m_active.m_used.end(); it = it->m_next)
        if (const GamAreaTrg &t = it->m_data; (t.m_flags & (INSIDE | CROSS)) == (INSIDE | CROSS) && within(t, pos) &&
            ((t.m_flags & FACING) == 0 || off(t.m_angle, rot[1]) < t.m_angleTol))
            return false;                                           /* she stands right before something */
    return true;
}

/* A test begins: she has been through no door yet. */
void doorsForget()
{
    s_known.clear();
    s_waits = false;
}

/* She is through: the door at this place in this room is one she knows. */
void doorLearned(int room, const float *at)
{
    s_known.insert(known(room, at));
    s_waits = false;
}

bool doorKnown(const float *at)
{
    return feel().door_known != 0.0f && s_known.count(known(g_gamMan.getWrdNo(), at)) != 0;
}

/* She walks or runs into a door she knows: that opens it, as Cross would. */
bool doorGives(const GamAreaTrg &trg)
{
    constexpr u_int  DOOR = INSIDE | FACING | CROSS;
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if ((trg.m_flags & DOOR) != DOOR || feel().door_known == 0.0f || someoneComes() || pc.m_actor == nullptr || (pc.m_state != 2 && pc.m_state != 3) ||
        pc.m_stick_mag <= 0.0f || s_known.empty() || s_waits || gameStep() - s_gave < 60)
        return false;
    const float mid[2] = { (trg.m_rect[0] + trg.m_rect[2]) / 2.0f, (trg.m_rect[1] + trg.m_rect[3]) / 2.0f };
    unsigned    oid = 0;
    if (nearestDoor(mid[0], mid[1], &oid) > 50.0f)
        return false;
    float door[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    g_gamMan.getFchr(oid)->getPos(door);
    const float *pos = pc.m_actor->m_trans, turn = pc.m_actor->m_rotate[1];
    const float  way[2] = { std::sin(trg.m_angle), std::cos(trg.m_angle) }, x = door[0] - pos[0], z = door[2] - pos[2];
    const float  before = x * way[0] + z * way[1], aside = std::fabs(x * way[1] - z * way[0]);
    if (before > 70.0f || before < 0.0f || aside > 45.0f || off(trg.m_angle, turn) > STRAIGHT || s_known.count(known(g_gamMan.getWrdNo(), door)) == 0)
        return false;
    s_gave = gameStep();
    s_which = known(g_gamMan.getWrdNo(), door);
    s_waits = true;
    return true;
}

bool doorGave()
{
    return gameStep() - s_gave <= 4;
}

/* The way she takes now leads through a door she knows: the name of the room behind it is no news. */
bool doorNoNews()
{
    return gameStep() - s_gave < SHUT;
}

/* Once a step. ROR15_KNOWN=1: she knows every door from the start. ROR15_TRIGGERS=1: whatever answers to Cross in this room, once she has been in it for a second. */
void triggersStep(GamArea &area)
{
    static const bool s_on = std::getenv("ROR15_TRIGGERS") != nullptr;
    static int        s_room = -1, s_steps;
    if (feel().door_known == 0.0f)
        s_known.clear();                                            /* switched off and on again she knows none */
    if (s_waits && gameStep() - s_gave > SHUT)
        s_known.erase(s_which), s_waits = false;                    /* she rattles at it once, not whenever she comes near */
    static const bool s_all = std::getenv("ROR15_KNOWN") != nullptr;
    if (!s_on && !s_all)
        return;
    if (g_gamMan.getWrdNo() != s_room)
        s_room = g_gamMan.getWrdNo(), s_steps = 0;
    if (++s_steps != 30)
        return;
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); s_all && node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
        if (float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f }; gamOidType(node->m_data->m_oid) == 9)
        {
            node->m_data->getPos(at);
            s_known.insert(known(s_room, at));
        }
    if (!s_on)
        return;
    for (SeqNode<GamAreaTrg> *it = area.m_active.m_used.begin(); it != area.m_active.m_used.end(); it = it->m_next)
    {
        const GamAreaTrg &t = it->m_data;
        if ((t.m_flags & 0x10) == 0)
            continue;
        unsigned    door = 0;
        const float d = nearestDoor((t.m_rect[0] + t.m_rect[2]) / 2.0f, (t.m_rect[1] + t.m_rect[3]) / 2.0f, &door);
        std::fprintf(stderr, "ror15trigger %d %d id %x flags %x %x rect %.0f %.0f %.0f %.0f angle %.2f within %.2f pri %d door %x %.0f away\n", g_gamMan.m_chapter,
                     s_room, t.m_id, t.m_flags, t.m_70, t.m_rect[0], t.m_rect[1], t.m_rect[2], t.m_rect[3], t.m_angle, t.m_angleTol, t.m_pri, door, d);
    }
}
} // namespace ror15
