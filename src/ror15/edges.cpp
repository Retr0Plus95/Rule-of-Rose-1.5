/* Where something stands in her way, and where she goes then (edges.h; no ROM counterpart).
 *
 * In 2006 a step that a wall stops becomes one along that wall. Which way "along" is, the game takes from the triangle it has hit. At a wall that is right; at a
 * corner of a table, at the end of a wall, between two things it isn't: she stands there although the stick says go. */
#include "ror15/edges.h"

#include "ror15/ask.h"
#include "ror15/doorway.h"
#include "ror15/furnish.h"
#include "ror15/ror15.h"
#include "ror15/feel.h"
#include "ror15/moves.h"
#include "ror15/eyes.h"
#include "ror15/tuned.h"
#include "ror15/timed.h"

#include "dog/dogactor.h"
#include "dog/dogmodel.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "i3d/i3cquery.h"
#include "i3d/i3dmath.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>

namespace ror15::edges
{
namespace
{
constexpr float PI = 3.14159265f, DEG = PI / 180.0f;
constexpr float HIGH = 95.0f, TALL = 50.0f;     /* cm over her feet where she is stopped, and how much of her: sweepMove's cylinder */
constexpr int   NODES = 256;                    /* DogModel's casts have room for so many */

struct Asked
{
    float               at[3], wide;
    std::vector<Touch> *out;
} s_asked;

/* The nearest point of this line, seen from above. */
void nearest(const float *a, const float *b, float x, float z, float *best, float *px, float *pz)
{
    const float dx = b[0] - a[0], dz = b[2] - a[2], len2 = dx * dx + dz * dz;
    const float t = len2 < 1e-6f ? 0.0f : std::clamp(((x - a[0]) * dx + (z - a[2]) * dz) / len2, 0.0f, 1.0f);
    const float nx = a[0] + dx * t, nz = a[2] + dz * t, far = std::hypot(x - nx, z - nz);
    if (far < *best)
        *best = far, *px = nx, *pz = nz;
}

void adds(float far, float px, float pz, float nx, float nz)
{
    if (far > s_asked.wide)
        return;
    Touch t;
    t.far = far;
    t.off[0] = s_asked.at[0] - px, t.off[1] = s_asked.at[2] - pz;
    if (far < 0.05f)                            /* right on it: its own side */
        t.off[0] = nx, t.off[1] = nz;
    const float len = std::hypot(t.off[0], t.off[1]);
    if (len < 1e-6f)
        return;
    t.off[0] /= len, t.off[1] /= len;
    s_asked.out->push_back(t);
}

/* A triangle within reach, as DogModel::castCylinder's own: only what stands upright counts. */
int hears(I3cQuery *, int, const u_short *prim, const float *verts, float *plane, float *)
{
    const float len = std::sqrt(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]);
    if (len <= 0.0f || std::fabs(plane[2]) > 0.5f * len)
        return 1;
    float v[3][3];
    for (int i = 0; i < 3; i++)                 /* the file has other axes: hitVec (dogmodel.cpp) */
    {
        const float *f = &verts[prim[i] * 4];
        v[i][0] = -f[0], v[i][1] = -f[2], v[i][2] = -f[1];
    }
    /* what of it is as high as she is */
    const float low = s_asked.at[1] - TALL, high = s_asked.at[1];
    float       poly[8][3];
    int         n = 0;
    std::vector<std::array<float, 3>> now = { { v[0][0], v[0][1], v[0][2] }, { v[1][0], v[1][1], v[1][2] }, { v[2][0], v[2][1], v[2][2] } }, next;
    for (const auto &[edge, keep] : { std::pair{ low, 1.0f }, { high, -1.0f } })
    {
        next.clear();
        for (std::size_t i = 0; i < now.size(); i++)
        {
            const auto &a = now[i], &b = now[(i + 1) % now.size()];
            const float da = (a[1] - edge) * keep, db = (b[1] - edge) * keep;
            if (da >= 0.0f)
                next.push_back(a);
            if ((da >= 0.0f) != (db >= 0.0f))
            {
                const float t = da / (da - db);
                next.push_back({ a[0] + (b[0] - a[0]) * t, edge, a[2] + (b[2] - a[2]) * t });
            }
        }
        now.swap(next);
    }
    for (const auto &p : now)
        if (n < 8)
            std::copy_n(p.data(), 3, poly[n++]);
    float far = 1e9f, px = 0.0f, pz = 0.0f;
    for (int i = 0; i < n; i++)
        nearest(poly[i], poly[(i + 1) % n], s_asked.at[0], s_asked.at[2], &far, &px, &pz);
    if (n > 0)
        adds(far, px, pz, plane[0], plane[1]);  /* turned as above: she is behind the file's triangle, so its other side is hers */
    return 1;
}
} // namespace

std::vector<Touch> touches(const float *at, float wide)
{
    std::vector<Touch> out;
    MagScene          &scene = g_magSystem.m_scene;
    std::copy_n(at, 3, s_asked.at);
    s_asked.wide = wide;
    s_asked.out = &out;
    for (const MagSceneVecPair &w : scene.m_vec_pair)
    {
        const float y0 = w.m_a[1], y1 = w.m_b[1];
        if (y0 == y1 || std::fabs((y0 + y1) * 0.5f - (at[1] - TALL * 0.5f)) > (std::fabs(y0 - y1) + TALL) * 0.5f)
            continue;
        float far = 1e9f, px = 0.0f, pz = 0.0f;
        nearest(w.m_a, w.m_b, at[0], at[2], &far, &px, &pz);
        adds(far, px, pz, w.m_a[2] - w.m_b[2], w.m_b[0] - w.m_a[0]);
    }
    if (float a[2], b[2]; doorway::leafWall(a, b))
    {
        const float ends[2][3] = { { a[0], 0.0f, a[1] }, { b[0], 0.0f, b[1] } };
        float       far = 1e9f, px = 0.0f, pz = 0.0f;
        nearest(ends[0], ends[1], at[0], at[2], &far, &px, &pz);
        adds(far, px, pz, a[1] - b[1], b[0] - a[0]);
    }
    float shape[2][4] = { { at[0], at[1], at[2], wide }, { 0.0f, -TALL, 0.0f, 0.0f } };
    static sceVu0FMATRIX mats[NODES];
    for (auto &m : mats)
        i3dMatUnit(m);
    for (int i = 0; i < 4; i++)
    {
        DogModel &model = scene.m_tenkyu[i].m_model[2];
        if (scene.m_tenkyu[i].m_id < 0 || !model.isAlive() || model.getI3cRootPtr() == nullptr)
            continue;
        I3cQuery q;
        q.m_root = model.getI3cRootPtr();
        q.m_mat = model.getModelMatrix();
        q.m_colli_tbl = model.getColliAssignTbl();
        q.m_group = -1;
        q.m_func = hears;
        q.m_box_func = nullptr;
        q.m_hit = nullptr;
        q.m_part = nullptr;
        q.m_all_group = 1;
        i3cCastCylinder(&q, shape[0], mats);
    }
    return out;
}

static int s_looks;

bool looks()
{
    return s_looks > 0;
}

bool free(MagLifePC &pc, const float *from, float x, float z)
{
    const float step[4] = { x, 0.0f, z, 1.0f };
    if (pc.sweepMove(pc.m_sweep_range, pc.m_sweep_radius, from, step, nullptr) >= 0.0f)
        return false;
    /* The leaf of a door that stands open and gives no further. Away from it there is always a way. */
    float a[2], b[2];
    if (!doorway::leafWall(a, b))
        return true;
    const float ends[2][3] = { { a[0], 0.0f, a[1] }, { b[0], 0.0f, b[1] } }, len = std::max(std::hypot(x, z), 0.001f), ahead = pc.m_sweep_radius / len, wide = pc.m_sweep_range - pc.m_sweep_radius;
    float       far = 1e9f, was = 1e9f, px = 0.0f, pz = 0.0f;
    nearest(ends[0], ends[1], from[0] + x * ahead, from[2] + z * ahead, &far, &px, &pz);
    if (far >= wide)
        return true;
    nearest(ends[0], ends[1], from[0], from[2], &was, &px, &pz);
    return (from[0] - px) * x + (from[2] - pz) * z > 0.0f;
}

/* Keys know eight ways, and a camera of 2006 hardly ever stands straight behind a path: on the long one of room 168 "up" was ten degrees beside it, she ran into its edge, was put right with a
 * second key, ran into the other edge, and so on (935). So with keys, running, she takes the nearest way that is free for some metres, when the one the keys say isn't. */
TUNED float FINDS_FAR = 420.0f, FINDS_MOST = 28.0f, FINDS_ROOM = 1.0f, FINDS_EASE = 0.3f;        /* cm; degrees; and so many more, to stay clear of the edge */
float finds(MagLifePC *pc, float to)
{
    static int   s_at = -100, s_began;                      /* counted from there: by the game's own steps the same fight went another way the second time */
    static float s_off, s_to;
    const int    now = gameStep();
    const bool   keys = !look::withPad() && feel().view == VIEW_ORIGINAL;
    if (feel().finds_way == 0.0f || !keys || pc->m_state != 3 || moves::freeEyes() || moves::corners() || pc->m_actor == nullptr)
    {
        s_at = -100;
        return 0.0f;
    }
    const float turned = std::remainder(to - s_to, 2.0f * PI);
    const bool  goes_on = now - s_at <= 3 && now >= s_at && std::fabs(turned) < 0.3f;
    if (!goes_on)
        s_began = now;
    else if ((now - s_began) % 3 != 0)
        return s_off;
    const float *at = pc->m_actor->m_trans, from[4] = { at[0], at[1] - HIGH, at[2], 1.0f };
    const auto   open = [&](float off) { return free(*pc, from, std::sin(to + off) * FINDS_FAR, std::cos(to + off) * FINDS_FAR); };
    const float  had = goes_on ? s_off : 0.0f, side = had < 0.0f ? -1.0f : 1.0f;        /* the side she has begun with first */
    float        best = 0.0f;
    if (!open(0.0f))
        for (float a = std::max(2.0f, std::fabs(had) / DEG - 4.0f); a <= FINDS_MOST && best == 0.0f; a += 2.0f)       /* from a little less than before: so she follows the edge */
            for (const float d : { side, -side })
                if (best == 0.0f && open(d * a * DEG))
                    best = d * std::min(a + FINDS_ROOM, FINDS_MOST) * DEG;
    best = had + (best - had) * (goes_on ? FINDS_EASE : 1.0f);
    s_at = now, s_to = to;
    return s_off = best;
}

namespace
{
struct V
{
    float x, z;
};
V     operator+(V a, V b) { return { a.x + b.x, a.z + b.z }; }
V     operator*(V a, float f) { return { a.x * f, a.z * f }; }
float dot(V a, V b) { return a.x * b.x + a.z * b.z; }
float length(V a) { return std::hypot(a.x, a.z); }

/* The nearest thing that this body touches on its way: which side of it is free, and how deep she is in, cm. */
bool nearestTouch(const MagLifePC &pc, const float *from, V way, V *off, float *deep)
{
    const float wide = pc.m_sweep_range - pc.m_sweep_radius, len = length(way);
    const float mid[3] = { from[0] + way.x / len * pc.m_sweep_radius, from[1] - pc.m_sweep_range - 50.0f - moves::over(), from[2] + way.z / len * pc.m_sweep_radius };
    float       far = 1e9f;
    for (const Touch &t : touches(mid, wide + 0.02f))
        if (t.far < far && dot({ t.off[0], t.off[1] }, way) < -0.001f * len)
            far = t.far, *off = { t.off[0], t.off[1] }, *deep = wide - t.far;
    return far < 1e8f;
}

/* Somebody, or a thing that is no wall for the game: it lies in the middle of all the ways that are shut. */
bool middleOf(MagLifePC &pc, const float *from, V way, float pace, V *off)
{
    const float to = std::atan2(way.x, way.z);
    float       turn[2] = { 0.0f, 0.0f };
    for (int side = 0; side < 2; side++)
    {
        const auto shut = [&](float a) {
            const float at = to + a * DEG * (side == 0 ? -1.0f : 1.0f);
            return !free(pc, from, std::sin(at) * pace, std::cos(at) * pace);
        };
        float a = 12.0f;
        while (a < 120.0f && shut(a))
            a += 12.0f;
        for (float half = 6.0f; half > 1.0f && a < 120.0f; half *= 0.5f)
            a += shut(a - half) ? 0.0f : -half;
        turn[side] = a;
    }
    if (turn[0] >= 120.0f && turn[1] >= 120.0f)
        return false;
    const float mid = to + (turn[1] - turn[0]) * 0.5f * DEG;
    *off = { -std::sin(mid), -std::cos(mid) };
    return dot(*off, way) < 0.0f;
}

bool isSomebody(MagLifePC &pc, const float *from, V way, float pace)
{
    const float to[4] = { from[0] + way.x * pace, from[1], from[2] + way.z * pace, 1.0f };
    unsigned    who = 0;
    if (pc.testObjHit(to, &who) == 0)
        return false;
    return who == g_gamMan.m_pcPtr->m_oid ||    /* a figure is named by her own number: GamMan::testPcHitAt */
           std::any_of(std::begin(g_emyManager.m_emy), std::end(g_emyManager.m_emy), [&](EmyMain *emy) { return emy != nullptr && emy->GetOid() == who; });
}

/* What is left of the way beside a thing: along it, a hair off it. */
V beside(V way, V off, float part)
{
    const float into = -dot(way, off);
    return into <= 0.0f ? way : way + off * (into * part + (part >= 1.0f ? 0.01f : 0.0f));
}

float soft(float low, float high, float x)
{
    const float t = std::clamp((x - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

constexpr float EASES = 3.0f;                   /* how soon she turns along a wall she comes to: 1 would take her close to it, more turns her at once and she trembles between two ways */
constexpr float EDGE = 12.0f;                   /* cm: ends the thing straight before her so near beside her, she should go round it (for the tests) */
constexpr float LEG = 7.0f;                     /* cm, a piece of the way round something */
constexpr int   LEGS = 5, LEGS_ON = 8;          /* so many of them: when she stands straight before it; when she comes along a wall */
constexpr float STOPS = 0.10f, GOES = 0.25f;    /* the part of her pace the angle leaves: straight before a wall she stands, from here on she goes along it */

} // namespace

namespace
{
struct Looks
{
    Looks() { s_looks++; }
    ~Looks() { s_looks--; }
};

/* What becomes of this way, as a part of a step of `pace` cm: all of it, some of it along what is there, or nothing. */
V what(MagLifePC &pc, const float *from, V way, float pace)
{
    const auto open = [&](V v) { return free(pc, from, v.x * pace, v.z * pace); };
    if (open(way))
        return way;
    const Looks looks_;
    V    v = way, off[4];
    int  n = 0;
    bool somebody = false;
    while (n < 4)
    {
        float deep = 0.0f;
        const bool thing = nearestTouch(pc, from, v, &off[n], &deep);
        if (!thing && !middleOf(pc, from, v, pace, &off[n]))
        {
            v = { 0.0f, 0.0f };
            break;
        }
        n++;
        somebody |= !thing && isSomebody(pc, from, v, pace);
        if (n == 1 && thing)                    /* only just reached: a little of the old way is left */
        {
            const float into = -dot(way, off[0]);
            v = beside(way, off[0], std::clamp(EASES * deep / (pc.m_sweep_radius * into), 0.0f, 1.0f));
            if (length(v) > 0.02f && open(v))
                break;
        }
        /* along one of them, and not into any other */
        V best = { 0.0f, 0.0f };
        for (int i = 0; i < n; i++)
        {
            const V one = beside(way, off[i], 1.0f);
            bool    fits = dot(one, way) > 0.0f;
            for (int k = 0; k < n && fits; k++)
                fits = dot(one, off[k]) > -0.001f;
            if (fits && length(one) > length(best))
                best = one;
        }
        v = best;
        if (length(v) < 0.02f || open(v))
            break;
        if (n == 4)
            v = { 0.0f, 0.0f };
    }
    const float left = length(v);
    if (left < GOES && somebody)                /* round him, on the side that was free last */
    {
        static float         s_side = 1.0f;
        static const Forgets s_forgets([] { s_side = 1.0f; });
        for (const float one : { s_side, -s_side })
            if (const V round = V{ way.z, -way.x } * (one * 0.5f); open(round))
            {
                s_side = one;
                return round;
            }
    }
    v = v * soft(STOPS, GOES, left);
    return length(v) > 0.005f && open(v) ? v : V{ 0.0f, 0.0f };
}

float against(MagLifePC &pc, const float *at, float way);

struct Round                                    /* on her way round a corner that stopped her */
{
    V     to = {}, way = {};
    float left = 0.0f, part = 0.0f;             /* cm; of her pace */
};

/* Nothing goes where the stick points, but a few steps beside it does the thing end? The way that turns her least, and only one from which she goes on:
 * every step of it brings her further where the stick points, so she can't come back to where she was and tremble there. */
bool past(MagLifePC &pc, const float *from, V way, Round *out)
{
    static float s_from[2], s_to;               /* there was none from here */
    const Looks  looks_;
    const float  to = std::atan2(way.x, way.z);
    if (std::hypot(from[0] - s_from[0], from[2] - s_from[1]) < 0.3f && std::fabs(std::remainder(to - s_to, 2.0f * PI)) < 0.03f)
        return false;
    const Timed timed("a way round a corner");
    const float lean = against(pc, from, to);
    const int   most = lean >= 0.0f && lean < 15.0f ? LEGS : LEGS_ON;
    for (float a = 12.0f; a <= 84.0f; a += 8.0f)
        for (const float side : { 1.0f, -1.0f })
        {
            const V v = { std::sin(to + a * side * DEG), std::cos(to + a * side * DEG) };
            float   at[4] = { from[0], from[1], from[2], 1.0f };
            for (int legs = 1; legs <= most && free(pc, at, v.x * LEG, v.z * LEG); legs++)
            {
                at[0] += v.x * LEG, at[2] += v.z * LEG;
                if (legs < 2)
                    continue;
                float then[4] = { at[0], at[1], at[2], 1.0f }, gets = 0.0f;
                for (int i = 0; i < 6; i++)
                {
                    const V on = what(pc, then, way, LEG);
                    if (length(on) < GOES)
                        break;
                    then[0] += on.x * LEG, then[2] += on.z * LEG, gets += dot(on, way) * LEG;
                }
                if (gets < 2.0f * LEG)
                    continue;
                *out = { v, way, (float)legs * LEG, std::max(std::cos(a * DEG), 0.5f) };
                return true;
            }
        }
    s_from[0] = from[0], s_from[1] = from[2], s_to = to;
    return false;
}

int s_shut, s_shutAt = -1;                      /* so many steps she has stood with the stick pushed; the last of them */
int s_slid = -10;                               /* the last step that went another way than the stick */
int   s_rubs;                                                   /* steps since "mark" in which she went along something and not where she wanted */
} // namespace

void mark()
{
    s_rubs = 0;
}

int rubs()
{
    return s_rubs;
}

bool slides()
{
    return gameStep() - s_slid <= 2;
}

bool along(MagLifePC *pc, const float *from, const float *move, float *out)
{
    const float pace = std::hypot(move[0], move[2]);
    if (feel().slip == 0.0f || pace < 0.001f)
        return false;
    static struct { V at, way; float part; } s_last = {};
    static Round s_round;
    const V      way = { move[0] / pace, move[2] / pace };
    const bool   goes_on = std::hypot(from[0] - s_last.at.x, from[2] - s_last.at.z) < 0.5f && dot(way, s_last.way) > 0.7f;
    V            v = { 0.0f, 0.0f };
    const auto   round = [&] {
        v = s_round.to * s_round.part;
        s_round.left -= pace * s_round.part;
        return free(*pc, from, v.x * pace, v.z * pace);
    };
    if (!goes_on || s_round.left <= 0.0f || dot(way, s_round.way) < 0.97f || !round())
    {
        s_round.left = 0.0f;
        v = what(*pc, from, way, pace);
        if (length(v) < GOES && !(past(*pc, from, way, &s_round) && round()))
            s_round.left = 0.0f, v = what(*pc, from, way, pace);
    }
    /* What a thing took of her pace comes back in a few steps, not in one: along a wall that isn't quite straight she would lurch. */
    const float most = goes_on ? s_last.part + 0.25f : 1.0f, much = length(v);
    if (much > most)
        v = v * (most / much);
    out[0] = v.x * pace, out[1] = move[1], out[2] = v.z * pace, out[3] = 1.0f;
    s_last = { { from[0] + out[0], from[2] + out[2] }, way, std::min(much, most) };
    if (much > 0.01f && dot(v, way) < 0.995f * length(v))
        s_slid = gameStep(), ++s_rubs;
    s_shut = much > 0.01f ? 0 : gameStep() > s_shutAt + 1 ? 1 : gameStep() == s_shutAt ? s_shut : s_shut + 1;
    s_shutAt = gameStep();
    return true;
}

bool rests(MagLifePC *pc)
{
    if (feel().slip == 0.0f || pc->m_stick_mag <= 0.0f || s_shut <= 5 || gameStep() > s_shutAt + 1 || pc->m_state < 1 || pc->m_state > 3)
        return false;
    if (pc->m_state == 1)                       /* she rests already: until there is a way again */
    {
        const float to = moves::stickHeading(pc);
        const V     way = { std::sin(to), std::cos(to) };
        Round       any;
        const Looks looks_;
        if (moves::busy() || length(what(*pc, pc->m_actor->m_trans, way, 6.0f)) > 0.01f || past(*pc, pc->m_actor->m_trans, way, &any))
            return false;
        s_shutAt = gameStep();
    }
    return true;
}

namespace
{
/* ---- what comes of a push of the stick, for tests ---- */

struct Found
{
    int   times = 0;
    float from[3] = {}, at[3] = {}, way = 0.0f, lean = 0.0f;
};

/* How far she has to turn at least until a hand's length (32 cm) of the way is free, degrees; 90: there is no such way. */
float opens(MagLifePC &pc, const float *at, float way)
{
    for (float a = 0.0f; a < 68.0f; a += 6.0f)
        for (const float side : { 1.0f, -1.0f })
        {
            const float x = std::sin(way + a * side * DEG) * 8.0f, z = std::cos(way + a * side * DEG) * 8.0f;
            int         n = 0;
            for (float there[4] = { at[0], at[1], at[2], 1.0f }; n < 4 && free(pc, there, x, z); n++)
                there[0] += x, there[2] += z;
            if (n == 4)
                return a;
        }
    return 90.0f;
}

/* What she pushes against here: how far from straight against it, degrees, the straightest of it; -1: nothing. */
float against(MagLifePC &pc, const float *at, float way)
{
    const float mid[3] = { at[0] + std::sin(way) * pc.m_sweep_radius, at[1] - HIGH, at[2] + std::cos(way) * pc.m_sweep_radius };
    float       most = 0.05f;
    for (const Touch &t : touches(mid, pc.m_sweep_range - pc.m_sweep_radius))
        most = std::max(most, -(t.off[0] * std::sin(way) + t.off[1] * std::cos(way)));
    return most > 0.05f ? std::acos(std::min(most, 1.0f)) / DEG : -1.0f;
}

/* The thing she stands straight before ends so near to one side that she would be past it with a small step: that side, 1 or -1; 0: it doesn't. */
int aside(MagLifePC &pc, const float *at, float way, float most)
{
    for (float k = 4.0f; k <= most; k += 4.0f)
        for (const float side : { 1.0f, -1.0f })
        {
            const float sx = std::cos(way) * side, sz = -std::sin(way) * side;
            const float there[4] = { at[0] + sx * k, at[1], at[2] + sz * k, 1.0f };
            if (!free(pc, at, sx * k, sz * k) || !free(pc, there, sx * 8.0f, sz * 8.0f))
                continue;
            const float lean = against(pc, there, way);
            const float past[4] = { at[0] + sx * (k + 26.0f), at[1], at[2] + sz * (k + 26.0f), 1.0f }, on[4] = { past[0] + std::sin(way) * 25.0f, at[1], past[2] + std::cos(way) * 25.0f, 1.0f };
            if ((lean < 0.0f || lean > 12.0f) && free(pc, past, std::sin(way) * 8.0f, std::cos(way) * 8.0f) && free(pc, on, std::sin(way) * 8.0f, std::cos(way) * 8.0f))
                return (int)side;
        }
    return 0;
}
} // namespace

static std::map<std::string, int> s_counts;             /* of the last time it was asked */

int counted(const char *what)
{
    const auto it = s_counts.find(what);
    return it == s_counts.end() ? 0 : it->second;
}

std::string snags(float pace, int steps, bool places, std::string *more)
{
    double took = 0.0;                          /* ms, of one step */
    const Looks looks_;
    MagLifePC  &pc = g_magSystem.m_scene.m_pc;
    DogActor   *she = pc.m_actor;
    if (she == nullptr || pc.m_health >= 3 || g_magSystem.m_scene.m_22b8 != 0)
        return "she can't move";
    float trans[4], ofs[4];
    std::copy_n(she->m_trans, 4, trans);
    std::copy_n(she->m_trans_ofs, 4, ofs);
    const float aar = she->m_rot_y_aar;
    const std::vector<std::array<float, 3>> all = furnish::everywhere();
    std::map<std::string, std::map<std::array<int, 3>, Found>> found;
    std::map<std::string, int> &counts = s_counts;
    counts.clear();
    int    pushes = 0, starts = 0;
    double kept = 0.0, could = 0.0;
    std::vector<std::array<float, 3>> path((std::size_t)steps + 1);
    for (const auto &p : all)
    {
        const int ix = (int)std::lround((p[0] - trans[0]) / 12.0f), iz = (int)std::lround((p[2] - trans[2]) / 12.0f);
        if (((ix + iz) & 1) != 0)
            continue;
        const float one[2][3] = { { p[0] - 1.5f, p[1], p[2] - 1.0f }, { p[0] + 1.5f, p[1], p[2] + 1.0f } }, two[2][3] = { { p[0] - 1.0f, p[1], p[2] + 1.5f }, { p[0] + 1.0f, p[1], p[2] - 1.5f } };
        if (wallBetween(one[0], one[1]) || wallBetween(two[0], two[1]))         /* in the very end of a wall: the game doesn't feel upright edges, and in steps of 12 cm one comes to stand there */
            continue;
        starts++;
        for (int d = 0; d < 24; d++)
        {
            const float way = (float)d * 15.0f * DEG, mx = std::sin(way) * pace, mz = std::cos(way) * pace;
            const float from[4] = { p[0], p[1], p[2], 1.0f };
            if (free(pc, from, mx, mz))
                continue;
            unsigned    who = 0;
            const float to[4] = { p[0] + mx, p[1], p[2] + mz, 1.0f };
            if (pc.testObjHit(to, &who) != 0)           /* somebody: not a thing */
                continue;
            pushes++;
            std::copy_n(from, 4, she->m_trans);
            path[0] = p;
            const float move[4] = { mx, 0.0f, mz, 1.0f };
            float       far = 0.0f, longest = 0.0f;
            int         turns = 0, through = 0, shut = 0;
            for (int i = 1; i <= steps; i++)
            {
                const auto began = std::chrono::steady_clock::now();
                pc.moveBy(move, ofs[1], 0.0f);
                took = std::max(took, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
                path[(std::size_t)i] = { she->m_trans[0], she->m_trans[1], she->m_trans[2] };
                const auto &a = path[(std::size_t)i - 1], &b = path[(std::size_t)i];
                const float len = std::hypot(b[0] - a[0], b[2] - a[2]);
                longest = std::max(longest, len);
                if (i > steps / 3)
                    far += len;
                if (i > 1)
                {
                    const auto &o = path[(std::size_t)i - 2];
                    const float ax = a[0] - o[0], az = a[2] - o[2], bx = b[0] - a[0], bz = b[2] - a[2], la = std::hypot(ax, az);
                    turns += la > 0.5f && len > 0.5f && ax * bx + az * bz < 0.5f * la * len;
                    turns += (la > 0.4f * pace) != (len > 0.4f * pace) && std::min(la, len) < 0.1f * pace;             /* goes, stands, goes */
                }
                if (len > 0.1f && wallBetween(a.data(), b.data()))
                    through++;
                /* every step of hers is one the game would allow if the stick pointed there; half a degree beside it counts too: where she only just touches something the last digit decides */
                if (const float was[4] = { a[0], a[1], a[2], 1.0f }, x = b[0] - a[0], z = b[2] - a[2]; len > 0.1f && !free(pc, was, x, z) && !free(pc, was, x + z * 0.01f, z - x * 0.01f) &&
                                                                                                       !free(pc, was, x - z * 0.01f, z + x * 0.01f))
                    shut++;
            }
            const auto &then = path[(std::size_t)(steps / 3)], &end = path[(std::size_t)steps];
            const float at[4] = { end[0], end[1], end[2], 1.0f };
            const float net = std::hypot(end[0] - then[0], end[2] - then[2]) / (pace * (float)(steps - steps / 3)), whole = far / (pace * (float)(steps - steps / 3));
            const float lean = against(pc, at, way);
            const auto &last = path[(std::size_t)steps - 1];
            const bool  still_goes = std::hypot(end[0] - last[0], end[2] - last[2]) > 0.3f * pace;
            const bool  stopped = !free(pc, at, mx, mz);
            if (stopped)
                could += lean < 0.0f ? 1.0 : std::sin(lean * DEG), kept += net;
            std::string what;
            if (through > 0)
                what = "goes through a wall";
            else if (shut > 0)
                what = "goes a way that is shut";
            else if (longest > pace * 1.3f)
                what = "jumps";
            else if (turns >= 4)
                what = "trembles";
            else if (net < 0.08f && stopped)
            {
                if (lean >= 0.0f && lean < 12.0f)
                    what = aside(pc, at, way, 12.0f) != 0 ? "stands at an edge" : "wall";
                else if (opens(pc, at, way) >= 90.0f)
                    what = "nook";
                else
                    what = "hangs";
            }
            else if (net > 0.3f && still_goes && stopped && lean >= 0.0f && lean < 6.0f && aside(pc, at, way, 24.0f) == 0)
                what = "runs aside before a wall";
            else
                what = "goes on";
            counts[what]++;
            Found &f = found[what][{ (int)std::floor(end[0] / 30.0f), (int)std::floor(end[2] / 30.0f), d / 3 }];
            if (f.times++ == 0)
            {
                std::copy_n(p.data(), 3, f.from);
                std::copy_n(end.data(), 3, f.at);
                f.way = (float)d * 15.0f;
                f.lean = lean;
            }
        }
    }
    std::copy_n(trans, 4, she->m_trans);
    std::copy_n(ofs, 4, she->m_trans_ofs);
    she->m_rot_y_aar = aar;
    she->m_dirty = 1;
    pc.updateSectaCells();
    char line[200];
    for (const char *what : { "goes through a wall", "goes a way that is shut", "jumps", "hangs", "stands at an edge", "trembles", "runs aside before a wall" })
    {
        std::vector<Found> list;
        for (const auto &[where, f] : found[what])
            list.push_back(f);
        std::stable_sort(list.begin(), list.end(), [](const Found &a, const Found &b) { return a.times > b.times; });
        for (std::size_t i = 0; i < list.size() && i < (places ? 40u : 0u); i++)
        {
            const Found &f = list[i];
            std::snprintf(line, sizeof line, "  %s: %d times, at %.0f %.0f height %.0f, pushed to %.0f, leans %.0f, from %.0f %.0f\n", what, f.times, f.at[0], f.at[2], f.at[1], f.way, f.lean, f.from[0], f.from[2]);
            *more += line;
        }
        std::snprintf(line, sizeof line, "  sum %s: %d pushes at %d places\n", what, counts[what], (int)list.size());
        *more += line;
    }
    std::snprintf(line, sizeof line, "%d places, %d pushes, wall %d, nook %d, goes on %d, keeps %.2f of what the angle leaves, the longest step took %.1f ms", starts, pushes, counts["wall"], counts["nook"], counts["goes on"],
                  could > 0.0 ? kept / could : 1.0, took);
    return line;
}

std::string snag(float x, float z, float to, float pace, int steps, std::string *more)
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    DogActor  *she = pc.m_actor;
    if (she == nullptr)
        return "she isn't here";
    float trans[4], ofs[4], on[3] = { x, 0.0f, z }, near = 1e9f;
    std::copy_n(she->m_trans, 4, trans);
    std::copy_n(she->m_trans_ofs, 4, ofs);
    const float aar = she->m_rot_y_aar;
    for (const auto &p : furnish::everywhere())         /* its height: that of the nearest place she can get to */
        if (const float far = std::hypot(p[0] - x, p[2] - z); far < near)
            near = far, on[1] = p[1];
    char        line[240];
    const float way = to * DEG;
    const float at[4] = { x, on[1], z, 1.0f }, mid[3] = { x + std::sin(way) * pc.m_sweep_radius, on[1] - HIGH, z + std::cos(way) * pc.m_sweep_radius };
    for (const Touch &t : touches(mid, pc.m_sweep_range - pc.m_sweep_radius + 6.0f))
    {
        std::snprintf(line, sizeof line, "  something %.1f cm from the middle of her, its free side is %.0f\n", t.far, std::atan2(t.off[0], t.off[1]) / DEG);
        *more += line;
    }
    std::string ways;
    for (int d = 0; d < 24; d++)
        ways += free(pc, at, std::sin((float)d * 15.0f * DEG) * pace, std::cos((float)d * 15.0f * DEG) * pace) ? "." : "#";
    *more += "  ways from 0 in steps of 15 degrees: " + ways + "\n";
    std::copy_n(at, 4, she->m_trans);
    const float move[4] = { std::sin(way) * pace, 0.0f, std::cos(way) * pace, 1.0f };
    for (int i = 0; i < steps; i++)
    {
        const float was[2] = { she->m_trans[0], she->m_trans[2] };
        pc.moveBy(move, ofs[1], 0.0f);
        const float dx = she->m_trans[0] - was[0], dz = she->m_trans[2] - was[1];
        std::snprintf(line, sizeof line, "  %2d: %.1f %.1f height %.0f, %.1f cm to %.0f\n", i + 1, she->m_trans[0], she->m_trans[2], she->m_trans[1], std::hypot(dx, dz), std::atan2(dx, dz) / DEG);
        *more += line;
    }
    std::copy_n(trans, 4, she->m_trans);
    std::copy_n(ofs, 4, she->m_trans_ofs);
    she->m_rot_y_aar = aar;
    she->m_dirty = 1;
    pc.updateSectaCells();
    return "looked at";
}
} // namespace ror15::edges
