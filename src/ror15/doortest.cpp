/* The door test (ROR15_DOORS=folder, with ROR15_WANDER): in every room she stands before each door in turn, it swings open
 * whether the story has locked it or not, and a picture is kept of what her eyes see behind it.
 * With ROR15_DOORWALK she goes through instead, as a player would: one press, and on from the room she comes to, always by the
 * nearest door she hasn't taken yet. It measures how long she can't be moved, and keeps a picture of the arrival. */
#include "ror15/feel.h"
#include "ror15/doorway.h"
#include "ror15/ror15.h"

#include "game/gamman.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_renderer.h"
#include "task/tsk_chr.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace ror15
{
namespace
{
const char *const s_folder = std::getenv("ROR15_DOORS");

struct Door
{
    unsigned oid;
    float    at[3], way[2];     /* way: from where she stands to it */
};
std::vector<Door> s_doors;
int               s_room = -1, s_stage, s_step;
size_t            s_door;

/* The doors she can stand before. */
void findDoors()
{
    s_doors.clear();
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        if (gamOidType(node->m_data->m_oid) != 9)
            continue;
        float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f }, rot[4] = {};
        node->m_data->getPos(at);
        node->m_data->getRot(rot);
        for (const float side : { 1.0f, -1.0f })
        {
            const float way[2] = { std::sin(rot[1]) * side, std::cos(rot[1]) * side };
            float       to[4] = { at[0] - way[0] * 110.0f, at[1], at[2] - way[1] * 110.0f, 1.0f };
            if (g_gamMan.pickSectaCell(to, 0) == nullptr || std::fabs(g_gamMan.getFloorY(to) - at[1]) > 60.0f)
                continue;
            s_doors.push_back({ node->m_data->m_oid, { at[0], at[1], at[2] }, { way[0], way[1] } });
            break;
        }
    }
}

const bool s_walks = std::getenv("ROR15_DOORWALK") != nullptr;
const bool s_runs = s_walks && std::strcmp(std::getenv("ROR15_DOORWALK"), "run") == 0;
std::set<std::array<int, 3>> s_taken;           /* the room, and where its door is: a door changes its number */

std::array<int, 3> place(int room, const Door &door)
{
    return { room, (int)std::lround(door.at[0] / 50.0f), (int)std::lround(door.at[2] / 50.0f) };
}

struct
{
    int      step = 0, room = -1, arrived = 0, frame = 0, steps = 0, ms = 0;
    unsigned oid = 0;
    float    at[3] = {};
    Uint64   since = 0;
} s_go;

void stand(const Door &door, float far_)
{
    float to[4] = { door.at[0] - door.way[0] * far_, door.at[1], door.at[2] - door.way[1] * far_, 1.0f };
    to[1] = g_gamMan.getFloorY(to);
    g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, to);
}

/* Once per read of the pad. listens: she can be moved. False: no door left here. */
bool doorWalk(bool listens, bool *press)
{
    constexpr int NO_DOOR = 40, TOO_LONG = 600, SETTLED = 24;
    const int     room = g_gamMan.getWrdNo();
    *press = false;
    if (s_go.step == 0)
    {
        if (!listens)
        {
            *press = ++s_go.arrived % 30 > 26;       /* a text: go on */
            return true;
        }
        s_go.arrived = 0;
        findDoors();
        float       best = 1e9f, her[3] = {};
        const Door *next = nullptr;
        g_gamMan.getPcPos(her);
        for (const Door &door : s_doors)
            if (const float way = std::hypot(door.at[0] - her[0], door.at[2] - her[2]); way < best && !s_taken.count(place(room, door)))
                best = way, next = &door;
        if (next == nullptr)
            return false;
        s_taken.insert(place(room, *next));
        s_go.room = room;
        s_go.oid = next->oid;
        std::copy_n(next->at, 3, s_go.at);
        stand(*next, 60.0f);
        const float rot[4] = { 0.0f, std::atan2(next->way[0], next->way[1]), 0.0f, 0.0f };
        g_gamMan.setPcRot(rot);
        s_go.step = 1;
        return true;
    }
    s_go.step++;
    if (s_go.step < 12)
        return true;
    if (s_go.step == 12)
    {
        s_go.since = SDL_GetTicksNS();
        s_go.frame = g_magSystem.m_frame;
    }
    *press = s_go.step < 15;
    if (*press && s_runs)
        doorRanTest();
    const auto over = [&](const char *how) {
        std::fprintf(stderr, "ror15doorwalk %d %d door %x at %.0f %.0f: %s\n", g_gamMan.m_chapter, s_go.room, s_go.oid, s_go.at[0], s_go.at[2], how);
        s_go.step = s_go.arrived = 0;
        return true;
    };
    if (room == s_go.room && s_go.arrived == 0)
    {
        if (s_go.step >= 12 + NO_DOOR && !atDoor() && listens)      /* also after rattling at a locked one */
            return over("shut");
        return s_go.step > TOO_LONG ? over("never ended") : true;
    }
    if (s_go.arrived == 0)
    {
        if (!listens)
            return s_go.step > TOO_LONG ? over("no control behind it") : true;
        s_go.steps = g_magSystem.m_frame - s_go.frame;
        s_go.ms = (int)((SDL_GetTicksNS() - s_go.since) / 1000000);
    }
    if (++s_go.arrived == 3)                /* the camera has been drawn by now */
        std::fprintf(stderr, "ror15doorwalk %d %d door %x at %.0f %.0f: through to %d in %d steps, %d ms, %s\n", g_gamMan.m_chapter, s_go.room, s_go.oid,
                     s_go.at[0], s_go.at[2], room, s_go.steps, s_go.ms, crossing() ? "followed" : beyondName());
    if (s_go.arrived == SETTLED)
    {
        const doorway::Shown &seen = doorway::shown();
        std::fprintf(stderr, "ror15doorone %d %d %.0f %.0f to %d body %.1f eye %.1f stood %.0f melts %d in %.1f %s: %s\n", g_gamMan.m_chapter, s_go.room, s_go.at[0], s_go.at[2], room, seen.body, seen.eye, seen.stood, seen.melts, seen.in, seen.part, doorway::told());
    }
    if (s_go.arrived == SETTLED)
        RosePan_RendererKeepPicture((std::string(s_folder) + "/walk-" + std::to_string(g_gamMan.m_chapter) + "-" + std::to_string(s_go.room) + "-" +
                                     std::to_string(room) + "-" + std::to_string(s_go.oid & 0xfff) + ".png").c_str());
    if (s_go.arrived > SETTLED + 4)
        s_go.step = s_go.arrived = 0;
    return true;
}
} // namespace

bool doorTesting()
{
    return s_folder != nullptr;
}

/* Once per read of the pad; false: this room is done. */
bool doorTest(bool listens, bool *press)
{
    if (s_walks)
        return doorWalk(listens, press);
    *press = false;
    if (g_gamMan.getWrdNo() != s_room || g_gamMan.m_chapter != s_stage)
    {
        s_room = g_gamMan.getWrdNo();
        s_stage = g_gamMan.m_chapter;
        s_door = 0;
        s_step = 0;
        findDoors();
        if (s_doors.empty())
            std::fprintf(stderr, "ror15doortest %d %d no doors\n", s_stage, s_room);
    }
    if (s_door >= s_doors.size())
        return false;
    const Door &door = s_doors[s_door];
    switch (s_step++)
    {
    case 0:
        editFeel().view = VIEW_ORIGINAL;
        stand(door, 110.0f);
        break;
    case 3:
    {
        const float rot[4] = { 0.0f, std::atan2(door.way[0], door.way[1]), 0.0f, 0.0f };
        g_gamMan.setPcRot(rot);
        break;
    }
    case 6:
        editFeel().view = VIEW_EYES;
        break;
    case 14:
        chrSetMotionByOid(1.0f / 20.0f, door.oid, 2, 1, 0, nullptr);
        break;
    case 40:
    {
        const std::string name = std::to_string(s_stage) + "-" + std::to_string(s_room) + "-" + std::to_string(s_door) + ".png";
        RosePan_RendererKeepPicture((std::string(s_folder) + "/" + name).c_str());
        std::fprintf(stderr, "ror15doortest %d %d door %d at %.0f %.0f: %s %s\n", s_stage, s_room, (int)s_door, door.at[0], door.at[2],
                     beyondName(), name.c_str());
        break;
    }
    case 46:
        leaveBeyond();
        s_step = 0;
        s_door++;
        break;
    default:
        break;
    }
    return true;
}

} // namespace ror15
