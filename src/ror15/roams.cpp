/* Enemies walk between rooms (roams.h). Who was left alive in a room is remembered. While she is next door one of them may come in, through a door she
 * has used herself: after a while by himself, or soon when she is loud near it. He doesn't look for her, he only walks about; killed here he is dead at home
 * as well (dead.cpp), and when she leaves he goes home. Imps, pigs and goats, never where one of the story's own is or while a scene runs. */
#include "ror15/roams.h"
#include "ror15/boss.h"
#include "ror15/feel.h"
#include "ror15/fights.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"
#include "utl/utlrand.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace ror15::roams
{
namespace
{
#define PART(name, number, text) constexpr float name = number;
#include "ror15/roams.def"
#undef PART
constexpr int SECOND = 30;
const bool    s_log = std::getenv("ROR15_LOG") != nullptr;

struct Left
{
    int                frame = 0;
    std::vector<Guest> who;
};
struct Door
{
    unsigned oid;
    int      to;
    float    at[4], inside[4];
};
using Room = std::pair<int, int>;                       /* chapter, room */
std::map<Room, Left>            s_left;
std::set<std::pair<Room, int>>  s_open;                 /* from this room she has come to that one, or the other way */
int                             s_room = -1, s_next, s_quiet;
unsigned                        s_loads;
std::map<unsigned, float>       s_ears;                 /* of the doors here: steps she was loud there */

int between(float from, float to) { return utlRandRange((int)(from * SECOND), (int)(to * SECOND)); }

void remembers(int room)
{
    Left here;
    here.frame = g_magSystem.m_frame;
    const std::string own = std::to_string(g_gamMan.m_chapter) + "." + std::to_string(room) + ".";
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        ACHRstat *chr = emy != nullptr ? g_gamMan.getAchr(emy->GetOid()) : nullptr;
        if (chr == nullptr || emy->GetType() > 2 || emy->m_state == 4)
            continue;
        const std::string key = keyOfDead(emy->GetOid());
        u_short           life = 0;
        g_gamMan.getObjParam(emy->GetOid(), 0x1b, &life);
        if (life > 0 && key.compare(0, own.size(), own) == 0)               /* a guest belongs to another room */
            here.who.push_back({ chr->m_kind, emy->GetType(), life, key });
    }
    s_left[{ g_gamMan.m_chapter, room }] = std::move(here);
}

/* A door of this room that she has used, and the place right behind it in here. */
std::vector<Door> doors(int room)
{
    std::vector<Door> all;
    const float      *she = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        if (gamOidType(node->m_data->m_oid) != 9)
            continue;
        int param[4] = {}, rooms[2] = {};
        node->m_data->getParam(0x41, param);
        g_gamMan.ctlObjParam((u_int)param[0], 0xc, rooms, 0);
        Door d = { node->m_data->m_oid, rooms[0] == room ? rooms[1] : rooms[0], { 0, 0, 0, 1 }, { 0, 0, 0, 1 } };
        if (s_open.count({ { g_gamMan.m_chapter, room }, d.to }) == 0)
            continue;
        node->m_data->getPos(d.at);
        float x = 0.0f, z = 0.0f;                       /* the middle of all sides on which there is floor: into the room */
        for (int i = 0; i < 16; i++)
        {
            const float a = (float)i * 0.3927f;
            float       p[4] = { d.at[0] + std::sin(a) * 70.0f, d.at[1], d.at[2] + std::cos(a) * 70.0f, 1.0f };
            if (g_gamMan.pickSectaCell(p, 0) != nullptr)
                x += std::sin(a), z += std::cos(a);
        }
        const float far = std::hypot(x, z);
        if (far < 0.5f)
            continue;
        d.inside[0] = d.at[0] + x / far * 65.0f;
        d.inside[1] = d.at[1];
        d.inside[2] = d.at[2] + z / far * 65.0f;
        if (g_gamMan.pickSectaCell(d.inside, 0) == nullptr || std::fabs(d.at[1] - she[1]) > 300.0f)
            continue;
        d.inside[1] = g_gamMan.getFloorY(d.inside);
        all.push_back(d);
    }
    return all;
}

/* Somebody of that room who is still alive and not here already. */
const Guest *anybody(int room)
{
    const auto it = s_left.find({ g_gamMan.m_chapter, room });
    if (it == s_left.end() || g_magSystem.m_frame - it->second.frame > (int)REMEMBERS * SECOND || g_magSystem.m_frame < it->second.frame)
        return nullptr;
    std::vector<const Guest *> can;
    for (const Guest &g : it->second.who)
        if (!isDead(g.key) && std::none_of(std::begin(g_emyManager.m_emy), std::end(g_emyManager.m_emy), [&](EmyMain *emy) { return emy != nullptr && keyOfDead(emy->GetOid()) == g.key; }))
            can.push_back(&g);
    return can.empty() ? nullptr : can[(std::size_t)utlRandRange(0, (int)can.size() - 1)];
}

/* All is quiet: nobody is after her and nothing of the story goes on. */
bool quiet()
{
    int here = 0;
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && g_gamMan.getAchr(emy->GetOid()) != nullptr)
        {
            if (emy->GetType() > 2)
                return false;
            here += keyOfDead(emy->GetOid()).compare(0, std::to_string(g_gamMan.m_chapter).size() + 1 + std::to_string(s_room).size() + 1,
                                                     std::to_string(g_gamMan.m_chapter) + "." + std::to_string(s_room) + ".") != 0;
        }
    if (here >= (int)MOST || someoneComes() || sceneRuns() || boss::fights())
        return false;
    for (const EnemySign &s : enemySigns())
        if (s.mood == HUNTING)
            return false;
    return true;
}

/* noise: where she was heard, or none. */
bool calls(const Door &d, const float *noise, int steps)
{
    const Guest *who = anybody(d.to);
    const float *she = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    if (who == nullptr || std::hypot(d.at[0] - she[0], d.at[2] - she[2]) < NOT_NEAR)
        return false;
    float to[4] = { d.inside[0], d.inside[1], d.inside[2], 1.0f };
    if (noise != nullptr)
        std::copy_n(noise, 3, to);
    else
    {
        const float x = (d.inside[0] - d.at[0]) / 65.0f, z = (d.inside[2] - d.at[2]) / 65.0f;
        for (float far = GOES_IN; far > 60.0f; far -= 60.0f)
        {
            float p[4] = { d.inside[0] + x * far, d.inside[1], d.inside[2] + z * far, 1.0f };
            if (g_gamMan.pickSectaCell(p, 0) == nullptr || !emyCanReach(d.inside, p))
                continue;
            std::copy_n(p, 3, to);
            break;
        }
    }
    if (!comesThrough(*who, d.oid, d.inside, to, steps))
        return false;
    if (s_log)
        std::fprintf(stderr, "ror15roams %d one of kind %x from room %d comes through door %x in %d steps, %s\n", g_magSystem.m_frame, (unsigned)who->kind, d.to, d.oid, steps,
                     noise != nullptr ? "he has heard her" : "by himself");
    s_next = between(AGAIN_FROM, AGAIN_TO);
    s_quiet = 0;
    s_ears.clear();
    return true;
}
} // namespace

std::string soon()
{
    if (!quiet())
        return "it isn't quiet here";
    const std::vector<Door> all = doors(s_room);
    if (all.empty())
        return "no door here that she has used";
    for (const Door &d : all)
        if (calls(d, nullptr, 10))
            return "";
    return "nobody is known next door, or she is too near to the door";
}

void step()
{
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (feel().enemies_roam == 0.0f || feel().enemies_follow == 0.0f || pc.m_actor == nullptr || g_magSystem.m_frame - controlFrame() > 1)
        return;
    const int room = g_gamMan.getWrdNo();
    if (s_loads != loads())
    {
        s_loads = loads();
        s_left.clear();
        s_open.clear();
        s_room = -1;
    }
    if (room != s_room)
    {
        if (s_room >= 0)
        {
            s_open.insert({ { g_gamMan.m_chapter, room }, s_room });
            s_open.insert({ { g_gamMan.m_chapter, s_room }, room });
        }
        s_room = room;
        s_quiet = 0;
        s_next = between(FIRST_FROM, FIRST_TO);
        s_ears.clear();
    }
    float where[4] = {};                        /* how fast she goes is only known to who listens at every step; in an empty room nobody else does */
    bool  hers = false;
    loudest(pc.m_actor->m_trans, where, &hers);
    if (g_magSystem.m_frame % 10 != 0)
        return;
    remembers(room);
    if (!quiet())
        return;
    s_quiet += 10;
    for (const Door &d : doors(room))
    {
        std::fill_n(where, 4, 0.0f);
        hers = false;
        const float loudness = loudest(d.inside, where, &hers);
        const bool loud = loudness > EAR && hers;
        float     &ear = s_ears[d.oid];
        ear = std::max(ear + (loud ? 10.0f : -5.0f), 0.0f);
        if (s_log && loudness > 0.0f)
            std::fprintf(stderr, "ror15roams %d at door %x she is %.2f loud, for %.0f steps, quiet for %d\n", g_magSystem.m_frame, d.oid, (double)loudness, (double)ear, s_quiet);
        if (s_quiet < (int)EAR_FROM * SECOND)
            ear = 0.0f;
        if (ear > EAR_LONG * SECOND && calls(d, where, between(COMES_FROM, COMES_TO)))
            return;
        if (s_quiet > s_next && calls(d, nullptr, 0))
            return;
    }
}
} // namespace ror15::roams
