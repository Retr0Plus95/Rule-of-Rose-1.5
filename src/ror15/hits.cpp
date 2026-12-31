/* When a blow counts: when it touches, as the picture shows it.
 *
 * In 2006 an enemy is one ball around its spine, her blade up to eight points tested 30 times a second with nothing in between, and
 * an enemy's hand counts from far away. Here everybody has a head, a trunk, arms and legs that follow the move, the blade is a line,
 * and its whole way since the last step counts, so nothing passes through. A wall between them stops it, in both directions.
 *
 * The enemies are a little thicker than they look, she a little thinner: in doubt for her. A boss's blows stay as they were until
 * each has been looked at. Off, all is as in 2006. */
#include "ror15/hits.h"
#include "ror15/tuned.h"
#include "ror15/feel.h"
#include "ror15/balance.h"
#include "ror15/heavy.h"
#include "ror15/panic.h"
#include "ror15/ror15.h"
#include "ror15/block.h"
#include "ror15/blows.h"
#include "ror15/brawl.h"
#include "ror15/carry.h"
#include "ror15/clash.h"
#include "ror15/strays.h"
#include "ror15/swing.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "i3d/i3rroot.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_i3dmesh.h"
#include "utl/utlgame.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>

namespace ror15::hits
{
namespace
{
TUNED float FINE = 6.0f;                    /* cm the blade goes between two looks */
constexpr int   LOOKS = 16;
TUNED float SAME_FLOOR = 150.0f;            /* for the blows that don't ask how high they are */
constexpr int   ENOUGH = 5;                      /* points: a bone that moves fewer is no part of its own */
TUNED float BLADE = 2.0f;                   /* cm: a knife is thinner, but nobody aims by the millimetre */
TUNED float SOLE = 8.0f;                    /* cm: a kick is aimed with less care than a blade */
constexpr int   OUT_OF_BREATH = 250;            /* of 1000 */
TUNED float SMALL = 1.2f;                   /* cm: fingers and the like */

/* A part of a body in the space of its bone, measured on the model's own points: so it is as thick as the picture shows. */
struct Limb
{
    int   node;
    float a[3], b[3], radius;
};
struct Shape
{
    long              mark;                     /* another model at the same place in the memory */
    int               room;
    std::vector<Limb> limbs, strikes;           /* strikes: the hands with every finger, and the head */
};
std::map<const I3rRoot *, Shape> s_shapes;

constexpr int   MOST = 64;                      /* points of a blow */
TUNED float FAST = 4.0f;                    /* cm a step: what moves slower doesn't strike */
TUNED float STEP_IN = 25.0f, QUICK = 3.5f;  /* cm in one blow, cm a step */
TUNED float TOO_CLOSE = 30.0f;              /* cm from middle to middle */
TUNED float LUNGE = 70.0f;                  /* cm nearer than where it began to draw back; drawing back carries it away again */
TUNED float TURNS = 0.05f;                  /* how far it turns to her in a step while it draws back: she can still walk round it */
TUNED float COMMITS = 0.65f;                /* of the draw-back: from there on it doesn't turn any more */
TUNED float HELD_EASIER = 8.0f;             /* cm: another one holds her, she is bent down and can't get out of the way */
TUNED float LEAP = 120.0f;                  /* cm that a leap to hold her can make up beside its own way */
constexpr float AIMS[3] = { 0.35f, 0.4f, 0.3f };  /* where she is, seen from its face, when the claw of an imp, a pig, a goat goes through her: measured */
constexpr float ARRIVES[3] = { 32.0f, 62.0f, 66.0f };       /* from there the claw of an imp, a pig, a goat reaches her: measured */

struct Way                                      /* where points were a step ago, and are now */
{
    float was[MOST][3], is[MOST][3], radius[MOST], stepped, wound;
    float slow = FAST;                          /* cm a step: slower doesn't strike */
    int   windTick;
    int   count, tick;
    int   past = -9;                            /* the last step of a blow that she has dodged: it doesn't come back for her */
    float leapFrom, leapTo[2];                  /* a leap to hold her: how far away it began, and where it lands */
    bool  moved;
};
Way                     s_hers;
std::map<unsigned, Way> s_theirs;
float                   s_clawGap;
std::vector<unsigned>   s_stamped;              /* whom this blow has touched */

bool place(DogActor &actor, const char *name, float *to)
{
    const int n = actor.getNodeIndexByName(name);
    float     at[4] = {};
    if (n < 0)
        return false;
    actor.getNodeWorldPos(at, n);
    std::copy_n(at, 3, to);
    return true;
}

float dot(const float *a, const float *b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/* What can't be hurt: it swings behind the body, or is too fine to aim at. */
bool loose(const std::string &name)
{
    for (const char *word : { "finger", "b_fg", "b_sk", "b_cn", "b_bsp", "n_blow", "hair", "skirt", "ribbon", "eye", "hit" })
        if (name.find(word) != std::string::npos)
            return true;
    return false;
}

bool striking(const std::string &name)
{
    for (const char *word : { "hand", "finger", "b_fg", "head" })
        if (name.find(word) != std::string::npos)
            return true;
    return false;
}

/* The direction in which a cloud is widest. What was found is taken out of spread, so the next call gives the next one. */
void widest(float (*spread)[3], float *axis)
{
    float first = 0.0f;
    for (int i = 0; i < 3; i++)
        if (spread[i][i] >= first)
        {
            first = spread[i][i];
            std::copy_n(spread[i], 3, axis);
        }
    float len = std::sqrt(dot(axis, axis));
    for (int k = 0; k < 40 && len > 1e-6f; k++)
    {
        float next[3];
        for (int i = 0; i < 3; i++)
            next[i] = dot(spread[i], axis) / len;
        std::copy_n(next, 3, axis);
        len = std::sqrt(dot(axis, axis));
    }
    for (int i = 0; i < 3; i++)
        axis[i] = len > 1e-6f ? axis[i] / len : 0.0f;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            spread[i][j] -= len * axis[i] * axis[j];
}

/* The parts that fill a cloud of points: one, or two beside each other when it is flat, as a chest is. */
std::vector<Limb> fit(int node, const std::vector<std::array<float, 3>> &points, bool thing)
{
    const int n = (int)points.size();
    if (n < ENOUGH)
        return {};
    float middle[3] = {}, spread[3][3] = {}, axis[3][3] = {}, low[3], high[3];
    for (const auto &p : points)
        for (int i = 0; i < 3; i++)
            middle[i] += p[i] / (float)n;
    for (const auto &p : points)
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                spread[i][j] += (p[i] - middle[i]) * (p[j] - middle[j]);
    widest(spread, axis[0]);
    widest(spread, axis[1]);
    for (int i = 0; i < 3; i++)
        axis[2][i] = axis[0][(i + 1) % 3] * axis[1][(i + 2) % 3] - axis[0][(i + 2) % 3] * axis[1][(i + 1) % 3];
    for (int k = 0; k < 3; k++)
    {
        std::vector<float> along;
        for (const auto &p : points)
        {
            const float d[3] = { p[0] - middle[0], p[1] - middle[1], p[2] - middle[2] };
            along.push_back(dot(d, axis[k]));
        }
        std::sort(along.begin(), along.end());
        low[k] = along[(size_t)((float)(n - 1) * 0.04f)];
        high[k] = along[(size_t)((float)(n - 1) * 0.96f)];
    }
    const float wide = (high[1] - low[1]) * 0.5f, thick = (high[2] - low[2]) * 0.5f;
    const bool  flat = wide > thick * 1.35f;
    const float radius = std::max(flat ? thick : (wide + thick) * 0.5f, thing ? BLADE : 0.0f), beside = flat && !thing ? std::min(wide - thick, thick * 1.5f) : 0.0f;
    if (radius < SMALL)
        return {};
    const float cut = std::min(radius, (high[0] - low[0]) * 0.5f);
    std::vector<Limb> limbs;
    for (const float side : { -beside, beside })
    {
        Limb limb = { node, {}, {}, radius };
        for (int i = 0; i < 3; i++)
        {
            const float at = middle[i] + axis[1][i] * ((high[1] + low[1]) * 0.5f + side) + axis[2][i] * (high[2] + low[2]) * 0.5f;
            limb.a[i] = at + axis[0][i] * (low[0] + cut);
            limb.b[i] = at + axis[0][i] * (high[0] - cut);
        }
        limbs.push_back(limb);
        if (beside == 0.0f)
            break;
    }
    return limbs;
}

std::string nameOf(DogActor &actor, int node)
{
    std::string name = static_cast<DogModel &>(actor).getNodeName(node);
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return name;
}

const Shape &shapeOf(DogActor &actor)
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    const I3rRoot    *root = actor.getI3rRootPtr();
    Shape            &shape = s_shapes[root];
    const long        mark = (long)i3rGetNumNode(root) * 4096 + (long)root->m_item.getChildren()[2].getNumChild();
    if (shape.mark == mark && shape.room == g_gamMan.m_wrdNo)
        return shape;
    shape = { mark, g_gamMan.m_wrdNo, {}, {} };
    std::map<int, std::vector<std::array<float, 3>>> clouds;
    RosePan_I3dMeshPoints(root, [&](int node, const float *at, float share)
                          {
                              if (share >= 0.4f)
                                  clouds[node].push_back({ at[0], at[1], at[2] });
                          });
    const bool thing = actor.getNodeIndexByName("Bip01") < 0;                   /* a weapon */
    for (const auto &[node, points] : clouds)
    {
        const std::string name = nameOf(actor, node);
        if (striking(name))
        {
            const std::vector<Limb> hand = fit(node, points, thing);
            shape.strikes.insert(shape.strikes.end(), hand.begin(), hand.end());
        }
        const std::vector<Limb> limbs = loose(name) ? std::vector<Limb>{} : fit(node, points, thing);
        shape.limbs.insert(shape.limbs.end(), limbs.begin(), limbs.end());
        if (s_log)
            std::fprintf(stderr, "ror15limb %s points %d parts %d radius %.1f\n", name.c_str(), (int)points.size(), (int)limbs.size(),
                         limbs.empty() ? 0.0f : limbs[0].radius);
    }
    return shape;
}

/* The nearest distance of two lines, each from p to q. */
float between(const float *p1, const float *q1, const float *p2, const float *q2)
{
    float d1[3], d2[3], r[3];
    for (int i = 0; i < 3; i++)
    {
        d1[i] = q1[i] - p1[i];
        d2[i] = q2[i] - p2[i];
        r[i] = p1[i] - p2[i];
    }
    const float a = dot(d1, d1), e = dot(d2, d2), f = dot(d2, r), c = dot(d1, r), b = dot(d1, d2), flat = a * e - b * b;
    float       s = 0.0f, t = 0.0f;
    if (a > 1e-4f)
    {
        s = flat > 1e-4f && e > 1e-4f ? std::clamp((b * f - c * e) / flat, 0.0f, 1.0f) : 0.0f;
        t = e > 1e-4f ? (b * s + f) / e : 0.0f;
        if (t < 0.0f || t > 1.0f || e <= 1e-4f)
        {
            t = std::clamp(t, 0.0f, 1.0f);
            s = std::clamp((b * t - c) / a, 0.0f, 1.0f);
        }
    }
    else if (e > 1e-4f)
        t = std::clamp(f / e, 0.0f, 1.0f);
    float away[3];
    for (int i = 0; i < 3; i++)
        away[i] = r[i] + d1[i] * s - d2[i] * t;
    return std::sqrt(dot(away, away));
}

float speed(const Way &way, int j)
{
    return !way.moved ? 0.0f : std::hypot(way.is[j][0] - way.was[j][0], way.is[j][1] - way.was[j][1], way.is[j][2] - way.was[j][2]);
}

/* How far a way passed from a body. The points are two by two the ends of a part, and only the fast ones count. */
float gapOf(const Way &way, const std::vector<Bone> &body, bool flat, int *node = nullptr)      /* node: the limb it went deepest into, or came nearest to */
{
    float far = 0.0f, gap = 1e9f;
    for (int j = 0; j < way.count && way.moved; j++)
        far = std::max(far, std::hypot(way.is[j][0] - way.was[j][0], way.is[j][1] - way.was[j][1], way.is[j][2] - way.was[j][2]));
    const int looks = std::clamp((int)std::ceil(far / FINE), 1, LOOKS);
    for (int k = way.moved ? 0 : looks; k <= looks; k++)
    {
        const float t = (float)k / (float)looks;
        float       at[MOST][3];
        for (int j = 0; j < way.count; j++)
            for (int i = 0; i < 3; i++)
                at[j][i] = flat && i == 1 ? 0.0f : way.is[j][i] + (way.moved ? (way.was[j][i] - way.is[j][i]) * (1.0f - t) : 0.0f);
        for (const Bone &bone : body)
        {
            float a[3], b[3];
            std::copy_n(bone.a, 3, a);
            std::copy_n(bone.b, 3, b);
            if (flat)
                a[1] = b[1] = 0.0f;
            for (int j = 0; j < way.count; j += 2)
            {
                const int next = j + 1 < way.count ? j + 1 : j;
                if (speed(way, j) < way.slow && speed(way, next) < way.slow)
                    continue;
                const float here = between(at[j], at[next], a, b) - bone.radius - way.radius[j];
                if (here >= gap)
                    continue;
                gap = here;
                if (node != nullptr)
                    *node = bone.node;
            }
        }
    }
    return gap;
}

/* The points of this step. After a pause there is no way yet. */
void follow(Way &way, const float (*points)[3], const float *radius, int count)
{
    const int tick = gameStep();
    way.moved = way.count == count && tick - way.tick <= 2 && tick > way.tick;
    for (int j = 0; j < count; j++)
    {
        std::copy_n(way.moved ? way.is[j] : points[j], 3, way.was[j]);
        std::copy_n(points[j], 3, way.is[j]);
        way.radius[j] = radius[j];
    }
    way.count = count;
    way.tick = tick;
}

bool hers(unsigned oid)
{
    return g_gamMan.m_pcPtr != NULL && oid == g_gamMan.m_pcPtr->m_oid;
}
} // namespace

bool on()
{
    return feel().true_hits != 0.0f;
}

static std::vector<Bone> placed(DogActor &actor, const std::vector<Limb> &limbs, float more)
{
    std::vector<Bone> all;
    for (const Limb &limb : limbs)
    {
        sceVu0FMATRIX m;
        Bone          bone = {};
        actor.getNodeWorldMatrix(m, limb.node);
        for (int i = 0; i < 3; i++)
        {
            bone.a[i] = limb.a[0] * m[0][i] + limb.a[1] * m[1][i] + limb.a[2] * m[2][i] + m[3][i];
            bone.b[i] = limb.b[0] * m[0][i] + limb.b[1] * m[1][i] + limb.b[2] * m[2][i] + m[3][i];
        }
        bone.radius = std::max(limb.radius * std::sqrt(dot(m[0], m[0])) + more, 1.0f);
        bone.node = limb.node;
        all.push_back(bone);
    }
    return all;
}

std::vector<Bone> body(int no, float more)
{
    if (no < 0 || no >= 0x80 || g_magSystem.m_scene.m_actors[no].getI3rRootPtr() == NULL)
        return {};
    DogActor &actor = g_magSystem.m_scene.m_actors[no];
    return placed(actor, shapeOf(actor).limbs, more);
}

struct Striker
{
    DogActor *actor;
    int       node;
};
static std::vector<Striker> s_with;             /* what she strikes with */

/* The truth, for the tests: how far the two models are from each other, point by point. Slow. */
static float seenGap(const std::vector<Striker> &fast, DogActor &hit)
{
    const auto points = [](DogActor &actor, const std::function<bool(int)> &wanted)
    {
        std::vector<std::array<float, 3>> all;
        std::map<int, bool>               known;
        RosePan_I3dMeshPoints(actor.getI3rRootPtr(), [&](int node, const float *p, float share)
                              {
                                  if (known.find(node) == known.end())
                                      known[node] = wanted(node);
                                  if (share < 0.4f || !known[node])
                                      return;
                                  sceVu0FMATRIX m;
                                  actor.getNodeWorldMatrix(m, node);
                                  std::array<float, 3> q;
                                  for (int i = 0; i < 3; i++)
                                      q[i] = p[0] * m[0][i] + p[1] * m[1][i] + p[2] * m[2][i] + m[3][i];
                                  all.push_back(q);
                              });
        return all;
    };
    const auto body = points(hit, [&](int node) { return !loose(nameOf(hit, node)); });
    float      gap = 999.0f;
    for (const Striker &s : fast)
        for (const auto &h : points(*s.actor, [&](int node) { return node == s.node; }))
            for (const auto &b : body)
                gap = std::min(gap, std::hypot(h[0] - b[0], h[1] - b[1], h[2] - b[2]));
    return gap;
}

std::vector<Bone> bodyOf(unsigned oid)
{
    return hers(oid) ? body(g_gamMan.getActorNo(oid), -feel().her_edge) : body(g_gamMan.getActorNo(oid), feel().enemy_edge);
}

/* In 2006 she shoots at the place where the enemy was when she raised the gun, and up to 10 degrees beside it. Here she shoots at its
 * trunk as it is now, or straight ahead when nobody is there. Only fear or no breath makes her hand shake. */
static const bool s_logShot = std::getenv("ROR15_LOG") != nullptr;
static float s_shotFrom[3];                              /* where the bullet of this shot begins */

void aimShot(MagLifePC *pc, const float *from, float *dir, float *shake)
{
    std::copy_n(from, 3, s_shotFrom);
    if (!on())
        return;
    if (!afraid() && pc->getStamina() >= OUT_OF_BREATH)
        *shake = 0.0f;
    const float turn = pc->m_actor->m_rotate[1];
    dir[0] = std::sin(turn);
    dir[1] = 0.0f;
    dir[2] = std::cos(turn);
    if (pc->m_target_no == 0 || g_gamMan.getAchr(pc->m_target_no) == nullptr)
        return;
    const Bone *trunk = nullptr;
    const std::vector<Bone> all = bodyOf(pc->m_target_no);
    for (const Bone &bone : all)
        if (trunk == nullptr || bone.radius > trunk->radius)
            trunk = &bone;
    if (trunk == nullptr)
        return;
    /* One right before her is nearer than the muzzle: the bullet began behind it and never met it. It begins at her body then. */
    const float *she = pc->m_actor->m_trans;
    float        to[3], middle[3];
    for (int i = 0; i < 3; i++)
        middle[i] = (trunk->a[i] + trunk->b[i]) * 0.5f;
    if (std::hypot(middle[0] - she[0], middle[2] - she[2]) < std::hypot(from[0] - she[0], from[2] - she[2]) + trunk->radius)
        s_shotFrom[0] = she[0], s_shotFrom[2] = she[2];
    for (int i = 0; i < 3; i++)
        to[i] = middle[i] - s_shotFrom[i];
    if (s_logShot)
        std::fprintf(stderr, "ror15aim %d %.0f before her, the muzzle %.0f, turned %.2f from it\n", gameStep(), std::hypot(middle[0] - she[0], middle[2] - she[2]),
                     std::hypot(from[0] - she[0], from[2] - she[2]), std::remainder(std::atan2(to[0], to[2]) - turn, 6.2831853f));
    if (std::fabs(std::remainder(std::atan2(to[0], to[2]) - turn, 6.2831853f)) < 1.2f)
        std::copy_n(to, 3, dir);
}

/* Does a bullet go through this body? -1: as in 2006. */
int shot(const float *from, const float *dir, float reach, const UtlEnemyInfo &e)
{
    from = s_shotFrom;                                  /* of the same shot, aimShot */
    const std::vector<Bone> all = on() ? bodyOf(e.m_obj_id) : std::vector<Bone>{};
    const float             len = std::sqrt(dot(dir, dir));
    if (all.empty() || len < 1e-4f)
        return -1;
    float to[3], gap = 1e9f;
    for (int i = 0; i < 3; i++)
        to[i] = from[i] + dir[i] / len * reach;
    for (const Bone &bone : all)
        gap = std::min(gap, between(from, to, bone.a, bone.b) - bone.radius);
    const bool wall = wallBetween(g_magSystem.m_scene.m_pc.m_actor->m_trans, e.m_trans);
    if (s_logShot)
        std::fprintf(stderr, "ror15shot %d %x gap %.0f away %.0f%s\n", gameStep(), e.m_obj_id, gap, e.m_dist, wall ? " behind a wall" : "");
    return gap < 0.0f && !wall ? 1 : 0;
}

/* Toward her, unless she is beside or behind it, or something is in the way. How far it went. */
static float goNearer(DogActor &actor, unsigned oid, const DogActor &her, float most, float until)
{
    const float x = her.m_trans[0] - actor.m_trans[0], z = her.m_trans[2] - actor.m_trans[2], away = std::hypot(x, z);
    const float go = std::min(most, away - until);
    static const bool s_truth = std::getenv("ROR15_TRUTH") != nullptr;
    if (s_truth)
        std::fprintf(stderr, "ror15nearer %d %x away %.0f until %.0f most %.1f turn %.2f frame %.0f\n", gameStep(), oid, away, until, most,
                     std::remainder(std::atan2(x, z) - actor.getRotY(), 6.2831853f), actor.getMotionFrame());
    if (feel().step_in == 0.0f || go <= 0.0f || std::fabs(std::remainder(std::atan2(x, z) - actor.getRotY(), 6.2831853f)) > 0.9f)
        return 0.0f;
    const float to[4] = { actor.m_trans[0] + x / away * go, actor.m_trans[1], actor.m_trans[2] + z / away * go, 1.0f };
    if (emyCanReach(actor.m_trans, to) == 0 || !strays::mayGo(actor.m_trans, to) || wallBetween(actor.m_trans, her.m_trans))
        return 0.0f;
    g_gamMan.setObjPos(oid, to);
    return go;
}

/* What it holds, or -1. */
static int thingOf(unsigned oid)
{
    int       held = 0;
    ACHRstat *who = g_gamMan.getAchr(oid);
    if (who != nullptr)
        who->getParam(0x67, &held);
    const int no = held != 0 && g_gamMan.isObj((unsigned)held) ? g_gamMan.getActorNo((unsigned)held) : -1;
    return no >= 0 && no < 0x80 && g_magSystem.m_scene.m_actors[no].getI3rRootPtr() != NULL ? no : -1;
}

/* The game asks for the weapon where one is held: who holds it? */
static EmyMain *striker(unsigned oid)
{
    if (EmyMain *emy = g_emyManager.findEmy(oid))
        return emy;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        int held = 0;
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr)
            continue;
        g_gamMan.getAchr(emy->GetOid())->getParam(0x67, &held);
        if (held != 0 && (unsigned)held == oid)
            return emy;
    }
    return nullptr;
}

/* Where its hands, its head and what it holds are in this step. */
static bool followHands(unsigned oid, DogActor &actor, std::vector<Striker> *strikers)
{
    float                at[MOST][3], radius[MOST];
    int                  found = 0;
    const auto           take = [&](DogActor &whose, const std::vector<Limb> &limbs)
    {
        const std::vector<Bone> bones = placed(whose, limbs, 0.0f);
        for (size_t i = 0; i < bones.size() && found + 2 <= MOST; i++)
        {
            strikers->push_back({ &whose, limbs[i].node });
            std::copy_n(bones[i].a, 3, at[found]);
            std::copy_n(bones[i].b, 3, at[found + 1]);
            radius[found] = radius[found + 1] = bones[i].radius;
            found += 2;
        }
    };
    take(actor, shapeOf(actor).strikes);
    if (const int thing = thingOf(oid); thing >= 0)
        take(g_magSystem.m_scene.m_actors[thing], shapeOf(g_magSystem.m_scene.m_actors[thing]).limbs);
    if (found == 0)
        return false;
    Way &way = s_theirs[oid];
    follow(way, at, radius, found);
    if (!way.moved)
        way.stepped = 0.0f;
    return true;
}

static int lifeLeft(unsigned oid)
{
    int       life = 0;
    ACHRstat *who = g_gamMan.getAchr(oid);
    if (who != nullptr)
        who->getParam(0x1b, &life);
    return life;
}

/* In 2006 a stamp with a weapon in her hand did nothing to one that still reacted to the last blow, and lying there is part of that.
 * Once per stamp now. */
bool stamps(unsigned oid, int height)
{
    if (!on() || height != 4 || g_magSystem.m_scene.m_pc.m_atk_weapon == 0 || g_emyManager.testEmyHittable(oid) != 0 || lifeLeft(oid) <= 0)
        return false;
    return std::find(s_stamped.begin(), s_stamped.end(), oid) == s_stamped.end();
}

/* She steps into a blow with a blade as well: toward the one in front of her, as near as that weapon needs. Added to her own way in
 * the move, so walls stop her as always. Bare hands have their own (hands.cpp). */
void herWay(MagLifePC *pc, float *move)
{
    block::slides(pc);
    heavy::pulls(pc, move);
    if (clash::going())
        panic::hits();                          /* a wall has stopped it: that is no blow into the air */
    panic::goes(pc, pc->m_state == 10 && swing::spent(pc), move);
    clash::room(pc, move);
    static int   s_last = -9;
    static float s_gone, s_frame;
    if (!on() || feel().step_in == 0.0f || pc->m_state != 10 || pc->m_atk_weapon == 0 || (pc->m_atk_weapon == 1 && pc->m_atk_height != 4))
        return;
    const bool stamp = pc->m_atk_height == 4;
    const float frame = pc->m_actor->getMotionFrame(), *me = pc->m_actor->m_trans, until = stamp ? 16.0f : pc->m_atk_weapon == 2 ? 50.0f : 80.0f;
    if (gameStep() - s_last > 2 || gameStep() < s_last || frame < s_frame)
    {
        s_gone = 0.0f;
        s_stamped.clear();
    }
    s_last = gameStep();
    s_frame = frame;
    const float    far = !stamp && blows::goesIn() ? 230.0f : 170.0f;
    float          best = far, x = 0.0f, z = 0.0f;
    const unsigned who = pc->m_target_no;
    unsigned       nearest = 0;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        const int no = emy != nullptr && g_gamMan.getAchr(emy->GetOid()) != nullptr ? g_gamMan.getActorNo(emy->GetOid()) : -1;
        if (no < 0 || (g_emyManager.testEmyHittable(emy->GetOid()) == 0) != stamp || (stamp && who != 0 && emy->GetOid() != who))
            continue;
        float at[4] = {};                                       /* one that lies there: where its trunk is */
        std::copy_n(g_magSystem.m_scene.m_actors[no].m_trans, 3, at);
        if (const std::vector<Bone> all = stamp ? bodyOf(emy->GetOid()) : std::vector<Bone>{}; !all.empty())
        {
            const Bone &trunk = *std::max_element(all.begin(), all.end(), [](const Bone &a, const Bone &b) { return a.radius < b.radius; });
            at[0] = (trunk.a[0] + trunk.b[0]) * 0.5f;
            at[2] = (trunk.a[2] + trunk.b[2]) * 0.5f;
        }
        const float dx = at[0] - me[0], dz = at[2] - me[2], away = std::hypot(dx, dz);
        if (away >= best || away < 1.0f || std::fabs(at[1] - me[1]) > 80.0f ||
            std::fabs(std::remainder(std::atan2(dx, dz) - pc->m_actor->m_rotate[1], 6.2831853f)) > (stamp || block::open(emy->GetOid()) || balance::broken(emy->GetOid()) ? 1.6f : 0.7f))
            continue;
        best = away;
        nearest = emy->GetOid();
        x = dx / away;
        z = dz / away;
    }
    if (best < far && frame < 16.0f && (stamp || block::open(nearest) || balance::broken(nearest)))     /* she turns to it, until the foot comes down; or to the one whose blow she has turned aside */
    {
        float &faces = pc->m_actor->m_rotate[1];
        faces = std::remainder(faces + std::clamp(std::remainder(std::atan2(x, z) - faces, 6.2831853f), -0.16f, 0.16f), 6.2831853f);
    }
    const bool  back = !stamp && blows::goesIn();               /* out of a step she comes back in with the blow: the step took her 115 cm away */
    const float go = std::min({ back ? 8.0f : QUICK, best - (back ? (block::open(nearest) ? until - 18.0f : until + 22.0f) : until), (back ? 80.0f : STEP_IN + (stamp ? 30.0f : 10.0f)) - s_gone });
    if (best >= far || go <= 0.0f)
        return;
    move[0] += x * go;
    move[2] += z * go;
    s_gone += go;
}

/* The game looks where the enemy is, not how it stands: a goat with its head on the ground after its butt was struck over. */
int height(MagLifePC *pc, int weapon, int height)
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    constexpr int     LOW = 2, BENT = 3;
    constexpr float   DOWN = 88.0f, REACHES = 190.0f;   /* cm: its highest point over the floor she stands on; how far from her */
    if (!on() || weapon < 2 || height > BENT || height == LOW || blows::shoves())
        return height;
    bool        down = false;                   /* on the floor, for the finishing blow */
    float       best = REACHES, top = 0.0f;
    const float *me = pc->m_actor->m_trans;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        const int no = emy != nullptr && g_gamMan.getAchr(emy->GetOid()) != nullptr ? g_gamMan.getActorNo(emy->GetOid()) : -1;
        if (no < 0 || g_emyManager.testEmyHittable(emy->GetOid()) == 0)
            continue;
        const float *at = g_magSystem.m_scene.m_actors[no].m_trans, x = at[0] - me[0], z = at[2] - me[2], away = std::hypot(x, z);
        if (away >= best || std::fabs(at[1] - me[1]) > 60.0f || std::fabs(std::remainder(std::atan2(x, z) - pc->m_actor->m_rotate[1], 6.2831853f)) > 0.8f)
            continue;
        const std::vector<Bone> all = bodyOf(emy->GetOid());
        if (all.empty())
            continue;
        best = away;
        down = balance::broken(emy->GetOid());
        top = 0.0f;
        for (const Bone &bone : all)
            top = std::max({ top, me[1] - bone.a[1] + bone.radius, me[1] - bone.b[1] + bone.radius });
    }
    if (best >= REACHES)
        return height;
    if (s_log)
        std::fprintf(stderr, "ror15height %d the one before her is %.0f cm high at %.0f cm, height %d\n", gameStep(), top, best, height);
    return top < DOWN || down ? LOW : height;
}

/* The game's numbers for when a blow counts, where they don't fit what is seen: it looked while her foot already stood again, and no
 * longer when the pipe came back at full speed. Measured, in frames of the move. */
void window(int weapon, int height, int combo, bool kick, float *from, float *to)
{
    if (!on())
        return;
    if (height == 4)
    {
        *from = kick ? 4.0f : 16.0f;
        *to = 20.0f;
    }
    else if (weapon == 2 && combo == 0)
        *to = 9.0f;
    else if (weapon == 3 && combo == 1)
        *to = 9.0f;
}

/* Her weapon as it is; without one her hands, or her leg when she kicks. */
void herStep()
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    const int  weapon = pc.getEquipItemChrNo();
    const bool leg = brawl::doing() ? brawl::leg() : pc.m_atk_height == 4 || (pc.m_atk_height == 2 && pc.m_atk_weapon == 0);        /* the stamp; the low blow of bare hands */
    s_with.clear();
    float at[MOST][3], radius[MOST];
    int   found = 0;
    const auto take = [&](DogActor &whose, const std::vector<Limb> &limbs, const char *one, const char *two, float more)
    {
        const std::vector<Bone> bones = placed(whose, limbs, more);
        for (size_t i = 0; i < bones.size() && found + 2 <= MOST; i++)
        {
            const std::string name = one != nullptr ? nameOf(whose, limbs[i].node) : "";
            if (one != nullptr && name.find(one) == name.npos && name.find(two) == name.npos)
                continue;
            s_with.push_back({ &whose, limbs[i].node });
            std::copy_n(bones[i].a, 3, at[found]);
            std::copy_n(bones[i].b, 3, at[found + 1]);
            radius[found] = radius[found + 1] = bones[i].radius;
            found += 2;
        }
    };
    if (leg || weapon < 0 || weapon >= 0x80 || g_magSystem.m_scene.m_actors[weapon].getI3rRootPtr() == NULL)
    {
        const Shape &shape = shapeOf(*pc.m_actor);
        if (leg)
            take(*pc.m_actor, shape.limbs, "calf", "foot", SOLE);
        else
            take(*pc.m_actor, shape.strikes, "hand", "b_fg", 0.0f);
    }
    else
    {
        DogActor   &its = g_magSystem.m_scene.m_actors[weapon];
        const bool  hung = carry::countsAsHung(&its, true);
        take(its, shapeOf(its).limbs, nullptr, nullptr, 0.0f);
        if (hung)
            carry::countsAsHung(&its, false);
    }
    follow(s_hers, at, radius, found);
    s_hers.slow = leg || pc.m_atk_weapon == 0 ? FAST : 1.0f;                    /* a blade cuts at any speed, the hand at rest does nothing */
    static const bool s_truth = std::getenv("ROR15_TRUTH") != nullptr;
    if (s_truth)
    {
        float fast = 0.0f, from = 0.0f, to = 0.0f, tip[3] = {};                 /* tip: how far to her left or right (radians), above the floor, away from her */
        for (int j = 0; j < found; j++)
        {
            fast = std::max(fast, speed(s_hers, j));
            const float x = s_hers.is[j][0] - pc.m_actor->m_trans[0], z = s_hers.is[j][2] - pc.m_actor->m_trans[2], far = std::hypot(x, z);
            if (far > tip[2])
            {
                tip[0] = std::remainder(std::atan2(x, z) - pc.m_actor->getRotY(), 6.2831853f);
                tip[1] = pc.m_actor->m_trans[1] - s_hers.is[j][1];
                tip[2] = far;
            }
        }
        std::fprintf(stderr, "ror15tip w%d c%d h%d frame %.1f angle %.0f up %.0f far %.0f\n", pc.m_weapon_type, pc.m_atk_combo, pc.m_atk_height, pc.m_actor->getMotionFrame(),
                     tip[0] * 57.3f, tip[1], tip[2]);
        pc.getHitFrameRange(&from, &to);
        std::fprintf(stderr, "ror15swing %d weapon %d combo %d height %d frame %.0f of %.0f counts %.0f to %.0f speed %.0f parts %d\n", gameStep(), pc.m_weapon_type, pc.m_atk_combo,
                     pc.m_atk_height, pc.m_actor->getMotionFrame(), pc.m_actor->getMotionFrame() / std::max(pc.m_actor->getMotionTimeRatio(), 0.01f), from, to, fast, found / 2);
    }
}

static std::map<unsigned, Touch> s_touched;

/* The rest of the names are the skirt (b_sk_), which hangs over the legs, and what sits on the head: eyes, chin, hair, ribbons. */
static Part partOf(const std::string &name)
{
    const auto has = [&](const char *what) { return name.find(what) != name.npos; };
    const bool right = has(" r ") || has("_r") || has("sk_sr") || has("sk_fr") || has("sk_br");
    if (has("thigh") || has("calf") || has("foot") || has("toe") || has("b_sk_"))
        return right ? LEG_R : LEG_L;
    if (has("upperarm") || has("forearm") || has("hand") || has("b_fg"))
        return right ? ARM_R : ARM_L;
    if (has("spine1") || has("clavicle") || has("b_bsp"))
        return CHEST;
    if (has("spine") || has("pelvis"))
        return BELLY;
    return name.empty() ? NOWHERE : HEAD;
}

static void remembers(unsigned oid, int node, const Way *with = nullptr)
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    const int         no = g_gamMan.getActorNo(oid);
    if (node < 0 || no < 0)
        return;
    const std::string name = nameOf(g_magSystem.m_scene.m_actors[no], node);
    Touch &t = s_touched[oid] = { node, gameStep(), partOf(name), {} };
    float  fast = 0.0f;
    for (int j = 0; with != nullptr && j < with->count; j++)
        if (const float v = std::hypot(with->is[j][0] - with->was[j][0], with->is[j][1] - with->was[j][1], with->is[j][2] - with->was[j][2]); v > fast)
        {
            fast = v;
            for (int i = 0; i < 3; i++)
                t.way[i] = with->is[j][i] - with->was[j][i];
        }
    if (s_log)
        std::fprintf(stderr, "ror15part %d %x %s: %s\n", gameStep(), oid, name.c_str(), partName(partOf(name)));
}

Touch touched(unsigned oid)
{
    const auto it = s_touched.find(oid);
    return it != s_touched.end() && gameStep() >= it->second.frame ? it->second : Touch{};
}

void sprays(unsigned oid, float *pos)
{
    const Touch t = touched(oid);
    const int   no = g_gamMan.getActorNo(oid);
    float       at[4];
    if (feel().enemy_reacts == 0.0f || t.node < 0 || no < 0 || gameStep() - t.frame > 3)
        return;
    g_magSystem.m_scene.m_actors[no].getNodeWorldPos(at, t.node);
    std::copy(at, at + 3, pos);
}

const char *partName(Part part)
{
    static constexpr const char *NAMES[] = { "nowhere", "head", "chest", "belly", "left arm", "right arm", "left leg", "right leg" };
    return NAMES[part];
}

const char *partOf(unsigned oid, int node)
{
    const int no = g_gamMan.getActorNo(oid);
    return partName(node < 0 || no < 0 ? NOWHERE : partOf(nameOf(g_magSystem.m_scene.m_actors[no], node)));
}

float herGap(const UtlEnemyInfo &e, int *node)
{
    std::vector<Bone> all = bodyOf(e.m_obj_id);
    if (all.empty())                            /* no model: the ball */
        all.push_back({ { e.m_pos[0], e.m_pos[1], e.m_pos[2] }, { e.m_pos[0], e.m_pos[1], e.m_pos[2] }, e.m_radius });
    return gapOf(s_hers, all, false, node);
}

bool herBlow(const UtlEnemyInfo &e)
{
    if (blows::shoves())
    {
        const int no = g_gamMan.getActorNo(e.m_obj_id);
        if (!blows::shoveTouches(e))
            return false;
        if (no >= 0)
            remembers(e.m_obj_id, g_magSystem.m_scene.m_actors[no].getNodeIndexByName("Bip01 Spine1"));
        return true;
    }
    int               node = -1;
    const float       gap = herGap(e, &node);
    if (brawl::doing())                         /* one reach for all looks; where he is touched is what is seen */
    {
        const bool lands = brawl::touches(e);
        if (lands)
        {
            s_stamped.push_back(e.m_obj_id);
            float     way[3];
            const int no = g_gamMan.getActorNo(e.m_obj_id), at = no < 0 ? -1 : g_magSystem.m_scene.m_actors[no].getNodeIndexByName(brawl::meets(way));
            remembers(e.m_obj_id, at >= 0 ? at : node);
            std::copy(way, way + 3, s_touched[e.m_obj_id].way);
        }
        return lands;
    }
    static const bool s_truth = std::getenv("ROR15_TRUTH") != nullptr;
    if (s_truth)
    {
        std::fprintf(stderr, "ror15truth %d her%x counts %.1f seen %.1f old %.1f frame %.0f\n", gameStep(), e.m_obj_id, gap,
                     seenGap(s_with, g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(e.m_obj_id)]),
                     std::hypot(e.m_pos[0] - s_hers.is[0][0], e.m_pos[1] - s_hers.is[0][1], e.m_pos[2] - s_hers.is[0][2]) - e.m_radius - s_hers.radius[0],
                     g_magSystem.m_scene.m_pc.m_actor->getMotionFrame());
    }
    const bool touches = gap < 0.0f && !wallBetween(g_magSystem.m_scene.m_pc.m_actor->m_trans, e.m_trans);
    if (touches)
    {
        s_stamped.push_back(e.m_obj_id);
        remembers(e.m_obj_id, node, &s_hers);
    }
    return touches;
}

/* In 2006 a leap to hold her began when she was near and then went as far as the move goes, mostly into nothing: it reached 45 cm, and that
 * for seven steps. Now it aims until it leaves the floor, and lands on her when she stands still. Who steps aside after that is rid of it. */
void leaps(unsigned oid, int step, float reach)
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    constexpr int     AIR = 11, CATCHES = 17, OVER = 23;
    EmyMain          *emy = g_emyManager.findEmy(oid);
    if (!on() || feel().step_in == 0.0f || emy == nullptr || emy->GetType() > 2 || g_magSystem.m_scene.m_pc.m_actor == NULL)
        return;
    Way            &way = s_theirs[oid];
    DogActor       &actor = g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(oid)];
    const DogActor &her = *g_magSystem.m_scene.m_pc.m_actor;
    const float     x = her.m_trans[0] - actor.m_trans[0], z = her.m_trans[2] - actor.m_trans[2], away = std::hypot(x, z);
    if (step <= 1)
        way.leapFrom = away;
    if (step <= AIR)
    {
        const float faces = actor.getRotY(), off = std::remainder(std::atan2(x, z) - faces, 6.2831853f);
        g_gamMan.setObjDir(oid, std::remainder(faces + std::clamp(off, -TURNS, TURNS), 6.2831853f));
        way.leapTo[0] = her.m_trans[0];
        way.leapTo[1] = her.m_trans[2];
    }
    const float tx = way.leapTo[0] - actor.m_trans[0], tz = way.leapTo[1] - actor.m_trans[2], left = std::hypot(tx, tz) - reach * 0.6f;
    if (step <= CATCHES && left > 0.0f && left < LEAP)
    {
        const float go = std::min(left / (float)(CATCHES - step + 1), QUICK), there = std::hypot(tx, tz);
        const float to[4] = { actor.m_trans[0] + tx / there * go, actor.m_trans[1], actor.m_trans[2] + tz / there * go, 1.0f };
        if (emyCanReach(actor.m_trans, to) != 0 && strays::mayGo(actor.m_trans, to) && !wallBetween(actor.m_trans, to))
            g_gamMan.setObjPos(oid, to);
    }
    if (s_log && (step == 1 || step == CATCHES || step == OVER))
        std::fprintf(stderr, "ror15leap %d %x step %d from her %.0f, began at %.0f, reach %.0f\n", gameStep(), oid, step, away, way.leapFrom, reach);
}

/* It draws back for a blow: meanwhile it comes as near as the blow needs. So it hits what it aims at, unless she moves. */
void windUp(unsigned oid)
{
    EmyMain *emy = g_emyManager.findEmy(oid);
    if (!on() || emy == nullptr || emy->GetType() > 2 || g_magSystem.m_scene.m_pc.m_actor == NULL)
        return;
    Way &way = s_theirs[oid];
    if (gameStep() - way.windTick > 2 || gameStep() < way.windTick)
        way.wound = 0.0f;
    way.windTick = gameStep();
    DogActor       &actor = g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(oid)];
    const DogActor &her = *g_magSystem.m_scene.m_pc.m_actor;
    if (way.wound == 0.0f)
        way.wound = std::hypot(her.m_trans[0] - actor.m_trans[0], her.m_trans[2] - actor.m_trans[2]);
    std::vector<Striker> strikers;
    followHands(oid, actor, &strikers);
    float     until = ARRIVES[emy->GetType()];
    if (const int thing = thingOf(oid); thing >= 0)                             /* a long one reaches further */
    {
        float longest = 0.0f;
        for (const Limb &limb : shapeOf(g_magSystem.m_scene.m_actors[thing]).limbs)
            longest = std::max({ longest, std::sqrt(dot(limb.a, limb.a)), std::sqrt(dot(limb.b, limb.b)) });
        until += longest * 0.6f;
    }
    const float faces = actor.getRotY(), off = std::remainder(std::atan2(her.m_trans[0] - actor.m_trans[0], her.m_trans[2] - actor.m_trans[2]) - faces, 6.2831853f);
    if (feel().step_in != 0.0f && actor.getMotionTimeRatio() < COMMITS)
        g_gamMan.setObjDir(oid, std::remainder(faces + std::clamp(off - AIMS[emy->GetType()], -TURNS, TURNS), 6.2831853f));
    goNearer(actor, oid, her, QUICK, std::max(until, way.wound - LUNGE));
}

void nearer(unsigned oid, float step, float until)
{
    const int no = g_gamMan.getActorNo(oid);
    if (no >= 0 && g_magSystem.m_scene.m_pc.m_actor != nullptr)
        goNearer(g_magSystem.m_scene.m_actors[no], oid, *g_magSystem.m_scene.m_pc.m_actor, step, until);
}

int bossBlow(unsigned oid, float wide)
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    const int       no = g_gamMan.getActorNo(oid);
    if (she == nullptr || no < 0 || g_gamMan.m_pcPtr == nullptr)
        return 0;
    DogActor               &actor = g_magSystem.m_scene.m_actors[no];
    const std::vector<Bone> all = bodyOf(g_gamMan.m_pcPtr->m_oid);
    std::vector<Striker>    strikers;
    if (all.empty() || !followHands(oid, actor, &strikers))
        return 0;
    int         node = -1;
    const float gap = s_clawGap = gapOf(s_theirs[oid], all, false, &node);
    if (gap >= wide || wallBetween(actor.m_trans, she->m_trans))
        return 0;
    remembers(g_gamMan.m_pcPtr->m_oid, node);
    return 1;
}

/* Blows count when they touch, so a step at the last moment simply takes her out of the way and nothing arrives that could be noticed as
 * dodged. What counts is the place she left: goes the blow through it now, the step was made at the last moment. */
void goesPast(unsigned oid, bool flat)
{
    static int s_told = -1000;
    float      back[2];
    if (g_gamMan.m_pcPtr == nullptr || gameStep() - s_told < 12 || !swing::steps(back) || std::hypot(back[0], back[1]) < 1.0f)
        return;
    std::vector<Bone> was = bodyOf(g_gamMan.m_pcPtr->m_oid);
    for (Bone &bone : was)
        for (float *p : { bone.a, bone.b })
        {
            p[0] += back[0];
            p[2] += back[1];
        }
    if (was.empty() || gapOf(s_theirs[oid], was, flat) >= STEP_IN)
        return;
    s_told = gameStep();
    if (dodged("blow"))
        s_theirs[oid].past = gameStep();
}

float clawGap()
{
    return s_clawGap;
}

int theirBlow(unsigned oid, bool flat, unsigned target)
{
    EmyMain *emy = on() && hers(target) ? striker(oid) : nullptr;
    if (emy == nullptr || emy->GetType() > 2)
        return -1;
    if (g_magSystem.m_scene.m_pc.m_actor == nullptr)        /* she looks at a thing she has picked up: nothing touches her there */
        return 0;
    oid = emy->GetOid();
    DogActor &actor = g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(oid)], &her = *g_magSystem.m_scene.m_pc.m_actor;
    const std::vector<Bone> all = bodyOf(target);
    std::vector<Striker>    strikers;
    if (all.empty() || !followHands(oid, actor, &strikers))
        return -1;
    Way &way = s_theirs[oid];
    int         node = -1;
    const bool  held = g_magSystem.m_scene.m_pc.m_state == 8 || g_magSystem.m_scene.m_pc.m_state == 9;
    const float gap = s_clawGap = gapOf(way, all, flat, &node) - (held ? HELD_EASIER : 0.0f);
    if (const int since = gameStep() - way.past; since >= 0 && since <= 2)
    {
        way.past = gameStep();
        return 0;
    }
    static const bool s_truth = std::getenv("ROR15_TRUTH") != nullptr;
    if (s_truth)
    {
        std::vector<Striker> fast;
        std::string          names;
        for (int j = 0; j + 1 < way.count; j += 2)
            if (speed(way, j) >= FAST || speed(way, j + 1) >= FAST)
            {
                fast.push_back(strikers[(size_t)j / 2]);
                names += "+" + (fast.back().actor == &actor ? nameOf(actor, fast.back().node) : "held");
            }
        std::replace(names.begin(), names.end(), ' ', '_');
        std::fprintf(stderr, "ror15truth %d %x counts %.1f seen %.1f frame %.0f by %s\n", gameStep(), oid, gap, seenGap(fast, her),
                     actor.getMotionFrame(), names.c_str());
    }
    if (gap >= 0.0f)
    {
        goesPast(oid, flat);
        if (gap < STEP_IN - way.stepped + 5.0f)
            way.stepped += goNearer(actor, oid, her, std::min({ gap + 2.0f, QUICK, STEP_IN - way.stepped }), TOO_CLOSE);
        return 0;
    }
    if (flat && std::fabs(actor.m_trans[1] - her.m_trans[1]) > SAME_FLOOR)
        return 0;
    if (wallBetween(actor.m_trans, her.m_trans))
        return 0;
    remembers(target, node);
    return 1;
}
} // namespace ror15::hits
