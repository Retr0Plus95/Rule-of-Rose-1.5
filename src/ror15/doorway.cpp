/* One world at a door (no ROM counterpart).
 *
 * In 2006 every door ends in black: she opens it, the picture goes dark while she still stands before it, and in the next room the script
 * sets her down half a metre behind the door. Now the two rooms are one place. After the opening she walks over the doorstep herself, in
 * her own step; when she is over it the rooms change, and her place in the new room is the one she had, only counted from its corner. Heading,
 * pace and stride go on, nothing is kept or faded. The world table says where the rooms meet (wrd/wrdsrv.h, doors_fit.inc); where they
 * don't, or the story sets her down elsewhere, it stays as the script wants it. */
#include "ror15/doorway.h"
#include "ror15/acts.h"
#include "ror15/edges.h"
#include "ror15/feel.h"
#include "ror15/moves.h"
#include "ror15/nextroom.h"
#include "ror15/ror15.h"
#include "ror15/timed.h"
#include "ror15/ways.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "task/tsk_man.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

namespace ror15::doorway
{
namespace
{
constexpr float PI = 3.14159265f;
constexpr float PAST = 48.0f, MOST_PAST = 80.0f;        /* cm behind the door where the rooms change; and where she stops when they don't */
constexpr float SIDE = 20.0f;                           /* so far from the middle of the doorway at most */
constexpr float WALK = 3.74f, RUN = 6.84f;              /* cm in one step of the motions at their own speed (moves.cpp) */
constexpr float GAINS = 1.4f, TURNS = 0.22f;            /* cm a step quicker, and radians round, in each step */
constexpr float LETS_PASS = -72.0f;                     /* cm before the door */
constexpr float SWINGS = 1.8f;                          /* times: a leaf she has pulled swings on by itself when she lets go */
constexpr float HERS = 0.72f;                           /* this part of the opening is the hand's; then she walks */
constexpr float STILL = 1e-7f;                         /* the game's own pause */
constexpr int   LATER = 3;                              /* the rooms change that many steps after the script has waited */
constexpr float ELSEWHERE = 140.0f;                     /* further from her place than this: the story has set her down */
const bool      s_log = std::getenv("ROR15_LOG") != nullptr;

enum Phase { NO, OPENS, WALKS, CHANGES, THERE };
struct
{
    Phase     phase = NO;
    int       from = -1, to = -1, waits = 0, since = 0, steps = 0;
    float     at[3], way[2], over[3];
    DogActor *she = nullptr;
    bool      runs = false, asks = false, arrives = false, told = false;
    bool      pulled = false;                           /* the leaf comes towards her: it has to be out of her way, and she keeps to the other side */
    float     pos[3], turn = 0.0f, pace = 0.0f, goal = 0.0f, stride = 0.0f, last[2] = {}, speed = 0.0f;
    char      motion[48] = "";
    int       leafMotion = -1;                          /* the leaf of the door, as it was before the scripts of this step */
    float     leafTime = 0.0f;
} s;
int s_hides;

float wrap(float a)
{
    return std::remainder(a, 2.0f * PI);
}

/* So far she is through the doorway, and so far beside its middle. */
float deep(const float *p)
{
    return (p[0] - s.at[0]) * s.way[0] + (p[2] - s.at[2]) * s.way[1];
}

float beside(const float *p)
{
    return (p[0] - s.at[0]) * s.way[1] - (p[2] - s.at[2]) * s.way[0];
}

/* One step of hers: towards the middle of the way behind the door, quicker by and by, round by and by. */
void goes(float *pos, float *turn, float *pace)
{
    const float d = deep(pos), b = beside(pos), want = s.pulled && std::fabs(b) > 6.0f ? std::copysign(SIDE, b) : std::clamp(b, -SIDE, SIDE), ahead = std::max(PAST - d, 30.0f);
    const float to[2] = { s.way[0] * ahead + s.way[1] * (want - b), s.way[1] * ahead - s.way[0] * (want - b) };
    *turn = wrap(*turn + std::clamp(wrap(std::atan2(to[0], to[1]) - *turn), -TURNS, TURNS));
    const float gains = s.pulled && !s.runs && d < LETS_PASS ? 0.35f * GAINS : GAINS;      /* the edge of the leaf goes by before her first */
    *pace += std::clamp(s.goal - *pace, -gains, gains);
    const float far = std::hypot(to[0], to[1]);
    pos[0] += to[0] / far * *pace;
    pos[2] += to[1] / far * *pace;
}

const char *motionOf(DogActor *who)
{
    const int no = who->m_motion.getNo();
    const char *name = no >= 0 ? who->getMotionName(no) : nullptr;
    return name != nullptr ? name : "";
}

/* The walk or the run begins with the foot that is before the other one now. */
void starts(DogActor *she, bool runs)
{
    const bool  child = std::strncmp(motionOf(she), "jnfc", 4) == 0;
    const char *name = runs ? (child ? "jnfc_run__x" : "pc_run__x") : child ? "jnfc_walk__x" : "pc_walk__x";
    const int   no = she->findMotionByName(name);
    if (no < 0 || std::strstr(motionOf(she), runs ? "_run__" : "_walk__") != nullptr)
        return;
    const float t = acts::stride(she, no);
    she->changeMotion(1.0f / 60.0f, no, 0x41, -1, 7);
    she->setMotionTime(t);
}
/* She takes that step. */
void moves_()
{
    if (deep(s.pos) > MOST_PAST)
        return;
    goes(s.pos, &s.turn, &s.pace);
    const float to[4] = { s.pos[0], s.she->m_trans[1], s.pos[2], 1.0f };
    float       rot[4] = { 0.0f, s.turn, 0.0f, 0.0f };
    g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, to);
    g_gamMan.setObjRot(g_gamMan.m_pcPtr->m_oid, rot);
    s.she->m_motion.m_speed = 1.0f / 60.0f * s.pace / (s.runs ? RUN : WALK);
}
} // namespace

static std::string s_told = "never opened";

void leafLeft(const float *at);

void begins(int from, int to, const float *at, const float *way, const float *over)
{
    leafLeft(at);
    if (s.phase > OPENS)
        return;
    s = {};
    s.phase = OPENS;
    s.from = from;
    s.to = to;
    std::copy_n(at, 3, s.at);
    std::copy_n(way, 2, s.way);
    std::copy_n(over, 3, s.over);
    s.since = gameStep();
    s_told = "opened only";
}

void noWay()
{
    if (s.phase <= OPENS)
        s.phase = NO, s_told = "nothing behind it";
}

bool otherSide(const float *spot)
{
    if (s.phase != OPENS || deep(spot) < 5.0f)
        return false;
    noWay();
    s_told = "the script shows it from the other side";
    return true;
}

const char *told()
{
    return s_told.c_str();
}

bool joined()
{
    return feel().door_one != 0.0f && s.phase != NO && (s.phase != OPENS || gameStep() - s.since < 300);
}

int opens(int steps)
{
    if (!joined() || s.phase != OPENS || doorRunning() || ++s.waits != 2 || steps < 8)
        return steps;
    return (int)std::lround((float)steps * HERS);
}

int walksOn(DogActor *she)
{
    if (!joined() || s.phase != OPENS || she == nullptr)
        return 0;
    const float moved = s.speed;
    s.phase = WALKS;
    s_told = "no other room came";
    s.she = she;
    s.since = gameStep();
    std::copy_n(she->m_trans, 3, s.pos);
    s.turn = she->m_rotate[1];
    s.runs = doorRunning() ? !doorWalking() : doorHurried();
    s.goal = doorRunning() ? std::clamp(moved, WALK, 16.0f) : s.runs ? RUN * feel().run_speed : WALK * feel().walk_speed * 1.25f;
    s.pace = doorRunning() ? s.goal : std::clamp(moved, 1.0f, s.goal);
    if (ACHRstat *chr = g_gamMan.getAchr(g_gamMan.m_pcPtr->m_oid); chr != nullptr && g_taskMan.getTask(chr->m_task[2]) != 0)
    {
        g_taskMan.killTask(chr->m_task[2]);             /* the task of the opening would push her too */
        chr->m_task[2] = -1;
    }
    if (!doorRunning())
        starts(she, s.runs);
    float hinge[2], along[2], shut[2];
    if (DogActor *leaf = doorLeaf(); !doorRunning() && acts::leafLine(leaf, hinge, along, shut) && along[0] * s.way[0] + along[1] * s.way[1] < -0.2f)
        s.pulled = true, leaf->m_motion.m_speed *= SWINGS;
    /* so many steps until she is over it */
    float pos[3], turn = s.turn, pace = s.pace;
    std::copy_n(s.pos, 3, pos);
    for (s.steps = 0; s.steps < 60 && deep(pos) < PAST; s.steps++)
        goes(pos, &turn, &pace);
    s.asks = true;
    s_hides = 60;
    if (s_log)
        std::fprintf(stderr, "ror15way %d walks on, %.0f through and %.0f beside, %d steps at %.1f (now %.1f), %s\n", gameStep(), deep(s.pos), beside(s.pos), s.steps, s.goal, s.pace,
                     motionOf(she));
    moves_();                                           /* the first one now: her motion has already had its own */
    return s.steps;
}

int waits()
{
    if (s.phase != WALKS || !s.asks)
        return 0;
    s.asks = false;
    return std::max(s.steps - LATER, 1);
}

bool walking(bool still)
{
    return s.phase == WALKS || (s.phase == CHANGES && !still);
}

void leafStep_();

void step()
{
    leafStep_();
    nextroom::step();
    s_hides = std::max(s_hides - 1, 0);
    if (DogActor *she = g_magSystem.m_scene.m_pc.m_actor; she != nullptr && s.phase == THERE)
        s.phase = NO;                                   /* nobody took her over in time */
    if (s.phase == CHANGES && gameStep() - s.since > 90)
        s.phase = NO;
    if (s.phase == OPENS)
    {
        if (DogActor *she = doorOpener(); she != nullptr)
        {
            const float way = std::hypot(she->m_trans[0] - s.last[0], she->m_trans[2] - s.last[1]);
            if (way < 25.0f)
                s.speed += (way - s.speed) * 0.5f;
            s.last[0] = she->m_trans[0], s.last[1] = she->m_trans[2];
        }
        return;
    }
    if (s.phase != WALKS)
        return;
    if (DogActor *leaf = doorLeaf())
    {
        s.leafMotion = leaf->m_motion.getNo(), s.leafTime = leaf->m_motion.m_frame;
        if (s.pulled && s.leafMotion > 0 && s.leafTime + leaf->m_motion.m_speed * 3.0f > leaf->getMotionLength(s.leafMotion))
            leaf->m_motion.m_speed = STILL;             /* at its very end the move would begin anew: shut */
    }
    if (s.she == nullptr || !s.she->isAlive() || gameStep() - s.since > 120)
    {
        s.phase = NO;
        return;
    }
    moves_();
}

void leaves()
{
    if (s.phase != WALKS)
        return;
    s.phase = CHANGES;
    s.since = gameStep();
    s.stride = s.she->m_motion.m_frame;
    std::snprintf(s.motion, sizeof(s.motion), "%s", motionOf(s.she));
    s.she = nullptr;
}

void arrives()
{
    s.arrives = s.phase == CHANGES;
    if (s.phase == WALKS)                               /* no other room after all */
        s.phase = NO;
    s_hides = std::min(s_hides, 4);
}

/* ------------------------------------------------------------------ the leaf
 * Each room has a door of its own, and in the new one it is shut. It stands open as she left it, and falls shut behind her.
 * Walking against it she pushes it on, as far as there is room for it: often it stands between her and where she wants to go. */
namespace
{
struct
{
    unsigned  oid = 0;
    int       motion = -1;                              /* the move of it that we hold. Has it another one, it isn't ours any more */
    int       since = 0, shuts = -1, all = 1;           /* steps it stands; steps until it is shut, of so many */
    float     at[3];
    float     held = 0.0f, more = 0.0f, posed = 0.0f;   /* the moment of its move in which it stands, how much further she has pushed it, radians, and what of that its figure shows */
    float     from[2] = {};                             /* both as it began to fall shut */
    int       pushed = -100;                            /* the last step in which she did */
    bool      pushedShut = false;                       /* she does that with her hands: it doesn't wait for her to go away */
    bool      stiff = false;                            /* something stands behind it, or it is as wide as it goes: a wall for her now */
    float     ends[2][2] = {}, her[2] = {};             /* its hinge and its edge; and where she was a step ago */
} s_leaf;
constexpr float SHUTS_AT = 105.0f;                                  /* cm she is away from it */
constexpr int   SHUTS_AFTER = 40, SHUTS = 26;                       /* steps she stands before it; and steps it takes */
constexpr float HER = 19.0f;                                       /* cm from her middle to her shoulder, and a little air */
constexpr float AWAY = 33.0f;                                      /* and to her knee, as she walks against it */
constexpr float OPEN = 1.35f, SHUT = 0.55f;          /* seconds of its own move, in which her hand has it first */
constexpr float DEG = PI / 180.0f, WIDEST = 150.0f * DEG;          /* no door in here opens further: its handle would be in the wall */
constexpr float TURN = 4.0f * DEG;                                 /* so much at a time it is turned on, and looked whether there is room */
constexpr float AHEAD = 43.0f;                                     /* and straight ahead of her to the toes of her longest step: so far before her the leaf goes when she pushes it */
constexpr float THICK = 6.0f, BODY = 22.0f;                        /* cm that stay free between it and a thing, or somebody's middle */

int leafMotion(DogActor &leaf, const char *end)
{
    for (int i = 0; i < leaf.m_max_motion; i++)
        if (const char *name = leaf.getMotionName(i); name != nullptr && std::strlen(name) > std::strlen(end) && std::strcmp(name + std::strlen(name) - std::strlen(end), end) == 0)
            return i;
    return -1;
}

/* It stands still in this moment of its move. At the very end it would begin anew: shut. */
void leafHolds(DogActor &leaf, int motion, float time)
{
    leaf.changeMotion(1.0f / 60.0f, motion, 0x41, -1, 1);
    leaf.setMotionTime(std::clamp(time, 0.0f, leaf.getMotionLength(motion) - 0.02f));
    leaf.m_motion.m_speed = STILL;
}

DogActor *leafOf(unsigned oid)
{
    FCHRstat *stat = oid != 0 ? g_gamMan.getFchr(oid) : nullptr;
    return stat != nullptr && stat->m_actor >= 0 ? &g_magSystem.m_scene.m_actors[stat->m_actor] : nullptr;
}

void leafOpens()
{
    const float at[2] = { s.at[0] + s.over[0], s.at[2] + s.over[2] };
    float       best = 80.0f;
    s_leaf = {};
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        float place[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (gamOidType(node->m_data->m_oid) != 9)
            continue;
        node->m_data->getPos(place);
        if (const float d = std::hypot(place[0] - at[0], place[1] - s.at[1] - s.over[1], place[2] - at[1]); d < best)
            best = d, s_leaf.oid = node->m_data->m_oid, std::copy_n(place, 3, s_leaf.at);
    }
    DogActor *leaf = leafOf(s_leaf.oid);
    const int open = leaf != nullptr ? leafMotion(*leaf, "_pc_open") : -1;
    if (s_log && leaf != nullptr)
        std::fprintf(stderr, "ror15leafs %x at %.0f %.0f turned %.2f: %s, %s %d\n", s_leaf.oid, s_leaf.at[0], s_leaf.at[2], leaf->m_rotate[1], leaf->getMotionName(leaf->m_motion.getNo()), "open", open);
    const char *is = leaf != nullptr ? leaf->getMotionName(leaf->m_motion.getNo()) : nullptr;
    if (open < 0 || is == nullptr || std::strstr(is, "_base") == nullptr)          /* at rest. Any other move is the story's: a child waves in the doorway, and the scene waits until its leaf has moved */
    {
        s_leaf.oid = 0;
        return;
    }
    leafHolds(*leaf, open, OPEN);
    s_leaf.held = OPEN, s_leaf.motion = open;
}

/* The leaf from above: its hinge, the way it lies when it is shut, to which side it opens, and how far it does now. */
struct Leaf
{
    float hinge[2], shut[2], side, open;

    void along(float angle, float *out) const
    {
        const float c = std::cos(angle), s_ = std::sin(angle) * side;
        out[0] = shut[0] * c - shut[1] * s_, out[1] = shut[1] * c + shut[0] * s_;
    }
    float angle(const float *to) const { return std::atan2(side * (shut[0] * to[1] - shut[1] * to[0]), shut[0] * to[0] + shut[1] * to[1]); }
};

/* As it stands now: its figure is a step behind. */
bool leafNow(DogActor *who, Leaf *out)
{
    float along[2];
    if (who == nullptr || !acts::leafLine(who, out->hinge, along, out->shut))
        return false;
    out->side = out->shut[0] * along[1] - out->shut[1] * along[0] < 0.0f ? -1.0f : 1.0f;
    out->open = std::acos(std::clamp(out->shut[0] * along[0] + out->shut[1] * along[1], -1.0f, 1.0f)) + s_leaf.more - s_leaf.posed;
    return true;
}

/* Is there room for it at this angle? A wall, furniture and somebody who stands there stop it. */
bool roomFor(MagLifePC &pc, const Leaf &leaf, float angle)
{
    float      along[2];
    const bool stiff = std::exchange(s_leaf.stiff, false);          /* it isn't in its own way */
    bool       free = true;
    leaf.along(angle, along);
    for (const float far : { acts::LEAF_WIDE, 60.0f, 36.0f })
        for (const float high : { 6.0f, 56.0f, 106.0f })
            if (const float at[4] = { leaf.hinge[0] + along[0] * far, pc.m_actor->m_trans[1] - high, leaf.hinge[1] + along[1] * far, 1.0f }; free)
                free = edges::touches(at, THICK).empty();
    s_leaf.stiff = stiff;
    if (!free)
        return false;
    const auto stands = [&](const DogActor *who) {
        if (who == nullptr || who->isHide())
            return false;
        const float to[2] = { who->m_trans[0] - leaf.hinge[0], who->m_trans[2] - leaf.hinge[1] }, on = std::clamp(to[0] * along[0] + to[1] * along[1], 0.0f, acts::LEAF_WIDE);
        return std::hypot(to[0] - along[0] * on, to[1] - along[1] * on) < BODY && leaf.angle(to) > leaf.open;      /* behind it: from who stands on her side it goes away */
    };
    if (stands(g_magSystem.m_scene.m_bwn.m_actor))
        return false;
    for (EmyMain *emy : g_emyManager.m_emy)
        if (const ACHRstat *chr = emy != nullptr ? g_gamMan.getAchr(emy->GetOid()) : nullptr; chr != nullptr && chr->m_actor >= 0 && stands(&g_magSystem.m_scene.m_actors[chr->m_actor]))
            return false;
    return true;
}

/* So far it has to be open for her to stand here, this near to it. */
float needs(const Leaf &leaf, const float *her, float near)
{
    const float to[2] = { her[0] - leaf.hinge[0], her[2] - leaf.hinge[1] }, far = std::hypot(to[0], to[1]), wide = acts::LEAF_WIDE;
    if (far <= near || far >= wide + near)
        return 0.0f;
    const float beside = std::sqrt(far * far - near * near);
    return leaf.angle(to) + (beside <= wide ? std::asin(near / far) : std::acos(std::clamp((far * far + wide * wide - near * near) / (2.0f * far * wide), -1.0f, 1.0f)));
}

/* She walks against it from inside: it turns on with her. */
void gives(MagLifePC &pc, DogActor *who)
{
    Leaf leaf;
    if (feel().door_gives == 0.0f || s_leaf.pushedShut || s.phase != NO || pc.m_actor == nullptr || pc.m_state < 1 || pc.m_state > 3 || !leafNow(who, &leaf) || leaf.open < 0.5f)
    {
        s_leaf.stiff = false;
        return;
    }
    const float *her = pc.m_actor->m_trans, to[2] = { her[0] - leaf.hinge[0], her[2] - leaf.hinge[1] }, far = std::hypot(to[0], to[1]);
    const bool   inside = leaf.angle(to) > 0.0f && leaf.angle(to) < leaf.open;
    /* Her feet go before her, or beside her when she looks elsewhere. 1: she looks or goes straight at it */
    float        lies[2];
    leaf.along(leaf.open, lies);
    const float  went[2] = { her[0] - s_leaf.her[0], her[2] - s_leaf.her[1] }, pace = std::max(std::hypot(went[0], went[1]), 1.0f), turned = pc.m_actor->m_rotate[1];
    const auto   at_ = [&](float x, float z) { return std::clamp(leaf.side * (z * lies[0] - x * lies[1]), 0.0f, 1.0f); };
    const float  faces = std::max(at_(std::sin(turned), std::cos(turned)), at_(went[0] / pace, went[1] / pace));
    s_leaf.her[0] = her[0], s_leaf.her[1] = her[2];
    const float  goal = inside ? std::min(needs(leaf, her, AWAY + (AHEAD - AWAY) * faces), leaf.open + (5.0f + 0.5f * (float)std::min(s_leaf.since, 40)) * DEG) : 0.0f, was = s_leaf.more;
    float        now = leaf.open;
    const Timed  timed("an open door gives way");
    if (s_leaf.stiff)
        s_leaf.stiff = inside && far < acts::LEAF_WIDE + 60.0f && (now + TURN > WIDEST || !roomFor(pc, leaf, now + TURN));
    while (!s_leaf.stiff && now < goal - 0.001f)
    {
        const float next = std::min(now + TURN, goal);
        if (next > WIDEST || !roomFor(pc, leaf, next))
            s_leaf.stiff = true;
        else
            now = next;
    }
    s_leaf.more += now - leaf.open;
    if (s_leaf.more != was)
        s_leaf.pushed = gameStep(), s_leaf.shuts = -1;  /* was it falling shut already: it does when she is gone */
    float along[2];
    leaf.along(now, along);
    for (int i = 0; i < 2; i++)
        s_leaf.ends[0][i] = leaf.hinge[i], s_leaf.ends[1][i] = leaf.hinge[i] + along[i] * acts::LEAF_WIDE;
    if (s_log && (s_leaf.more != was || s_leaf.stiff))
        std::fprintf(stderr, "ror15leafs %d she at %.0f %.0f pushes it to %.0f degrees%s\n", gameStep(), her[0], her[2], now / DEG, s_leaf.stiff ? ", no further" : "");
}

/* Would it go through her, on its way shut? */
bool inItsWay(const float *her, const float *hinge, const float *along, const float *shut)
{
    const float to[2] = { her[0] - hinge[0], her[2] - hinge[1] }, far = std::hypot(to[0], to[1]);
    if (far > acts::LEAF_WIDE + HER)
        return false;
    if (far < HER)
        return true;
    const float turns = shut[0] * along[1] - shut[1] * along[0] < 0.0f ? -1.0f : 1.0f, open = std::acos(std::clamp(shut[0] * along[0] + shut[1] * along[1], -1.0f, 1.0f));
    const float at = std::atan2(turns * (shut[0] * to[1] - shut[1] * to[0]), shut[0] * to[0] + shut[1] * to[1]), wide = std::asin(HER / far);
    return at > -wide && at < open + wide;
}

/* The game knows nothing of a leaf that stands open: she goes round it, not through it. */
void solid(MagLifePC &pc, const float *hinge, const float *along)
{
    if (s.phase != NO || pc.m_actor == nullptr || pc.m_state < 1 || pc.m_state > 3)
        return;
    const float *her = pc.m_actor->m_trans;
    const float  on = std::clamp((her[0] - hinge[0]) * along[0] + (her[2] - hinge[1]) * along[1], 0.0f, acts::LEAF_WIDE);
    const float  off[2] = { her[0] - hinge[0] - along[0] * on, her[2] - hinge[1] - along[1] * on }, far = std::hypot(off[0], off[1]);
    if (far >= AWAY || far < 0.5f)
        return;
    const float more = std::min(AWAY - far, 1.0f + 0.7f * (float)std::min(s_leaf.since, 16)) / far, to[4] = { her[0] + off[0] * more, her[1], her[2] + off[1] * more, 1.0f };
    if (ACHRstat *chr = g_gamMan.getAchr(g_gamMan.m_pcPtr->m_oid); chr != nullptr && chr->hasSectaAt(to) != 0)
        g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, to);
}

void leafSolid()
{
    DogActor *who = leafOf(s_leaf.oid);
    gives(g_magSystem.m_scene.m_pc, who);
    Leaf leaf;
    if (float along[2]; leafNow(who, &leaf))
    {
        leaf.along(leaf.open, along);
        solid(g_magSystem.m_scene.m_pc, leaf.hinge, along);
    }
}

void leafStep()
{
    DogActor *leaf = leafOf(s_leaf.oid);
    if (leaf == nullptr)
    {
        s_leaf.oid = 0;
        beyondShut();
        return;
    }
    if (leaf->m_motion.getNo() != s_leaf.motion)
    {                                                   /* a scene moves this door itself, and waits for the end of that move. Ours over it, it never came: the night's kitchen, 13:181, stood for good */
        if (s_log)
            std::fprintf(stderr, "ror15leafs %d the story has it now\n", gameStep());
        s_leaf = {};
        beyondShut();
        return;
    }
    s_leaf.since++;
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    float      hinge[2], along[2], shut[2];
    const bool line = pc.m_actor != nullptr && acts::leafLine(leaf, hinge, along, shut), waits = line && inItsWay(pc.m_actor->m_trans, hinge, along, shut);
    if (s_leaf.shuts >= 0)
    {
        if (waits && !s_leaf.pushedShut)
            return;
        const float u = (float)s_leaf.shuts / (float)s_leaf.all, left = u * u * (3.0f - 2.0f * u);
        s_leaf.held = SHUT + (s_leaf.from[0] - SHUT) * left;
        s_leaf.more = s_leaf.from[1] * left;
        leaf->setMotionTime(s_leaf.held);
        if (--s_leaf.shuts <= 0)
        {
            leaf->changeMotion(1.0f / 60.0f, 0, 0x41, -1, 2);
            s_leaf = {};
            beyondShut();
        }
        return;
    }
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she == nullptr || crossing() || waits || (s_leaf.since < SHUTS_AFTER && std::hypot(she->m_trans[0] - s_leaf.at[0], she->m_trans[2] - s_leaf.at[2]) < SHUTS_AT))
        return;
    s_leaf.all = s_leaf.shuts = std::max((int)std::lround((float)SHUTS * ((s_leaf.held - SHUT) / (OPEN - SHUT) + s_leaf.more / (0.5f * PI))), 2);      /* pushed open wider it takes longer */
    s_leaf.from[0] = s_leaf.held, s_leaf.from[1] = s_leaf.more;
}
} // namespace

void shape(DogActor *who)
{
    if (s_leaf.oid == 0 || (s_leaf.more == 0.0f && s_leaf.posed == 0.0f) || leafOf(s_leaf.oid) != who)
        return;
    float hinge[2], along[2], shut[2];
    if (acts::leafLine(who, hinge, along, shut))
        acts::leafTurns(who, shut[0] * along[1] - shut[1] * along[0] < 0.0f ? -s_leaf.more : s_leaf.more);
    s_leaf.posed = s_leaf.more;
}

bool pushes(float hinge[2], float along[2])
{
    if (s_leaf.oid == 0 || gameStep() - s_leaf.pushed > 2)
        return false;
    for (int i = 0; i < 2; i++)
        hinge[i] = s_leaf.ends[0][i], along[i] = (s_leaf.ends[1][i] - s_leaf.ends[0][i]) / acts::LEAF_WIDE;
    return true;
}

bool leafWall(float a[2], float b[2])
{
    if (s_leaf.oid == 0 || !s_leaf.stiff)
        return false;
    std::copy_n(s_leaf.ends[0], 2, a), std::copy_n(s_leaf.ends[1], 2, b);
    return true;
}

void leafSlams(int steps)
{
    if (s_leaf.oid == 0 || (s_leaf.pushedShut && s_leaf.shuts >= 0))
        return;
    s_leaf.pushedShut = true;
    s_leaf.all = s_leaf.shuts = steps;
    s_leaf.from[0] = s_leaf.held, s_leaf.from[1] = s_leaf.more;
}

float leafOpen()
{
    Leaf leaf;
    return s_leaf.oid != 0 && leafNow(leafOf(s_leaf.oid), &leaf) ? leaf.open / DEG : 0.0f;
}

void leafStep_()
{
    if (s_leaf.oid != 0)
        leafStep();
}

/* ---- for the tests: a door of this room stands open as if she had just come through it, and she behind it */

namespace
{
/* The door with this number, and the way into the room from it. */
FCHRstat *doorOf(unsigned oid, float *at, float *in)
{
    FCHRstat *door = gamOidType(oid) == 9 ? g_gamMan.getFchr(oid) : nullptr;
    if (door == nullptr || door->m_actor < 0)
        return nullptr;
    float place[4] = { 0.0f, 0.0f, 0.0f, 1.0f }, turned[4] = {};
    door->getPos(place);
    door->getRot(turned);
    std::copy_n(place, 3, at);
    if (places().empty())
        return nullptr;
    const float *best = places()[0].at;
    for (const float side : { 1.0f, -1.0f })
    {
        in[0] = std::sin(turned[1]) * side, in[1] = std::cos(turned[1]) * side;
        const float to[4] = { at[0] + in[0] * PAST, at[1], at[2] + in[1] * PAST, 1.0f };
        if (g_gamMan.pickSectaCell(to, 0) != nullptr && !ways::over(to, best).empty())
            return door;
    }
    return nullptr;
}
} // namespace

bool standsOpen(unsigned oid)
{
    float at[3], in[2];
    if (doorOf(oid, at, in) == nullptr)
        return false;
    s = {};
    std::copy_n(at, 3, s.at);
    leafOpens();
    if (s_leaf.oid == 0)
        return false;
    const float to[4] = { at[0] + in[0] * PAST, at[1], at[2] + in[1] * PAST, 1.0f };
    float       rot[4] = { 0.0f, std::atan2(in[0], in[1]), 0.0f, 0.0f };
    g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, to);
    g_gamMan.setObjRot(g_gamMan.m_pcPtr->m_oid, rot);
    return true;
}

/* One that stands open: which ways from it lead across its leaf, to the other doors and the roomy places of this room. */
std::string leafWays()
{
    Leaf        leaf;
    float       at[3], in[2], along[2];
    char        out[160];
    std::string all;
    MagLifePC  &pc = g_magSystem.m_scene.m_pc;
    if (s_leaf.oid == 0 || pc.m_actor == nullptr || !leafNow(leafOf(s_leaf.oid), &leaf) || doorOf(s_leaf.oid, at, in) == nullptr)
        return "";
    leaf.along(leaf.open, along);
    const float from[4] = { at[0] + in[0] * PAST, at[1], at[2] + in[1] * PAST, 1.0f };
    float       wide = leaf.open;
    while (wide + TURN < WIDEST && roomFor(pc, leaf, wide + TURN))
        wide += TURN;
    std::snprintf(out, sizeof(out), "  %x at %.0f %.0f opens %s, %.0f degrees, room for %.0f\n", s_leaf.oid, at[0], at[2], along[0] * in[0] + along[1] * in[1] > 0.0f ? "in" : "away", leaf.open / DEG, wide / DEG);
    all += out;
    const auto goes_ = [&](const float *to, const char *name) {
        const std::vector<std::array<float, 3>> way = ways::over(from, to);
        float a[2] = { from[0], from[2] };
        for (std::size_t i = 0; i < way.size(); i++)
        {
            const float b[2] = { way[i][0], way[i][2] };
            const auto  side = [](const float *p, const float *q, const float *r) { return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0]); };
            const float tip[2] = { leaf.hinge[0] + along[0] * acts::LEAF_WIDE, leaf.hinge[1] + along[1] * acts::LEAF_WIDE };
            if (side(a, b, leaf.hinge) * side(a, b, tip) < 0.0f && side(leaf.hinge, tip, a) * side(leaf.hinge, tip, b) < 0.0f)
            {
                std::snprintf(out, sizeof(out), "  across to %s at %.0f %.0f by %.0f %.0f\n", name, to[0], to[2], b[0], b[1]);
                all += out;
                return;
            }
            std::copy_n(b, 2, a);
        }
        std::snprintf(out, sizeof(out), "  %s to %s at %.0f %.0f\n", way.empty() ? "no way" : "free", name, to[0], to[2]);
        all += out;
    };
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        float      other[3], back[2];
        const auto oid = node->m_data->m_oid;
        if (oid == s_leaf.oid || doorOf(oid, other, back) == nullptr)
            continue;
        const float to[4] = { other[0] + back[0] * 55.0f, other[1], other[2] + back[1] * 55.0f, 1.0f };
        std::snprintf(out, sizeof(out), "door %x", oid);
        goes_(to, std::string(out).c_str());
    }
    for (std::size_t i = 0; i < places().size() && i < 6; i++)
        goes_(places()[i].at, ("place " + std::to_string(i + 1)).c_str());
    return all;
}

/* She turns round and opens it again: it is hers now. */
void leafLeft(const float *at)
{
    if (s_leaf.oid != 0 && std::hypot(at[0] - s_leaf.at[0], at[2] - s_leaf.at[2]) < 80.0f)
        s_leaf = {};
}

bool leafStands(const DogActor *who)
{
    return s_leaf.oid != 0 && leafOf(s_leaf.oid) == who;
}

bool leafStands()
{
    return s_leaf.oid != 0;
}

void placed()
{
    if (s_leaf.oid != 0)
        leafSolid();
    if (s.phase == WALKS)
    {
        DogActor *leaf = doorLeaf();
        if (s_log)
            std::fprintf(stderr, "ror15way %d walks: she %s%s%s at %.1f %.1f in motion %d; the leaf %s in motion %d at %.3f, before it %d at %.3f\n", gameStep(), s.she->isAlive() ? "alive" : "gone",
                         s.she->isHide() ? " hidden" : "", s.she->getParent() != nullptr ? " held" : "", s.she->m_trans[0], s.she->m_trans[2], s.she->m_motion.getNo(), leaf == nullptr ? "gone" : leaf->isHide() ? "hidden" : "there",
                         leaf != nullptr ? leaf->m_motion.getNo() : -1, leaf != nullptr ? (double)leaf->m_motion.m_frame : 0.0, s.leafMotion, (double)s.leafTime);
        if (leaf != nullptr && s.leafMotion > 0 && leaf->m_motion.getNo() != s.leafMotion)          /* the script shuts it: in 2006 the picture was black by now */
        {
            leafHolds(*leaf, s.leafMotion, s.leafTime);
        }
        meltKeeps();                                    /* the rooms change before the next picture: the last one stays for that blink */
    }
    if (!s.arrives)
        return;
    s.arrives = false;
    float now[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    g_gamMan.getObjPos(g_gamMan.m_pcPtr->m_oid, now);
    float       to[4] = { s.pos[0] + s.over[0], now[1], s.pos[2] + s.over[2], 1.0f };
    const float off = std::hypot(now[0] - to[0], now[2] - to[2]), high = std::fabs(now[1] - (s.pos[1] + s.over[1]));
    if (s_log)
        std::fprintf(stderr, "ror15way %d in room %d of %d, the script sets her down %.0f cm away and %.0f higher, over %.0f %.0f %.0f\n", gameStep(), g_gamMan.getWrdNo(), s.to, off, high,
                     s.over[0], s.over[1], s.over[2]);
    s.phase = NO;
    s_told = g_gamMan.getWrdNo() != s.to ? "another room than the one behind it" : off > ELSEWHERE ? "the script puts her " + std::to_string((int)off) + " cm away" : high > 60.0f ? "the script puts her " + std::to_string((int)high) + " cm higher or lower" : "one place";
    if (g_gamMan.getWrdNo() == s.to)                        /* she knows this door now, in the view of 2006 too (crossDoor in beyond.cpp learns it in the others) */
    {
        const float here[3] = { s.at[0] + s.over[0], s.at[1] + s.over[1], s.at[2] + s.over[2] };
        unsigned    oid = 0;
        doorLearned(s.from, s.at);
        if (float place[4] = { 0.0f, 0.0f, 0.0f, 1.0f }; nearestDoor(here[0], here[2], &oid) < 80.0f)
        {
            g_gamMan.getFchr(oid)->getPos(place);
            doorLearned(s.to, place);
        }
    }
    if (g_gamMan.getWrdNo() != s.to || off > ELSEWHERE || high > 60.0f)
        return;
    ACHRstat *chr = g_gamMan.getAchr(g_gamMan.m_pcPtr->m_oid);
    for (int i = 0; i <= 4 && chr != nullptr && chr->hasSectaAt(to) == 0; i++)          /* no floor there: as near to it as there is one */
        for (int k = 0; k < 3; k += 2)
            to[k] += (now[k] - to[k]) * 0.35f;
    float       rot[4] = { 0.0f, s.turn, 0.0f, 0.0f };
    g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, to);
    g_gamMan.setObjRot(g_gamMan.m_pcPtr->m_oid, rot);
    s.phase = THERE;
    leafOpens();
    nextroom::arrives(s.over);
    const float at[3] = { s.at[0] + s.over[0], s.at[1] + s.over[1], s.at[2] + s.over[2] };
    if (leafStands())
        beyondBehind(s.from, at, s.way);
}

void goesOn(MagLifePC *pc)
{
    if (s.phase != THERE)
        return;
    s.phase = NO;
    DogActor *she = pc->m_actor;
    const int no = she->findMotionByName(s.motion);
    moves::keeps(pc, s.pace / std::max(RUN * feel().run_speed * moves::run(), 1.0f));
    pc->changeState(s.runs ? 3 : 2, 0, 0);
    if (no < 0)
        return;
    if (she->m_motion.getNo() != no)
        she->changeMotion(1.0f / 60.0f, no, 0x41, -1, 1);
    she->setMotionTime(s.stride + s.pace / (s.runs ? RUN : WALK) / 60.0f);
    /* Her body in the new room is a new one, and it isn't posed before it is drawn. With the stick let go her run ends in this same step: out of the run, then, and not out of nothing. */
    if (she->m_posture != nullptr)
    {
        she->m_motion.getPose(she->m_posture);
        she->savePosture();
    }
}

bool hides()
{
    return s_hides > 0;
}

/* ------------------------------------------------------------------ for the tests */

namespace
{
Shown  s_shown;
int    s_sees;
bool   s_had;
Uint64 s_drawn;
float  s_eye[3], s_her[3];
bool   s_gone;                                          /* the rooms have changed since the last picture */
} // namespace

void roomGone()
{
    s_leaf = {};                                        /* a door of the next room may have the same number */
    s_gone = true;
    s_had = s_had && s_sees != 0;                       /* any other change of rooms: nothing to compare with */
}

void measures()
{
    s_gone = false;
    s_sees = 1;
    s_shown = {};
}

void mark()
{
    s_shown = {};
}

const Shown &shown()
{
    return s_shown;
}

void melted()
{
    if (s_sees > 0)
        s_shown.melts++;
}

/* Every drawn step, from the button on until a second after she has arrived. */
void seen(const float *eye, const float *her)
{
    if (meltHeld())                                     /* the picture before this step is still there */
        return;
    if (s_sees != 0 || s_leaf.oid != 0)
    {
        DogActor *she = g_magSystem.m_scene.m_pc.m_actor != nullptr ? g_magSystem.m_scene.m_pc.m_actor : doorOpener();
        static float s_along[2];
        static int   s_at = -10;
        if (float hinge[2], along[2]; s_leaf.oid == 0 && acts::leafAt(doorLeaf(), hinge, along))
        {
            if (gameStep() - s_at == 1)
                s_shown.swing = std::max(s_shown.swing, std::acos(std::clamp(along[0] * s_along[0] + along[1] * s_along[1], -1.0f, 1.0f)) * 180.0f / PI);
            std::copy_n(along, 2, s_along);
            s_at = gameStep();
        }
        for (DogActor *leaf : { s_leaf.oid != 0 ? nullptr : doorLeaf(), leafOf(s_leaf.oid) })
        {
            const char *part = "nothing";
            const float in = leaf != nullptr && !leaf->isHide() ? acts::inLeaf(she, leaf, &part) : 0.0f;
            if (in > s_shown.in)
                s_shown.in = in, s_shown.part = part;
            if (s_log && in > 1.0f)
                std::fprintf(stderr, "ror15in %d %.1f of her %s in the leaf, %s, she at %.0f %.0f turned %.2f, falls shut %d\n", gameStep(), in, part, s_leaf.oid != 0 ? "behind her" : "before her", she->m_trans[0], she->m_trans[2], she->m_rotate[1], s_leaf.shuts);
        }
    }
    const int    room = g_gamMan.getWrdNo();
    const Uint64 now = SDL_GetTicksNS();
    const bool   gone = s_gone, had = s_had && s_sees != 0;
    if (s_had && s_gone)
    {
        s_sees = 2;
        s_gone = false;
        for (int i = 0; i < 3; i++)
            s_eye[i] += s.over[i], s_her[i] += s.over[i];
    }
    if (had)
    {
        const float body = std::hypot(her[0] - s_her[0], her[2] - s_her[2]), look = std::hypot(eye[0] - s_eye[0], eye[1] - s_eye[1], eye[2] - s_eye[2]), off = std::hypot(eye[0] - her[0], eye[2] - her[2]);
        const float ms = (float)((double)(now - s_drawn) / 1.0e6);
        s_shown.body = std::max(s_shown.body, body);
        if (feel().view != VIEW_ORIGINAL || (!gone && look < 60.0f))    /* there the picture cuts from camera to camera */
            s_shown.eye = std::max(s_shown.eye, look);
        s_shown.off = std::max(s_shown.off, off);
        s_shown.stood = std::max(s_shown.stood, ms);
        if (s_log)
            std::fprintf(stderr, "ror15pass %d room %d her %.1f %.1f moved %.1f eye moved %.1f, %.0f from her, %.0f ms, %s %.3f%s\n", gameStep(), room, her[0], her[2], body, look, off, ms,
                         g_magSystem.m_scene.m_pc.m_actor != nullptr ? motionOf(g_magSystem.m_scene.m_pc.m_actor) : "door", (double)(g_magSystem.m_scene.m_pc.m_actor != nullptr ? g_magSystem.m_scene.m_pc.m_actor->m_motion.m_frame : 0.0f),
                         melting() ? " MELTS" : "");
    }
    s_had = true;
    s_drawn = now;
    std::copy_n(eye, 3, s_eye);
    std::copy_n(her, 3, s_her);
    if (s_sees == 1 && g_magSystem.m_scene.m_pc.m_actor == nullptr)
        s_shown.steps++;
    if (s_sees >= 2 && ++s_sees > 27)
    {
        s_sees = 0;
        if (s_log)
            std::fprintf(stderr, "ror15shown body=%.1f eye=%.1f off=%.0f melts=%d steps=%d stood=%.0f in=%.0f part=%s\n", s_shown.body, s_shown.eye, s_shown.off, s_shown.melts, s_shown.steps, s_shown.stood, s_shown.in, std::strcmp(s_shown.part, "a hand") == 0 ? "hand" : s_shown.part);
    }
}
} // namespace ror15::doorway
