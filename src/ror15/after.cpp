/* Somebody comes after her (no ROM counterpart). In 2006 every door was the end of every chase.
 *
 * Who hunts her close by when she leaves through a door comes to it a moment later: first the handle moves, then the door opens, then
 * they are in, with the life they had left. She can hold it shut: as long as she stands right at the door it doesn't open, and that costs
 * breath. Then they let go. Two at most, the small kinds only, never where one of the story's own is, never into her face. Killed in
 * another room they are dead in their own as well (dead.cpp); whoever loses her goes home. */
#include "ror15/acts.h"
#include "ror15/debug.h"
#include "ror15/doorway.h"
#include "ror15/tuned.h"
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
#include <utility>
#include <vector>

namespace ror15
{
namespace
{
constexpr float NEAR[3] = {520.0f, 380.0f, 420.0f};     /* cm from which one still comes: imp, pig, goat */
constexpr float PACE[3] = {8.0f, 5.5f, 7.0f};           /* cm a step, on the way to the door */
constexpr int   HANDLE = 30;                            /* steps from one rattle to the next */
constexpr int   RATTLES = 18;                           /* steps it rattles before the door opens */
constexpr int   SLAMMED = 5 * 30;                       /* steps a slam holds them up */
constexpr int   GIVES_UP = 8 * 30;                      /* steps it holds out at a door she keeps shut */
constexpr int   LATER = 25;                             /* the second one, after the first */
TUNED float AT_DOOR = 85.0f;                        /* as near as this she holds it shut */
TUNED float HOLDS = 0.03f;                          /* petals a step that costs her */
constexpr int   LOCKED = 1, OPENS = 2, SHUTS = 60;      /* the door's moves; steps until it falls shut again */
constexpr int   CLOSES = 20, OPEN_WAIT = 45;            /* the last of them, in which it turns; and the longest he waits for a leaf */
constexpr float SHUT = 0.5f, OPEN = 1.35f;              /* seconds of its move: until then only the handle moves; here it stands wide open */
constexpr float QUICK = 2.4f / 60.0f, SWINGS = 1.6f / 60.0f, STILL = 1e-7f;    /* seconds of it in a step: the handle, the leaf, and the game's own pause */
TUNED float     BEHIND = 105.0f;                        /* cm behind the door he waits until he fits through: beyond where a leaf swings */
TUNED float     SLIT = 14.0f;                           /* degrees: from here on one could see him there */
constexpr int   RUNS = 7, STRIDES = 5;                  /* their moves on the way through it: who is after her runs, a guest walks */
constexpr float RUN_WAY[3] = {6.1f, 5.5f, 6.5f}, STRIDE_WAY = 1.6f, STRIDE_FAST = 2.0f;        /* cm a step their own feet take them in these; how much faster than on the disc a guest walks */
constexpr float WIDE = 45.0f;                           /* degrees: he fits through */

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

/* Who is seen coming in: he stands in the room behind the door, and then he walks to where she came in. No floor of this room is there, so his own mind rests until he has arrived. */
struct Entering
{
    u_int oid = 0;
    float from[3] = {}, to[3] = {};
    float gone = -1.0f, pace = 5.0f;                    /* cm of his way; -1: he waits for the leaf */
    bool  moves = false, guest = false;
};
std::vector<Entering> s_enter;
bool                  s_shows;                          /* the room behind shows, for him */

std::vector<Hunter> s_near;                             /* in the last step she was in the room before */
std::vector<Coming> s_coming;
std::vector<u_int>  s_inside;                           /* who came in after her */
int                 s_room = -1, s_seen = -1, s_in, s_shut, s_shake, s_opening;
float               s_wide;                             /* the moment of its move in which it stood before it turned back */
unsigned            s_loads, s_door;
bool                s_byDoor, s_set, s_slammed;
int                 s_slamAt = -1000;
float               s_stoodOpen = -1.0f;                /* how far the door stood open when the last one came in, degrees */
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

/* How far its leaf stands open, degrees. -1: it has none that turns. */
float opened(DogActor *door)
{
    float hinge[2], along[2], shut[2];
    if (door == nullptr || !acts::leafLine(door, hinge, along, shut))
        return -1.0f;
    return std::acos(std::clamp(along[0] * shut[0] + along[1] * shut[1], -1.0f, 1.0f)) * 57.29578f;
}

/* The door is shut again: nothing shows behind it any more. */
void shutsAgain()
{
    if (std::exchange(s_shows, false))
        beyondShut();
}

void rests(DogActor *door)
{
    shutsAgain();
    s_shut = s_shake = 0;
    if (door != nullptr && door->getMotionName(0) != nullptr)
        door->changeMotion(1.0f / 60.0f, 0, 0, 0, -1);
}

/* The handle moves. The move goes on to open the door: it is stopped before that (leafStep). */
void rattles(DogActor *door, float speed)
{
    if (door == nullptr || door->getMotionName(LOCKED) == nullptr || doorway::leafStands(door))
        return;
    door->changeMotion(speed, LOCKED, 0, 0, -1);
    s_shake = (int)(SHUT / speed) - 1;
}

/* The door he opens: it stops when it is wide open, turns back after him, and never opens for nobody. */
void leafStep()
{
    DogActor *door = s_shut > 0 || s_shake > 0 || s_set ? doorActor() : nullptr;
    if (door == nullptr || atDoor() || doorway::leafStands(door))                       /* she opens it herself, or it is still open behind her */
    {
        s_shut = std::max(s_shut - 1, 0);
        s_shake = 0;
        return;
    }
    const int move = door->m_motion.getNo();
    if (s_shake > 0 && --s_shake == 0 && move == LOCKED)
        rests(door);
    if (move != OPENS)
    {
        s_shut = std::max(s_shut - 1, 0);
        if (s_shut == 0 && !s_set && s_shake == 0)
            shutsAgain();
        return;
    }
    if (door->getMotionTime() >= std::min(OPEN, door->getMotionLength(OPENS) - 0.06f))
        door->m_motion.m_speed = STILL;                 /* at its very end it would begin anew: shut */
    if (s_shut <= 0)
        return;
    if (--s_shut == 0 || sceneOfStory())
        rests(door);
    else if (s_shut < CLOSES)
    {
        if (s_shut == CLOSES - 1)
            s_wide = door->getMotionTime();
        const float u = (float)s_shut / (float)CLOSES;
        door->m_motion.m_speed = STILL;
        door->setMotionTime(SHUT + std::max(s_wide - SHUT, 0.0f) * u * u * (3.0f - 2.0f * u));
    }
}

void staysOut();

void forget(const char *why)
{
    if (!s_coming.empty() && s_set && s_shut == 0)
        s_shut = CLOSES;                                /* it was just opening */
    if (!s_coming.empty() && s_log)
        std::fprintf(stderr, "ror15after %zu stay behind: %s\n", s_coming.size(), why);
    staysOut();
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
    s_enter.clear();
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

/* He is there now, and stands behind the open door or right in this room. */
u_int brings(const Coming &c, const float *at, float facing)
{
    const u_int oid = bringOne(c.kind, at, facing);
    if (oid == 0)
        return 0;
    g_gamMan.setObjParam(oid, 0x1b, &c.life);
    isTheOne(oid, c.key);
    s_inside.push_back(oid);
    knowsOfHer(oid, !c.guest);
    if (EmyMain *emy = g_emyManager.findEmy(oid); c.guest && emy != nullptr && emy->m_param != nullptr)
        emy->m_param->setParam(0x59, c.to);             /* he walks about there */
    return oid;
}

/* The way through the door, from the room behind it. false: nobody knows it, he comes as before. */
bool wayIn(float *from)
{
    FCHRstat *stat = s_door != 0 ? g_gamMan.getFchr(s_door) : nullptr;
    float     at[4] = {0.0f, 0.0f, 0.0f, 1.0f}, rot[4] = {};
    if (stat == nullptr)
        return false;
    stat->getPos(at);
    stat->getRot(rot);
    float       way[2] = {std::sin(rot[1]), std::cos(rot[1])};
    const float past = (s_at[0] - at[0]) * way[0] + (s_at[2] - at[2]) * way[1];
    if (std::fabs(past) < 5.0f || std::fabs(past) > 200.0f)
        return false;
    for (float &w : way)
        w = past > 0.0f ? w : -w;
    from[0] = at[0] - way[0] * BEHIND, from[1] = s_at[1], from[2] = at[2] - way[1] * BEHIND;
    return true;
}

/* Behind the door, before he comes in. */
void waitsBehind(const Coming &c)
{
    Entering e;
    if (!wayIn(e.from))
        return;
    std::copy_n(s_at, 3, e.to);
    e.oid = brings(c, e.to, std::atan2(e.to[0] - e.from[0], e.to[2] - e.from[2]));
    if (e.oid == 0)
        return;
    e.guest = c.guest;
    e.pace = c.guest ? STRIDE_WAY * STRIDE_FAST : RUN_WAY[std::clamp(c.type, 0, 2)];
    const float at[4] = {e.from[0], e.from[1], e.from[2], 1.0f};
    g_gamMan.setObjPos(e.oid, at);
    s_enter.push_back(e);
}

/* She has pushed the door shut before he was through. */
void staysOut()
{
    for (size_t i = s_enter.size(); i-- > 0;)
        if (s_enter[i].gone < 0.0f)
        {
            s_inside.erase(std::remove(s_inside.begin(), s_inside.end(), s_enter[i].oid), s_inside.end());
            if (g_gamMan.getAchr(s_enter[i].oid) != nullptr)
                g_gamMan.releaseChr(s_enter[i].oid);
            s_enter.erase(s_enter.begin() + (std::ptrdiff_t)i);
        }
}

void comesIn(const Coming &c)
{
    if (s_shows && std::none_of(s_enter.begin(), s_enter.end(), [](const Entering &e) { return e.gone < 0.0f; }))
        waitsBehind(c);
    for (Entering &e : s_enter)
        if (e.gone < 0.0f)
        {
            e.gone = 0.0f;
            s_stoodOpen = opened(doorActor());
            debug::tell(c.guest ? "Somebody walks in from next door" : "Somebody comes after her through the door");
            return;
        }
    const float  at[3] = {s_at[0], s_at[1], s_at[2]};
    const float *she = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    const float *looks = c.guest ? c.to : she;
    if (brings(c, at, std::atan2(looks[0] - at[0], looks[2] - at[2])) == 0)
    {
        forget("there is no room for it");
        return;
    }
    s_stoodOpen = opened(doorActor());
    debug::tell(c.guest ? "Somebody walks in from next door" : "Somebody comes after her through the door");
}
} // namespace

/* Once a step for each of them, in the place of his own mind: is he still on his way through the door? */
bool walksIn(int slot)
{
    EmyMain   *emy = g_emyManager.m_emy[slot];
    const auto it = emy == nullptr ? s_enter.end() : std::find_if(s_enter.begin(), s_enter.end(), [&](const Entering &e) { return e.oid == emy->m_oid; });
    if (it == s_enter.end())
        return false;
    Entering   &e = *it;
    const float long_ = std::hypot(e.to[0] - e.from[0], e.to[2] - e.from[2]);
    if (emy->m_emy_out != nullptr && (!e.moves || e.gone == 0.0f))
    {
        e.moves = true;
        if (e.gone < 0.0f)
            emy->m_emy_out->setBaseMotion();
        else
            emy->m_emy_out->setMotionSpeed((e.guest ? STRIDE_FAST : 1.0f) / 60.0f, e.guest ? STRIDES : RUNS, 0x100);
    }
    if (e.gone >= 0.0f)
        e.gone += e.pace;
    const float u = std::clamp(e.gone / std::max(long_, 1.0f), 0.0f, 1.0f);
    const float at[4] = {e.from[0] + (e.to[0] - e.from[0]) * u, e.to[1], e.from[2] + (e.to[2] - e.from[2]) * u, 1.0f};
    g_gamMan.setObjPos(e.oid, at);
    if (u < 1.0f)
        return true;
    s_enter.erase(it);
    return false;
}

/* For tests: how far he is on his way, cm; -1: he waits behind the door, -2: nobody comes in. */
float walkedIn()
{
    return s_enter.empty() ? -2.0f : s_enter.front().gone;
}

float comesLeaf()
{
    return opened(s_door != 0 ? doorActor() : nullptr);
}

float cameThrough()
{
    return s_stoodOpen;
}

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
    s_opening = 0;
    s_set = s_slammed = false;
    return true;
}

/* She presses Cross at a door. While somebody is coming through this one, the first press slams it: only the next one takes her back. */
bool doorSlams(bool pressed)
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (gameStep() - s_slamAt < 12)
        return true;                                    /* the same press */
    if (!pressed || s_in < 8 || s_coming.empty() || s_slammed || s_set || she == nullptr || std::hypot(she->m_trans[0] - s_at[0], she->m_trans[2] - s_at[2]) > 130.0f)
        return false;
    s_slammed = true;
    s_slamAt = gameStep();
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
    if (DogActor *door = doorActor(); door != nullptr && doorway::leafStands(door))
        doorway::leafSlams(6);
    else
        rattles(door, 2.5f / 60.0f);
    makeNoise(s_at, 600.0f);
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
        s_enter.clear();
        s_shows = false;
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
        s_enter.clear();
        s_shows = false;
        if (s_byDoor && s_room >= 0)
            begins();
        s_byDoor = false;
        s_room = room;
        s_in = 0;
        s_opening = 0;
        s_shut = s_shake = 0;
        s_set = false;
        s_slammed = false;
        s_seen = controlFrame();
        return;
    }
    if (s_log && std::getenv("ROR15_AFTER") != nullptr && s_door != 0 && (!s_coming.empty() || s_shut > 0))
        if (DogActor *door = doorActor(); door != nullptr)
            std::fprintf(stderr, "ror15after %d leaf %.0f move %d at %.2f waits %d shut %d\n", gameStep(), opened(door), door->m_motion.getNo(), door->getMotionTime(), s_coming.empty() ? -1 : s_coming.front().waits, s_shut);
    leafStep();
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
            std::fprintf(stderr, "ror15after %d: %zu are after her in room %d\n", gameStep(), s_near.size(), room);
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
    const bool   hers = door != nullptr && doorway::leafStands(door);     /* it is still open behind her: first it falls shut */
    if (hers && holds)
        doorway::leafSlams(14);                         /* she pushes it shut */
    if (hers && (holds || ++s_opening < OPEN_WAIT))
        return;
    first.waits++;
    if (first.waits % HANDLE == 1 && door != nullptr && !s_set && !hers)
    {
        for (int i = 0; s_log && first.waits == 1 && i < 12; i++)
            if (door->getMotionName(i) != nullptr)
                std::fprintf(stderr, "ror15after the door's move %d is %s, %.0f\n", i, door->getMotionName(i), door->getMotionLength(i) * 60.0f);
        makeNoise(s_at, 300.0f);
        rattles(door, 1.0f / 60.0f);
        debug::tell(holds ? "The handle moves: she holds the door shut" : "The handle moves");
    }
    if (holds)
    {
        moves::effort(&pc, HOLDS);
        if (first.waits >= GIVES_UP)
        {
            debug::tell("They let go of the door");
            forget("she held the door");
            return;
        }
        if (s_set && door != nullptr && !hers)          /* it was opening already: she pushes it shut again */
        {
            s_shut = 0;
            door->m_motion.m_speed = STILL;
            door->setMotionTime(std::max(door->getMotionTime() - 0.1f, 0.0f));
            if (opened(door) < SLIT)
                staysOut();
            if (door->getMotionTime() < SHUT)
            {
                rests(door);
                s_set = false;
                first.waits = (first.waits / HANDLE + 1) * HANDLE;
            }
        }
        return;
    }
    if (first.waits < RATTLES)
        return;
    if (!s_set)
    {
        s_set = true;
        s_opening = 0;
        if (door != nullptr && !hers && feel().follow_seen != 0.0f && opened(door) >= 0.0f)
            s_shows = beyondOpens(s_door);
        if (door != nullptr && !hers && door->getMotionName(OPENS) != nullptr)
        {
            s_shake = 0;
            door->changeMotion(QUICK, OPENS, 0, 0, -1);
        }
        if (s_log)
            std::fprintf(stderr, "ror15after door %x opens, its move is %s\n", s_door, door != nullptr && door->getMotionName(OPENS) != nullptr ? door->getMotionName(OPENS) : "-");
        return;
    }
    s_opening++;
    if (const float wide = opened(door); wide < 0.0f)   /* no leaf that turns: a moment, as long as the others take */
    {
        if (s_opening < 2 * (HANDLE - RATTLES) && s_shut == 0)
            return;
    }
    else if (!hers && wide < WIDE && s_opening < OPEN_WAIT)
    {
        door->m_motion.m_speed = door->getMotionTime() < SHUT ? QUICK : SWINGS;
        if (s_shows && s_enter.empty() && wide > SLIT)
            waitsBehind(first);
        return;
    }
    const Coming now = first;
    s_coming.erase(s_coming.begin());
    comesIn(now);
    s_shut = SHUTS;
    for (const Entering &e : s_enter)                   /* not before he is through */
        s_shut = std::max(s_shut, CLOSES + 6 + (int)(std::hypot(e.to[0] - e.from[0], e.to[2] - e.from[2]) / e.pace));
    if (!s_coming.empty())
        s_coming.front().waits = HANDLE - 1;            /* the door is open now */
}
} // namespace ror15
