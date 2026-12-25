/* Somebody comes after her (no ROM counterpart). In 2006 every door was the end of every chase.
 *
 * Who hunts her close by when she leaves through a door comes to it a moment later: first the handle moves, then the door opens, then
 * they are in, with the life they had left. She can hold it shut: as long as she stands right at the door it doesn't open, and that costs
 * breath. Then they let go. Two at most, the small kinds only, never where one of the story's own is, never into her face. Killed in
 * another room they are dead in their own as well (dead.cpp); whoever loses her goes home. */
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/moves.h"
#include "ror15/roams.h"
#include "ror15/ror15.h"
#include "ror15/timed.h"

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
#include <string>
#include <vector>

namespace ror15
{
namespace
{
constexpr float NEAR[3] = {520.0f, 380.0f, 420.0f};     /* cm from which one still comes: imp, pig, goat */
constexpr float PACE[3] = {8.0f, 5.5f, 7.0f};           /* cm a step, on the way to the door */
constexpr int   HANDLE = 30;                            /* steps it rattles before the door opens */
constexpr int   SLAMMED = 5 * 30;                       /* steps a slam holds them up */
constexpr int   GIVES_UP = 8 * 30;                      /* steps it holds out at a door she keeps shut */
constexpr int   LATER = 25;                             /* the second one, after the first */
constexpr float AT_DOOR = 85.0f;                        /* as near as this she holds it shut */
constexpr float HOLDS = 0.03f;                          /* petals a step that costs her */
constexpr int   LOCKED = 1, OPENS = 2, SHUTS = 60;      /* the door's moves; steps until it falls shut again */

struct Hunter
{
    int         kind = 0, type = 0;
    u_short     life = 0;
    float       far = 0.0f;
    std::string key;                                    /* who it is in its own room, for the dead */
};

struct Coming : Hunter
{
    int  steps = 0;                                     /* until it is at the door */
    int  waits = 0;                                     /* steps at it */
    bool guest = false;                                 /* he isn't after her: he only walks from room to room (roams.cpp) */
    float to[4] = {};                                   /* and goes there */
};

std::vector<Hunter> s_near;                             /* in the last step she was in the room before */
std::vector<Coming> s_coming;
std::vector<u_int>  s_inside;                           /* who came in after her */
int                 s_room = -1, s_seen = -1, s_in, s_shut;
unsigned            s_loads, s_door;
bool                s_byDoor, s_set, s_slammed;
int                 s_slamAt = -1000;
float               s_at[4];                            /* where she stood when she had come in */
const bool          s_log = std::getenv("ROR15_LOG") != nullptr;

int typeOf(int kind)
{
    u_short type[8] = {0xffff};
    g_gamMan.m_sysData.getField((short)kind, 0x72, type);
    return type[0];
}

/* Everybody who is after her right now and could walk to where she is. */
std::vector<Hunter> hunters()
{
    std::vector<Hunter>  all;
    const DogActor      *she = g_magSystem.m_scene.m_pc.m_actor;
    const std::vector<EnemySign> signs = enemySigns();
    for (const EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr)
            continue;
        const u_int     oid = emy->m_oid;
        const ACHRstat *chr = g_gamMan.getAchr(oid);
        if (chr == nullptr || g_gamMan.getActorNo(oid) < 0)
            continue;
        const int type = typeOf(chr->m_kind);
        if (type > 2)
            return {};                                  /* the story's own is here: nobody leaves this fight */
        u_short life = 0;
        g_gamMan.getObjParam(oid, 0x1b, &life);
        const float *at = chr->m_pos, far = std::hypot(at[0] - she->m_trans[0], at[2] - she->m_trans[2]);
        if (s_log && std::getenv("ROR15_AFTER") != nullptr)
            std::fprintf(stderr, "ror15after %x type %d life %d state %d, %.0f cm away, %.0f higher, hittable %d\n", oid, type, life, emy->m_state, far,
                         she->m_trans[1] - at[1], g_emyManager.testEmyHittable(oid));
        if (life == 0 || emy->m_state == 4 || far > NEAR[type] || std::fabs(at[1] - she->m_trans[1]) > 120.0f || !g_emyManager.testEmyHittable(oid))
            continue;
        if (feel().stealth != 0.0f && std::none_of(signs.begin(), signs.end(), [&](const EnemySign &s) { return s.oid == oid && s.mood == HUNTING; }))
            continue;
        all.push_back({chr->m_kind, type, life, far, keyOfDead(oid)});
    }
    std::sort(all.begin(), all.end(), [](const Hunter &a, const Hunter &b) { return a.far < b.far; });
    return all;
}

DogActor *doorActor()
{
    FCHRstat *stat = s_door != 0 ? g_gamMan.getFchr(s_door) : nullptr;
    return stat != nullptr && stat->m_actor >= 0 ? &g_magSystem.m_scene.m_actors[stat->m_actor] : nullptr;
}

void forget(const char *why)
{
    if (!s_coming.empty() && s_log)
        std::fprintf(stderr, "ror15after %zu stay behind: %s\n", s_coming.size(), why);
    s_coming.clear();
}

bool storysOwnHere()
{
    return std::any_of(std::begin(g_emyManager.m_emy), std::end(g_emyManager.m_emy), [](const EmyMain *emy) {
        return emy != nullptr && g_gamMan.getAchr(emy->m_oid) != nullptr && typeOf(g_gamMan.getAchr(emy->m_oid)->m_kind) > 2;
    });
}

/* A scene knows nothing of them, and Hoffman fights alone: nobody comes any more, and who is in goes home. The dead stay. */
void storyTakesOver(const char *why)
{
    forget(why);
    for (const u_int oid : s_inside)
    {
        u_short life = 0;
        if (g_gamMan.getAchr(oid) == nullptr)
            continue;
        g_gamMan.getObjParam(oid, 0x1b, &life);
        if (life == 0)
            continue;
        g_gamMan.releaseChr(oid);
        if (s_log)
            std::fprintf(stderr, "ror15after %x goes home: %s\n", oid, why);
        debug::tell("Whoever followed her goes home: the story goes on");
    }
    s_inside.clear();
}

/* She has come through a door: who comes too? */
void begins()
{
    s_coming.clear();
    for (const Hunter &h : s_near)
    {
        if (s_coming.size() == 2 || (s_coming.size() == 1 && utlRandRange(0, 1) == 0))
            break;
        Coming c;
        static_cast<Hunter &>(c) = h;
        c.steps = std::max((int)(h.far / PACE[h.type]), 10) + (int)s_coming.size() * LATER;
        s_coming.push_back(c);
        if (s_log)
            std::fprintf(stderr, "ror15after kind %x with life %d comes after her, %.0f cm behind, at the door in %d steps\n", (unsigned)c.kind, c.life, c.far, c.steps);
    }
    s_near.clear();
}

void comesIn(const Coming &c)
{
    const float  at[3] = {s_at[0], s_at[1], s_at[2]};
    const float *she = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    const float *looks = c.guest ? c.to : she;
    const u_int  oid = bringOne(c.kind, at, std::atan2(looks[0] - at[0], looks[2] - at[2]));
    if (oid == 0)
    {
        forget("there is no room for it");
        return;
    }
    g_gamMan.setObjParam(oid, 0x1b, &c.life);
    isTheOne(oid, c.key);
    s_inside.push_back(oid);
    if (EmyMain *emy = g_emyManager.findEmy(oid); c.guest && emy != nullptr && emy->m_param != nullptr)
        emy->m_param->setParam(0x59, c.to);             /* he walks about there */
    debug::tell(c.guest ? "Somebody walks in from next door" : "Somebody comes after her through the door");
}
} // namespace

bool someoneComes()
{
    return !s_coming.empty();
}

bool roams::comesThrough(const Guest &who, unsigned door, const float *at, const float *to, int steps)
{
    if (!s_coming.empty() || s_shut > 0 || storysOwnHere())
        return false;
    Coming c;
    c.kind = who.kind, c.type = who.type, c.life = who.life, c.key = who.key, c.steps = steps, c.guest = true;
    std::copy_n(to, 3, c.to);
    c.to[3] = 1.0f;
    s_coming.push_back(c);
    std::copy_n(at, 3, s_at);
    s_at[3] = 1.0f;
    s_door = door;
    s_in = 1;
    s_set = s_slammed = false;
    return true;
}

/* She presses Cross at a door. While somebody is coming through this one, the first press slams it: only the next one takes her back. */
bool doorSlams(bool pressed)
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (g_magSystem.m_frame - s_slamAt < 12)
        return true;                                    /* the same press */
    if (!pressed || s_in < 8 || s_coming.empty() || s_slammed || s_set || she == nullptr || std::hypot(she->m_trans[0] - s_at[0], she->m_trans[2] - s_at[2]) > 130.0f)
        return false;
    s_slammed = true;
    s_slamAt = g_magSystem.m_frame;
    const bool stood = s_coming.front().steps == 0;     /* right behind it: it flies into its face */
    if (stood && s_coming.front().type == 0)
        s_coming.erase(s_coming.begin());
    int later = 0;
    for (Coming &c : s_coming)
    {
        c.steps += SLAMMED + later;
        c.waits = 0;
        later += LATER;
    }
    if (DogActor *door = doorActor(); door != nullptr && door->getMotionName(LOCKED) != nullptr)
        door->changeMotion(2.5f / 60.0f, LOCKED, 0, 0, -1);
    makeNoise(s_at, 600.0f);
    hintDone(HINT_DOOR);
    debug::tell(stood && s_coming.empty() ? "She slams the door into its face" : "She slams the door");
    return true;
}

/* Once a step. */
void afterStep()
{
    timedStep();
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (feel().enemies_follow == 0.0f || s_loads != loads())
    {
        s_loads = loads();
        s_coming.clear();
        s_near.clear();
        s_inside.clear();
        s_room = -1;
        s_byDoor = false;
        return;
    }
    if (atDoor())
        s_byDoor = true;                                /* until she can move again */
    if (pc.m_actor == nullptr)                          /* between two rooms */
        return;
    const int room = g_gamMan.getWrdNo();
    if (room != s_room)
    {
        if (s_log)
            std::fprintf(stderr, "ror15after from room %d to %d%s, %zu are after her\n", s_room, room, s_byDoor ? " through a door" : "", s_near.size());
        s_coming.clear();
        s_inside.clear();
        if (s_byDoor && s_room >= 0)
            begins();
        s_byDoor = false;
        s_room = room;
        s_in = 0;
        s_shut = 0;
        s_set = false;
        s_slammed = false;
        s_seen = controlFrame();
        return;
    }
    if (s_shut > 0 && --s_shut == 0)
        if (DogActor *door = doorActor(); door != nullptr && door->getMotionName(0) != nullptr)
            door->changeMotion(1.0f / 60.0f, 0, 0, 0, -1);
    const bool story = sceneOfStory();
    if (!s_coming.empty() || !s_inside.empty())
    {
        if (storysOwnHere())
            storyTakesOver("the story's own is here");
        else if (story)
            storyTakesOver("a scene begins");
    }
    if (controlFrame() == s_seen || g_magSystem.m_scene.m_pc.m_actor == nullptr)        /* a door, a scene, a page: they wait as well */
        return;
    s_seen = controlFrame();
    if (!atDoor())
    {
        const size_t was = s_near.size();
        s_near = hunters();
        s_byDoor = false;
        if (s_log && was != s_near.size())
            std::fprintf(stderr, "ror15after %d: %zu are after her in room %d\n", g_magSystem.m_frame, s_near.size(), room);
    }
    if (s_coming.empty())
        return;
    if (s_in++ == 0)
    {
        std::copy_n(pc.m_actor->m_trans, 3, s_at);
        s_at[3] = 1.0f;
        s_door = 0;
        if (nearestDoor(s_at[0], s_at[2], &s_door) > 160.0f)
            forget("no door where she came in");
        return;
    }
    Coming &first = s_coming.front();
    for (Coming &c : s_coming)
        c.steps = std::max(c.steps - 1, 0);
    if (first.steps > 0)
        return;
    const float *she = pc.m_actor->m_trans;
    const bool   holds = std::hypot(she[0] - s_at[0], she[2] - s_at[2]) < AT_DOOR && breathLeft() > 0.02f;
    DogActor    *door = doorActor();
    first.waits++;
    if (first.waits % HANDLE == 1 && door != nullptr)
    {
        for (int i = 0; s_log && first.waits == 1 && i < 12; i++)
            if (door->getMotionName(i) != nullptr)
                std::fprintf(stderr, "ror15after the door's move %d is %s, %.0f\n", i, door->getMotionName(i), door->getMotionLength(i) * 60.0f);
        makeNoise(s_at, 300.0f);
        if (door->getMotionName(LOCKED) != nullptr)
            door->changeMotion(1.0f / 60.0f, LOCKED, 0, 0, -1);
        debug::tell(holds ? "The handle moves: she holds the door shut" : "The handle moves");
    }
    if (holds)
    {
        moves::effort(&pc, HOLDS);
        if (first.waits >= GIVES_UP)
        {
            debug::tell("They let go of the door");
            s_coming.clear();
        }
        return;
    }
    if (first.waits < HANDLE)
        return;
    if (!s_set)
    {
        s_set = true;
        if (door != nullptr && door->getMotionName(OPENS) != nullptr)
            door->changeMotion(1.6f / 60.0f, OPENS, 0, 0, -1);
        if (s_log)
            std::fprintf(stderr, "ror15after door %x opens, its move is %s\n", s_door, door != nullptr && door->getMotionName(OPENS) != nullptr ? door->getMotionName(OPENS) : "-");
        first.waits = HANDLE - 12;                      /* it needs a moment to swing open */
        return;
    }
    const Coming now = first;
    s_coming.erase(s_coming.begin());
    comesIn(now);
    s_shut = SHUTS;
    if (!s_coming.empty())
        s_coming.front().waits = HANDLE - 1;            /* the door is open now */
}
} // namespace ror15
