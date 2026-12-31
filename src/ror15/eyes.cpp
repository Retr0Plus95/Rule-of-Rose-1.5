/* Through her eyes. The game goes in 30 steps a second and the pictures come 60 times: here the view is turned for each of them, by
 * the mouse as it is at that moment. Her arms and what she holds go with the view, else they would shake against it.
 *
 * Her body is drawn without the head, and its open neck stays behind the lower edge of the picture however far down she looks. With
 * the weapon up her arms are lifted into the picture; they leave the body then, and the upper arm is drawn out to a shoulder behind
 * the eye. So no open end of anything is ever to be seen. */
#include "ror15/acts.h"
#include "ror15/brawl.h"
#include "ror15/eyes.h"
#include "ror15/tuned.h"
#include "ror15/bones.h"
#include "ror15/feel.h"
#include "ror15/fists.h"
#include "ror15/blows.h"
#include "ror15/carry.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

#include "dog/dogactor.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"
#include "game/gamman.h"
#include "mag/magsystem.h"
#include "rosepan/os/rosepan_host.h"

namespace ror15::eyes
{
int   recording = NOT_HERS, drawing = NOT_HERS;
float spins;

namespace
{
constexpr float PI = 3.14159265f;
TUNED float HIGHEST = 1.25f;
constexpr int   AX = 0xa29, HAMMER = 0xa28;
constexpr int   KNIFE = 2, GUN = 1, LONG = 3;
TUNED float GUN_LOW = 11.0f, GUN_AHEAD = 36.0f, GUN_ELBOW = 31.0f, GUN_NEAR = 34.0f;       /* a gun is held straight out: seen along her arms, the sleeves hide it. Its hand rests so far below the eye and so far ahead, and her elbows stay so far below. A shot throws it back: not nearer than that */
TUNED float LOW = 0.34f, HIGH = 0.02f, AHEAD = 34.0f;       /* how far below the middle of the picture her hand stays, radians; how far before the eye it rests, cm: the same for all weapons */

Step  s_was, s_now;
bool  s_on;
int   s_frame = -10;                            /* the last one that was seen from there */
float s_arms[16], s_body[16], s_weapon[16];
int   s_placed = -1;                             /* the step they were made for */
float s_handWas[3], s_handNow[3];               /* her right wrist */
int   s_handAt = -10;
float s_wristWas[3], s_wristNow[3];             /* how her right hand and what it holds are turned around that wrist, so that it goes on from the arm as it is drawn: axis times radians */
float s_moveWas[3], s_moveNow[3];               /* and so far that wrist is elsewhere in a wide blow, cm */
float s_wall;                                   /* the nearest wall ahead, cm; 0: none that her arms or a weapon could reach */
float s_cuff;                                   /* how far her right hand stands over the edge of its sleeve, degrees; below 0 the sleeve hides it */
float s_dropWas, s_dropNow;                     /* with a gun: so much lower than her stance has it, cm */
float s_pullWas, s_pullNow;                     /* and pulled back so far that her shoulders can stay outside of it, cm */
float s_liftWas, s_liftNow;                     /* a blow goes down to her knees: her arms are swung up so far that hand and weapon stay in the picture, radians */
float s_armsNow[16];                            /* the same at the end of this step, before any newer mouse */
float s_backWas, s_backNow;                     /* how far her body is drawn behind where it is, cm */
bool  s_apart, s_noBody;
int   s_open;
float s_jolt, s_speed[3];
int   s_backAt = -10;

float wrap(float a)
{
    return std::remainder(a, 2.0f * PI);
}

float between(float a, float b, float t)
{
    return a + (b - a) * t;
}

float turned(float a, float b, float t)
{
    return wrap(a + wrap(b - a) * t);
}

/* Matrices as the game has them: a point times a matrix, y points down. */
void times(const float *a, const float *b, float *out)
{
    float r[16];
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++)
            r[i * 4 + k] = a[i * 4] * b[k] + a[i * 4 + 1] * b[4 + k] + a[i * 4 + 2] * b[8 + k] + a[i * 4 + 3] * b[12 + k];
    std::memcpy(out, r, sizeof(r));
}

void moved(float x, float y, float z, float *out)
{
    std::memset(out, 0, 16 * sizeof(float));
    out[0] = out[5] = out[10] = out[15] = 1.0f;
    out[12] = x;
    out[13] = y;
    out[14] = z;
}

/* The middle of a turn stays where it is. */
void around(const float *middle, float *m)
{
    for (int k = 0; k < 3; k++)
        m[12 + k] = middle[k] - (middle[0] * m[k] + middle[1] * m[4 + k] + middle[2] * m[8 + k]);
}

/* What looked to yaw looks to yaw + by. */
void turn(const float *middle, float by, float *m)
{
    moved(0.0f, 0.0f, 0.0f, m);
    const float c = std::cos(by), s = std::sin(by);
    m[0] = c;
    m[2] = -s;
    m[8] = s;
    m[10] = c;
    around(middle, m);
}

/* What lay so far down, seen along yaw, lies deeper by this. */
void tilt(const float *middle, float yaw, float by, float *m)
{
    const float ahead[3] = { std::sin(yaw), 0.0f, std::cos(yaw) }, side[3] = { std::cos(yaw), 0.0f, -std::sin(yaw) }, down[3] = { 0.0f, 1.0f, 0.0f };
    const float c = std::cos(by), s = std::sin(by);
    moved(0.0f, 0.0f, 0.0f, m);
    for (int i = 0; i < 3; i++)
        for (int k = 0; k < 3; k++)
            m[i * 4 + k] = side[i] * side[k] + ahead[i] * (ahead[k] * c + down[k] * s) + down[i] * (down[k] * c - ahead[k] * s);
    around(middle, m);
}

/* A turn around a point: axis times radians. */
void around(const float *middle, bones::V turns, float *m)
{
    const float    much = bones::length(turns);
    const bones::R r = much < 1.0e-4f ? bones::NONE : bones::around(turns * (1.0f / much), much);
    moved(0.0f, 0.0f, 0.0f, m);
    m[0] = r.x.x, m[1] = r.x.y, m[2] = r.x.z, m[4] = r.y.x, m[5] = r.y.y, m[6] = r.y.z, m[8] = r.z.x, m[9] = r.z.y, m[10] = r.z.z;
    around(middle, m);
}

void eyeOf(const float *view, float *eye)
{
    for (int k = 0; k < 3; k++)
        eye[k] = -(view[12] * view[k * 4] + view[13] * view[k * 4 + 1] + view[14] * view[k * 4 + 2]);
}
} // namespace

float tune(const char *name, float value)
{
    static const char *const s_file = std::getenv("ROR15_TUNE");
    if (s_file == nullptr)
        return value;
    if (std::FILE *file = std::fopen(s_file, "r"); file != nullptr)
    {
        char  word[32];
        float number;
        while (std::fscanf(file, "%31s %f", word, &number) == 2)
            if (std::strcmp(word, name) == 0)
                value = number;
        std::fclose(file);
    }
    return value;
}

void step(const Step &now, bool jump)
{
    s_was = jump || s_frame < gameStep() - 2 ? now : s_now;
    s_now = now;
    s_on = true;
    float much = 0.0f;
    for (int i = 0; i < 3; i++)
    {
        const float speed = s_now.eye[i] - s_was.eye[i];
        much += (speed - s_speed[i]) * (speed - s_speed[i]);
        s_speed[i] = speed;
    }
    s_jolt = std::max(s_jolt, jump ? 0.0f : std::sqrt(much));
    s_frame = gameStep();
}

void leaves()
{
    s_on = false;
}

bool on()
{
    return s_on;
}

bool away()
{
    return s_on && std::hypot(s_now.eye[0] - s_now.axis[0], s_now.eye[2] - s_now.axis[2]) > 45.0f;
}

/* Where her arms and her body are drawn: she turns with the view, and with the weapon up her arms are lifted into it. */
static void places(float t, float geometry, const float *late, const float *eye, float *arms, float *body)
{
    const float axis[2] = { between(s_was.axis[0], s_now.axis[0], t) + between(s_was.trail[0], s_now.trail[0], t),
                            between(s_was.axis[2], s_now.axis[2], t) + between(s_was.trail[1], s_now.trail[1], t) };
    const float where[3] = { between(s_was.axis[0], s_now.axis[0], geometry), 0.0f, between(s_was.axis[2], s_now.axis[2], geometry) };
    const float yaw = turned(s_was.yaw, s_now.yaw, t), pitch = between(s_was.pitch, s_now.pitch, t) + late[1], guard = between(s_was.guard, s_now.guard, t);
    const float heading = wrap(yaw + late[0]), she = turned(s_was.body, s_now.body, geometry), back = between(s_backWas, s_backNow, geometry);
    const float by = std::clamp(wrap(heading - she), -0.6f, 0.6f) * between(s_was.own, s_now.own, t);
    const float ahead[2] = { std::sin(heading), std::cos(heading) };
    float       turns[16], place[16], bends[16];
    turn(where, by, turns);
    moved(axis[0] - where[0] - ahead[0] * back, 0.0f, axis[1] - where[2] - ahead[1] * back, place);
    times(turns, place, body);
    const float forth = 15.0f * guard - back * (1.0f - guard) - between(s_pullWas, s_pullNow, geometry), up = 21.0f * guard - between(s_dropWas, s_dropNow, geometry), right = 2.0f * guard;
    moved(axis[0] - where[0] + ahead[0] * forth + ahead[1] * right, -up, axis[1] - where[2] + ahead[1] * forth - ahead[0] * right, place);
    tilt(eye, heading, pitch * 0.8f * guard - between(s_liftWas, s_liftNow, geometry), bends);
    times(place, bends, place);
    times(turns, place, arms);
}

void picture(float t, float geometry, float *view)
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (const float spin = tune("spin", 0.0f), dip = tune("dip", 0.0f); spin != 0.0f || dip != 0.0f)        /* a hand that turns the mouse evenly */
        look::turn(spin, dip);
    float late[2] = {}, eye[3], axis[3];
    if (s_now.free)
    {
        look::waits(&late[0], &late[1]);
        late[0] = feel().view_flip != 0.0f ? -late[0] : late[0];
        for (int i = 0; i < 2; i++)
            late[i] += s_now.mouse[i] * (1.0f - t);
    }
    for (int i = 0; i < 3; i++)
        axis[i] = between(s_was.axis[i], s_now.axis[i], t) + (i == 1 ? 0.0f : between(s_was.trail[i / 2], s_now.trail[i / 2], t));
    eyeOf(view, eye);
    const float yaw = turned(s_was.yaw, s_now.yaw, t), pitch = between(s_was.pitch, s_now.pitch, t);
    late[1] = std::clamp(pitch + late[1], -HIGHEST, HIGHEST) - pitch;
    float turns[16], tilts[16], more[16], to[3];
    turn(axis, -late[0], turns);                /* the world the other way */
    tilt(eye, yaw, -late[1], tilts);
    times(turns, tilts, more);
    times(more, view, view);
    eyeOf(view, to);
    places(t, geometry, late, to, s_arms, s_body);
    s_placed = gameStep();
    float held[3], wrist[16];
    for (int i = 0; i < 3; i++)
        held[i] = between(s_handWas[i], s_handNow[i], geometry);
    around(held, { between(s_wristWas[0], s_wristNow[0], geometry), between(s_wristWas[1], s_wristNow[1], geometry), between(s_wristWas[2], s_wristNow[2], geometry) }, wrist);
    for (int i = 0; i < 3; i++)
        wrist[12 + i] += between(s_moveWas[i], s_moveNow[i], geometry);
    times(wrist, s_arms, s_weapon);
    if (const float low = std::max(1.0f - between(s_was.guard, s_now.guard, t) * (feel().both_hands != 0.0f ? 3.0f : 1.0f), 0.0f); low > 0.0f && (g_gamMan.m_equipItem == AX || (g_gamMan.m_equipItem == HAMMER && feel().both_hands != 0.0f)))
    {   /* she carries it upright, and its blade would stand beside her eye like a wall: it leans back over her shoulder. In both
         * hands it is upright again before one sees them */
        float leans[16];
        tilt(held, turned(s_was.body, s_now.body, geometry), -0.55f * low, leans);
        times(leans, wrist, leans);
        times(leans, s_arms, s_weapon);
    }
    if (s_log)
    {
        const float heading = wrap(yaw + late[0]);
        const float fx = view[2], fy = view[6], fz = view[10], sign = fx * std::sin(heading) + fz * std::cos(heading) < 0.0f ? -1.0f : 1.0f;
        std::fprintf(stderr, "ror15eye %d %.2f %.3f %.3f %.3f %.2f %.2f %.2f %.2f %.3f\n", gameStep(), t, std::atan2(fx * sign, fz * sign) * 180.0f / PI,
                     std::asin(std::clamp(fy * sign, -1.0f, 1.0f)) * 180.0f / PI, std::asin(std::clamp(view[4], -1.0f, 1.0f)) * 180.0f / PI, to[0], to[1], to[2],
                     between(s_was.guard, s_now.guard, t), between(s_backWas, s_backNow, geometry));
    }
}

float before(int kind)
{
    return s_on && (kind == ARMS || kind == WEAPON) ? s_wall : 0.0f;
}

bool placed() { return s_on && s_placed == gameStep(); }

const float *body(int kind)
{
    return !s_on || kind == NOT_HERS ? nullptr : kind == ARMS ? s_arms : kind == WEAPON ? s_weapon : s_body;
}

/* ---- her body ---- */

static std::vector<char> s_parts;
static const float      *s_nodes;
static int               s_neck = -1, s_shoulder[2], s_elbow[2], s_wrist[2], s_leg[4], s_other[4];         /* her right leg: thigh, calf, foot, toes; and her left one */
static std::vector<int>  s_parent;
static int               s_holds = -1;          /* what she holds hangs on it */

static void learn(DogActor *her, int count)
{
    static const I3rRoot *s_root;
    static const bool     s_log = std::getenv("ROR15_LOG") != nullptr;
    if (s_root == her->m_i3r_root && (int)s_parts.size() == count)
        return;
    s_root = her->m_i3r_root;
    s_parts.assign((std::size_t)count, BODY);
    s_neck = her->getNodeIndexByName("Bip01 Neck");
    s_holds = her->getNodeIndexByName("p_hn_r");
    s_parent.clear();
    for (int i = 0; i < 4; i++)
        s_leg[i] = her->getNodeIndexByName(std::array{ "Bip01 R Thigh", "Bip01 R Calf", "Bip01 R Foot", "Bip01 R Toe0" }[(std::size_t)i]),
        s_other[i] = her->getNodeIndexByName(std::array{ "Bip01 L Thigh", "Bip01 L Calf", "Bip01 L Foot", "Bip01 L Toe0" }[(std::size_t)i]);
    for (int side = 0; side < 2; side++)
    {
        s_shoulder[side] = her->getNodeIndexByName(side == 0 ? "Bip01 R UpperArm" : "Bip01 L UpperArm");
        s_elbow[side] = her->getNodeIndexByName(side == 0 ? "Bip01 R Forearm" : "Bip01 L Forearm");
        s_wrist[side] = her->getNodeIndexByName(side == 0 ? "Bip01 R Hand" : "Bip01 L Hand");
    }
    const I3rItem *items = her->m_i3r_root->m_item.getChildren()[3].getChildren();
    for (int i = 0; i < count; i++)                 /* a parent always comes before its children */
    {
        const int parent = ((const I3rNodeData *)items[i].getData())->m_parent;
        s_parent.push_back(parent);
        s_parts[(std::size_t)i] = i == s_neck ? NOT_HERS : i == s_shoulder[0] || i == s_shoulder[1] ? ARMS : parent >= 0 && parent < i ? s_parts[(std::size_t)parent] : BODY;
        if (const char *name = i3rGetNodeNameByIndex(s_root, i); s_log && name != nullptr)
            std::fprintf(stderr, "ror15bone %d %s under %d: %d\n", i, name, parent, s_parts[(std::size_t)i]);
    }
}

/* The other way round; the matrix may turn, move and scale. */
static void back(const float *m, float *out)
{
    const float a = m[5] * m[10] - m[6] * m[9], b = m[6] * m[8] - m[4] * m[10], c = m[4] * m[9] - m[5] * m[8];
    const float one = 1.0f / (m[0] * a + m[1] * b + m[2] * c);
    float       r[16] = { a * one, (m[2] * m[9] - m[1] * m[10]) * one, (m[1] * m[6] - m[2] * m[5]) * one, 0.0f,
                          b * one, (m[0] * m[10] - m[2] * m[8]) * one, (m[2] * m[4] - m[0] * m[6]) * one, 0.0f,
                          c * one, (m[1] * m[8] - m[0] * m[9]) * one, (m[0] * m[5] - m[1] * m[4]) * one, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f };
    for (int k = 0; k < 3; k++)
        r[12 + k] = -(m[12] * r[k] + m[13] * r[4 + k] + m[14] * r[8 + k]);
    std::memcpy(out, r, sizeof(r));
}

static void through(const float *p, const float *m, float *out)
{
    const float x = p[0], y = p[1], z = p[2];
    for (int k = 0; k < 3; k++)
        out[k] = x * m[k] + y * m[4 + k] + z * m[8 + k] + m[12 + k];
}

/* Where an open end would be seen, with room for its rim. at: to the right, down, ahead of the eye. */
static bool inPicture(const float *at)
{
    return at[2] > -4.0f && std::fabs(at[0]) < at[2] * 1.6f + 14.0f && std::fabs(at[1]) < at[2] * 0.95f + 10.0f;
}

struct V
{
    float x, y, z;
};
static V     operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
static V     operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static V     operator*(V a, float b) { return { a.x * b, a.y * b, a.z * b }; }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V     cross(V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static V     whole(V a) { const float l = std::sqrt(dot(a, a)); return l > 1.0e-5f ? a * (1.0f / l) : V{ 0.0f, 0.0f, 0.0f }; }
static V     beside(V a, V way) { return whole(a - way * dot(a, way)); }       /* what of it lies across way */
static V     of(const float *p) { return { p[0], p[1], p[2] }; }

/* Of all ways the one closest to a that goes no further along n than this. */
static V atMost(V a, V n, float most)
{
    if (dot(a, n) <= most)
        return a;
    most = std::max(most, -0.999f);
    return n * most + beside(a, n) * std::sqrt(1.0f - most * most);
}

/* A bone keeps its length: what pointed along a, with its hinge along n, points along b with the hinge along m, and begins at "at". */
static void swing(float *bone, V a, V n, V b, V m, V at)
{
    n = beside(n, a);
    m = beside(m, b);
    const V an = cross(a, n), bm = cross(b, m);
    for (int row = 0; row < 3; row++)
    {
        const V v = of(bone + row * 4), w = b * dot(v, a) + m * dot(v, n) + bm * dot(v, an);
        bone[row * 4] = w.x, bone[row * 4 + 1] = w.y, bone[row * 4 + 2] = w.z;
    }
    bone[12] = at.x, bone[13] = at.y, bone[14] = at.z;
}

/* Seen from the eye: to the right, down, ahead. */
static void seen(const float *p, float *out)
{
    const float d[3] = { p[0] - s_now.eye[0], p[1] - s_now.eye[1], p[2] - s_now.eye[2] };
    const float sy = std::sin(s_now.yaw), cy = std::cos(s_now.yaw), sp = std::sin(s_now.pitch), cp = std::cos(s_now.pitch);
    const float flat = d[0] * sy + d[2] * cy;
    out[0] = d[0] * cy - d[2] * sy;
    out[1] = d[1] * cp - flat * sp;
    out[2] = flat * cp + d[1] * sp;
}

static void unseen(const float *q, float *out)
{
    const float sy = std::sin(s_now.yaw), cy = std::cos(s_now.yaw), sp = std::sin(s_now.pitch), cp = std::cos(s_now.pitch);
    const float flat = q[2] * cp - q[1] * sp;
    out[0] = s_now.eye[0] + q[0] * cy + flat * sy;
    out[1] = s_now.eye[1] + q[1] * cp + q[2] * sp;
    out[2] = s_now.eye[2] - q[0] * sy + flat * cy;
}

/* A way seen from the eye (right, down, ahead), in the world. */
static V outward(V a)
{
    const float p[3] = { a.x, a.y, a.z }, none[3] = {};
    float       to[3], from[3];
    unseen(p, to);
    unseen(none, from);
    return of(to) - of(from);
}

/* What her arms and a weapon could stick in: how far ahead the nearest wall, piece of furniture or shut door is. In 2006 nobody looked along her arms, and she may stand 25 cm from a wall. */
static float wallAhead()
{
    constexpr float REACH = 120.0f;
    const float     sy = std::sin(s_now.yaw), cy = std::cos(s_now.yaw);
    float           nearest = REACH;
    for (const float side : { 0.0f, -0.25f, 0.25f, -0.6f, 0.6f })
    {
        const float to[3] = { s_now.eye[0] + (sy + cy * side) * REACH, s_now.eye[1], s_now.eye[2] + (cy - sy * side) * REACH };
        nearest = std::min(nearest, freeShare(s_now.eye, to) * REACH);
    }
    return nearest < REACH ? std::max(nearest, 1.0f) : 0.0f;
}

/* She kicks: in her own picture the foot comes up to where she looks, instead of staying below its edge. Her hip is where it is. */
static void lifts(float *nodes, const float *world, const float *unworld, const float *body, const float *to, float much)
{
    bones::Tree tree;
    tree.parent = s_parent;
    float undone[16], at[3];
    back(body, undone);
    unseen(to, at);
    through(at, undone, at);
    through(at, unworld, at);
    bones::M      *all = reinterpret_cast<bones::M *>(nodes);
    const int     *leg = brawl::left() ? s_other : s_leg;
    const bones::V foot = all[leg[2]].at(), own = bones::whole(all[leg[1]].at() - bones::mix(all[leg[0]].at(), foot, 0.5f));       /* on the way down her knee goes back to where it was, not up before her eyes */
    tree.bends(all, leg[0], leg[1], leg[2], bones::mix(foot, { at[0], at[1], at[2] }, much), bones::mix(own, bones::V{ 0.1f, -1.0f, 0.4f }, much));
}

/* The hand is put where her fist is in the picture: its fingers go on from the arm, or point up when she pushes. */
static void handTo(DogActor *her, int side, const fists::Place &hand, float much, V wrist, V along, const float *undone, const float *world, const float *unworld, float *nodes)
{
    float     *is = nodes + s_wrist[side] * 16, now[16];
    times(is, world, now);
    const V    was[3] = { of(now), of(now + 4), of(now + 8) }, x = whole(was[0]), y = whole(was[1]);
    const float out = side == 0 ? 1.0f : -1.0f, up = std::clamp(hand.palm - 1.0f, 0.0f, 1.0f), over = std::min(hand.palm, 1.0f), big[3] = { std::sqrt(dot(was[0], was[0])), std::sqrt(dot(was[1], was[1])), std::sqrt(dot(was[2], was[2])) };
    const auto turned = [&](V a) { const float p[3] = { a.x, a.y, a.z }, none[3] = {}; float to[3], from[3]; through(p, undone, to); through(none, undone, from); return whole(of(to) - of(from)); };
    V          fingers = whole(along * (1.0f - up) + V{ out * 0.10f, -1.0f, 0.30f } * up), palm = V{ -out, 0.0f, 0.0f } * (1.0f - over) + V{ 0.0f, 1.0f, 0.0f } * (over - up) + V{ 0.0f, 0.2f, 1.0f } * up;
    fingers = turned(outward(fingers)), palm = turned(outward(palm));
    fingers = whole(x + (fingers - x) * much);
    palm = beside(y + (palm - y) * much, fingers);
    const V rows[3] = { fingers * big[0], palm * big[1], cross(fingers, palm) * big[2] };
    float   next[16] = { rows[0].x, rows[0].y, rows[0].z, 0, rows[1].x, rows[1].y, rows[1].z, 0, rows[2].x, rows[2].y, rows[2].z, 0, wrist.x, wrist.y, wrist.z, 1 }, undo[16], change[16];
    back(now, undo);
    times(undo, next, change);
    for (int i = s_wrist[side]; i < (int)s_parent.size(); i++)      /* what hangs on it goes along */
    {
        if (i != s_wrist[side] && s_parent[(std::size_t)i] != s_wrist[side])
            continue;
        float at[16];
        times(nodes + i * 16, world, at);
        times(at, change, at);
        if (const char *name = i3rGetNodeNameByIndex(her->m_i3r_root, i); i != s_wrist[side] && name != nullptr && std::strncmp(name, "b_fg", 4) == 0)
        {   /* how far this bone is bent, so far are they all closed (fingers.cpp) */
            const float a = hand.bent, c = std::cos(a), s = std::sin(a);
            const V     f = fingers * c + palm * s, p = palm * c - fingers * s, z = cross(f, p);
            const V     had[2] = { of(at), of(at + 4) };
            const V     go = whole(whole(had[0]) + (f - whole(had[0])) * much), side_ = beside(whole(had[1]) + (p - whole(had[1])) * much, go), third = much > 0.99f ? z : cross(go, side_);
            const float size = std::sqrt(dot(had[0], had[0]));
            for (int k = 0; k < 3; k++)
                at[k] = (&go.x)[k] * size, at[4 + k] = (&side_.x)[k] * size, at[8 + k] = (&third.x)[k] * size;
        }
        times(at, unworld, nodes + i * 16);
    }
}

/* ---- the wide blow ---- */

struct
{
    bool     has = false;                       /* she holds something whose handle is known */
    bones::V tip, palm;                         /* in the world: which way its tip is, and its handle in her right palm */
    float    out = 0.0f, butt = 0.0f;           /* cm of it before that palm, and behind it */
} s_held;

static void swinging(DogActor *her, const float *nodes, const float *world)
{
    constexpr bones::V PALM = { 7.2f, 1.8f, 0.0f }, PALM_UP = { 0.07f, 0.15f, 0.985f };         /* see acts.cpp */
    s_held.has = false;
    if (s_holds < 0)
        return;
    float hand[16], holds[16];
    times(nodes + s_wrist[0] * 16, world, hand);
    times(nodes + s_holds * 16, world, holds);
    const auto     at = [](const float *m) { return bones::V{ m[12], m[13], m[14] }; };
    const auto     turn = [](const float *m) { return bones::upright(bones::R{ { m[0], m[1], m[2] }, { m[4], m[5], m[6] }, { m[8], m[9], m[10] } }); };
    const bones::R right = turn(hand), hangs = turn(holds);
    const bones::V palm = bones::back(at(hand) + bones::by(PALM, right) - at(holds), hangs), up = bones::back(bones::by(PALM_UP, right), hangs);
    const carry::Thing *thing = carry::thing(her, &palm.x, &up.x);
    if (thing == nullptr)
        return;
    const bones::V axis = { thing->axis[0], thing->axis[1], thing->axis[2] }, middle = { thing->middle[0], thing->middle[1], thing->middle[2] };
    s_held.out = 0.0f;
    for (const auto &p : thing->points)
        s_held.out = std::max(s_held.out, bones::dot(bones::V{ p[0], p[1], p[2] } - middle, axis));
    s_held.tip = bones::by(axis, hangs), s_held.palm = bones::by(middle, hangs) + at(holds), s_held.butt = thing->butt, s_held.has = true;
}

/* Her wide blow goes round her: drawn back it is behind her, gone through it is on her other side, and in the picture stood the arm that comes round in front of it.
 * So here all of it is closer together: the same blow in the same steps, straight ahead when it is straight ahead, but her hand and the tip stay within so many
 * degrees of the middle, the tip a little up. Her other hand is on the handle where there is room for it, and below the picture where there is none. Only what is
 * drawn in this view: what is hit has been asked before. */
TUNED float WIDE = 1.0f, WIDE_HAND = 25.0f, WIDE_TIP = 58.0f, WIDE_UP = 10.0f, WIDE_ENDS = 26.0f, WIDE_NEAR = 38.0f, WIDE_FAR = 54.0f, WIDE_SHORT = 30.0f, WIDE_LOW = 0.34f, WIDE_HIGH = 0.10f, WIDE_BENDS = 55.0f, WIDE_COMES = 0.2f;      /* how much of that; degrees; degrees the tip is up, and so many more at both ends; cm at least and at most; degrees up for what is short and would lie behind her sleeve; the hand below the middle, in shares of how far away it is; degrees a wrist bends at most; per step */
struct
{
    float    much = 0.0f;                       /* 0..1 */
    int      frame = -10;
    bool     both = false;
    V        wrist[2];                          /* as she sees them */
    V        out[2];                            /* which way her forearms go there */
    bones::R turn[2];                           /* of her hands around their wrists, in the world */
} s_wide;

static void wides(const float *nodes, const float *world, const float *undone, float up)
{
    constexpr bones::V GRIP = { 6.5f, 1.7f, 0.0f }, GRIP_UP = { 0.10f, 0.05f, -0.99f };         /* see acts.cpp */
    constexpr float    APART = 7.5f, END = 3.0f;
    const MagLifePC   &pc = g_magSystem.m_scene.m_pc;
    const bool         on_ = WIDE > 0.0f && s_held.has && !s_noBody && pc.m_state == 10 && pc.m_atk_combo == 2 && (pc.m_weapon_type == LONG || pc.m_weapon_type == KNIFE) && !blows::shoves() && !fists::kicks();
    if (s_wide.frame != gameStep())
        s_wide.much = std::clamp((s_wide.frame == gameStep() - 1 ? s_wide.much : 0.0f) + (on_ ? WIDE_COMES : -WIDE_COMES), 0.0f, 1.0f);
    s_wide.frame = gameStep();
    if (!s_held.has || s_noBody)
        s_wide.much = 0.0f;
    if (s_wide.much <= 0.0f)
        return;
    const auto point = [](bones::V p) { float q[3]; through(&p.x, s_armsNow, q); seen(q, q); return bones::V{ q[0], q[1], q[2] }; };
    const auto way = [&](bones::V a) { return bones::whole(point(a) - point({ 0.0f, 0.0f, 0.0f })); };
    const auto real = [&](bones::V a) { const V o = outward({ a.x, a.y, a.z }); float p[3], q[3]; const float none[3] = {}; through(&o.x, undone, p); through(none, undone, q); return bones::whole({ p[0] - q[0], p[1] - q[1], p[2] - q[2] }); };
    const auto soft = [](float a, float most) { most *= PI / 180.0f; return most * std::tanh(a / most); };
    const bones::V palm = point(s_held.palm), tip = way(s_held.tip), hand = { s_handNow[0], s_handNow[1], s_handNow[2] };

    const float round = soft(std::atan2(palm.x, palm.z), WIDE_HAND), far = std::clamp(std::hypot(palm.x, palm.z), WIDE_NEAR, WIDE_FAR), ahead = far * std::cos(round);
    const bones::V to = { far * std::sin(round), std::clamp(palm.y, WIDE_HIGH * ahead, WIDE_LOW * ahead), ahead };
    const float side = soft(std::atan2(tip.x, tip.z), WIDE_TIP), rises = (WIDE_UP + (WIDE_SHORT - WIDE_UP) * std::clamp((62.0f - s_held.out) / 24.0f, 0.0f, 1.0f) + WIDE_ENDS * std::fabs(side) / (WIDE_TIP * PI / 180.0f)) * PI / 180.0f + soft(std::asin(std::clamp(-tip.y, -1.0f, 1.0f)), 12.0f);
    const bones::V points = { std::sin(side) * std::cos(rises), -std::sin(rises), std::cos(side) * std::cos(rises) };
    s_wide.out[0] = whole({ -0.75f, -0.50f, 0.50f });
    s_wide.out[1] = whole({ 0.65f, -0.70f, 0.30f });
    float right_[16];
    times(nodes + s_wrist[0] * 16, world, right_);
    /* No wrist bends further than it can: her hand turns round the handle, as little as it takes. */
    const bones::V tip_ = real(points);
    const auto     rolled = [&](const bones::R &turned_, bones::V fingers, int side) {
        const bones::V f = bones::by(bones::whole(fingers), turned_), arm = real({ s_wide.out[side].x, s_wide.out[side].y, s_wide.out[side].z });
        const bones::V a = bones::beside(f, tip_), b = bones::beside(arm, tip_);
        const float    all = std::atan2(bones::dot(bones::cross(a, b), tip_), bones::dot(a, b)), can = std::cos(WIDE_BENDS * PI / 180.0f);
        float          from = 0.0f, to_ = 1.0f;
        if (bones::dot(f, arm) >= can)
            return turned_;
        for (int i = 0; i < 12; i++)
            (bones::dot(bones::by(f, bones::around(tip_, all * (from + to_) * 0.5f)), arm) < can ? from : to_) = (from + to_) * 0.5f;
        return bones::then(turned_, bones::around(tip_, all * to_));
    };
    const bones::R turn = rolled(bones::arc(s_held.tip, tip_), bones::V{ right_[0], right_[1], right_[2] }, 0);
    const auto     goes = [&](bones::V from) { const bones::V a = bones::by(from, turn); return way(a) * bones::length(a); };       /* the view neither stretches nor shrinks */
    const bones::V wrist = to - goes(s_held.palm - hand);
    s_wide.turn[0] = turn, s_wide.wrist[0] = { wrist.x, wrist.y, wrist.z };
    s_wide.both = pc.m_weapon_type == LONG;
    if (!s_wide.both)
    {
        s_wide.wrist[1] = { -26.0f, 40.0f, 14.0f }, s_wide.turn[1] = bones::NONE;
        return;
    }
    float left[16];
    times(nodes + s_wrist[1] * 16, world, left);
    const bones::R had = bones::upright(bones::R{ { left[0], left[1], left[2] }, { left[4], left[5], left[6] }, { left[8], left[9], left[10] } }), lies = bones::arc(bones::by(GRIP_UP, had), s_held.tip);
    const float    t = std::clamp(bones::dot(bones::V{ left[12], left[13], left[14] } + bones::by(GRIP, had) - s_held.palm, s_held.tip), -std::max(s_held.butt - END, APART), -APART);
    const bones::R left_ = rolled(bones::then(lies, bones::arc(s_held.tip, tip_)), had.x, 1);
    const auto     long_ = [&](bones::V a) { return way(a) * bones::length(a); };
    const bones::V there = to + points * t - long_(bones::by(GRIP, bones::then(had, left_)));
    s_wide.wrist[1] = { there.x, there.y, there.z }, s_wide.turn[1] = left_;
}

/* For tests: how much of what she holds is in the picture in a blow, whether her left arm lies over its middle, and how far her left palm is from the handle. */
static V     s_line[2][2];                      /* elbow and wrist, as she sees them */
static float s_shown, s_offHandle;
static int   s_steps, s_over;

static void watches(const float *nodes, const float *world)
{
    const bones::V hand = { s_handNow[0], s_handNow[1], s_handNow[2] }, turn = { s_wristNow[0], s_wristNow[1], s_wristNow[2] }, move = { s_moveNow[0], s_moveNow[1], s_moveNow[2] };
    const float    much = bones::length(turn);
    const auto     drawn = [&](bones::V p) { return hand + move + (much > 1.0e-4f ? bones::by(p - hand, bones::around(bones::whole(turn), much)) : p - hand); };
    const auto     sees = [](bones::V p) { float q[3]; through(&p.x, s_armsNow, q); seen(q, q); return V{ q[0], q[1], q[2] }; };
    constexpr int  PARTS = 20;
    int            in = 0, over = 0;
    for (int i = 0; i < PARTS; i++)
    {
        const V q = sees(drawn(s_held.palm + s_held.tip * (s_held.out * ((float)i + 0.5f) / (float)PARTS)));
        in += q.z > 4.0f && std::fabs(q.x) < q.z * 1.15f && std::fabs(q.y) < q.z * 0.65f;
        const V a = s_line[1][0] + (s_line[1][1] - s_line[1][0]) * ((s_wide.both && s_wide.much > 0.5f ? 1.0f : 1.4f) * (float)i / (float)PARTS);         /* and on to her knuckles, when they don't hold the handle */
        over += a.z > 4.0f && std::fabs(a.x) < a.z * 0.40f && std::fabs(a.y) < a.z * 0.30f;
    }
    s_shown += (float)in / (float)PARTS, s_over += over > 0, s_steps++;
    if (g_magSystem.m_scene.m_pc.m_weapon_type != LONG)
        return;
    float left[16];
    times(nodes + s_wrist[1] * 16, world, left);
    const bones::R had = bones::upright(bones::R{ { left[0], left[1], left[2] }, { left[4], left[5], left[6] }, { left[8], left[9], left[10] } });
    const bones::V grip = bones::V{ left[12], left[13], left[14] } + bones::by({ 6.5f, 1.7f, 0.0f }, had), from = drawn(s_held.palm), tip = bones::whole(drawn(s_held.palm + s_held.tip) - from);
    s_offHandle = std::max(s_offHandle, bones::length(grip - from - tip * bones::dot(grip - from, tip)));
}

float weaponSeen() { return s_steps > 0 ? 100.0f * s_shown / (float)s_steps : -1.0f; }
int   leftOver() { return s_over; }
float offHandle() { return s_offHandle; }

void hasBones(DogActor *her, float *nodes)
{
    const int count = (int)her->m_i3r_root->m_item.getChildren()[3].getNumChild();
    learn(her, count);
    s_nodes = nodes;
    const float *world = &her->m_matrix[0][0];
    s_apart = s_now.guard > 0.0f;
    s_noBody = false;
    if (s_neck < 0 || s_shoulder[0] < 0 || s_shoulder[1] < 0 || s_elbow[0] < 0 || s_elbow[1] < 0 || s_wrist[0] < 0 || s_wrist[1] < 0)
        return;

    std::copy_n(s_handNow, 3, s_handWas);
    std::copy_n(s_wristNow, 3, s_wristWas);
    std::copy_n(s_moveNow, 3, s_moveWas);
    std::fill_n(s_wristNow, 3, 0.0f);
    std::fill_n(s_moveNow, 3, 0.0f);
    through(nodes + s_wrist[0] * 16 + 12, world, s_handNow);
    if (s_frame - 1 != s_handAt && s_frame != s_handAt)         /* asked once more in the same step, for a picture while the game stands, all of it stands */
    {
        std::copy_n(s_handNow, 3, s_handWas);
        std::fill_n(s_wristWas, 3, 0.0f);
        std::fill_n(s_moveWas, 3, 0.0f);
    }
    s_handAt = s_frame;

    /* Her neck stays so far behind the eye that the lower edge of the picture doesn't reach it, not even when she looks at her feet;
     * and with her arms gone, the shoulders too. She bends forward as she runs, and so do these. */
    float       need = 0.0f, hole[3];
    const float ahead[2] = { std::sin(s_now.yaw), std::cos(s_now.yaw) };
    for (const int bone : { s_neck, s_shoulder[0], s_shoulder[1] })
    {
        float at[3];
        through(nodes + bone * 16 + 12, world, at);
        if (bone == s_neck)
            std::copy_n(at, 3, hole);
        else if (!s_apart)
            break;
        const float before = (at[0] - s_now.eye[0]) * ahead[0] + (at[2] - s_now.eye[2]) * ahead[1], below = at[1] - s_now.eye[1];
        need = std::max(need, before + 0.42f * std::max(below, 0.0f) + (bone == s_neck ? 9.0f : 8.0f));
    }
    need = std::min(need, 70.0f);
    s_backWas = s_frame - 1 == s_backAt ? s_backNow : need;
    s_backNow = s_frame - 1 == s_backAt ? s_backWas + (need - s_backWas) * (need > s_backWas ? 0.5f : 0.15f) : need;
    s_backAt = s_frame;
    hole[0] -= ahead[0] * s_backNow;
    hole[2] -= ahead[1] * s_backNow;
    float at[3];
    seen(hole, at);
    s_noBody = inPicture(at);           /* she lies, or is thrown about */
    if (s_noBody)
        s_apart = true;
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (s_log && s_apart)
        std::fprintf(stderr, "ror15arms %d guard %.2f own %.2f need %.0f back %.0f neck %.0f %.0f %.0f%s\n", gameStep(), s_now.guard, s_now.own, need, s_backNow, at[0], at[1], at[2], s_noBody ? " no body" : "");
    if (!s_apart)
    {
        s_liftWas = s_liftNow = s_pullWas = s_pullNow = s_dropWas = s_dropNow = s_wall = 0.0f;
        return;
    }

    swinging(her, nodes, world);
    s_wall = wallAhead();
    /* the shoulders: down behind the corners of the picture */
    float nowhere[2] = {}, bodyNow[16], undone[16], unworld[16];
    s_liftWas = s_liftNow;
    s_pullWas = s_pullNow;
    s_dropWas = s_dropNow;
    s_liftNow = s_pullNow = s_dropNow = 0.0f;
    places(1.0f, 1.0f, nowhere, s_now.eye, s_armsNow, bodyNow);
    fists::Place fist[2];
    const bool   mine[2] = { fists::sees(0, &fist[0]) && !s_noBody, fists::sees(1, &fist[1]) && !s_noBody };
    if (float he[3]; (mine[0] || mine[1]) && brawl::face(he))
    {
        seen(he, he);
        for (int side = 0; side < 2; side++)
            if (mine[side])
                brawl::aims(side, he, fist[side].at);
    }
    const float  own_ = std::clamp((s_now.guard - 0.4f) * 1.8f, 0.0f, 1.0f);
    if (const float up = std::clamp((s_now.guard - 0.8f) * 5.0f, 0.0f, 1.0f); up > 0.0f && !s_noBody && !mine[0])
    {
        float wrist[3];
        through(s_handNow, s_armsNow, wrist);
        seen(wrist, wrist);
        const float down = std::atan2(wrist[1], std::max(wrist[2], 1.0f));                  /* a block holds it above her eyes, a blow goes to her knees */
        const bool  gun = g_magSystem.m_scene.m_pc.m_weapon_type == GUN;
        static float s_lower = 7.0f;                        /* learned while it rests: a shot throws it up from there */
        static float s_height;
        if (gun)
        {
            if (up > 0.99f && std::fabs(wrist[1] - s_height) < 0.4f)
                s_lower += (std::clamp(GUN_LOW - wrist[1], 0.0f, 20.0f) - s_lower) * 0.12f;
            s_height = wrist[1];
            s_dropNow = up * s_lower;
        }
        s_liftNow = up * (down > LOW ? std::min(down - LOW, 0.75f) : down < HIGH ? std::max(down - HIGH, -0.9f) : 0.0f);
        places(1.0f, 1.0f, nowhere, s_now.eye, s_armsNow, bodyNow);
        {
            static std::map<int, float> s_evens;            /* each weapon has its own stance: how much further ahead it is held */
            static float                s_last[3];
            float                      &even = s_evens.try_emplace(g_gamMan.m_equipItem, gun ? 17.0f : 0.0f).first->second;
            through(s_handNow, s_armsNow, wrist);
            seen(wrist, wrist);
            if (up > 0.99f && std::hypot(wrist[0] - s_last[0], wrist[1] - s_last[1], wrist[2] - s_last[2]) < 0.7f)       /* it rests */
                even += (std::clamp(wrist[2] - (gun ? GUN_AHEAD : AHEAD), -8.0f, 26.0f) - even) * 0.12f;
            std::copy_n(wrist, 3, s_last);
            s_pullNow = up * (gun ? std::min(even, std::max(wrist[2] - GUN_NEAR, 0.0f)) : even);
        }
        places(1.0f, 1.0f, nowhere, s_now.eye, s_armsNow, bodyNow);
        float nearest = 1000.0f, more = 0.0f;
        for (int side = 0; side < 2; side++)
        {
            float hand[3], a[3], b[3], w[3];
            through(nodes + s_shoulder[side] * 16 + 12, world, a);
            through(nodes + s_elbow[side] * 16 + 12, world, b);
            through(nodes + s_wrist[side] * 16 + 12, world, w);
            through(w, s_armsNow, hand);
            seen(hand, hand);
            const float reach = 0.985f * (std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]) + std::hypot(w[0] - b[0], w[1] - b[1], w[2] - b[2]));
            const float across = 17.0f - (side == 0 ? hand[0] : -hand[0]), round = std::sqrt(std::max(reach * reach - across * across, 100.0f));
            nearest = std::min(nearest, hand[2]);
            more = std::max(more, up * std::clamp(((0.95f * hand[2] + 12.0f - hand[1]) / 1.379f - round) / 0.69f, 0.0f, 38.0f));
        }
        s_pullNow += std::min(more, std::max(nearest - 21.0f, 0.0f));
        places(1.0f, 1.0f, nowhere, s_now.eye, s_armsNow, bodyNow);
    }
    back(s_armsNow, undone);
    back(world, unworld);
    wides(nodes, world, undone, own_);
    const float much = s_noBody ? 1.0f : std::min(s_now.guard * 5.0f, 1.0f);
    bool        open = false;
    /* A knife's stance has her left hand at her mouth. Lifted into the picture like the other one it would lie before the knife: it stays low on the left, as with every other weapon */
    const float     low_ = g_magSystem.m_scene.m_pc.m_weapon_type == KNIFE ? 1.0f : 0.0f;
    static float    s_low;
    s_low = own_ <= 0.0f ? low_ : s_low + (low_ - s_low) * 0.3f;
    const V aside = V{ -14.0f, 19.0f, -6.0f } * (mine[1] || s_noBody ? 0.0f : s_low * own_);
    static V s_hinge[2];                            /* the axis her elbow bends around, in the upper arm: learned while it is bent */
    for (int side = 0; side < 2; side++)
    {
        const float out = side == 0 ? 1.0f : -1.0f;
        float      *upper = nodes + s_shoulder[side] * 16, *fore = nodes + s_elbow[side] * 16, arm[16], low[16], q[3][3], at[3];
        times(upper, world, arm);
        times(fore, world, low);
        through(nodes + s_wrist[side] * 16 + 12, world, at);
        const V real[3] = { of(arm + 12), of(low + 12), of(at) };
        /* The view turns her right hand and what it holds around that wrist. On a short handle her left hand lies close under it, and goes round with it */
        const float   grips = side == 1 && !mine[1] && !s_noBody ? acts::grips() : 0.0f;
        const bones::V turned_ = bones::V{ s_wristNow[0], s_wristNow[1], s_wristNow[2] };
        const bones::R rounds = grips > 0.0f && bones::length(turned_) > 1.0e-4f ? bones::around(bones::whole(turned_), bones::length(turned_) * grips) : bones::NONE;
        V             held = {};
        if (grips > 0.0f)
        {
            const bones::V from_ = bones::by({ at[0] - s_handNow[0], at[1] - s_handNow[1], at[2] - s_handNow[2] }, rounds);
            const float    p[3] = { s_handNow[0] + from_.x, s_handNow[1] + from_.y, s_handNow[2] + from_.z };
            float          there[3];
            through(p, s_armsNow, there);
            seen(there, there);
            held = of(there);
        }
        for (int k = 0; k < 3; k++)
        {
            const float p[3] = { real[k].x, real[k].y, real[k].z };
            through(p, s_armsNow, q[k]);
            seen(q[k], q[k]);
        }
        const V     was[3] = { of(q[0]), of(q[1]), of(q[2]) };
        V           wrist = mine[side] ? was[2] + (of(fist[side].at) - was[2]) * own_ : side == 1 ? (grips > 0.0f ? held : was[2] + aside) : was[2];
        const float wide = mine[side] ? 0.0f : bones::ease(s_wide.much) * own_;
        if (wide > 0.0f)
            wrist = wrist + (s_wide.wrist[side] - wrist) * wide;
        {
            const float p[3] = { wrist.x, wrist.y, wrist.z };
            float       there[3];
            unseen(p, there);
            fists::shown(side, there);
        }
        const float first = std::sqrt(dot(was[1] - was[0], was[1] - was[0])), second = std::sqrt(dot(was[2] - was[1], was[2] - was[1]));
        if (first < 1.0f || second < 1.0f)
            continue;

        /* her shoulder: outside of the picture, and no further from the hand than her arm is long */
        const float reach = 0.985f * (first + second);
        V           to = { out * std::max(was[0].x * out, 17.0f), std::max(was[0].y, 20.0f), std::min(was[0].z, 0.0f) };
        if (mine[side])                         /* low and behind her: so the arm comes flat into the picture */
            to = to + (V{ out * 18.0f, 27.0f, -11.0f } - to) * own_;
        const float round = std::sqrt(std::max(reach * reach - (to.x - wrist.x) * (to.x - wrist.x), 100.0f));
        for (int i = 0; i < 12; i++)
        {
            if (const float in = (0.95f * to.z + 12.0f - to.y) / (1.0f + 0.95f * 0.95f); in > 0.0f)
                to.y += in, to.z -= 0.95f * in;
            if (const float far = std::hypot(to.y - wrist.y, to.z - wrist.z); far > round)
                to.y = wrist.y + (to.y - wrist.y) * round / far, to.z = wrist.z + (to.z - wrist.z) * round / far;
        }
        if (const float near = std::sqrt(dot(to - wrist, to - wrist)); near < 15.0f && near > 1.0f)         /* no arm folds up entirely */
            to = wrist + (to - wrist) * (15.0f / near);
        V           shoulder = was[0] + (to - was[0]) * much, elbow;
        const V     own = whole(whole(was[2] - was[1]) * (1.0f - wide) + s_wide.out[side] * wide);
        if (mine[side])
        {   /* her elbow: down and a little outwards */
            const V     all = wrist - shoulder, way = whole(all), hung = beside(was[1] - was[0], whole(wrist - was[0])), down = beside({ out * 0.55f, 1.0f, -0.1f }, way);
            const V     pole = beside(hung + (down - hung) * much, way);
            const float far = std::min(std::sqrt(dot(all, all)), first + second - 0.05f), along = (first * first - second * second + far * far) / (2.0f * far);
            elbow = shoulder + way * along + pole * std::sqrt(std::max(first * first - along * along, 0.0f));
        }
        else
        {   /* The hand has its turn from her move, so the arm comes to it as near as it can to the way it does there, else her wrist is broken. What it can't do: her elbow
             * doesn't come up before her eyes, and it stays so near the lower edge of the picture that the shoulder can be outside. */
            const V     edge = whole(V{ 0.0f, 1.0f, -0.95f });
            const float elbow_down = g_magSystem.m_scene.m_pc.m_weapon_type == GUN ? GUN_ELBOW : 14.0f, outside = 12.0f / std::sqrt(1.0f + 0.95f * 0.95f);
            V           fore = own, upper;
            for (int i = 0; i < 6; i++)
            {
                fore = atMost(fore, { 0.0f, 1.0f, 0.0f }, (wrist.y - elbow_down) / second);
                fore = atMost(fore, edge, (dot(wrist, edge) - outside + 0.97f * first) / second);
            }
            elbow = wrist - fore * second;
            const bones::V as = bones::by(bones::whole({ was[0].x - was[1].x, was[0].y - was[1].y, was[0].z - was[1].z }), bones::arc({ own.x, own.y, own.z }, { fore.x, fore.y, fore.z }));
            upper = { as.x, as.y, as.z };
            for (int i = 0; i < 6; i++)
            {
                upper = atMost(upper, fore, 0.75f);         /* no arm folds up entirely */
                upper = atMost(upper, edge * -1.0f, (dot(elbow, edge) - outside) / first);
            }
            elbow = wrist - whole(own + (fore - own) * much) * second;
            shoulder = elbow + whole(whole(was[0] - was[1]) + (upper - whole(was[0] - was[1])) * much) * first;
        }

        const V places[3] = { shoulder, elbow, wrist };
        V       now[3];
        for (int k = 0; k < 3; k++)
        {
            const float p[3] = { places[k].x, places[k].y, places[k].z };
            unseen(p, at);
            through(at, undone, at);
            now[k] = of(at);
        }
        const V     a = whole(real[1] - real[0]), b = whole(real[2] - real[1]), bends = cross(a, b), axes[3] = { whole(of(arm)), whole(of(arm + 4)), whole(of(arm + 8)) };
        const float bent = std::sqrt(dot(bends, bends));
        if (bent > 0.35f)
            s_hinge[side] = whole(s_hinge[side] * 0.95f + V{ dot(bends, axes[0]), dot(bends, axes[1]), dot(bends, axes[2]) } * 0.05f);
        const V     knows = axes[0] * s_hinge[side].x + axes[1] * s_hinge[side].y + axes[2] * s_hinge[side].z;
        const float sure = std::clamp(bent / 0.35f, 0.0f, 1.0f);
        const V     hinge = whole(whole(bends) * sure + knows * (1.0f - sure)), after = cross(now[1] - now[0], now[2] - now[1]);
        const V     line = whole(now[2] - now[0]), side3 = beside(now[1] - now[0], line);
        const V     turns = dot(after, after) > 1.0f ? whole(after) : cross(side3, line);
        swing(arm, a, hinge, whole(now[1] - now[0]), turns, now[0]);
        const V     goes = whole(now[2] - now[1]), across_ = beside(hinge, b);
        const auto  carried = [&](V v) { const bones::V r = bones::by({ v.x, v.y, v.z }, bones::arc({ b.x, b.y, b.z }, { goes.x, goes.y, goes.z })); return V{ r.x, r.y, r.z }; };
        swing(low, b, hinge, goes, mine[side] ? turns : beside(carried(across_) * much + across_ * (1.0f - much), goes), now[1]);       /* no roll between her forearm and her hand but that of her move: her cuff would come through the sleeve */
        times(arm, unworld, upper);
        times(low, unworld, fore);
        if (mine[side])
            handTo(her, side, fist[side], own_, now[2], whole(wrist - elbow), undone, world, unworld, nodes);
        else
        {   /* her hand goes on from the arm: the left one as in her move, the right one, which shows how she holds her weapon, is left as it is where a wrist can do that. In a blow it stood at a right angle behind the sleeve */
            const float CAN = 25.0f * PI / 180.0f, MOST = (low_ > 0.0f ? 22.0f : 40.0f) * PI / 180.0f;         /* a stab goes away from her eyes: further bent, hand and knife would lie behind the sleeve */
            bones::Tree tree;
            tree.parent = s_parent;
            bones::M      *all = reinterpret_cast<bones::M *>(nodes);
            const auto     inside = [&](bones::V a) { const float p[3] = { a.x, a.y, a.z }; float to[3]; through(p, unworld, to); return bones::V{ to[0], to[1], to[2] }; };
            float          is[16];
            times(nodes + s_wrist[side] * 16, world, is);
            const bones::V from = { b.x, b.y, b.z }, onto = bones::whole({ now[2].x - now[1].x, now[2].y - now[1].y, now[2].z - now[1].z }), hand = bones::whole({ is[0], is[1], is[2] });
            const auto     apart = [](bones::V p, bones::V q) { return std::atan2(bones::length(bones::cross(p, q)), bones::dot(p, q)); };
            const float    far = apart(from, onto);
            const bones::R first_ = bones::arc(from, onto, side == 1 && g_magSystem.m_scene.m_pc.m_weapon_type != GUN ? 1.0f : std::max(far - CAN, 0.0f) / std::max(far, 0.001f));
            const float    bends_ = apart(bones::by(hand, first_), onto);
            bones::R       turns_ = bones::then(first_, bones::arc(bones::by(hand, first_), onto, much * std::max(bends_ - MOST, 0.0f) / std::max(bends_, 0.001f)));
            if (grips > 0.0f)
                turns_ = bones::mix(turns_, rounds, grips);
            if (wide > 0.0f && (side == 0 || s_wide.both))
                turns_ = bones::mix(turns_, s_wide.turn[side], wide);
            /* the same turn as axis times radians */
            const bones::V axis = { turns_.y.z - turns_.z.y, turns_.z.x - turns_.x.z, turns_.x.y - turns_.y.x };
            const float    much_ = std::atan2(bones::length(axis), turns_.x.x + turns_.y.y + turns_.z.z - 1.0f);
            const bones::V turn_ = bones::whole(axis) * much_;
            if (side == 0)
                s_wristNow[0] = turn_.x, s_wristNow[1] = turn_.y, s_wristNow[2] = turn_.z;
            if (side == 0 && wide > 0.0f)
                s_moveNow[0] = now[2].x - s_handNow[0], s_moveNow[1] = now[2].y - s_handNow[1], s_moveNow[2] = now[2].z - s_handNow[2];
            const bones::V at = all[s_wrist[side]].at(), zero = inside({ 0.0f, 0.0f, 0.0f });
            tree.moves(all, s_wrist[side], at, much_ < 1.0e-4f ? bones::NONE : bones::around(bones::whole(inside(turn_) - zero), much_), inside({ now[2].x, now[2].y, now[2].z }) - at);
        }
        if (side == 0)
        {   /* the edge of her sleeve and her hand, one above the other as she sees them */
            constexpr float CUFF = 8.0f, THICK = 5.5f;
            const V         edge = wrist + whole(elbow - wrist) * CUFF;
            s_cuff = (std::atan2(edge.y - THICK, std::max(edge.z, 1.0f)) - std::atan2(wrist.y, std::max(wrist.z, 1.0f))) * 180.0f / PI;
        }
        s_line[side][0] = elbow, s_line[side][1] = wrist;
        const float rim[3] = { shoulder.x, shoulder.y, shoulder.z };
        if (rim[2] > -2.0f && std::fabs(rim[0]) < rim[2] * 1.15f + 12.0f && std::fabs(rim[1]) < rim[2] * 0.7f + 10.0f)         /* the picture itself, wide window and rim of the sleeve included */
        {
            open = true;
            std::fprintf(stderr, "ror15open %d %s shoulder %.0f %.0f %.0f wrist %.0f %.0f %.0f reach %.0f guard %.2f lift %.2f pull %.0f\n", gameStep(), side == 0 ? "R" : "L", rim[0], rim[1], rim[2], wrist.x, wrist.y, wrist.z, reach, s_now.guard, s_liftNow, s_pullNow);
        }
        if (s_log)
            std::fprintf(stderr, "ror15arm %d %s shoulder %.0f %.0f %.0f elbow %.0f %.0f %.0f wrist %.0f %.0f %.0f long %.1f %.1f now %.1f %.1f\n", gameStep(), side == 0 ? "R" : "L", shoulder.x, shoulder.y, shoulder.z,
                         elbow.x, elbow.y, elbow.z, wrist.x, wrist.y, wrist.z, first, second, std::sqrt(dot(elbow - shoulder, elbow - shoulder)), std::sqrt(dot(wrist - elbow, wrist - elbow)));
    }
    s_open += open;
    if (g_magSystem.m_scene.m_pc.m_state == 10 && s_held.has && !mine[0])
        watches(nodes, world);
    float foot[3];
    if (const float much_ = fists::foot(foot); much_ > 0.0f && !s_noBody && std::min(*std::min_element(s_leg, s_leg + 4), *std::min_element(s_other, s_other + 4)) >= 0)
        lifts(nodes, world, unworld, bodyNow, foot, much_);
}

const char *parts(const float *nodes, unsigned count)
{
    return nodes != nullptr && nodes == s_nodes && s_parts.size() == count ? s_parts.data() : nullptr;
}

bool apart()
{
    return s_apart;
}

float cuff()
{
    return s_cuff;
}

bool noBody()
{
    return s_noBody;
}

void mark()
{
    s_open = 0;
    s_shown = s_offHandle = 0.0f, s_steps = s_over = 0;
    s_jolt = 0.0f;
}

int openEnds()
{
    return s_open;
}

float jolt()
{
    return s_jolt;
}
} // namespace ror15::eyes
