/* A running start at a door (no ROM counterpart).
 *
 * In 2006 she stops at every door, reaches for the knob, and stands on the other side. Half of the time goes to the reaching. When
 * she comes running she now goes on running: a door that opens away from her flies open as she gets there; one she has to pull,
 * and a sliding one, begin with the hand on the knob, and go quicker. Behind it she keeps her pace. Who is near hears it. */
#include "ror15/debug.h"
#include "ror15/tuned.h"
#include "ror15/acts.h"
#include "ror15/doorway.h"
#include "ror15/feel.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ror15
{
namespace
{
enum Run { NOT, THROUGH, QUICKER };
TUNED float LEAF_TO = 1.35f;                /* seconds of the door's own move, until it is open */
TUNED float LEAF_STEPS = 9.0f;              /* running she pushes it: quick at first, then it swings out by itself. In half of it, as it was, it was a blow */
TUNED float LEAD_STEPS = 9.0f;              /* walking, her hand leads it */
TUNED float STILL = 1e-7f;                  /* the game's own pause: at 0 a move counts as over */
constexpr int   BLEND = 5;                      /* the hand goes to the knob in the last steps of the reaching */
TUNED float QUICK = 1.45f;                  /* times the other doors */
TUNED float PAST = 45.0f, GOES_ON = 20.0f;  /* she arrives that far behind the door in the next room; both rooms one place: from here on doorway.cpp has her */
TUNED float STEP = 1.0f / 60.0f;            /* of a move, for each step of the game */
constexpr int   JUST = 3, KEEPS = 12;
constexpr int   OPENS = 2;                      /* the move of a door that opens */
TUNED float JOGS = 1.0f, BURSTS = 1.2f, BURSTS_FROM = 12.0f;        /* times the pace she came with, running and sprinting; a burst is a lunge, never slower than this */
TUNED float NOISE = 900.0f, BANG = 1600.0f;                 /* heard from so far, running and sprinting */
TUNED float BANG_STEPS = 2.0f, BANG_COSTS = 0.35f;          /* the leaf flies open; petals */
TUNED float QUIET = 0.4f, PUSHED = 0.6f, LOUD = 1.25f;      /* times the door's own sound: walking, running, with the shoulder */
const bool      s_log = std::getenv("ROR15_LOG") != nullptr;

/* Her last steps, while she can be moved. */
struct
{
    int   frame = -1000;
    float at[2] = {}, pace = 0.0f, stride = 0.0f;
    bool  sprint = false, walked = false;
} s_ran;

struct
{
    Run   how = NOT;
    int   since = 0, steps = 0, leaf = 0;       /* until she is through; until the door gives way */
    int   waits = 0, reach = 35;                /* the script of a door waits for the reaching, then for the opening */
    int   late = 0;                             /* the leaf waits so many steps until she stands before it */
    float turn = 0.0f;
    bool  bursts = false;
} s_go;
float s_loud = 1.0f;
int   s_loudest;

/* The script puts her on the one spot before the door, up to 90 cm away from one step to the next. In 2006 the camera cut hid it.
 * Now she goes there while the hand is still on its way, at the pace she came with and on her own feet (acts.cpp, steps): in a few steps
 * with her feet standing it looked like the jump it was. */
struct
{
    int   frame = -1000;                        /* where she stood when she could last be moved */
    float at[2] = {}, turn = 0.0f;
    float off[2] = {}, aside = 0.0f;            /* what is missing to the spot, and to its turn */
    int   steps = 0, done = 0;
    bool  asked = false, walks = false, quick = false;
} s_spot;
TUNED float GOES = 7.0f, GOES_SLOW = 4.4f, TURNS = 0.3f, FAR = 200.0f;        /* cm and radians for each step; further away the story moved her */
constexpr int   MOST_SLOW = 17, MOST_QUICK = 13;                    /* steps: then the hand is at the knob */
constexpr int   HAND = 3;                                           /* and out of a run it is there so many steps before she stands */
constexpr float PI = 3.14159265f;

float wrapped(float angle)
{
    return std::remainder(angle, 2.0f * PI);
}

int spotSteps(float far, float aside, bool slow)
{
    return std::clamp(std::max((int)std::ceil(far / (slow ? GOES_SLOW : GOES)), (int)std::ceil(std::fabs(aside) / TURNS)), slow ? 4 : 3, slow ? MOST_SLOW : MOST_QUICK);
}

void spotStep(DogActor *she)
{
    if (s_spot.asked)
    {
        s_spot.asked = false;
        s_spot.steps = s_spot.done = 0;
        s_spot.walks = s_spot.quick = false;
        s_spot.off[0] = she->m_trans[0] - s_spot.at[0];
        s_spot.off[1] = she->m_trans[2] - s_spot.at[1];
        s_spot.aside = wrapped(she->m_rotate[1] - s_spot.turn);
        const float far = std::hypot(s_spot.off[0], s_spot.off[1]);
        if (gameStep() - s_spot.frame > JUST || far > FAR)
            return;
        s_spot.walks = true;                    /* where she stands already, too: out of her stride into the stand before a door her feet step */
        if ((far < 3.0f && std::fabs(s_spot.aside) < 0.05f))
        {
            acts::steps(she, false);
            return;
        }
        s_spot.steps = spotSteps(far, s_spot.aside, s_go.how == NOT);
        she->m_trans[0] = s_spot.at[0];
        she->m_trans[2] = s_spot.at[1];
        she->m_rotate[1] = s_spot.turn;
        if (s_log)
            std::fprintf(stderr, "ror15doorspot %d %.0f cm and %.1f to turn, in %d steps\n", gameStep(), far, s_spot.aside, s_spot.steps);
    }
    if (s_spot.walks)
        acts::steps(she, s_spot.done < s_spot.steps);
    if (s_spot.done >= s_spot.steps)
        return;
    const auto  part = [](int i) { const float t = std::min((float)i / (float)s_spot.steps, 1.0f); return 0.5f * (t + t * t * (3.0f - 2.0f * t)); };
    const int   by = s_spot.quick ? 2 : 1;
    const float share = part(s_spot.done + by) - part(s_spot.done);
    s_spot.done += by;
    she->m_trans[0] += s_spot.off[0] * share;
    she->m_trans[2] += s_spot.off[1] * share;
    she->m_rotate[1] += s_spot.aside * share;
    she->normalizeRotate();
    she->m_dirty = 1;
}

unsigned s_leaf;                                /* the door that moves */
bool     s_opens;                               /* and it opens: others give way a crack and throw her back */
int  s_keeps;
bool s_keepsSprint;

} // namespace

/* Every step in which she can be moved. */
void doorRan(const MagLifePC *pc, bool sprint)
{
    if (s_go.how != NOT)                        /* she is through */
    {
        s_go.how = NOT;
        s_keeps = KEEPS;
        s_keepsSprint = s_ran.sprint;
    }
    else if (s_keeps > 0)
        s_keeps--;
    if (pc->m_actor != nullptr)
    {
        s_spot.frame = gameStep();
        s_spot.at[0] = pc->m_actor->m_trans[0];
        s_spot.at[1] = pc->m_actor->m_trans[2];
        s_spot.turn = pc->m_actor->m_rotate[1];
        s_spot.asked = false;
        s_spot.steps = 0;
    }
    if ((pc->m_state != 3 && pc->m_state != 2) || pc->m_actor == nullptr)
        return;
    const float *at = pc->m_actor->m_trans, way = std::hypot(at[0] - s_ran.at[0], at[2] - s_ran.at[1]);
    s_ran.pace = gameStep() - s_ran.frame > JUST ? 0.0f : s_ran.pace + (std::min(way, 25.0f) - s_ran.pace) * 0.25f;
    s_ran.frame = gameStep();
    s_ran.at[0] = at[0];
    s_ran.at[1] = at[2];
    s_ran.stride = pc->m_actor->m_motion.m_frame;
    s_ran.sprint = sprint;
    s_ran.walked = pc->m_state == 2;
}

/* The first steps in the next room: a sprint goes on while the stick is still pushed. */
bool keepsSprint()
{
    return s_keeps > 0 && s_keepsSprint;
}

/* For tests: a child stood behind the leaf of the last door, and so many seconds of the two moves they were apart at the worst. */
static float s_apart;
static bool  s_child;

/* A door starts to move; hers begins right after it. */
void doorRunLeaf(unsigned oid, int motion)
{
    s_child = false;
    s_leaf = oid;
    s_opens = motion == OPENS;
}

/* The script of a door starts her move. It stands her half a metre before the door and turns her to it, before and after this. */
int doorRuns(DogActor *she, int motion)
{
    const char *name = motion >= 0 ? she->getMotionName(motion) : nullptr;
    const bool  child = name != nullptr && std::strncmp(name, "jnfc_door", 9) == 0;         /* chapter 7 */
    if (name == nullptr || !(child || std::strncmp(name, "pc_door", 7) == 0) || std::strstr(name, "_open__") == nullptr || std::strstr(name, "mitugi") != nullptr)
        return motion;
    s_go = {};
    s_loudest = 0;
    const bool pace = feel().door_pace != 0.0f, comes = gameStep() - s_ran.frame <= JUST;
    s_loud = !pace ? 1.0f : !comes || s_ran.walked ? QUIET : s_ran.sprint ? LOUD : PUSHED;
    s_spot.walks = false;
    s_spot.asked = !doorway::otherSide(she->m_trans) && (feel().door_one != 0.0f || (feel().door_walk != 0.0f && feel().view != VIEW_ORIGINAL));
    FCHRstat *stat = g_gamMan.getFchr(s_leaf);
    if (feel().door_run == 0.0f || stat == nullptr || !s_opens || gameStep() - s_ran.frame > JUST || (s_ran.walked && !doorGave()))
    {
        if (s_log)
            std::fprintf(stderr, "ror15doorrun %d no: opens %d, %d steps ago, walked %d, pace %.1f\n", gameStep(), (int)s_opens, gameStep() - s_ran.frame, (int)s_ran.walked, (double)s_ran.pace);
        return motion;                          /* walking she stops at a door, but not at one she knows */
    }
    s_go.how = QUICKER;
    s_go.late = s_spot.asked ? std::max(spotSteps(std::hypot(she->m_trans[0] - s_ran.at[0], she->m_trans[2] - s_ran.at[1]), wrapped(she->m_rotate[1] - s_spot.turn), false) - HAND, 0) : 0;
    float door[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    stat->getPos(door);
    const float *stands = she->m_trans;                 /* where the script has put her */
    const float  turn = she->m_rotate[1], way[2] = { std::sin(turn), std::cos(turn) };
    const float  before = (door[0] - s_ran.at[0]) * way[0] + (door[2] - s_ran.at[1]) * way[1];
    const int    run = she->findMotionByName(s_ran.walked ? (child ? "jnfc_walk__x" : "pc_walk__x") : child ? "jnfc_run__x" : "pc_run__x");
    if (std::strstr(name, "dooro") != nullptr && run >= 0 && before > 15.0f && before < 140.0f)
    {
        /* past the edge of the door, on the side of the knob, where the script has her stand too */
        const float knob = ((stands[0] - door[0]) * way[1] - (stands[2] - door[2]) * way[0]) * 0.4f;
        const float past = doorway::joined() ? GOES_ON : PAST;
        const float x = door[0] + way[0] * past + way[1] * knob - s_ran.at[0], z = door[2] + way[1] * past - way[0] * knob - s_ran.at[1];
        const bool  lunges = feel().door_pace != 0.0f && s_ran.sprint && !s_ran.walked;
        const float pace = s_ran.walked ? std::clamp(s_ran.pace, 3.5f, 7.0f)
                           : lunges     ? std::clamp(s_ran.pace * BURSTS, BURSTS_FROM, 15.0f)
                                        : std::clamp(s_ran.pace, 8.0f, 14.0f) * (feel().door_pace != 0.0f ? JOGS : 1.0f);
        s_go.how = THROUGH;
        s_spot.asked = false;
        s_go.steps = std::max((int)std::lround(std::hypot(x, z) / pace), 5);
        s_go.leaf = std::max((int)std::lround((before - 42.0f) / pace), 1);
        s_go.turn = std::atan2(x, z);
        motion = she->m_motion_data[run].m_no;
        s_go.bursts = lunges;
    }
    if (!s_ran.walked)
        makeNoise(door, s_go.bursts ? BANG : NOISE);
    note(s_ran.walked ? "walks through a door she knows" : s_go.bursts ? "bursts through a door" : s_go.how == THROUGH ? "runs through a door" : "tears a door open");
    if (s_go.bursts)
        debug::tell("She bursts through the door");
    if (s_log)
        std::fprintf(stderr, "ror15doorrun %d %s, %.0f before it, pace %.1f, %d steps, the door after %d\n", gameStep(),
                     s_go.how == THROUGH ? "through" : "quicker", before, s_ran.pace, s_go.steps, s_go.leaf);
    return motion;
}

bool doorWalking()
{
    return s_go.how == THROUGH && s_ran.walked;
}

bool doorRunning()
{
    return s_go.how == THROUGH;
}

bool doorHurried()
{
    return s_go.how != NOT;
}

void doorRanTest()
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she == nullptr)
        return;
    s_ran.frame = gameStep();
    s_ran.at[0] = she->m_trans[0];
    s_ran.at[1] = she->m_trans[2];
    s_ran.pace = 11.0f;
    s_ran.sprint = s_ran.walked = false;
}

/* The door she opens now. */
DogActor *doorLeaf()
{
    FCHRstat *stat = g_gamMan.getFchr(s_leaf);
    return stat != nullptr && stat->m_actor >= 0 ? &g_magSystem.m_scene.m_actors[stat->m_actor] : nullptr;
}

/* A button while she opens it: the leaf goes as much faster as her hand. */
void doorLeafQuicker(float times)
{
    FCHRstat *stat = g_gamMan.getFchr(s_leaf);
    if (stat != nullptr && stat->m_actor >= 0)
        g_magSystem.m_scene.m_actors[stat->m_actor].m_motion.m_speed *= times;
    s_spot.quick = times > 1.0f;
}

/* The sounds of a door she opens: hardly heard, as always, or a bang. */
float doorLoud()
{
    return atDoor() ? s_loud : 1.0f;
}

void doorHeard(int se, int left, int right)
{
    if (s_log)
        std::fprintf(stderr, "ror15sound %d number %x at %d %d, at a door %d\n", gameStep(), (unsigned)se, left, right, (int)atDoor());
    if (atDoor())
        s_loudest = std::max({ s_loudest, left, right });
}

int doorLoudest()
{
    return s_loudest;
}

float doorRunSpeed()
{
    return s_go.how == QUICKER ? QUICK : 1.0f;
}

/* The script waits, frames of the move in 2006: first for the reaching, then for the opening. */
int doorRunWait(int frames)
{
    if (s_go.how == NOT)
        return frames;
    const bool first = s_go.waits++ == 0;
    if (first && frames <= 50)
        s_go.reach = frames;
    if (s_go.how == THROUGH)
        return first && frames <= 50 ? s_go.leaf : std::max(s_go.steps - s_go.since, 2);
    return first ? std::max(frames - s_go.reach + BLEND, 2) : frames;
}

/* Steps the script waits longer for the first of the two. */
int doorLate()
{
    return s_go.how == QUICKER && s_go.waits == 1 ? s_go.late : 0;
}

/* A child stands behind the leaf that moves: how far was the leaf ahead of it at the worst? */

static void withChild()
{
    DogActor       *leaf = doorLeaf();
    const char     *is = leaf != nullptr && leaf->m_motion.getNo() >= 0 ? leaf->getMotionName(leaf->m_motion.getNo()) : nullptr;
    if (is == nullptr || std::strstr(is, "_susp") == nullptr)
        return;
    for (DogActor &who : g_magSystem.m_scene.m_actors)
    {
        const int   no = who.isAlive() ? who.m_motion.getNo() : -1;
        const char *name = no >= 0 ? who.getMotionName(no) : nullptr;
        if (name == nullptr || std::strstr(name, "_susp_d") == nullptr)
            continue;
        s_apart = std::max(s_child ? s_apart : 0.0f, std::fabs(leaf->m_motion.m_frame - who.m_motion.m_frame));
        s_child = true;
    }
}

float doorChild()
{
    return s_child ? s_apart : -1.0f;
}

/* Every step of her move, before it is taken. */
void doorRunStep(DogActor *she)
{
    spotStep(she);
    if (s_log)
    {
        float hinge[2], along[2], at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        DogActor *leaf = doorLeaf();
        if (FCHRstat *stat = g_gamMan.getFchr(s_leaf); stat != nullptr && acts::leafAt(leaf, hinge, along))
        {
            stat->getPos(at);
            std::fprintf(stderr, "ror15leafat %d %s of %s time %.3f: bone %.1f %.1f from its place, along %.2f %.2f, turned %.2f; she %.1f %.1f from it, turned %.2f\n", gameStep(),
                         leaf->getMotionName(leaf->m_motion.getNo()), she->getMotionName(she->m_motion.getNo()), leaf->m_motion.m_frame, hinge[0] - at[0], hinge[1] - at[2], along[0], along[1],
                         leaf->m_rotate[1], she->m_trans[0] - at[0], she->m_trans[2] - at[2], she->m_rotate[1]);
        }
    }
    withChild();
    if (s_go.how == NOT)
        return;
    FCHRstat *stat = g_gamMan.getFchr(s_leaf);
    DogActor *door = stat != nullptr && stat->m_actor >= 0 ? &g_magSystem.m_scene.m_actors[stat->m_actor] : nullptr;
    const float reached = (float)(s_go.reach - BLEND) * STEP;
    if (s_go.since == 0)
    {
        she->setMotionTime(s_go.how == THROUGH ? s_ran.stride : std::max(reached - (float)s_go.late * she->m_motion.m_speed, 0.0f));
        if (door != nullptr)
            door->setMotionTime(s_go.how == THROUGH ? (float)s_go.reach * STEP : reached);
        if (s_go.how == THROUGH)                /* not where the script put her: she comes from where she was */
        {
            const float at[4] = { s_ran.at[0], she->m_trans[1], s_ran.at[1], 1.0f };
            float       rot[4] = { 0.0f, s_go.turn, 0.0f, 0.0f };
            g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, at);
            g_gamMan.setObjRot(g_gamMan.m_pcPtr->m_oid, rot);
        }
    }
    if (s_go.how == QUICKER && door != nullptr && s_go.since <= s_go.late)
        door->m_motion.m_speed = s_go.since < s_go.late ? STILL : she->m_motion.m_speed;
    if (s_go.how == THROUGH && door != nullptr)
    {
        const float  steps = s_go.bursts ? BANG_STEPS : s_ran.walked ? LEAD_STEPS : LEAF_STEPS, done = (float)(s_go.since - s_go.leaf) / steps;
        const float  swings = s_go.bursts || s_ran.walked ? 1.0f : std::max(1.3f - 0.65f * done, 0.5f);
        door->m_motion.m_speed = done < 0.0f ? STILL : (LEAF_TO - reached) / steps * swings;
    }
    if (s_go.how == THROUGH)
        acts::door(she, s_go.bursts ? acts::SHOULDER : s_ran.walked ? acts::QUIET : acts::PUSH, s_go.since, s_go.leaf, door);
    if (s_go.bursts && s_go.since == s_go.leaf)
    {
        doorBangs();
        moves::effort(&g_magSystem.m_scene.m_pc, BANG_COSTS);
    }
    s_go.since++;
}

} // namespace ror15
