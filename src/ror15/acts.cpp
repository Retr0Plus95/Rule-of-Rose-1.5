/* Moves of her own (acts.h). A move is a plan: the way of her body step by step, and where each foot stands and when it goes. The pose is made
 * from that plan on top of the motion that is playing (standing, or the weapon up): hips first, then her trunk; the legs are bent so that each
 * foot is exactly where the plan has it, so a foot on the ground can't slide; arms, head and coat hang on springs and come late. The numbers of
 * each move stand together in tables of keys: at which step, how much. */
#include "ror15/acts.h"
#include "ror15/block.h"
#include "ror15/chain.h"
#include "ror15/feel.h"
#include "ror15/lockon.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "i3d/i3mpose.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "utl/utlgame.h"

namespace ror15::acts
{
namespace
{
constexpr float PI = 3.14159265f, GRAD = PI / 180.0f;

/* ---- a little geometry; y points down, a greater heading is further to the right ---- */
struct V
{
    float x, y, z;
};
V     operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
V     operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
V     operator*(V a, float b) { return { a.x * b, a.y * b, a.z * b }; }
float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V     cross(V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
float length(V a) { return std::sqrt(dot(a, a)); }
V     whole(V a) { const float l = length(a); return l > 1.0e-5f ? a * (1.0f / l) : V{ 0.0f, 0.0f, 0.0f }; }
V     mix(V a, V b, float t) { return a + (b - a) * t; }
V     ahead(float heading) { return { std::sin(heading), 0.0f, std::cos(heading) }; }
V     right(float heading) { return { std::cos(heading), 0.0f, -std::sin(heading) }; }
const V UP = { 0.0f, -1.0f, 0.0f }, DOWN = { 0.0f, 1.0f, 0.0f };

struct R                        /* a turn: where the three axes go */
{
    V x, y, z;
};
V by(V a, const R &r) { return r.x * a.x + r.y * a.y + r.z * a.z; }
R then(const R &a, const R &b) { return { by(a.x, b), by(a.y, b), by(a.z, b) }; }
const R NONE = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
R around(V n, float a)
{
    const float c = std::cos(a), s = std::sin(a);
    const auto  one = [&](V v) { return v * c + cross(n, v) * s + n * (dot(n, v) * (1.0f - c)); };
    return { one({ 1, 0, 0 }), one({ 0, 1, 0 }), one({ 0, 0, 1 }) };
}
float floorAt(V at, float near)          /* of the ground she walks on; GamMan::getFloorY is a flat one, made for the enemies */
{
    const float from[4] = { at.x, near - 45.0f, at.z, 1.0f }, down[4] = { 0.0f, 90.0f, 0.0f, 1.0f };
    MagSceneRayHit hit = {};
    hit.m_50 = -1;
    const float t = g_magSystem.m_scene.castRay(&hit, from, down, -1);
    return t >= 0.0f && t <= 1.0f ? from[1] + down[1] * t : near;
}

/* What pointed along a, with m across, points along b, with n across. */
R onto(V a, V m, V b, V n)
{
    a = whole(a), b = whole(b);
    m = whole(m - a * dot(a, m)), n = whole(n - b * dot(b, n));
    const V   p = cross(a, m), q = cross(b, n);
    const auto one = [&](V v) { return b * dot(v, a) + n * dot(v, m) + q * dot(v, p); };
    return { one({ 1, 0, 0 }), one({ 0, 1, 0 }), one({ 0, 0, 1 }) };
}
/* The shortest turn from a to b, or a part of it. */
R arc(V a, V b, float part = 1.0f)
{
    a = whole(a), b = whole(b);
    const V n = cross(a, b);
    if (length(n) < 1.0e-4f)
        return NONE;
    return around(whole(n), std::atan2(length(n), dot(a, b)) * part);
}

float wrap(float a) { return std::remainder(a, 2.0f * PI); }
float ease(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }

struct M                        /* a bone as the game has it: three axes and a place, a point goes through it as a row */
{
    float v[16];
    V     at() const { return { v[12], v[13], v[14] }; }
    void  put(V p) { v[12] = p.x, v[13] = p.y, v[14] = p.z; }
    R     turn() const { return { { v[0], v[1], v[2] }, { v[4], v[5], v[6] }, { v[8], v[9], v[10] } }; }
    void  turn(const R &r) { v[0] = r.x.x, v[1] = r.x.y, v[2] = r.x.z, v[4] = r.y.x, v[5] = r.y.y, v[6] = r.y.z, v[8] = r.z.x, v[9] = r.z.y, v[10] = r.z.z; }
};
M times(const M &a, const M &b)
{
    M out;
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++)
            out.v[i * 4 + k] = a.v[i * 4] * b.v[k] + a.v[i * 4 + 1] * b.v[4 + k] + a.v[i * 4 + 2] * b.v[8 + k] + a.v[i * 4 + 3] * b.v[12 + k];
    return out;
}
R upright(R r)                  /* its axes at right angles and one long again */
{
    r.x = whole(r.x);
    r.y = whole(r.y - r.x * dot(r.x, r.y));
    r.z = whole(r.z - r.x * dot(r.x, r.z) - r.y * dot(r.y, r.z));
    return r;
}
R mix(const R &a, const R &b, float t) { return upright({ mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t) }); }

/* ---- keys: at which step, how much; soft through every one of them, never beyond ---- */
struct Key
{
    float t, v;
};
template <std::size_t N> float at(const Key (&k)[N], float t)
{
    if (t <= k[0].t)
        return k[0].v;
    for (std::size_t i = 1; i < N; i++)
        if (t < k[i].t)
        {
            const auto steep = [&](std::size_t j) {
                if (j == 0 || j + 1 >= N)
                    return 0.0f;
                const float before = (k[j].v - k[j - 1].v) / (k[j].t - k[j - 1].t), after = (k[j + 1].v - k[j].v) / (k[j + 1].t - k[j].t);
                return before * after <= 0.0f ? 0.0f : 2.0f * before * after / (before + after);
            };
            const float d = k[i].t - k[i - 1].t, u = (t - k[i - 1].t) / d, a = steep(i - 1) * d, b = steep(i) * d;
            return (2 * u * u * u - 3 * u * u + 1) * k[i - 1].v + (u * u * u - 2 * u * u + u) * a + (3 * u * u - 2 * u * u * u) * k[i].v + (u * u * u - u * u) * b;
        }
    return k[N - 1].v;
}

/* ---- the moves ---- */

/* How her body is held in one step of a move. Degrees and cm. */
struct Held
{
    float low = 0;              /* her hips, down from where they are when she stands */
    float lean = 0, bend = 0;   /* all of her over the way she goes; her back on top of that */
    float twist = 0;            /* her hips turn into the way */
    float arms = 0;             /* how much the arms are these: */
    float swing[2] = {}, out[2] = {}, elbow[2] = {};       /* 0: on the side of the foot that goes first */
};

/* The step aside. The hips go first, so she leans the other way for a moment; then she is over the foot that landed. */
constexpr int   ASIDE_LASTS = 13;
constexpr float ASIDE_WAY[] = { 0.75f, 1.3f, 1.5f, 1.5f, 1.4f, 1.25f, 1.1f, 0.95f, 0.75f, 0.6f, 0.45f, 0.3f, 0.15f };
constexpr Key   ASIDE_LOW[] = { { 0, 0 }, { 2, 9 }, { 4, 14 }, { 6, 18 }, { 8, 14 }, { 11, 5 }, { 13, 0 } };
constexpr Key   ASIDE_LEAN[] = { { 0, 0 }, { 2, -9 }, { 4, -8 }, { 6, 2 }, { 8, 9 }, { 10, 5 }, { 13, 0 } };
constexpr Key   ASIDE_BEND[] = { { 0, 0 }, { 3, 10 }, { 6, 15 }, { 9, 9 }, { 13, 0 } };
constexpr Key   ASIDE_TWIST[] = { { 0, 0 }, { 3, 16 }, { 6, 12 }, { 10, 3 }, { 13, 0 } };
constexpr Key   ASIDE_ARMS[] = { { 0, 0 }, { 3, 0.75f }, { 9, 0.7f }, { 13, 0.1f } };
constexpr Key   ASIDE_FIRST[] = { { 0, 0 }, { 3, -14 }, { 6, 10 }, { 9, 24 }, { 13, 4 } }, ASIDE_SECOND[] = { { 0, 0 }, { 3, 26 }, { 6, 16 }, { 9, -8 }, { 13, 0 } };
constexpr Key   ASIDE_OUT[] = { { 0, 6 }, { 3, 18 }, { 6, 34 }, { 9, 24 }, { 13, 7 } }, ASIDE_ELBOW[] = { { 0, 24 }, { 3, 48 }, { 7, 52 }, { 13, 22 } };

/* Light feet (switch): the same way in the same time, but she goes over the ground in one low hop with both feet under her, instead of a stride as
 * wide as the whole way. A push, short in the air, the first foot down, the other one right beside it. */
constexpr float LIGHT_ON[2] = { 7.0f, 7.9f }, LIGHT_OFF = 0.6f;                      /* when the feet come down; when the second one leaves */
constexpr Key   LIGHT_LOW[] = { { 0, 0 }, { 1.5f, 7 }, { 4, 6 }, { 7, 12 }, { 8.5f, 12 }, { 11, 5 }, { 13, 0 } };
constexpr Key   LIGHT_TWIST[] = { { 0, 0 }, { 3, 26 }, { 7, 20 }, { 10, 6 }, { 13, 0 } };
constexpr int   TURNS_TO = 6;                                                           /* up to this step her way still follows the stick */
constexpr float TURNS_BY = 0.30f;                                                       /* radians in each of them */

/* The step back, away from the one she faces: a push off the front foot, one long low step, the weight onto the back foot, and up again. Her
 * guard stays up and her chest stays towards him: the hips leave first, so she leans to him while she goes. */
constexpr int   BACK_LASTS = 13;
constexpr float BACK_WAY[] = { 0.6f, 1.2f, 1.5f, 1.55f, 1.5f, 1.35f, 1.15f, 0.9f, 0.65f, 0.42f, 0.25f, 0.12f, 0.05f };
constexpr Key   BACK_LOW[] = { { 0, 0 }, { 2, 5 }, { 4, 8 }, { 6, 10 }, { 8, 15 }, { 10, 9 }, { 13, 0 } };
constexpr Key   BACK_LEAN[] = { { 0, 0 }, { 2, -6 }, { 4, -10 }, { 6, -9 }, { 8, -3 }, { 9.5f, 2 }, { 13, 0 } };
constexpr Key   BACK_BEND[] = { { 0, 0 }, { 3, 6 }, { 6, 9 }, { 8, 15 }, { 10, 9 }, { 13, 0 } };
/* with her hands down they come up before her for the moment */
constexpr Key   BACK_ARMS[] = { { 0, 0 }, { 3, 0.7f }, { 9, 0.75f }, { 13, 0.05f } };
constexpr Key   BACK_FIRST[] = { { 0, 0 }, { 3, 24 }, { 7, 40 }, { 13, 5 } }, BACK_SECOND[] = { { 0, 0 }, { 3, 36 }, { 7, 30 }, { 13, 5 } };
constexpr Key   BACK_OUT[] = { { 0, 6 }, { 4, 16 }, { 8, 24 }, { 13, 7 } }, BACK_ELBOW[] = { { 0, 24 }, { 3, 70 }, { 8, 78 }, { 13, 24 } };

/* The jump out of a run: one foot pushes, the other goes far ahead and lands, and she runs on. */
constexpr int RUNS_UP = 3, RUNS_DOWN = 16, RUNS_LASTS = 17;
constexpr Key RUNS_LOW[] = { { 0, 0 }, { 2, 8 }, { 3.4f, 2 }, { 5, -3 }, { 12, -1 }, { 16, 8 }, { 18, 13 } };
constexpr Key RUNS_LEAN[] = { { 0, 6 }, { 3, 11 }, { 8, 7 }, { 13, 9 }, { 17, 16 } };
constexpr Key RUNS_BEND[] = { { 0, 4 }, { 2, 10 }, { 5, 0 }, { 9, 4 }, { 14, 10 }, { 17, 12 } };
constexpr Key RUNS_TWIST[] = { { 0, 0 }, { 5, 9 }, { 11, 7 }, { 17, 0 } };
constexpr Key RUNS_ARMS[] = { { 0, 0 }, { 3, 0.9f }, { 12, 1 }, { 17, 0.6f } };
constexpr Key RUNS_FIRST[] = { { 0, 20 }, { 3, -10 }, { 7, -46 }, { 12, -34 }, { 17, -5 } }, RUNS_SECOND[] = { { 0, -10 }, { 3, 28 }, { 7, 66 }, { 12, 48 }, { 17, 14 } };
constexpr Key RUNS_OUT[] = { { 0, 8 }, { 4, 14 }, { 9, 32 }, { 14, 36 }, { 17, 18 } }, RUNS_ELBOW[] = { { 0, 70 }, { 6, 66 }, { 11, 48 }, { 17, 66 } };
/* in the air, over the time from up to down: how far a foot is before her hips, how far below them */
constexpr Key RUNS_AHEAD[] = { { 0, 28 }, { 0.3f, 50 }, { 0.7f, 50 }, { 1, 32 } }, RUNS_UNDER[] = { { 0, 60 }, { 0.3f, 56 }, { 0.7f, 70 }, { 1, 80 } };
constexpr Key RUNS_BEHIND[] = { { 0, -44 }, { 0.3f, -54 }, { 0.65f, -38 }, { 1, -12 } }, RUNS_TRAILS[] = { { 0, 74 }, { 0.3f, 56 }, { 0.65f, 48 }, { 1, 54 } };

/* The leap, for when there is no other way out: she gathers, throws herself off one foot, flies stretched, lands deep and stumbles on. */
constexpr int   LEAP_UP = 6, LEAP_DOWN = 22, LEAP_LASTS = 37;
constexpr Key   LEAP_LOW[] = { { 0, 0 }, { 2, 12 }, { 4, 25 }, { 6, 5 }, { 8, -4 }, { 18, -1 }, { 22, 12 }, { 25, 30 }, { 29, 21 }, { 33, 13 }, { 37, 4 } };
constexpr Key   LEAP_LEAN[] = { { 0, 0 }, { 2, 10 }, { 4, 16 }, { 7, 20 }, { 12, 24 }, { 19, 14 }, { 22, 14 }, { 26, 24 }, { 31, 20 }, { 37, 7 } };
constexpr Key   LEAP_BEND[] = { { 0, 0 }, { 4, 22 }, { 7, -8 }, { 12, -12 }, { 18, 6 }, { 23, 20 }, { 27, 24 }, { 32, 12 }, { 37, 3 } };
constexpr Key   LEAP_TWIST[] = { { 0, 0 }, { 4, -8 }, { 8, 14 }, { 16, 10 }, { 23, -6 }, { 29, 8 }, { 34, -5 }, { 37, 0 } };
constexpr Key   LEAP_ARMS[] = { { 0, 0 }, { 2, 0.8f }, { 4, 1 }, { 30, 1 }, { 37, 0.85f } };
constexpr Key   LEAP_FIRST[] = { { 0, 0 }, { 3, -48 }, { 9, 36 }, { 13, 18 }, { 18, -18 }, { 23, 44 }, { 28, 58 }, { 33, -10 }, { 37, -8 } };
constexpr Key   LEAP_SECOND[] = { { 0, 0 }, { 3, -52 }, { 9.5f, 98 }, { 14, 88 }, { 19, 60 }, { 23, 70 }, { 27, 22 }, { 32, 46 }, { 37, 14 } };
constexpr Key   LEAP_OUT[] = { { 0, 6 }, { 4, 22 }, { 8, 24 }, { 14, 52 }, { 20, 56 }, { 25, 40 }, { 30, 46 }, { 37, 12 } }, LEAP_ELBOW[] = { { 0, 24 }, { 4, 34 }, { 8, 22 }, { 15, 24 }, { 21, 40 }, { 26, 62 }, { 37, 58 } };
constexpr Key   LEAP_AHEAD[] = { { 0, 30 }, { 0.22f, 60 }, { 0.7f, 64 }, { 1, 40 } }, LEAP_UNDER[] = { { 0, 58 }, { 0.22f, 46 }, { 0.7f, 54 }, { 1, 70 } };
constexpr Key   LEAP_BEHIND[] = { { 0, -48 }, { 0.25f, -68 }, { 0.6f, -62 }, { 0.85f, -36 }, { 1, -18 } }, LEAP_TRAILS[] = { { 0, 66 }, { 0.25f, 44 }, { 0.6f, 40 }, { 0.85f, 50 }, { 1, 56 } };

/* The jump where she stands: both knees, up and a little ahead, both knees. */
constexpr int SPOT_UP = 6, SPOT_DOWN = 17, SPOT_LASTS = 26, SPOT_FREE = 21;
constexpr Key SPOT_LOW[] = { { 0, 0 }, { 2, 11 }, { 4, 23 }, { 5.4f, 8 }, { 6.6f, -4 }, { 14, 0 }, { 17, 6 }, { 19.5f, 21 }, { 22, 13 }, { 26, 0 } };
constexpr Key SPOT_LEAN[] = { { 0, 0 }, { 4, 9 }, { 7, 3 }, { 12, 2 }, { 17, 4 }, { 20, 7 }, { 26, 0 } };
constexpr Key SPOT_BEND[] = { { 0, 0 }, { 4, 25 }, { 7, -6 }, { 12, 6 }, { 17, 10 }, { 20, 22 }, { 23, 9 }, { 26, 0 } };
constexpr Key SPOT_ARMS[] = { { 0, 0 }, { 2, 0.8f }, { 4, 1 }, { 20, 0.9f }, { 26, 0 } };
constexpr Key SPOT_SWING[] = { { 0, 0 }, { 3, -44 }, { 9, 52 }, { 12.5f, 44 }, { 17, 18 }, { 20, 8 }, { 26, 0 } };
constexpr Key SPOT_OUT[] = { { 0, 6 }, { 4, 16 }, { 8, 20 }, { 13, 40 }, { 17, 38 }, { 20, 22 }, { 26, 7 } }, SPOT_ELBOW[] = { { 0, 22 }, { 4, 20 }, { 8, 56 }, { 13, 44 }, { 18, 34 }, { 21, 46 }, { 26, 22 } };
constexpr Key SPOT_AHEAD[] = { { 0, -9 }, { 0.4f, -4 }, { 0.75f, 8 }, { 1, 7 } }, SPOT_UNDER[] = { { 0, 85 }, { 0.5f, 70 }, { 0.75f, 70 }, { 1, 80 } };

constexpr float PACE = 2.53f;   /* cm a step, with the weapon up: what the walks of 2006 make on the whole, in all eight ways */

/* ---- the plan ---- */
constexpr int MOST = 48;

bool own()                      /* the switch, and what it stands on */
{
    const Feel &f = feel();
    return f.light_feet != 0.0f && f.own_moves != 0.0f && f.feet_stand != 0.0f;
}

struct Swing                    /* a foot goes from one place to the next */
{
    float off, on;
    V     to;                   /* the ankle, on the ground there */
    float heading;
    float high;                 /* over the ground on the way, cm */
    bool  flies;                /* on the way it is where the tables of the move have it, seen from her hips */
};
struct Foot
{
    V     at;                   /* the ankle, where it stands or left from */
    V     ball;
    R     turn;                 /* as it stood there */
    Swing goes[6];
    int   count = 0, now = -1;  /* the one it is in, or was in last */
    bool  down = true;
};

bool   s_on;
Kind   s_kind;
int    s_t, s_lasts;
bool   s_back;                  /* the step goes away from where she looks */
bool   s_stance, s_goes;        /* the weapon is up; she runs on at the end of it */
bool   s_light, s_whole;        /* with light feet; with all her strength: not without breath */
V      s_rootAt;                /* where it began */
float  s_stickAt = 10.0f;       /* where the stick pointed then, less what her way has turned since; 10: nowhere */
int    s_first;                 /* the foot that goes first: 0 right, 1 left */
float  s_strong, s_to, s_high;
int    s_state;
V      s_way[MOST + 1];
float  s_heading[MOST + 1];
V      s_slip;                  /* where she really is, beside the plan */
Foot   s_foot[2];
int    s_after;                 /* steps since the end, until everything is the game's again */
bool   s_carries;               /* a blow has taken over: her weight stays behind it until it has counted. Only her feet are on the ground at once */
constexpr int AFTER = 6, LONGEST = 18;
bool   s_holds[2];              /* afterwards: this foot still stands where the move put it, until the run itself lifts it */
int    s_freed[2];              /* steps since */
V      s_ownWas[2];             /* where the motion had it, and how far that went in this step */
float  s_ownWent[2];
int    s_closes;                /* she stops: this foot closes up first */

/* what was drawn in the last step */
struct Shown
{
    V   hips, ankle[2], ball[2];
    R   turn[2];
    V   arm[2][2];                  /* which way her upper arms and forearms pointed: to her right, down, ahead */
    int frame = -10;
} s_shown;
float s_ankle = 6.5f;           /* over the ground when she stands */
V     s_was, s_went;            /* where she was a step ago, and how far she has gone in it */
V     s_fix, s_fixFoot[2];
R     s_fixTurn[2];
Held  s_last;

/* how her feet stand while a motion waits */
struct Rest
{
    int  motion = -1;
    V    foot[2];               /* to the right, 0, ahead */
    R    turn[2];               /* seen from her */
};

/* ---- her bones ---- */
const I3rRoot   *s_root;
std::vector<int> s_parent;
int              s_hip, s_pelvis, s_spine, s_chest, s_neck, s_upper[2], s_fore[2], s_hand[2], s_thigh[2], s_calf[2], s_ankleNode[2], s_toe[2], s_coat[6];
bool             s_knows;

void learn(DogActor *she)
{
    if (s_root == she->m_i3r_root)
        return;
    s_root = she->m_i3r_root;
    const I3rItem &nodes = s_root->m_item.getChildren()[3];
    s_parent.assign(nodes.getNumChild(), -1);
    for (std::size_t i = 0; i < s_parent.size(); i++)
        s_parent[i] = ((const I3rNodeData *)nodes.getChildren()[i].getData())->m_parent;
    const auto node = [&](const char *name) { return she->getNodeIndexByName(name); };
    s_hip = node("Bip01"), s_pelvis = node("Bip01 Pelvis"), s_spine = node("Bip01 Spine"), s_chest = node("Bip01 Spine1"), s_neck = node("Bip01 Neck");
    s_knows = s_hip >= 0 && s_pelvis >= 0 && s_spine >= 0 && s_chest >= 0 && s_neck >= 0;
    for (int side = 0; side < 2; side++)
    {
        const std::string a = side == 0 ? "Bip01 R " : "Bip01 L ";
        s_upper[side] = node((a + "UpperArm").c_str()), s_fore[side] = node((a + "Forearm").c_str()), s_hand[side] = node((a + "Hand").c_str());
        s_thigh[side] = node((a + "Thigh").c_str()), s_calf[side] = node((a + "Calf").c_str()), s_ankleNode[side] = node((a + "Foot").c_str()), s_toe[side] = node((a + "Toe0").c_str());
        s_knows = s_knows && s_upper[side] >= 0 && s_fore[side] >= 0 && s_hand[side] >= 0 && s_thigh[side] >= 0 && s_calf[side] >= 0 && s_ankleNode[side] >= 0 && s_toe[side] >= 0;
    }
    static const char *const COAT[6] = { "b_sk_fr1", "b_sk_fl1", "b_sk_br1", "b_sk_bl1", "b_sk_sr1", "b_sk_sl1" };
    for (int i = 0; i < 6; i++)
        s_coat[i] = node(COAT[i]);
}

bool under(int node, int top)
{
    while (node > top)
        node = s_parent[(std::size_t)node];
    return node == top;
}

/* All that hangs on a bone turns around a point, and moves. */
void moves(std::vector<M> &bones, int top, V around, const R &r, V shift = { 0, 0, 0 })
{
    for (std::size_t i = (std::size_t)top; i < bones.size(); i++)
        if (under((int)i, top))
        {
            bones[i].turn(then(bones[i].turn(), r));
            bones[i].put(around + by(bones[i].at() - around, r) + shift);
        }
}

/* The pose of a motion at a moment, seen from her: her bones, without anything of what is going on. */
bool pose(DogActor *she, int motion, float seconds, std::vector<M> &out)
{
    if (motion < 0 || motion >= she->m_max_motion || she->m_motion_data[motion].m_i3m_root == nullptr || she->m_mat_local == nullptr)
        return false;
    DogMotionBlend one = she->m_motion;
    one.m_no = motion;
    one.m_frame = seconds;
    for (DogMotionBlendEntry &entry : one.m_blend)
        entry.m_no = -1;
    static std::vector<unsigned char> s_pose;
    s_pose.assign((std::size_t)she->m_num_posture_node * sizeof(I3mPose) + 64, 0);
    one.getPose(s_pose.data());
    out.resize(s_parent.size());
    std::memcpy(out.data(), she->m_mat_local, out.size() * sizeof(M));
    i3mPoseToMatrices(s_pose.data(), reinterpret_cast<sceVu0FMATRIX *>(out.data()), she->m_assign_tbl);
    for (std::size_t i = 0; i < out.size(); i++)
        if (s_parent[i] >= 0)
            out[i] = times(out[i], out[(std::size_t)s_parent[i]]);
    return true;
}

const Rest &rests(DogActor *she, int motion)
{
    static Rest s_known[6];
    static int  s_next;
    for (const Rest &one : s_known)
        if (one.motion == motion)
            return one;
    Rest &one = s_known[s_next++ % 6];
    one = {};
    std::vector<M> bones;
    if (pose(she, motion, 0.0f, bones))
    {
        one.motion = motion;
        for (int side = 0; side < 2; side++)
        {
            const V foot = bones[(std::size_t)s_ankleNode[side]].at();
            one.foot[side] = { foot.x, 0.0f, foot.z };
            one.turn[side] = upright(bones[(std::size_t)s_ankleNode[side]].turn());
        }
    }
    return one;
}

/* Where a foot stands when she stands there, looking that way. */
V stands(const Rest &rest, int side, V place, float heading, float ground)
{
    const V at = place + right(heading) * rest.foot[side].x + ahead(heading) * rest.foot[side].z;
    return { at.x, ground - s_ankle, at.z };
}
R footed(const Rest &rest, int side, float heading)
{
    return then(rest.turn[side], around(DOWN, heading));
}

void adds(int side, float off, float on, V to, float heading, float high, bool flies = false)
{
    Foot &foot = s_foot[side];
    if (foot.count < (int)std::size(foot.goes))
        foot.goes[foot.count++] = { off, on, to, heading, high, flies };
}

/* The motion she rests in while a move has her. */
int restMotion(DogActor *she)
{
    return she->m_motion.getNo();
}

/* How far she gets that way before something stands in it, as a part of the plan. */
float room(MagLifePC *pc, const V *way, int steps, bool flies)
{
    float at[4] = { pc->m_actor->m_trans[0], pc->m_actor->m_trans[1], pc->m_actor->m_trans[2], 1.0f };
    float whole_ = 0.0f, good = 0.0f;
    for (int i = 1; i <= steps; i++)
        whole_ += length(way[i] - way[i - 1]);
    for (int i = 1; i <= steps; i++)
    {
        const V     d = way[i] - way[i - 1];
        const float step[4] = { d.x, 0.0f, d.z, 1.0f };
        if (length(d) < 0.05f)
            continue;
        if (pc->sweepMove(pc->m_sweep_range, pc->m_sweep_radius, at, step, nullptr) >= 0.0f)
            break;
        at[0] += d.x;
        at[2] += d.z;
        good += length(d);
        if (flies && i == steps && freeSteps(at) < 4)
            return 0.0f;
    }
    return whole_ > 0.0f ? good / whole_ : 1.0f;
}

/* Her way, step by step. */
void draws(Kind kind, float to, float strong, V carries, const float *foe)
{
    s_way[0] = { 0, 0, 0 };
    for (int i = 1; i <= MOST; i++)
    {
        const float t = (float)i;
        float       cm = 0.0f;
        switch (kind)
        {
        case ASIDE:
        {
            static_assert(std::size(ASIDE_WAY) == ASIDE_LASTS && std::size(BACK_WAY) == BACK_LASTS && ASIDE_LASTS == BACK_LASTS);
            const float *share = s_back ? BACK_WAY : ASIDE_WAY;
            float        sum = 0.0f;
            for (int k = 0; k < ASIDE_LASTS; k++)
                sum += share[k];
            cm = i <= ASIDE_LASTS ? (s_back ? chain::BACK_FAR : chain::STEP_FAR) * strong * share[i - 1] / sum : 0.0f;
            break;
        }
        case RUNS:
            cm = (i <= RUNS_DOWN + 1 ? std::clamp(length(carries) * chain::JUMP_PACE, 9.5f, 14.5f) : 9.0f) * strong;
            break;
        case LEAP:
        {
            static constexpr Key RUNS_IN[] = { { 0, 3 }, { 3, 8 }, { 5, 13 }, { 7, 17 }, { 22, 16.5f }, { 24, 13 }, { 28, 11 }, { 33, 9.5f }, { 37, 8.7f } };
            static constexpr Key STANDS[] = { { 0, 0.5f }, { 3, 4 }, { 5, 9 }, { 7, 17 }, { 22, 16.5f }, { 24, 13 }, { 28, 11 }, { 33, 9.5f }, { 37, 8.7f } };
            static const float all = [] {
                float sum = 0.0f;
                for (int k = 1; k <= LEAP_LASTS; k++)
                    sum += at(RUNS_IN, (float)k);
                return sum;
            }();
            cm = (length(carries) < 5.0f ? at(STANDS, t) : at(RUNS_IN, t)) * strong * chain::LEAP_FAR / all;
            break;
        }
        case SPOT:
        {
            static constexpr Key PACE[] = { { 0, 0 }, { 4, 0.8f }, { 6, 4 }, { 8, 4.6f }, { 16, 4.2f }, { 18, 1.6f }, { 21, 0 } };
            cm = at(PACE, t);
            break;
        }
        }
        float way = to;
        if (foe != nullptr)                                 /* to the side of the one she faces: round him */
        {
            const V     from = { foe[0] - s_way[i - 1].x, 0.0f, foe[2] - s_way[i - 1].z };
            const float his = std::atan2(from.x, from.z), side = wrap(to - std::atan2(foe[0], foe[2]));
            if (std::fabs(std::fabs(side) - PI / 2.0f) < 0.6f)
                way = his + side;
        }
        V d = ahead(way) * cm;
        if (kind != SPOT && kind != RUNS)                   /* what she had goes on for a moment, whichever way she pushes off */
            d = d + carries * std::pow(0.5f, t) * (kind == LEAP ? 0.7f : 0.45f);
        s_way[i] = s_way[i - 1] + d;
    }
}

int upAt()
{
    return s_kind == RUNS ? RUNS_UP : s_kind == LEAP ? LEAP_UP : s_kind == SPOT ? SPOT_UP : MOST;
}
int downAt()
{
    return s_kind == RUNS ? RUNS_DOWN : s_kind == LEAP ? LEAP_DOWN : s_kind == SPOT ? SPOT_DOWN : 0;
}

V place(int step)               /* of the plan, in the world */
{
    const float *she = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    return V{ she[0], 0.0f, she[2] } + s_way[std::min(step, MOST)] - s_way[s_t];
}

bool isEnemy(unsigned oid)
{
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && emy->GetOid() == oid)
            return true;
    return false;
}

/* Into the run, with the foot that stands on the ground where the run has it standing. */
void runsOn(MagLifePC *pc, float part)
{
    DogActor *she = pc->m_actor;
    moves::keeps(pc, part);
    pc->changeState(pc->m_move_level == 2 ? 3 : 2, 0, 0);
    const char *name = she->getMotionName(she->m_motion.getNo());
    if (pc->m_state == 3 && name != nullptr && std::strstr(name, "run__") == nullptr)
    {
        pc->changeMotion(1.0f / 60.0f * pc->getHealthMotionStep(), "run__x", 0x45, nullptr, 4);
        name = she->getMotionName(she->m_motion.getNo());
    }
    if (name == nullptr || (std::strstr(name, "run__") == nullptr && std::strstr(name, "walk__") == nullptr))
        return;
    if (she->isBlendIn() && she->m_interpolation > 5)
        she->m_interpolation = 5;
    const int   foot = s_foot[0].down && s_foot[1].down ? 1 - s_first : s_foot[s_first].down ? s_first : 1 - s_first;
    const float heading = she->m_rotate[1], long_ = she->getMotionLength(she->m_motion.getNo());
    const V     root = { she->m_trans[0], 0.0f, she->m_trans[2] };
    const float stood = dot(s_shown.ankle[foot] - root, ahead(heading));
    std::vector<M> bones;
    float          best = 1.0e9f, when = 0.0f, was = 0.0f;
    constexpr int  LOOKS = 26;
    for (int i = -1; i < LOOKS; i++)
    {
        const float t = std::fmod((float)(i + LOOKS) / (float)LOOKS, 1.0f) * long_;
        if (!pose(she, she->m_motion.getNo(), t, bones))
            return;
        const V now = bones[(std::size_t)s_ankleNode[foot]].at(), other = bones[(std::size_t)s_ankleNode[1 - foot]].at();
        if (i >= 0 && now.z < was && now.y > other.y - 2.0f)            /* it stands, the other one is in the air */
            if (const float off = std::fabs(now.z - stood); off < best)
                best = off, when = t;
        was = now.z;
    }
    if (best < 1.0e8f)
        she->setMotionTime(when);
}
} // namespace

float stride(DogActor *she, int motion)
{
    learn(she);
    std::vector<M> bones;
    const float    all = she->getMotionLength(motion);
    float          best = 1.0e9f, when = 0.0f;
    if (!s_knows || she->m_mat_model == nullptr)
        return 0.0f;
    M now[2];
    for (int side = 0; side < 2; side++)
        std::memcpy(&now[side], she->m_mat_model[s_ankleNode[side]], sizeof(M));
    for (int i = 0; i < 24; i++)
    {
        const float t = all * (float)i / 24.0f;
        if (!pose(she, motion, t, bones))
            return 0.0f;
        float off = 0.0f;
        for (int side = 0; side < 2; side++)
        {
            const V d = bones[(std::size_t)s_ankleNode[side]].at() - now[side].at();
            off += dot(d, d);
        }
        if (off < best)
            best = off, when = t;
    }
    return when;
}

float ground(float x, float z, float near)
{
    return floorAt({ x, 0.0f, z }, near);
}

bool start(MagLifePC *pc, Kind kind, float to, float strong, bool stance)
{
    DogActor *she = pc->m_actor;
    learn(she);
    if (feel().own_moves == 0.0f || !s_knows || s_shown.frame < gameStep() - 2)
        return false;
    const V     root = { she->m_trans[0], 0.0f, she->m_trans[2] };
    const float ground = she->m_trans[1], was = she->m_rotate[1];
    static V    s_before;
    V           carries = s_before = root - V{ she->m_trans[0], 0.0f, she->m_trans[2] };
    const float *pace = moves::pace();
    carries = { pace[0], 0.0f, pace[1] };
    float      foe[4];
    const bool round_ = kind == ASIDE && stance && lockon::at(foe);
    if (round_)
        foe[0] -= root.x, foe[2] -= root.z;

    /* a way that is free: the one she wants, or one a little beside it */
    s_t = 0;
    float     free = 0.0f, best = -1.0f, chosen = to;
    const int far = kind == ASIDE ? ASIDE_LASTS - 3 : kind == LEAP ? LEAP_DOWN + 2 : kind == RUNS ? RUNS_DOWN : SPOT_DOWN;
    const Kind was_ = s_kind;
    s_kind = kind;
    s_back = kind == ASIDE && std::fabs(wrap(to - was)) > 2.2f;
    const bool passes_ = kind == LEAP;
    const bool on_ = s_on;
    s_on = passes_;                                         /* the sweep asks whether she may go through somebody */
    s_t = passes_ ? LEAP_UP + 1 : 0;
    for (const float beside : { 0.0f, 0.35f, -0.35f, 0.8f, -0.8f, 1.3f, -1.3f, 1.8f, -1.8f })            /* the last ones: round one who stands right before her */
    {
        if (beside != 0.0f && kind != ASIDE)
            break;
        draws(kind, to + beside, strong, carries, round_ ? foe : nullptr);
        const float gets = room(pc, s_way, far, kind != ASIDE), worth = gets * (0.35f + 0.65f * std::cos(beside));
        if (worth > best + 0.05f)
            best = worth, free = gets, chosen = to + beside;
        if (gets > 0.99f)
            break;
    }
    s_on = on_;
    s_t = 0;
    if ((kind == RUNS || kind == LEAP) && free < 0.5f)      /* no place to land */
    {
        s_kind = was_;
        return false;
    }
    const float share = kind == SPOT ? (free < 0.99f ? 0.0f : 1.0f) : free < 0.99f ? std::max(free - 0.08f, 0.0f) : 1.0f;
    draws(kind, chosen, strong * share, carries * share, round_ ? foe : nullptr);
    s_to = wrap(chosen);
    s_strong = strong * std::max(share, 0.35f);
    s_stance = stance;
    s_goes = false;
    s_light = own() && kind == ASIDE;
    s_whole = strong > 0.7f;
    s_rootAt = root;
    s_stickAt = pc->m_stick_mag > 0.0f ? std::atan2(pc->m_stick_x, -pc->m_stick_y) : 10.0f;
    s_on = true;
    s_carries = false;
    s_after = 0;
    s_slip = { 0, 0, 0 };
    s_lasts = kind == ASIDE ? ASIDE_LASTS : kind == RUNS ? RUNS_LASTS : kind == LEAP ? LEAP_LASTS : SPOT_LASTS;
    s_high = kind == RUNS ? chain::JUMP_HIGH : kind == LEAP ? chain::LEAP_TALL * std::min(strong * 1.15f, 1.0f) : chain::SPOT_HIGH;
    moves::keeps(pc, 0.0f);
    s_state = stance ? 5 : 1;
    if (pc->m_state != s_state)
        pc->changeState(s_state, 0, 0);
    if (!stance)
        pc->changeMotion(1.0f / 60.0f, pc->m_health == 2 ? "w_wait" : "wait", 0, nullptr, 5);

    /* her feet as they are */
    for (int side = 0; side < 2; side++)
    {
        s_foot[side] = {};
        s_foot[side].at = s_shown.ankle[side];
        s_foot[side].ball = s_shown.ball[side];
        s_foot[side].turn = s_shown.turn[side];
        s_foot[side].down = ground - s_shown.ankle[side].y < s_ankle + 4.5f;
    }
    /* where she looks at the end */
    const bool turns = kind != ASIDE && kind != SPOT && !moves::freeEyes();
    for (int i = 0; i <= MOST; i++)
    {
        float now = was;
        if (round_)
            now = std::atan2(foe[0] - s_way[i].x, foe[2] - s_way[i].z);
        else if (turns)
            now = wrap(was + wrap(s_to - was) * ease((float)i / 5.0f));
        s_heading[i] = now;
    }
    const Rest &rest = rests(she, restMotion(she));
    const V     d = ahead(s_to);
    const float across = dot(d, right(was));
    const auto  along = [&](int side) { return dot(s_foot[side].at - root, d); };
    if (kind == ASIDE)
    {
        s_first = std::fabs(across) > 0.35f ? (across > 0.0f ? 0 : 1) : !s_foot[0].down ? 0 : !s_foot[1].down ? 1 : along(0) > along(1) ? 0 : 1;
        const int   other = 1 - s_first, end = ASIDE_LASTS;
        const float heading = s_heading[end];
        const V     there = root + s_way[end];
        if (s_light)
        {
            adds(s_first, 0.0f, LIGHT_ON[0], stands(rest, s_first, there, heading, ground), heading, 7.0f);
            adds(other, LIGHT_OFF, LIGHT_ON[1], stands(rest, other, there, heading, ground), heading, 7.0f);
        }
        else if (!s_foot[other].down)                            /* she was running: it has to stand first, to push */
            adds(other, 0.0f, 1.5f, stands(rest, other, root + s_way[1], heading, ground), was, 1.0f);
        if (s_light)
            ;
        else if (s_back)
        {
            adds(s_first, 0.0f, 6.5f, stands(rest, s_first, there, heading, ground), heading, 9.0f);
            adds(other, 3.6f, 10.8f, stands(rest, other, there, heading, ground), heading, 8.0f);
        }
        else
        {
            adds(s_first, 0.0f, 6.0f, stands(rest, s_first, there, heading, ground), heading, 9.0f);
            adds(other, 5.0f, 11.5f, stands(rest, other, there, heading, ground), heading, 11.0f);
        }
    }
    else if (kind == SPOT)
    {
        s_first = rest.foot[0].z > rest.foot[1].z ? 0 : 1;
        for (int side = 0; side < 2; side++)
            adds(side, (float)SPOT_UP - (side == s_first ? 0.0f : 0.5f), (float)SPOT_DOWN + (side == s_first ? 0.0f : 1.0f), stands(rest, side, root + s_way[SPOT_LASTS], was, ground), was, 0.0f, true);
    }
    else
    {
        const int up = upAt(), down = downAt();
        /* the foot she pushes with: the one that stands and is not too far behind her yet, or the one that comes down next */
        int push = s_foot[0].down && s_foot[1].down ? (along(0) > along(1) ? 1 : 0) : s_foot[0].down ? 0 : 1;
        if (kind == LEAP && length(carries) < 5.0f)         /* out of a stand: off the foot in front, the other one swings through */
            push = along(0) > along(1) ? 0 : 1;
        const V at_ = root + s_way[up];
        if (dot(s_foot[push].at - at_, d) < -52.0f || !s_foot[push].down)
        {
            if (kind == RUNS || s_foot[1 - push].down == false)
                push = s_foot[push].down ? 1 - push : push;
            const float on_ground = kind == LEAP ? 3.0f : 1.6f;
            const V     put = root + s_way[(int)on_ground] + d * (kind == LEAP ? 24.0f : 16.0f) + right(s_to) * (push == 0 ? 7.0f : -7.0f);
            adds(push, 0.0f, on_ground, { put.x, ground - s_ankle, put.z }, s_to, 5.0f);
        }
        s_first = 1 - push;
        const auto lands_ = [&](int side, int step, float before) {
            const V p = root + s_way[step] + d * before + right(s_to) * (side == 0 ? 6.5f : -6.5f);
            return V{ p.x, ground - s_ankle, p.z };
        };
        if (kind == RUNS)
        {
            adds(s_first, 0.0f, (float)down, lands_(s_first, down, 27.0f), s_to, 0.0f, true);
            adds(push, (float)up, (float)down + 9.0f, lands_(push, down + 9, 30.0f), s_to, 0.0f, true);
        }
        else
        {
            adds(s_first, s_foot[s_first].down ? 2.0f : 0.0f, (float)down, lands_(s_first, down, 37.0f), s_to, 0.0f, true);
            adds(push, (float)up, (float)down + 5.0f, lands_(push, down + 5, 26.0f), s_to, 0.0f, true);
            adds(s_first, (float)down + 4.5f, (float)down + 9.4f, lands_(s_first, down + 9, 27.0f), s_to, 14.0f);
            adds(push, (float)down + 8.2f, (float)down + 13.8f, lands_(push, down + 14, 24.0f), s_to, 16.0f);
        }
    }
    std::fprintf(stderr, "ror15act %d %s to %.2f, %.0f cm of %.0f%s, first %s\n", gameStep(), kind == ASIDE ? "step" : kind == LEAP ? "leap" : kind == RUNS ? "jump, running" : "jump, standing", s_to,
                 length(s_way[s_lasts]), 100.0f * free, stance ? ", weapon up" : "", s_first == 0 ? "right" : "left");
    return true;
}

/* The stick is read in every step of a step aside: at first her way still turns after it, and at the end she goes on that way. */
static void follows(MagLifePC *pc)
{
    if (s_kind != ASIDE || pc->m_stick_mag <= 0.0f)
        return;
    const float want = lockon::round(moves::stickHeading(pc)), now = std::atan2(pc->m_stick_x, -pc->m_stick_y);
    if (s_t <= 1 && s_stickAt > 9.0f && !s_back)
        s_stickAt = now;
    /* how far the stick itself has turned since the press: held still it changes nothing, whatever the view does, and round him the way bends by itself */
    const float off = s_stickAt > 9.0f ? wrap(want - s_to) : wrap(now - s_stickAt);
    if (s_stance && s_whole && s_t == ASIDE_LASTS - 5)      /* both feet are down: from here she walks */
    {
        s_lasts = ASIDE_LASTS - 4;
        const V d = s_way[s_t + 1] - s_way[s_t];
        if (const float cm = length(d); std::fabs(off) < 1.2f && cm < PACE)
            s_way[s_t + 1] = s_way[s_t] + ahead(want) * PACE;
        return;
    }
    if (s_t < 1 || s_t > TURNS_TO || std::fabs(off) < 0.02f || std::fabs(off) > 2.2f)          /* right back again: only when she has landed */
        return;
    static V    s_kept[MOST + 1];
    const float by_ = std::clamp(off, -TURNS_BY, TURNS_BY), before = room(pc, s_way + s_t, ASIDE_LASTS - 3 - s_t, false);
    std::copy_n(s_way, MOST + 1, s_kept);
    const R turns = around(DOWN, by_);
    for (int i = s_t + 1; i <= MOST; i++)
        s_way[i] = s_way[s_t] + by(s_kept[i] - s_kept[s_t], turns);
    if (room(pc, s_way + s_t, ASIDE_LASTS - 3 - s_t, false) < before - 0.05f)              /* a wall there: as it was */
    {
        std::copy_n(s_kept, MOST + 1, s_way);
        return;
    }
    s_to = wrap(s_to + by_);
    if (s_stickAt < 9.0f)
        s_stickAt = wrap(s_stickAt + by_);
    DogActor   *she = pc->m_actor;
    const Rest &rest = rests(she, restMotion(she));
    float       foe[4];
    if (s_stance && lockon::at(foe))
        for (int i = s_t + 1; i <= MOST; i++)
            s_heading[i] = std::atan2(foe[0] - s_rootAt.x - s_way[i].x, foe[2] - s_rootAt.z - s_way[i].z);
    for (int side = 0; side < 2; side++)
        if (Foot &foot = s_foot[side]; foot.count > 0 && !foot.down)
            foot.goes[foot.count - 1].to = stands(rest, side, s_rootAt + s_way[ASIDE_LASTS], s_heading[ASIDE_LASTS], she->m_trans[1]);
}

bool go(MagLifePC *pc)
{
    DogActor *she = pc->m_actor;
    if (!s_on)
        return false;
    if (pc->m_state != s_state && !(s_stance && pc->m_state == 6))              /* a hit, an event */
    {
        s_on = false;
        s_after = 1;
        return false;
    }
    if (s_light)
        follows(pc);
    /* aside with her hands down and the stick still held: she runs on that way */
    if (s_kind == ASIDE && !s_back && s_t == 4 && !s_stance && pc->m_stick_mag > 0.0f && !moves::freeEyes())
    {
        s_goes = true;
        const float was = she->m_rotate[1], off = wrap(s_to - was);
        for (int i = s_t; i <= MOST; i++)
            s_heading[i] = std::fabs(off) < 2.4f ? wrap(was + off * ease((float)(i - s_t) / 6.0f)) : was;
        const V back = s_way[s_t];
        for (int i = s_t + 1; i <= MOST; i++)               /* her pace doesn't end: it goes over into the run */
        {
            const V d = s_way[i] - s_way[i - 1];
            const float cm = std::max(length(d), std::min(7.6f * s_strong, 7.6f));
            (void)back;
            s_heading[i] = s_heading[i];
            static V s_new[MOST + 1];
            s_new[i] = ahead(s_to) * cm;
            if (i == MOST)
            {
                V p = s_way[s_t];
                for (int k = s_t + 1; k <= MOST; k++)
                    p = p + s_new[k], s_way[k] = p;
            }
        }
        const int  other = 1 - s_first;
        Foot      &foot = s_foot[other];
        s_lasts = 9;
        const V p = place(16) + ahead(s_to) * 24.0f + right(s_to) * (other == 0 ? 6.0f : -6.0f);
        if (s_light)                                        /* it is in the air already: from there */
            adds(other, 5.0f, 16.0f, { p.x, she->m_trans[1] - s_ankle, p.z }, s_to, 18.0f);
        else if (foot.count > 0)
            foot.goes[foot.count - 1] = { 5.0f, 16.0f, { p.x, she->m_trans[1] - s_ankle, p.z }, s_to, 24.0f, false };       /* a stride of the run: she is in it before it lands */
    }
    s_t++;
    const V     want = s_way[s_t] - s_way[s_t - 1];
    const V     from = { she->m_trans[0], 0.0f, she->m_trans[2] };
    const float move[4] = { want.x, 0.0f, want.z, 1.0f };
    if (length(want) > 0.01f)
        pc->moveBy(move, she->m_trans_ofs[1], 0.0f);
    s_slip = s_slip + (V{ she->m_trans[0], 0.0f, she->m_trans[2] } - from) - want;
    if (!moves::freeEyes() && !(s_stance && lockon::who() != 0))
    {
        const float turn = wrap(s_heading[s_t] - she->m_rotate[1]);
        if (std::fabs(turn) > 0.001f)
        {
            const float to = wrap(s_heading[s_t]);
            she->m_rotate[1] = to >= PI ? -PI : to;
            she->addBaseRotY(turn);
            she->m_dirty = 1;
        }
    }
    if (s_t < s_lasts && !(s_kind == SPOT && s_t >= SPOT_FREE && pc->m_stick_mag > 0.0f))
        return true;
    lands();
    return true;
}

void lands()
{
    if (!s_on)
        return;
    MagLifePC *pc = &g_magSystem.m_scene.m_pc;
    s_on = false;
    s_after = 1;
    if (s_kind == LEAP)
        moves::runsAt(0.85f, 0.85f);
    else
        moves::runsAt(s_kind == SPOT ? 0.6f : 0.85f, 2.0f);
    if (s_light && s_stance && s_whole && pc->m_stance != 0 && pc->m_stick_mag > 0.0f && s_t < ASIDE_LASTS)
        pc->changeState(6, 0, 0);                           /* on into walking, without a stand between */
    else if (!s_stance && pc->m_stick_mag > 0.0f)
        runsOn(pc, s_back ? 0.0f : s_kind == ASIDE ? chain::KEEPS_STEP : s_kind == SPOT ? 0.5f : 1.0f);
    else if (s_kind == RUNS || s_kind == LEAP)
        moves::keeps(pc, 0.6f);                             /* she needs a moment to stop */
}

void stops()
{
    if (!s_on || s_kind != ASIDE || !own())
        return;
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    s_carries = g_magSystem.m_scene.m_pc.m_state == 10;
    s_on = false;                                           /* in another room there is nothing left of where she was */
    s_after = she != nullptr && std::hypot(she->m_trans[0] - s_was.x, she->m_trans[2] - s_was.z) < 60.0f ? 1 : 0;
}

bool on()
{
    return s_on;
}

Kind kind()
{
    return s_kind;
}

int step()
{
    return s_t;
}

int length()
{
    return s_lasts;
}

bool frees()
{
    return s_on && s_kind == ASIDE && s_stance && s_t >= (int)chain::STEP_FREE;
}

bool airy()
{
    return s_on && s_kind != ASIDE && s_t > upAt() && s_t < downAt();
}

bool untouched()
{
    return s_on && s_kind == LEAP && s_t >= 3 && s_t <= LEAP_DOWN + 2;
}

bool passes(const float *from, const float *to, unsigned oid)
{
    /* GamMan::testPcHitAt names herself when it is a figure she would touch */
    if (oid != g_gamMan.m_pcPtr->m_oid && !isEnemy(oid))
        return false;
    if (s_on && s_kind == LEAP && s_t >= LEAP_UP - 2)
        return true;
    if (feel().own_moves == 0.0f)
        return false;
    /* she came down inside somebody: out of him she may always walk */
    float    near = 90.0f, soon = 0.0f;
    unsigned inside = 0;
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr)
        {
            float his[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
            utlGetObjPos(his, emy->GetOid());
            if (const float far = std::hypot(from[0] - his[0], from[2] - his[2]); far < near)
                near = far, soon = std::hypot(to[0] - his[0], to[2] - his[2]);
        }
    return soon > near + 0.01f && g_magSystem.m_scene.m_pc.testObjHit(from, &inside) != 0;
}

float lift()
{
    if (!airy())
        return 0.0f;
    const float u = (float)(s_t - upAt()) / (float)(downAt() - upAt());
    return s_high * 4.0f * u * (1.0f - u);
}

/* ---- the pose ---- */

namespace
{
Held held(float t)
{
    Held h;
    switch (s_kind)
    {
    case ASIDE:
        if (s_back)
        {
            h.low = at(BACK_LOW, t), h.lean = at(BACK_LEAN, t), h.bend = at(BACK_BEND, t), h.arms = at(BACK_ARMS, t);
            h.swing[0] = at(BACK_FIRST, t), h.swing[1] = at(BACK_SECOND, t), h.out[0] = h.out[1] = at(BACK_OUT, t), h.elbow[0] = h.elbow[1] = at(BACK_ELBOW, t);
            break;
        }
        h.low = at(ASIDE_LOW, t), h.lean = at(ASIDE_LEAN, t), h.bend = at(ASIDE_BEND, t), h.twist = at(ASIDE_TWIST, t), h.arms = at(ASIDE_ARMS, t);
        h.swing[0] = at(ASIDE_FIRST, t), h.swing[1] = at(ASIDE_SECOND, t), h.out[0] = h.out[1] = at(ASIDE_OUT, t), h.elbow[0] = h.elbow[1] = at(ASIDE_ELBOW, t);
        break;
    case RUNS:
        h.low = at(RUNS_LOW, t), h.lean = at(RUNS_LEAN, t), h.bend = at(RUNS_BEND, t), h.twist = at(RUNS_TWIST, t), h.arms = at(RUNS_ARMS, t);
        h.swing[0] = at(RUNS_FIRST, t), h.swing[1] = at(RUNS_SECOND, t), h.out[0] = h.out[1] = at(RUNS_OUT, t), h.elbow[0] = h.elbow[1] = at(RUNS_ELBOW, t);
        break;
    case LEAP:
        h.low = at(LEAP_LOW, t), h.lean = at(LEAP_LEAN, t), h.bend = at(LEAP_BEND, t), h.twist = at(LEAP_TWIST, t), h.arms = at(LEAP_ARMS, t);
        h.swing[0] = at(LEAP_FIRST, t), h.swing[1] = at(LEAP_SECOND, t), h.out[0] = h.out[1] = at(LEAP_OUT, t), h.elbow[0] = h.elbow[1] = at(LEAP_ELBOW, t);
        break;
    case SPOT:
        h.low = at(SPOT_LOW, t), h.lean = at(SPOT_LEAN, t), h.bend = at(SPOT_BEND, t), h.arms = at(SPOT_ARMS, t);
        h.swing[0] = h.swing[1] = at(SPOT_SWING, t), h.out[0] = h.out[1] = at(SPOT_OUT, t), h.elbow[0] = h.elbow[1] = at(SPOT_ELBOW, t);
        break;
    }
    if (s_light && s_kind == ASIDE)
    {
        h.low = at(LIGHT_LOW, t);
        h.twist = s_back ? 0.0f : at(LIGHT_TWIST, t);
    }
    if (s_kind == ASIDE)
        h.low *= 0.4f + 0.6f * std::min(s_strong, 1.0f);
    return h;
}

/* In the air: a foot seen from her hips. */
V airs(int side, float u)
{
    const bool first = side == s_first;
    float      on, low;
    if (s_kind == RUNS)
        on = first ? at(RUNS_AHEAD, u) : at(RUNS_BEHIND, u), low = first ? at(RUNS_UNDER, u) : at(RUNS_TRAILS, u);
    else if (s_kind == LEAP)
        on = first ? at(LEAP_AHEAD, u) : at(LEAP_BEHIND, u), low = first ? at(LEAP_UNDER, u) : at(LEAP_TRAILS, u);
    else
        on = at(SPOT_AHEAD, u) + (first ? 3.0f : -3.0f), low = at(SPOT_UNDER, u);
    return { side == 0 ? 7.5f : -7.5f, low, on };
}

/* A spring that hangs behind her: how far it is pulled out, cm. */
struct Late
{
    V    x, v;
    void step(V pulls, float stiff, float brakes)
    {
        v = v - x * stiff - v * brakes - pulls;
        x = x + v;
    }
};
Late s_lateChest, s_lateArms, s_lateCoat;
V    s_hipsWere[2];

/* A limb of two bones: it ends at "end", its joint points to "out". */
void bends(std::vector<M> &bones, int top, int mid, int end, V to, V out, V hinge)
{
    const V     a = bones[(std::size_t)top].at(), b = bones[(std::size_t)mid].at(), c = bones[(std::size_t)end].at();
    const float first = length(b - a), second = length(c - b);
    V           way = to - a;
    const float far = std::clamp(length(way), std::fabs(first - second) + 2.0f, (first + second) * 0.9985f);
    way = whole(way);
    const float along = (first * first - second * second + far * far) / (2.0f * far);
    const V     pole = whole(out - way * dot(out, way));
    const V     joint = a + way * along + pole * std::sqrt(std::max(first * first - along * along, 0.0f)), tip = a + way * far;
    const V     bent = cross(whole(b - a), whole(c - b));
    const V     had = length(bent) > 0.12f ? whole(bent) * (dot(bent, hinge) < 0.0f ? -1.0f : 1.0f) : hinge;
    const V     has = whole(cross(pole, way));
    const V     across = dot(has, hinge) < 0.0f ? has * -1.0f : has;
    moves(bones, top, a, onto(b - a, had, joint - a, across));
    const V now = bones[(std::size_t)mid].at(), low = bones[(std::size_t)end].at();
    moves(bones, mid, now, onto(low - now, across, tip - now, across));
}

float s_slid, s_slidNow[2], s_wide;
int   s_stoodNow, s_stoodMost;
bool  s_stood[2];
V     s_stoodAt[2];
} // namespace

namespace
{
/* All of it as the game wants it: seen from her. */
void gives(DogActor *she, const std::vector<M> &bones, const M &world)
{
    const R     turn = world.turn();
    const float size[3] = { dot(turn.x, turn.x), dot(turn.y, turn.y), dot(turn.z, turn.z) };
    const R     back = { { turn.x.x / size[0], turn.y.x / size[1], turn.z.x / size[2] }, { turn.x.y / size[0], turn.y.y / size[1], turn.z.y / size[2] }, { turn.x.z / size[0], turn.y.z / size[1], turn.z.z / size[2] } };
    for (std::size_t i = 0; i < bones.size(); i++)
    {
        M one = bones[i];
        one.turn(then(bones[i].turn(), back));
        one.put(by(bones[i].at() - world.at(), back));
        std::memcpy(she->m_mat_model[i], &one, sizeof(one));
    }
}

/* A leg goes where its foot is to be, and the foot stands as it is to stand. */
void puts(std::vector<M> &bones, int side, V to, const R &turn, V f, V r)
{
    const auto node = [&](int i) -> M & { return bones[(std::size_t)i]; };
    const V    top = node(s_thigh[side]).at(), bent = whole(node(s_calf[side]).at() - (top + node(s_ankleNode[side]).at()) * 0.5f);
    const V    shin = whole(node(s_ankleNode[side]).at() - node(s_calf[side]).at()), own = cross(whole(node(s_calf[side]).at() - top), shin);
    bends(bones, s_thigh[side], s_calf[side], s_ankleNode[side], to, whole(f * 0.5f + bent), length(own) > 0.1f ? whole(own) : r * -1.0f);
    const R had = upright(node(s_ankleNode[side]).turn()), back = { { had.x.x, had.y.x, had.z.x }, { had.x.y, had.y.y, had.z.y }, { had.x.z, had.y.z, had.z.z } };
    moves(bones, s_ankleNode[side], node(s_ankleNode[side]).at(), then(back, turn));
}

/* Her coat: the cloth before a leg goes along when it comes forward, the cloth behind it when it goes back. */
void hem(std::vector<M> &bones, const V *thighWas, const V *thighIs, float heading, V drags)
{
    for (int i = 0; i < 6; i++)
    {
        if (s_coat[i] < 0)
            continue;
        const int   side = i % 2;
        const float goes_ = dot(thighIs[side] - thighWas[side], ahead(heading));
        const float part = i < 2 ? (goes_ > 0.0f ? 0.92f : 0.2f) : i < 4 ? (goes_ < 0.0f ? 0.85f : 0.2f) : 0.5f;
        const R     legs = arc(thighWas[side], thighIs[side], part);
        moves(bones, s_coat[i], bones[(std::size_t)s_coat[i]].at(), then(legs, arc(DOWN, DOWN * 55.0f + drags * 0.7f)));
        for (std::size_t k = (std::size_t)s_coat[i] + 1; k < bones.size(); k++)                     /* the hem hangs, and swings further */
            if (s_parent[k] == s_coat[i])
                moves(bones, (int)k, bones[k].at(), then(arc(thighIs[side], thighWas[side], part * 0.4f), arc(DOWN, DOWN * 45.0f + drags)));
    }
}

/* ---- a foot that stands, stands ----
 * With the weapon up the motions of 2006 shuffle: the standing foot goes along at one pace and she at another. Here it stays where it came down
 * until the motion lifts it; and where a blow has left it, until she sets it anew with a step. */
struct Held_
{
    bool stands = false;
    V    at, was;                                           /* where it stands; where the motion had it a step ago */
    R    turn = NONE, fromTurn = NONE;
    V    off;                                               /* what is left to the motion's place while it goes there */
    int  goes = 0, lasts = 0;                               /* steps of that; 0: it is the motion's */
    int  calm = 0;                                          /* steps in which the motion would have it stand */
} s_held[2];
int   s_heldFrame = -10;
float s_lift[2];

int s_settles;                                              /* steps left of coming to rest */

bool roundJust();

/* with the weapon up, in a blow, and while she turns round on the spot */
bool guards()
{
    const int state = g_magSystem.m_scene.m_pc.m_state;
    return feel().feet_stand != 0.0f && (state == 5 || state == 6 || state == 10 || state == 4 || (state == 1 && s_settles > 0));
}

/* She comes to rest, from the guard or out of a run: until both feet are where she stands with them. */
void settles()
{
    static int s_was;
    const int  state = g_magSystem.m_scene.m_pc.m_state;
    if (state != 1)
        s_settles = 0;
    else if (s_was != 1 && s_was != 0)
        s_settles = 30;
    else if (s_settles > 0)
    {
        const auto rests = [](const Held_ &one) { return one.stands && one.calm > 3 && std::hypot(one.at.x - one.was.x, one.at.z - one.was.z) < 0.7f; };
        s_settles = rests(s_held[0]) && rests(s_held[1]) ? 0 : s_settles - 1;
    }
    s_was = state;
}

bool holds(DogActor *she, std::vector<M> &bones, bool again)
{
    const int frame = gameStep(), state = g_magSystem.m_scene.m_pc.m_state;
    if (!guards())
        return false;
    const auto  node = [&](int i) -> M & { return bones[(std::size_t)i]; };
    const float heading = she->m_rotate[1], ground = she->m_trans[1];
    const V     root = { she->m_trans[0], 0.0f, she->m_trans[2] }, f = ahead(heading), r = right(heading);
    static V    s_root;
    static V    s_place[2];
    static R    s_sole[2];
    static bool s_moves[2];
    const bool  fresh = s_heldFrame < frame - 1;
    if (!again)
    {
        const float pace = fresh ? 0.0f : std::hypot(root.x - s_root.x, root.z - s_root.z);
        for (int side = 0; side < 2; side++)
        {
            Held_  &one = s_held[side];
            const V foot = node(s_ankleNode[side]).at();
            const R sole = upright(node(s_ankleNode[side]).turn());
            const float low = floorAt(foot, ground);
            if (fresh || pace > 30.0f)
            {
                one = {};
                one.stands = low - s_shown.ankle[side].y < s_ankle + 3.0f && s_shown.frame >= frame - 1;
                one.at = s_shown.ankle[side], one.turn = s_shown.turn[side];
                one.was = foot;
                if (!one.stands && fresh && roundJust())  /* a blow out of the turn, one foot still on its way: it goes on to where the blow has it */
                {
                    one.off = s_shown.ankle[side] - foot, one.fromTurn = one.turn;
                    one.goes = 1, one.lasts = 4;
                }
            }
            const float went = std::hypot(foot.x - one.was.x, foot.z - one.was.z), high = low - foot.y - s_ankle;
            one.was = foot;
            one.calm = went < 0.45f * pace + 0.9f && high < 5.5f ? one.calm + 1 : 0;
            const V     to = one.stands ? one.at : foot;
            const float off = std::hypot(foot.x - one.at.x, foot.z - one.at.z);
            const float far = length(to - node(s_thigh[side]).at()), reach = length(node(s_calf[side]).at() - node(s_thigh[side]).at()) + length(foot - node(s_calf[side]).at());
            if (one.stands)
            {
                const bool other = s_held[1 - side].stands;
                /* the motion takes a step with it; one foot after the other */
                const bool leaves = one.calm == 0 && (pace > 0.8f || high > 5.5f) && (other || off > 16.0f);
                const bool resets = off > (state == 6 ? 16.0f : one.calm > 3 ? 2.5f : 20.0f) && other;
                const V    toe = whole(V{ one.turn.z.x, 0.0f, one.turn.z.z }), own = whole(V{ sole.z.x, 0.0f, sole.z.z });
                const bool twists = dot(toe, own) < 0.45f;                                   /* she turns: a foot goes along so far */
                if (leaves || resets || twists || far > reach * 0.999f || off > 34.0f)
                {
                    one.stands = false;
                    one.off = one.at - foot;
                    one.fromTurn = one.turn;
                    one.goes = 1, one.lasts = leaves ? 4 : 6;
                }
            }
            else if (one.goes > 0 && ++one.goes > one.lasts)
                one.goes = 0;
            if (!one.stands && one.goes == 0 && one.calm >= 2)
            {
                one.stands = true;
                one.at = s_shown.ankle[side];
                one.at.y = floorAt(one.at, ground) - s_ankle;
                one.turn = s_shown.turn[side];
            }
            /* where it is in this step */
            s_moves[side] = true;
            if (one.stands)
                s_place[side] = one.at, s_sole[side] = one.turn;
            else
            {
                const float u = one.goes > 0 ? (float)one.goes / (float)(one.lasts + 1) : 1.0f, left = 1.0f - ease(u);
                V           at = foot + one.off * left;
                /* a foot that goes is off the ground */
                const float over = std::min(std::hypot(one.off.x, one.off.z) * 0.45f + 1.5f, 9.0f) * std::sin(PI * u), swings = one.calm == 0 && pace > 0.8f ? 7.0f : 0.0f;
                const float lifts = std::min(swings, s_lift[side] + 2.6f), hangs = std::clamp(node(s_toe[side]).at().y - foot.y - s_ankle, 0.0f, 12.0f);     /* its toes point down */
                at.y = std::min(foot.y + one.off.y * left - (one.goes > 0 ? over : 0.0f), low - s_ankle - lifts - (swings > 0.0f ? hangs * lifts / swings : 0.0f));
                s_lift[side] = swings > 0.0f ? lifts : std::max(s_lift[side] - 3.0f, 0.0f);
                s_place[side] = at, s_sole[side] = one.goes > 0 ? mix(sole, one.fromTurn, left) : sole;
            }
        }
        s_root = root;
        s_heldFrame = frame;
    }
    for (int side = 0; side < 2; side++)
        if (s_moves[side])
            puts(bones, side, s_place[side], s_sole[side], f, r);
    return true;
}

/* ---- the weapon is up: small quick steps of her own (switch light_feet) ----
 * The walks of 2006 lurch: a wide stride at 3.8 cm a step, then she drags the other foot after it at 1, and from one way into another the motion
 * begins anew. Here her body goes at one even pace, the same on the whole, and her feet follow it: each stands until she has gone past it, then it
 * goes in five steps to where she will need it. So every way is alike, and any way goes over into any other. What is above her hips is the motion
 * she stands in, weapon and all; her hips turn into the way, her chest doesn't. */
constexpr float LEADS = 3.4f;                               /* steps of her way a foot comes down before its place: half of the time it then stands */
constexpr int   IN_AIR = 5;                                 /* steps a foot is on its way */
constexpr float TWISTS = 32.0f;                             /* degrees her hips turn into the way when she goes sideways */

/* And with her whole body in it (switch armed_walk): two to three footfalls a second as in any walk, so that each is as long as the pace asks for. Aside her hips turn
 * further into the way, else her legs would cross. */
struct Gait
{
    float beat = 0.0f;                                      /* steps from one footfall to the next; 0: the small quick ones */
    int   air = IN_AIR;
    float leads = LEADS;
} s_gait;
constexpr float GAIT_LEADS = 0.61f, GAIT_AIR = 0.78f;       /* beats that a foot lands before its place, as many as she has gone past it when it leaves; and how long it is on its way */
constexpr float GAIT_NARROW = 0.85f, GAIT_AHEAD = 5.0f;      /* she stands with one foot far before the other: so much of that goes while she walks. cm: she leans forwards, her feet with her */
constexpr float BEAT_SLOW = 15.0f, BEAT_QUICK = 11.0f, QUICK = 2.0f, TWISTS_FAR = 56.0f;     /* at her old pace, and at QUICK times it */
float s_clock;                                              /* steps until the next foot leaves: right, left, right, whatever the way does */
int   s_nextFoot;
float s_legs, s_beats;                                      /* which leg is ahead: 1 the right one, -1 the left one; how much of the gait is in her body */
int   s_same, s_lastFall = -1, s_fallAt = -100;                              /* twice the same foot, or both at once */
int   s_falls;                                              /* for tests: footfalls since mark(), and how far her chest has turned either way against where she faces */
float s_chestMost[2];

struct Tread
{
    bool  stands = false;
    V     at, from;                                         /* where it stands; where it left */
    R     turn = NONE, fromTurn = NONE;
    int   t = 0, lasts = IN_AIR;
} s_tread[2];
/* Half a turn on the spot: one foot steps round to where she will stand, the other one comes after it. The first can't land where the other still
 * stands, so it lands beside it and her body comes over it. Which one goes first, and to which side of the other, is what moves her least without her
 * legs crossing. A foot on the ground turns on its ball. */
struct Rounds
{
    int   at = -10, t = 0;
    float by = 0.0f, left = 0.0f;
    bool  on = false, known = false, went[2] = {};
    int   first = 0;                                        /* the foot that goes first */
    float side = 1.0f;                                      /* on which side of the other it lands */
    V     began, other;                                     /* where the first one left, and where the other stood then */
    V     needs;                                            /* how far she still has to come over the first one */
} s_round;
constexpr int   ROUND_AIR[2] = { 5, 6 };                    /* steps in the air: the first foot, the other */
constexpr float ROUND_APART = 13.0f, ROUND_OUT = 3.0f, ROUND_TWIST = 40.0f;   /* cm between her ankles at least; further out than straight; degrees a foot on the ground stays behind her */
float s_eager = 1.0f;
int   s_treadAt = -10, s_walkedAt = -10, s_calm;           /* the last step with these feet; the last one the stick was held; steps she has stood */
V     s_goesNow, s_wish;                                    /* how she really goes, cm a step; how her body wants to go */
float s_hipsTurn, s_lowNow, s_lateMuch;
bool  s_trod;
V     s_leftOff[2];
R     s_leftTurn[2];

bool roundJust()                                            /* she was turning round a moment ago (about.cpp) */
{
    return s_round.on && gameStep() - s_round.at <= 3;
}

bool eyesOn()
{
    float yaw;
    return feel().view == VIEW_EYES && viewRotY(&yaw);
}

/* Her hips turn into the way, her chest stays. In every state, so that it goes away softly wherever she goes from here. */
bool sways(DogActor *she, std::vector<M> &bones, bool again)
{
    const int state = g_magSystem.m_scene.m_pc.m_state;
    if (!again)
    {
        const bool  walks_ = !s_on && state == 6 && gameStep() - s_walkedAt <= 1;
        const float pace = std::min(length(s_goesNow) / PACE, 1.0f), to = walks_ && pace > 0.2f ? (feel().armed_walk != 0.0f ? TWISTS_FAR : TWISTS) * std::sin(wrap(std::atan2(s_goesNow.x, s_goesNow.z) - she->m_rotate[1])) * pace : 0.0f;
        s_hipsTurn += std::clamp((to - s_hipsTurn) * 0.3f, -7.0f, 7.0f);
        s_lowNow += ((walks_ ? (2.6f + 2.2f * s_beats) * pace : s_round.on && state == 5 ? 3.4f : 0.0f) - s_lowNow) * 0.3f;
        if (state != 5 && state != 6)
            s_lateMuch = 0.0f;
    }
    if (std::fabs(s_hipsTurn) < 0.25f)
        return false;
    const R turns = around(DOWN, s_hipsTurn * GRAD), back = around(DOWN, -0.5f * s_hipsTurn * GRAD);
    moves(bones, 0, bones[(std::size_t)s_hip].at(), turns);
    moves(bones, s_spine, bones[(std::size_t)s_spine].at(), back);
    moves(bones, s_chest, bones[(std::size_t)s_chest].at(), back);
    return true;
}

float yawOf(const R &r) { return std::atan2(r.z.x, r.z.z); }
V     turned(V a, float by_) { return by(a, around(DOWN, by_)); }

/* Beside the other foot, across the line between them, when what the motion wants is too close to it. */
V roundBeside(V home, V began, V other, float side)
{
    V off = home - other, line = other - began;
    off.y = line.y = 0.0f;
    if (length(off) >= ROUND_APART || length(line) < 1.0f)
        return home;
    line = whole(line);
    return other + right(std::atan2(line.x, line.z)) * (side * ROUND_APART) + line * dot(off, line);
}

/* Where this foot will stand when she has turned: where the motion wants it then. */
V roundGoal(int side, V place, V root)
{
    const V home = root + turned(place - root, s_round.left);
    return side != s_round.first ? home + s_round.needs : roundBeside(home, s_round.began, s_round.other, s_round.side);
}

void roundPlans(const V *place, V root, float heading)
{
    const auto near_ = [](V p, V a, V b) {                  /* how close the way from a to b comes to p */
        const V     way = b - a, to = p - a;
        const float t = std::clamp((way.x * to.x + way.z * to.z) / std::max(way.x * way.x + way.z * way.z, 1.0f), 0.0f, 1.0f);
        return std::hypot(to.x - way.x * t, to.z - way.z * t);
    };
    const float lands = heading + s_round.left - 0.28f * s_round.by;    /* how she looks when the first one lands */
    float       best = 1.0e9f;
    for (int first = 0; first < 2; first++)
        for (const float side : { 1.0f, -1.0f })
        {
            const V     began = s_tread[first].at, other = s_tread[1 - first].at, home = root + turned(place[first] - root, s_round.left), land = roundBeside(home, began, other, side);
            const V     needs = land - home, then_ = root + turned(place[1 - first] - root, s_round.left) + needs;
            const float right_ = dot(land - other, right(lands)) * (first == 0 ? 1.0f : -1.0f);         /* it stands on its own side of the other */
            const float worth = std::hypot(needs.x, needs.z) + 4.0f * std::max(3.0f - right_, 0.0f) + 4.0f * std::max(11.0f - near_(other, began, land), 0.0f) + 4.0f * std::max(11.0f - near_(land, other, then_), 0.0f)
                                + 0.5f * std::max(std::hypot(began.x - land.x, began.z - land.z), std::hypot(then_.x - other.x, then_.z - other.z));
            if (worth < best)
                best = worth, s_round.first = first, s_round.side = side;
        }
}

/* One step of the two: who lifts, who has landed, and what stands turns on its ball. */
void rounds(const V *place, const R *sole, V root, float heading)
{
    if (!s_round.known && s_tread[0].stands && s_tread[1].stands)
    {
        s_round.known = true;
        roundPlans(place, root, heading);
    }
    const int first = s_round.first, second = 1 - first;
    const auto goes_ = [&](int side, int lasts) {
        Tread &one = s_tread[side];
        s_round.went[side] = true;
        one.from = one.at, one.fromTurn = one.turn;
        one.stands = false;
        one.t = 0, one.lasts = lasts;
        if (side == first)
            s_round.began = one.at, s_round.other = s_tread[second].at;
    };
    for (int side = 0; side < 2; side++)
        if (Tread &one = s_tread[side]; one.stands)         /* it lies on its ball, and the heel goes round */
        {
            const bool  landed = s_round.went[side];
            const float behind = wrap(yawOf(sole[side]) - yawOf(one.turn)), rest = std::fabs(behind) - (landed ? 0.0f : ROUND_TWIST * GRAD);
            const float turns = landed ? std::clamp(wrap(behind + s_round.left) * 0.35f, -0.3f, 0.3f) : rest > 0.0f ? std::copysign(std::min(rest, 0.5f), behind) : 0.0f;
            if (turns == 0.0f || s_shown.frame < gameStep() - 1)
                continue;
            const V ball = one.at + (s_shown.ball[side] - s_shown.ankle[side]);
            const float y = one.at.y;
            one.at = ball + turned(one.at - ball, turns);
            one.at.y = y;
            one.turn = then(one.turn, around(DOWN, turns));
        }
    if (!s_round.went[first])
    {
        if (s_round.known && s_tread[first].stands && s_tread[second].stands)
            goes_(first, ROUND_AIR[0]);
    }
    else if (!s_round.went[second] && s_tread[first].stands)
        goes_(second, ROUND_AIR[1]);
    else if (s_round.went[second] && s_tread[second].stands)
        s_round.on = false;
    s_round.needs = { 0, 0, 0 };
    if (s_round.went[first])
    {
        s_round.needs = (s_tread[first].stands ? s_tread[first].at : roundGoal(first, place[first], root)) - (root + turned(place[first] - root, s_round.left));
        s_round.needs.y = 0.0f;
    }
}

/* A foot on its way: past the other one, a little further out than straight. */
void roundWay(int side, V place, const R &sole, V root, float ground, float there, V *to, R *turn)
{
    const Tread &one = s_tread[side], &other = s_tread[1 - side];
    const int    first = s_round.first;
    const float  dir = s_round.by > 0.0f ? 1.0f : -1.0f;
    const V      goal = roundGoal(side, place, root) + s_goesNow * ((float)(one.lasts - one.t) + LEADS), way = goal - one.from;
    V            out = right(std::atan2(way.x, way.z));
    out = out * (dot(out, other.at - one.from) > 0.0f ? -1.0f : 1.0f);
    *to = mix(one.from, goal, there) + out * (ROUND_OUT * std::sin(PI * there));
    to->y = floorAt(*to, ground) - s_ankle;
    /* the first one lands with its toes not quite round yet: it turns the rest on its ball */
    const float is = yawOf(sole), was = yawOf(one.fromTurn), aims = is + s_round.left - (side == first ? 0.2f * s_round.by : 0.0f);
    float       spins = std::fmod((aims - was) * dir, 2.0f * PI);
    spins = spins < 0.0f ? spins + 2.0f * PI : spins;
    spins = dir * (spins > 1.7f * PI ? spins - 2.0f * PI : spins);
    *turn = mix(then(one.fromTurn, around(DOWN, spins * there)), then(sole, around(DOWN, wrap(was + spins * there - is))), there);
}

/* ---- nobody near: her arms get tired (switch weapon_low) ----
 * What she holds up sinks after a moment and hangs low before her, and comes up again when somebody is near, or for a blow, a block or a step. Both
 * hands go as one with a long weapon, so it stays in them. */
constexpr float LOW_NEAR = 500.0f;                          /* cm: somebody this near, and no wall between */
constexpr int   LOW_AFTER = 40;                             /* steps alone until it sinks */
constexpr float LOW_SINKS = 0.045f, LOW_RISES = 0.17f;      /* share of the way in a step */
float s_low;                                                /* 0: held up, 1: all the way down */
int   s_alone;

bool someNear(DogActor *she)
{
    if (lockon::who() != 0)
        return true;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        float at_[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (emy == nullptr || !g_emyManager.testEmyHittable(emy->GetOid()))
            continue;
        g_gamMan.getObjPos(emy->GetOid(), at_);
        if (std::hypot(at_[0] - she->m_trans[0], at_[2] - she->m_trans[2]) < LOW_NEAR && !wallBetween(she->m_trans, at_))
            return true;
    }
    return false;
}

bool sinks(DogActor *she, std::vector<M> &bones, bool again)
{
    constexpr int HAND = 0, GUN = 1, KNIFE = 2;
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    const bool       eyes = eyesOn();
    if (!again)
    {
        static bool s_near;
        const bool  holds_ = feel().weapon_low != 0.0f && pc.m_stance != 0 && (pc.m_state == 5 || pc.m_state == 6) && !s_on && !block::blocks() && pc.m_weapon_type != GUN;
        if (holds_ && (gameStep() % 4 == 0 || s_alone == 0))
            s_near = someNear(she);
        s_alone = holds_ && !s_near ? s_alone + 1 : 0;
        s_low = s_alone > LOW_AFTER ? std::min(s_low + LOW_SINKS, 1.0f) : std::max(s_low - (pc.m_state == 10 ? 0.25f : LOW_RISES), 0.0f);
    }
    if (s_low < 0.004f || (eyes && pc.m_weapon_type == HAND))           /* through her own eyes the fists have a guard of their own */
        return false;
    const auto  node = [&](int i) -> M & { return bones[(std::size_t)i]; };
    const float heading = she->m_rotate[1], much = ease(s_low);
    const bool  both = pc.m_weapon_type != HAND && pc.m_weapon_type != KNIFE;
    const V     f = ahead(heading), r = right(heading), middle = (node(s_hand[0]).at() + node(s_hand[1]).at()) * 0.5f;
    const R     tips = around(cross(UP, f), (eyes ? 15.0f : both ? 34.0f : 16.0f) * GRAD * much);
    const V     down = DOWN * ((eyes ? 8.0f : 17.0f) * much) + f * ((eyes ? 0.0f : -3.0f) * much);
    for (int side = 0; side < 2; side++)
    {
        const V  top = node(s_upper[side]).at(), elbow = node(s_fore[side]).at(), was = node(s_hand[side]).at();
        const R  had = upright(node(s_hand[side]).turn()), wants = then(had, tips);
        const V  to = both ? middle + by(was - middle, tips) + down : was + down;
        const V  bent = cross(whole(elbow - top), whole(was - elbow));
        bends(bones, s_upper[side], s_fore[side], s_hand[side], to, whole(elbow - (top + was) * 0.5f), length(bent) > 0.1f ? whole(bent) : r);
        const R is = upright(node(s_hand[side]).turn()), back = { { is.x.x, is.y.x, is.z.x }, { is.x.y, is.y.y, is.z.y }, { is.x.z, is.y.z, is.z.z } };
        moves(bones, s_hand[side], node(s_hand[side]).at(), then(back, wants));
    }
    return true;
}

/* body: her trunk and arms as well; false right after a step of her own, which still has them. */
void treads(DogActor *she, std::vector<M> &bones, bool again, bool body)
{
    const auto  node = [&](int i) -> M & { return bones[(std::size_t)i]; };
    const int   frame = gameStep();
    const float heading = she->m_rotate[1], ground = she->m_trans[1];
    const V     root = { she->m_trans[0], 0.0f, she->m_trans[2] }, f = ahead(heading), r = right(heading);
    const bool  eyes = eyesOn();
    V           place[2], thighWas[2], thighIs[2];
    R           sole[2];
    for (int side = 0; side < 2; side++)
    {
        place[side] = node(s_ankleNode[side]).at(), sole[side] = upright(node(s_ankleNode[side]).turn());
        thighWas[side] = whole(node(s_calf[side]).at() - node(s_thigh[side]).at());
    }
    const auto narrows = [&] {                              /* the places below her: one behind the other as in any walk, not in a fighting stance */
        const V d = whole(s_goesNow);
        if (s_beats > 0.02f && length(s_goesNow) > 0.3f)
            for (V &p : place)
            {
                V from = p - node(s_hip).at();
                from.y = 0.0f;
                p = p + d * (s_beats * (GAIT_AHEAD * std::max(dot(d, f), 0.0f) - GAIT_NARROW * dot(from, d)));
            }
    };
    if (again)
        narrows();
    if (!again)
    {
        const bool fresh = s_treadAt < frame - 1 || std::hypot(root.x - s_was.x, root.z - s_was.z) > 60.0f;
        const V    went = s_shown.frame == frame - 1 ? root - s_was : V{ 0, 0, 0 };
        s_goesNow = fresh ? went : mix(s_goesNow, went, 0.6f);
        s_treadAt = frame;
        const float pace = length(s_goesNow);
        const V     d = whole(s_goesNow);
        const bool  moving = pace > 0.7f;
        s_gait = {};
        if (feel().armed_walk != 0.0f && moving && !s_round.on && frame - s_walkedAt <= 1)       /* not at a door, where she has these feet as well */
        {
            const float quick = std::clamp((pace / PACE - 1.0f) / (QUICK - 1.0f), 0.0f, 1.0f), aside = std::fabs(dot(d, r));
            s_gait.beat = (BEAT_SLOW + (BEAT_QUICK - BEAT_SLOW) * quick) * (1.0f - 0.12f * aside);
            s_gait.air = (int)std::lround(s_gait.beat * GAIT_AIR);
            s_gait.leads = s_gait.beat * GAIT_LEADS;
        }
        s_beats += ((s_gait.beat > 0.0f ? 1.0f : 0.0f) - s_beats) * 0.2f;
        narrows();
        for (int side = 0; side < 2; side++)
        {
            Tread &one = s_tread[side];
            if (fresh)
            {
                one = {};
                one.at = one.from = s_shown.ankle[side], one.turn = one.fromTurn = s_shown.turn[side];
                one.stands = floorAt(one.at, ground) - one.at.y < s_ankle + 3.0f;
            }
            else if (!one.stands && ++one.t >= one.lasts)
            {
                one.stands = true;
                one.at = place[side] + s_goesNow * s_gait.leads;
                one.turn = sole[side];
                if (s_round.on)
                    roundWay(side, place[side], sole[side], root, ground, 1.0f, &one.at, &one.turn);
                one.at.y = floorAt(one.at, ground) - s_ankle;
                s_trod = s_trod || moving || s_round.on;
                s_falls += moving;
                s_same += moving && (s_lastFall == side || frame - s_fallAt < 4);
                s_fallAt = frame;
                s_lastFall = side;
            }
        }
        const auto  off = [&](int side) { V a = place[side] - s_tread[side].at; a.y = 0.0f; return a; };
        if (s_round.on && frame - s_round.at > 12)
            s_round.on = false;
        if (s_round.on)
            rounds(place, sole, root, heading);
        const auto  lifts = [&](int side) {
            Tread &one = s_tread[side];
            if (std::getenv("ROR15_FEET") != nullptr)
                std::fprintf(stderr, "ror15foot %d lifts %d off %.1f along %.1f beat %.1f air %d other %s\n", frame, side, (double)length(off(side)), (double)dot(off(side), d), (double)s_gait.beat, s_gait.air, s_tread[1 - side].stands ? "stands" : "up");
            one.from = one.at, one.fromTurn = one.turn;
            one.stands = false;
            one.t = 0;
            one.lasts = s_gait.beat > 0.0f ? s_gait.air : length(off(side)) > 30.0f ? IN_AIR + 2 : IN_AIR;
        };
        const bool both = s_tread[0].stands && s_tread[1].stands && !s_round.on;
        static bool s_ticks;
        const bool  ticked = std::exchange(s_ticks, s_gait.beat > 0.0f && !fresh);
        if (s_ticks)
        {
            if (!ticked)                                        /* out of a stand: the foot goes first that is further back */
                s_clock = 0.0f, s_nextFoot = !s_tread[0].stands ? 1 : !s_tread[1].stands ? 0 : dot(off(0), d) > dot(off(1), d) ? 0 : 1;
            s_clock = std::min(s_clock, s_gait.beat) - 1.0f;
            const bool late = dot(off(s_nextFoot), d) > 0.85f * s_gait.beat * pace;             /* she has just got quicker: it doesn't wait for the beat */
            if ((s_clock <= 0.0f || late) && s_tread[0].stands && s_tread[1].stands)
            {
                lifts(s_nextFoot);
                Tread &one = s_tread[s_nextFoot];
                if (!ticked)                                    /* out of a stand a short one first */
                    one.lasts = std::min(one.lasts, 7);
                s_nextFoot = 1 - s_nextFoot;
                s_clock = ticked ? std::min(s_clock, 0.0f) + s_gait.beat : (float)one.lasts + 1.0f;
            }
        }
        else if (both && moving)
        {
            /* out of a stand the foot on that side goes first; then always the one she has gone past further */
            const int   leads = dot(place[0] - place[1], d) > 0.0f ? 0 : 1, past = dot(off(0), d) > dot(off(1), d) ? 0 : 1;
            const float far = dot(off(past), d);
            if (s_calm > 2 && std::fabs(dot(off(0), d) - dot(off(1), d)) < 8.0f)
                lifts(leads);
            else if (far > 0.4f * pace || length(off(past) - d * far) > 9.0f)
                lifts(past);
        }
        else if (both)                                      /* she stands: whichever is off goes home */
        {
            const auto twists = [&](int side) { return 1.0f - dot(whole(V{ s_tread[side].turn.z.x, 0.0f, s_tread[side].turn.z.z }), whole(V{ sole[side].z.x, 0.0f, sole[side].z.z })); };
            const auto wrong = [&](int side) { return length(off(side)) + 60.0f * twists(side); };
            if (const int side = wrong(0) > wrong(1) ? 0 : 1; wrong(side) > (s_calm < 25 ? 4.5f : 7.0f))
                lifts(side);
        }
        for (int side = 0; side < 2 && !s_round.on; side++)                /* out of reach: it can't wait for the other one */
            if (const float reach = length(node(s_calf[side]).at() - node(s_thigh[side]).at()) + length(node(s_ankleNode[side]).at() - node(s_calf[side]).at()); s_tread[side].stands && !s_ticks && length(s_tread[side].at - node(s_thigh[side]).at()) > reach * 0.999f)
                lifts(side);
        s_calm = moving ? 0 : s_calm + 1;
        s_lateMuch = body ? s_lateMuch + (1.0f - s_lateMuch) * 0.2f : 0.0f;
    }
    const float pace = std::min(length(s_goesNow) / PACE, 1.0f), calm = eyes ? 0.15f : 1.0f;
    const V     d = whole(s_goesNow);

    /* which leg is ahead: that hip goes with it, and the other shoulder, and on them the arms with what they hold */
    if (!again)
    {
        float legs = 0.0f;
        for (int side = 0; side < 2; side++)
            if (const Tread &one = s_tread[side]; !one.stands && s_tread[1 - side].stands)
                legs = (side == 0 ? -1.0f : 1.0f) * std::cos(PI * (float)one.t / (float)one.lasts);
            else if (one.stands && s_tread[1 - side].stands)
                legs = s_legs;
        s_legs += (legs - s_legs) * 0.45f;
    }
    if (body && s_beats > 0.02f && !s_round.on)
    {
        const float strong = s_beats * std::clamp(length(s_goesNow) / PACE, 0.0f, 1.7f) * (eyes ? 0.35f : 1.0f), along = std::fabs(dot(d, f)), way = dot(d, f) < -0.3f ? -1.0f : 1.0f;
        const float turns = 8.0f * GRAD * s_legs * strong * way * (0.35f + 0.65f * along);
        moves(bones, 0, node(s_hip).at(), then(around(DOWN, -turns), around(f, 2.4f * GRAD * s_legs * strong)));
        moves(bones, s_spine, node(s_spine).at(), around(DOWN, turns * 1.1f));
        moves(bones, s_chest, node(s_chest).at(), around(DOWN, turns * 1.1f));
        for (int side = 0; side < 2; side++)                /* what she holds sinks a little with every footfall and goes along with her shoulders */
            moves(bones, s_upper[side], node(s_chest).at(), then(around(DOWN, turns * 0.7f), around(cross(UP, f), 6.0f * GRAD * strong * (std::fabs(s_legs) - 0.5f))));
        moves(bones, s_neck, node(s_neck).at(), around(DOWN, -turns * 1.4f));               /* her eyes stay where they were */
    }

    /* her body: a little lower, over the foot that stands, and what hangs on it late */
    if (body)
    {
        V shift = { 0.0f, s_lowNow * calm, 0.0f };
        for (int side = 0; side < 2; side++)
            if (const Tread &one = s_tread[side]; !one.stands && s_tread[1 - side].stands)
            {
                const float up = std::sin(PI * (float)one.t / (float)one.lasts);
                V           to = s_tread[1 - side].at - node(s_hip).at();
                to.y = 0.0f;
                shift = shift + whole(to) * ((1.5f + 1.2f * s_beats) * up * pace * calm);
                shift.y -= (1.3f + 2.4f * s_beats) * up * pace * calm;
            }
        const R leans = around(cross(UP, d), 3.5f * GRAD * pace * calm);
        moves(bones, 0, node(s_hip).at(), length(d) > 0.5f ? leans : NONE, shift);
        const V now = node(s_hip).at();
        if (!again)
        {
            V pull = now - s_hipsWere[0] * 2.0f + s_hipsWere[1];
            if (const float hard = length(pull); hard > 5.0f)
                pull = pull * (5.0f / hard);
            s_lateChest.step(pull * 0.55f, 0.30f, 0.62f);
            s_lateArms.step(pull * 1.0f, 0.16f, 0.42f);
            s_lateCoat.step(pull * 0.9f, 0.20f, 0.42f);
        }
        const auto level = [](V a, float most) { a.y = 0.0f; const float l = length(a); return l > most ? a * (most / l) : a; };
        const V    chestOff = level(s_lateChest.x, 9.0f) * (s_lateMuch * (eyes ? 0.2f : 1.0f));
        const R    back = arc(UP, UP * 46.0f + chestOff, 0.5f);
        moves(bones, s_spine, node(s_spine).at(), back);
        moves(bones, s_chest, node(s_chest).at(), back);
        /* weapon and arms: both hands go the same way, so what they hold stays in them */
        const V hangs = level(s_lateArms.x, 14.0f) * (s_lateMuch * (eyes ? 0.1f : 0.5f));
        if (length(hangs) > 0.05f)
            for (int side = 0; side < 2; side++)
            {
                const V a = node(s_upper[side]).at(), b = node(s_fore[side]).at(), c = node(s_hand[side]).at(), upper = whole(b - a), fore = whole(c - b);
                moves(bones, s_upper[side], a, arc(upper, upper * 40.0f + hangs * 0.75f));
                const V b2 = node(s_fore[side]).at();
                moves(bones, s_fore[side], b2, arc(node(s_hand[side]).at() - b2, fore * 40.0f + hangs * 0.9f));
            }
    }

    if (body && s_round.on)                                 /* she looks round first, her shoulders come after it, her hips last */
    {
        static constexpr Key LOOKS[] = { { 0, 0 }, { 1, 12 }, { 3, 27 }, { 6, 17 }, { 10, 0 } }, CHEST[] = { { 0, 0 }, { 2, 7 }, { 4, 11 }, { 7, 5 }, { 10, 0 } }, LATE[] = { { 0, 0 }, { 3, -5 }, { 6, -4 }, { 9, 1 }, { 10, 0 } };
        const float dir = s_round.by / PI, much = eyes ? 0.0f : dir, t = (float)s_round.t;
        const R     half = around(DOWN, 0.5f * at(CHEST, t) * GRAD * much);
        moves(bones, s_spine, node(s_spine).at(), half);
        moves(bones, s_chest, node(s_chest).at(), half);
        moves(bones, s_neck, node(s_neck).at(), around(DOWN, at(LOOKS, t) * GRAD * much));
        if (eyes)                                           /* through her own eyes nothing leads, but what she holds comes a little late */
            for (int side = 0; side < 2; side++)
                moves(bones, s_upper[side], node(s_chest).at(), around(DOWN, at(LATE, t) * GRAD * dir));
    }

    for (int side = 0; side < 2; side++)
    {
        const Tread &one = s_tread[side];
        V            to = one.at;
        R            turn = one.turn;
        if (!one.stands)
        {
            const float u = (float)one.t / (float)one.lasts, there = ease(u);
            V           goal = place[side] + s_goesNow * ((float)(one.lasts - one.t) + s_gait.leads);
            goal.y = floorAt(goal, ground) - s_ankle;
            const V     way = goal - one.from;
            const float high = std::clamp(std::hypot(way.x, way.z) * 0.14f + 4.0f, 4.0f, 10.0f);
            to = mix(one.from, goal, there);
            if (s_round.on)
                roundWay(side, place[side], sole[side], root, ground, there, &to, &turn);
            to.y = std::min(to.y, floorAt(to, ground) - s_ankle) - high * std::pow(std::sin(PI * u), 0.7f);
            if (!s_round.on)
                turn = mix(one.fromTurn, sole[side], there);
            if (std::hypot(way.x, way.z) > 4.0f)            /* the toes hang a little */
                turn = then(turn, around(cross(UP, whole(V{ way.x, 0.0f, way.z })), 7.0f * GRAD * std::sin(PI * u)));
        }
        /* the knee lies between where the foot points and where her hips do */
        const float knee = s_round.on ? 0.5f * std::clamp(wrap(yawOf(turn) - yawOf(sole[side])), -1.3f, 1.3f) : 0.0f;
        puts(bones, side, to, turn, knee != 0.0f ? ahead(heading + knee) * 2.4f : f, r);
        thighIs[side] = whole(node(s_calf[side]).at() - node(s_thigh[side]).at());
    }
    const auto level = [](V a, float most) { a.y = 0.0f; const float l = length(a); return l > most ? a * (most / l) : a; };
    hem(bones, thighWas, thighIs, heading, level(s_lateCoat.x, 16.0f) * s_lateMuch);
}

/* She lowers it and walks or runs off: from where her feet were into the motion. */
bool leaves(DogActor *she, std::vector<M> &bones)
{
    constexpr int SOFT = 6;
    const int     state = g_magSystem.m_scene.m_pc.m_state, n = gameStep() - s_treadAt;
    if ((state != 2 && state != 3) || n < 1 || n >= SOFT)
        return false;
    const float left = 1.0f - ease((float)n / (float)SOFT), ground = she->m_trans[1];
    for (int side = 0; side < 2; side++)
    {
        const V own_ = bones[(std::size_t)s_ankleNode[side]].at();
        const R sole = upright(bones[(std::size_t)s_ankleNode[side]].turn());
        if (n == 1 && s_shown.frame < gameStep())
            s_leftOff[side] = s_shown.ankle[side] - own_, s_leftTurn[side] = s_shown.turn[side];
        V to = own_ + s_leftOff[side] * left;
        to.y = std::min(to.y, ground - s_ankle);
        puts(bones, side, to, mix(sole, s_leftTurn[side], left), ahead(she->m_rotate[1]), right(she->m_rotate[1]));
    }
    return true;
}

/* To the spot before a door: her arm already reaches, in the move of the door, and her feet go there. Then they are where that move has them. */
struct
{
    DogActor *she = nullptr;
    int       frame = -10, fades = 0, t = 0;
    bool      on = false, goes = false;
    V         arm[2][2];                                    /* as they were when she began */
} s_toDoor;

void goesTo(DogActor *she, std::vector<M> &bones, bool again)
{
    constexpr int   SOFT = 6, ARMS = 4;
    constexpr float HOME = 5.0f;
    V               own_[2];
    if (!again && s_toDoor.t++ == 0)
        std::copy_n(&s_shown.arm[0][0], 4, &s_toDoor.arm[0][0]);
    /* out of the swing of her run the arm is at the knob after four steps and not at once */
    if (const float kept = 1.0f - (float)s_toDoor.t / (float)ARMS; kept > 0.0f)
        for (int side = 0; side < 2; side++)
        {
            const V    f = ahead(she->m_rotate[1]), r = right(she->m_rotate[1]);
            const auto were = [&](int k) { const V a = s_toDoor.arm[side][k]; return r * a.x + DOWN * a.y + f * a.z; };
            const V    a = bones[(std::size_t)s_upper[side]].at(), b = bones[(std::size_t)s_fore[side]].at(), c = bones[(std::size_t)s_hand[side]].at(), upper = whole(b - a), lower = whole(c - b);
            const V    has[2] = { whole(mix(upper, were(0), kept)), whole(mix(lower, were(1), kept)) }, had = cross(upper, lower), bent = cross(has[0], has[1]);
            const V    hinge = length(had) > 0.12f ? whole(had) : r, hinge2 = length(bent) > 0.12f ? whole(bent) : hinge;
            moves(bones, s_upper[side], a, onto(upper, hinge, has[0], hinge2));
            const V b2 = bones[(std::size_t)s_fore[side]].at();
            moves(bones, s_fore[side], b2, onto(bones[(std::size_t)s_hand[side]].at() - b2, hinge2, has[1], hinge2));
        }
    for (int side = 0; side < 2; side++)
        own_[side] = bones[(std::size_t)s_ankleNode[side]].at();
    if (s_toDoor.fades == 0)
    {
        treads(she, bones, again, false);
        const auto home = [&](int side) { return s_tread[side].stands && std::hypot(s_tread[side].at.x - own_[side].x, s_tread[side].at.z - own_[side].z) < HOME; };
        if (!again && !s_toDoor.goes && home(0) && home(1))
        {
            s_toDoor.fades = 1;
            for (int side = 0; side < 2; side++)
                s_leftOff[side] = bones[(std::size_t)s_ankleNode[side]].at() - own_[side], s_leftTurn[side] = upright(bones[(std::size_t)s_ankleNode[side]].turn());
        }
        return;
    }
    const float left = 1.0f - ease((float)s_toDoor.fades / (float)SOFT);
    for (int side = 0; side < 2; side++)
        puts(bones, side, own_[side] + s_leftOff[side] * left, mix(upright(bones[(std::size_t)s_ankleNode[side]].turn()), s_leftTurn[side], left), ahead(she->m_rotate[1]), right(she->m_rotate[1]));
    if (!again && ++s_toDoor.fades >= SOFT)
        s_toDoor.on = false;
}

/* ---- through a door ----
 * She walks or runs in the game's own motion; this is what her body does with the leaf. Counted from the step in which it gives way. */
/* walking: the hand lies on the leaf and leads it, she makes herself small */
constexpr Key QUIET_HAND[] = { { -4, 0 }, { -1, 0.9f }, { 0, 1 } }, QUIET_LOW[] = { { -4, 0 }, { 1, 5 }, { 8, 4 }, { 13, 0 } }, QUIET_BEND[] = { { -4, 0 }, { 1, 9 }, { 8, 7 }, { 13, 0 } };
/* running: the arm out before her, her weight behind it */
constexpr Key PUSH_HAND[] = { { -3, 0 }, { -0.5f, 1 } }, PUSH_LOW[] = { { -3, 0 }, { 0, 5 }, { 2, 6 }, { 8, 0 } }, PUSH_LEAN[] = { { -3, 0 }, { 0, 10 }, { 1.5f, 5 }, { 5, 9 }, { 10, 0 } };
constexpr Key PUSH_TWIST[] = { { -3, 0 }, { 0, 20 }, { 3, 24 }, { 7, -6 }, { 11, 0 } };
/* sprinting: the shoulder first; it stops her for a moment, then two strides until she has her feet again */
constexpr Key HITS_LOW[] = { { -3, 0 }, { 0, 9 }, { 1, 7 }, { 4, 13 }, { 8, 7 }, { 12, 6 }, { 17, 0 } }, HITS_LEAN[] = { { -3, 0 }, { 0, 15 }, { 1.2f, 3 }, { 5, 21 }, { 10, 13 }, { 17, 0 } };
constexpr Key HITS_TWIST[] = { { -3, 0 }, { -0.5f, 52 }, { 1, 40 }, { 5, -16 }, { 10, 9 }, { 15, 0 } }, HITS_ROLL[] = { { -3, 0 }, { 0, 12 }, { 2, 8 }, { 6, -9 }, { 11, 4 }, { 16, 0 } };
constexpr Key HITS_FOLD[] = { { -3, 0 }, { -1, 1 }, { 1.5f, 1 }, { 4, 0.8f }, { 10, 0.5f }, { 17, 0 } };
constexpr Key HITS_SWING[] = { { -3, 0 }, { 0, 22 }, { 2, 14 }, { 5, 48 }, { 10, -8 }, { 17, 0 } }, HITS_OUT[] = { { -3, 8 }, { 0, 20 }, { 2, 30 }, { 5, 56 }, { 10, 40 }, { 17, 10 } }, HITS_ELBOW[] = { { -3, 60 }, { 0, 112 }, { 2, 100 }, { 5, 38 }, { 10, 56 }, { 17, 60 } };
constexpr Key HITS_SWING2[] = { { -3, 0 }, { 0, -34 }, { 3, -12 }, { 6, 30 }, { 11, 20 }, { 17, 0 } }, HITS_OUT2[] = { { -3, 8 }, { 0, 26 }, { 4, 60 }, { 9, 46 }, { 17, 10 } }, HITS_ELBOW2[] = { { -3, 60 }, { 0, 66 }, { 4, 40 }, { 10, 50 }, { 17, 60 } };

/* no breath left: both hands on it, her head down between her arms, and it gives way slowly */
constexpr Key WEIGHT_HAND[] = { { -4, 0 }, { -1, 1 } }, WEIGHT_LOW[] = { { -4, 0 }, { 0, 8 }, { 5, 12 }, { 10, 8 }, { 17, 0 } }, WEIGHT_LEAN[] = { { -4, 0 }, { 0, 15 }, { 4, 25 }, { 9, 20 }, { 17, 0 } };
constexpr Key WEIGHT_TWIST[] = { { -4, 0 }, { 0, 6 }, { 4, -7 }, { 9, 5 }, { 15, 0 } };
/* towards her: she catches the handle out of the run, her weight goes back and takes the leaf with it, then she dives past its edge */
constexpr Key PULL_HAND[] = { { -5, 0 }, { -1, 0.9f }, { 0, 1 } }, PULL_LOW[] = { { -5, 0 }, { 0, 6 }, { 3, 11 }, { 7, 7 }, { 13, 0 } }, PULL_LEAN[] = { { -5, 0 }, { -1, 5 }, { 1, -5 }, { 3.5f, -16 }, { 6, -4 }, { 9, 13 }, { 15, 0 } };
constexpr Key PULL_TWIST[] = { { -5, 0 }, { 0, 17 }, { 3.5f, -27 }, { 6, -18 }, { 9, 12 }, { 14, 0 } };

/* The hand lets go when the leaf has gone from it, at the latest so many steps after it gave way. Then the arm swings down beside her and into the swing of
 * her run, no quicker than it swings there: out of the reach across her chest it was far behind her two steps later. */
constexpr float LETS_GO[] = { 7, 3, 3, 8, 5, 5, 5, 5 }, ACROSS = 24.0f;        /* for each Door; cm from her shoulder inwards */
constexpr int   SWINGS_BACK = 10;

struct
{
    bool  on = false, held[2] = {};                         /* held: that hand touches the leaf */
    int   gone[2] = { -1, -1 };                             /* in this step it let go */
    Door  how = QUIET;
    int   t = 0, leaf = 0;
    DogActor *she = nullptr;                                /* a figure of the scene while a door has her, not the one that is played */
    int   knob = 0, side = 0;                               /* where the free edge is, and the hand that goes to it; 0 right */
    V     hinge, along;                                     /* the leaf now: from its hinge to its free edge, one long */
    V     hand[2];                                          /* where the hands were last, seen from her chest */
    bool  known = false;                                    /* the leaf has a place */
} s_door;
float s_leaf = 999.0f;

void through(DogActor *she, std::vector<M> &bones, bool again)
{
    const auto  node = [&](int i) -> M & { return bones[(std::size_t)i]; };
    const bool  hits = s_door.how == SHOULDER, push = s_door.how == PUSH, weight_ = s_door.how == WEIGHT, pulls = s_door.how >= DRAW, both = weight_ || s_door.how == HAUL;
    const float since = (float)(s_door.t - s_door.leaf), heading = she->m_rotate[1], sign = s_door.knob == 0 ? 1.0f : -1.0f;
    const float t = since > 0.0f && s_door.how == TEAR ? since * 1.4f : since > 0.0f && (s_door.how == DRAW || s_door.how == HAUL) ? since * 0.65f : since;      /* the leaf is quicker, or slower */
    const float hard = s_door.how == TEAR ? 1.25f : s_door.how == DRAW ? 0.35f : 1.0f;
    float       yaw;
    const bool  eyes = feel().view == VIEW_EYES && viewRotY(&yaw);
    /* out of her stride into it within three steps, however near the leaf was when she began; a blow with the shoulder is quicker, and nobody sees her arm
     * come up through her eyes */
    const float comes = std::min((float)(s_door.t + (hits || eyes ? 2 : 1)) / 3.0f, 1.0f);
    const float calm = (eyes ? 0.25f : 1.0f) * comes;
    const V     f = ahead(heading), r = right(heading);
    const float low = (hits ? at(HITS_LOW, t) : push ? at(PUSH_LOW, t) : weight_ ? at(WEIGHT_LOW, t) : pulls ? at(PULL_LOW, t) * hard : at(QUIET_LOW, t)) * calm;
    const float lean = (hits ? at(HITS_LEAN, t) : push ? at(PUSH_LEAN, t) : weight_ ? at(WEIGHT_LEAN, t) : pulls ? at(PULL_LEAN, t) * hard : 0.0f) * calm;
    const float bend = push || hits || weight_ || pulls ? 0.0f : at(QUIET_BEND, t) * calm;
    const float twist = -sign * (hits ? at(HITS_TWIST, t) : push ? at(PUSH_TWIST, t) : weight_ ? at(WEIGHT_TWIST, t) : pulls ? at(PULL_TWIST, t) * hard * (s_door.side == s_door.knob ? 1.0f : -1.0f) : 0.0f) * (eyes ? 0.55f : 1.0f) * comes;
    const float roll = sign * (hits ? at(HITS_ROLL, t) : 0.0f) * calm;

    /* her hips, and her legs back to where the motion has her feet */
    const V foot[2] = { node(s_ankleNode[0]).at(), node(s_ankleNode[1]).at() };
    const R sole[2] = { upright(node(s_ankleNode[0]).turn()), upright(node(s_ankleNode[1]).turn()) };
    const V hips = node(s_hip).at();
    moves(bones, 0, hips, then(around(DOWN, 0.35f * twist * GRAD), around(cross(UP, f), 0.45f * lean * GRAD)), { 0.0f, low, 0.0f });
    for (int side = 0; side < 2; side++)
    {
        const V top = node(s_thigh[side]).at(), kneeWay = whole(node(s_calf[side]).at() - (top + node(s_ankleNode[side]).at()) * 0.5f);
        bends(bones, s_thigh[side], s_calf[side], s_ankleNode[side], foot[side], whole(f + kneeWay * 0.5f), r * -1.0f);
        const R had = upright(node(s_ankleNode[side]).turn()), back = { { had.x.x, had.y.x, had.z.x }, { had.x.y, had.y.y, had.z.y }, { had.x.z, had.y.z, had.z.z } };
        moves(bones, s_ankleNode[side], node(s_ankleNode[side]).at(), then(back, sole[side]));
    }

    /* her back: into the door, or small over it. Her head looks where she goes */
    const R half = then(then(around(DOWN, 0.35f * twist * GRAD), around(cross(UP, f), (0.3f * lean + 0.5f * bend) * GRAD)), around(f, 0.5f * roll * GRAD));
    moves(bones, s_spine, node(s_spine).at(), half);
    moves(bones, s_chest, node(s_chest).at(), half);
    moves(bones, s_neck, node(s_neck).at(), then(then(around(f, -0.8f * roll * GRAD), around(cross(UP, f), (-0.7f * lean - 0.8f * bend) * GRAD)), around(DOWN, -0.8f * twist * GRAD)));

    const R trunk = then(around(DOWN, twist * GRAD), around(cross(UP, f), (lean + bend) * GRAD));
    const V fore_ = by(f, trunk), side_ = by(r, trunk), down_ = by(DOWN, trunk);
    if (hits && !eyes)
        for (int side = 0; side < 2; side++)
        {
            const bool  first = side == s_door.knob;
            const float weight = at(HITS_FOLD, t) * comes, away = side == 0 ? 1.0f : -1.0f;
            const float swing = first ? at(HITS_SWING, t) : at(HITS_SWING2, t), out = first ? at(HITS_OUT, t) : at(HITS_OUT2, t), elbow = first ? at(HITS_ELBOW, t) : at(HITS_ELBOW2, t);
            const auto  points = [&](float a, float b) {
                const float cs = std::cos(a * GRAD), ss = std::sin(a * GRAD), co = std::cos(b * GRAD), so = std::sin(b * GRAD);
                return down_ * (cs * co) + fore_ * (ss * co) + side_ * (away * so);
            };
            const V a = node(s_upper[side]).at(), b = node(s_fore[side]).at(), c = node(s_hand[side]).at();
            /* folded across her chest at the blow: the hand goes in */
            const V upper = whole(mix(whole(b - a), points(swing, out), weight)), lower = whole(mix(whole(c - b), points(swing + elbow, first && t < 3.0f ? -38.0f : out * 0.5f), weight));
            const V had = cross(whole(b - a), whole(c - b)), has = cross(upper, lower);
            const V hingeWas = length(had) > 0.15f ? whole(had) : side_, hinge = length(has) > 0.15f ? whole(has) : hingeWas;
            moves(bones, s_upper[side], a, onto(b - a, hingeWas, upper, hinge));
            const V b2 = node(s_fore[side]).at();
            moves(bones, s_fore[side], b2, onto(node(s_hand[side]).at() - b2, hinge, lower, hinge));
        }
    else
    {
        const float weight = push || hits ? std::max(at(PUSH_HAND, t), comes) : weight_ ? at(WEIGHT_HAND, t) : pulls ? at(PULL_HAND, t) : at(QUIET_HAND, t);
        const V     chest = node(s_chest).at();
        for (int side = 0; side < 2; side++)
        {
            if (side != s_door.side && !both)
                continue;
            const V     top = node(s_upper[side]).at(), elbow = node(s_fore[side]).at(), was = node(s_hand[side]).at();
            const float whole_ = (length(elbow - top) + length(was - elbow)) * 0.985f;
            const V     aside = r * (side == 0 ? 1.0f : -1.0f);
            if (s_door.held[side] && s_door.gone[side] < 0)
            {
                /* the palm on her side of the leaf, as far towards the edge as her arm goes; or the hand on the handle */
                const V     over = V{ s_door.along.z, 0.0f, -s_door.along.x }, hers = over * (dot(over, chest - s_door.hinge) < 0.0f ? -1.0f : 1.0f);
                /* through her eyes it has to be in the picture: as high as her shoulder */
                const float high = eyes ? (hits ? -6.0f : -2.0f) : pulls ? 26.0f : push ? 12.0f : weight_ ? 9.0f : 24.0f;
                const float far = pulls ? (side == s_door.side ? 81.0f : 74.0f) : weight_ ? (side == s_door.knob ? 70.0f : 38.0f) : side == s_door.knob ? 74.0f : 48.0f;
                V           to = s_door.hinge + s_door.along * far + hers * 5.0f;
                to.y = top.y + high;
                if (((!pulls || since > 0.0f) && (dot(to - top, f) < -6.0f || length(to - top) > whole_ + 26.0f)) || (since > 0.0f && !pulls && dot(to - top, aside) < -ACROSS) || t > LETS_GO[s_door.how])
                    s_door.gone[side] = s_door.t;           /* it has gone from her, or she past it */
                else
                    s_door.hand[side] = to - chest;
            }
            else if (s_door.gone[side] < 0 && t > 0.0f)
                s_door.gone[side] = s_door.t;
            const float swings = s_door.gone[side] < 0 ? 1.0f : 1.0f - (float)(s_door.t - s_door.gone[side] + 1) / (float)SWINGS_BACK, much = std::min({ weight, comes, ease(swings) });
            if (much <= 0.0f)
                continue;
            const V to = chest + s_door.hand[side];
            const V out = whole(DOWN * 0.7f + aside * 0.6f - f * 0.3f), had = cross(whole(elbow - top), whole(was - elbow)), hinge = length(had) > 0.15f ? whole(had) : side_;
            const V own[2] = { whole(elbow - top), whole(was - elbow) };
            bends(bones, s_upper[side], s_fore[side], s_hand[side], to, out, hinge);
            /* on the way there and back the arm turns in its joints; the hand doesn't take the short way, which leads through her */
            const V elbow2 = node(s_fore[side]).at(), hand2 = node(s_hand[side]).at(), reach[2] = { whole(elbow2 - top), whole(hand2 - elbow2) };
            const auto between = [&](V a, V b) {
                const V mid = whole(a + b + DOWN * 0.6f + aside * 0.25f);
                return whole(mix(mix(a, mid, much), mix(mid, b, much), much));
            };
            const V bent = cross(reach[0], reach[1]), hinge2 = length(bent) > 0.12f ? whole(bent) : hinge, upper = between(own[0], reach[0]), lower = between(own[1], reach[1]);
            const V has = cross(upper, lower), hinge3 = length(has) > 0.12f ? whole(has) * (dot(has, hinge2) < 0.0f ? -1.0f : 1.0f) : hinge2;
            moves(bones, s_upper[side], top, onto(elbow2 - top, hinge2, upper, hinge3));
            const V elbow3 = node(s_fore[side]).at();
            moves(bones, s_fore[side], elbow3, onto(node(s_hand[side]).at() - elbow3, hinge3, lower, hinge3));
            /* the hand stands up against it */
            const V wrist = node(s_hand[side]).at(), points = whole(wrist - node(s_fore[side]).at());
            moves(bones, s_hand[side], wrist, arc(points, whole(UP * (pulls ? 0.25f : 1.0f) + f * (pulls ? 1.0f : 0.55f)), 0.75f * much));
        }
    }
    /* how near her hand or her shoulder came to the leaf, for the tests */
    const V part = node(hits && !eyes ? s_upper[s_door.knob] : s_hand[hits ? s_door.knob : s_door.side]).at() - s_door.hinge;
    if (s_door.known && since >= -1.0f && since <= 3.0f)
    {
        const float on = std::clamp(dot(part, s_door.along), 0.0f, 90.0f);
        s_leaf = std::min(s_leaf, std::hypot(part.x - s_door.along.x * on, part.z - s_door.along.z * on));
    }
    if (!again && ++s_door.t > s_door.leaf + 18)
        s_door.on = false;
}
} // namespace

DogActor *figure()
{
    return s_door.on ? s_door.she : nullptr;
}

bool leafAt(DogActor *who, float hinge[2], float along[2])
{
    const int node = who != nullptr ? who->getNodeIndexByName("door") : -1;
    if (node < 0 || who->m_mat_model == nullptr)
        return false;
    M model, world;
    std::memcpy(&model, who->m_mat_model[node], sizeof(model));
    std::memcpy(&world, who->m_matrix, sizeof(world));
    const M now = times(model, world);
    const V way = whole(V{ now.v[0], 0.0f, now.v[2] });
    hinge[0] = now.v[12], hinge[1] = now.v[14];
    along[0] = way.x, along[1] = way.z;
    return true;
}

bool leafLine(DogActor *who, float hinge[2], float along[2], float shut[2])
{
    if (!leafAt(who, hinge, along))
        return false;
    M world;
    std::memcpy(&world, who->m_matrix, sizeof(world));
    const V middle = whole(V{ who->m_trans[0] - hinge[0], 0.0f, who->m_trans[2] - hinge[1] }), bone = { along[0], 0.0f, along[1] };
    /* The leaf lies to that side of its bone: seen as long as it is almost shut; before that as the doors of the house have it. */
    static std::map<const void *, float> s_signs;
    if (const float is = dot(bone, middle); std::fabs(is) > 0.9f)
        s_signs[who->m_i3r_root] = is < 0.0f ? -1.0f : 1.0f;
    const auto  known = s_signs.find(who->m_i3r_root);
    const float sign = known != s_signs.end() ? known->second : world.v[0] * middle.x + world.v[2] * middle.z > 0.0f ? -1.0f : 1.0f;
    along[0] *= sign, along[1] *= sign;
    shut[0] = middle.x, shut[1] = middle.z;
    return true;
}

float inLeaf(DogActor *she, DogActor *who, const char **part)
{
    float at_[2], along_[2], shut_[2];
    *part = "nothing";
    if (she == nullptr || she->m_mat_model == nullptr || !leafLine(who, at_, along_, shut_))
        return 0.0f;
    learn(she);
    if (!s_knows)
        return 0.0f;
    M world;
    std::memcpy(&world, she->m_matrix, sizeof(world));
    const V hinge = { at_[0], 0.0f, at_[1] }, along = { along_[0], 0.0f, along_[1] }, over = { along.z, 0.0f, -along.x };
    const auto node = [&](int i) {
        M one;
        std::memcpy(&one, she->m_mat_model[i], sizeof(one));
        return times(one, world).at();
    };
    constexpr float WIDE = LEAF_WIDE, THICK = 2.0f;
    float      worst = 0.0f;
    const auto is = [&](V p, float round, const char *name) {
        const V     d = p - hinge;
        const float on = dot(d, along), off = std::fabs(dot(d, over)), beyond = std::max({ on - WIDE, 4.0f - on, 0.0f });
        if (const float deep = round + THICK - std::hypot(off, beyond); deep > worst)
            worst = deep, *part = name;
    };
    const V chest = node(s_chest);
    is(node(s_pelvis), 11.0f, "hips"), is(node(s_spine), 10.0f, "belly"), is(chest, 11.0f, "chest"), is(node(s_neck) + UP * 12.0f, 8.0f, "head");
    for (int side = 0; side < 2; side++)
    {
        const V top = node(s_upper[side]), elbow = node(s_fore[side]), hand = node(s_hand[side]);
        is(top, 5.0f, "shoulder"), is(elbow, 3.5f, "elbow"), is(node(s_calf[side]), 5.0f, "knee"), is(node(s_ankleNode[side]), 4.0f, "foot"), is(node(s_toe[side]), 3.0f, "toes");
        /* a hand may touch it, not be on its other side */
        const float on = dot(hand - hinge, along), here = dot(chest - hinge, over), there = dot(hand - hinge, over);
        if (on > 6.0f && on < WIDE - 4.0f && here * there < 0.0f && std::fabs(there) > worst)
            worst = std::fabs(there), *part = "a hand";
    }
    return worst;
}

void door(DogActor *she, Door how, int since, int leaf, DogActor *who)
{
    if (feel().own_moves == 0.0f)
        return;
    const int node = who != nullptr ? who->getNodeIndexByName("door") : -1;
    if (since == 0)
    {
        s_door = {};
        s_door.on = true;
        s_door.she = she;
        s_door.how = how;
        s_door.leaf = leaf;
    }
    s_door.held[0] = s_door.held[1] = false;
    if (s_door.t < leaf)                                    /* a little late she still changes her mind */
        s_door.how = how, s_door.leaf = leaf;
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (s_log && since == 0)
        std::fprintf(stderr, "ror15leaf %d how %d, node %d of %d, model %d\n", gameStep(), (int)how, node, who != nullptr ? (int)who->m_num_posture_node : -1, who != nullptr && who->m_mat_model != nullptr);
    if (node < 0)
        return;
    if (who->m_mat_model == nullptr)
        return;
    M model, world;
    std::memcpy(&model, who->m_mat_model[node], sizeof(model));
    std::memcpy(&world, who->m_matrix, sizeof(world));
    const M leafNow = times(model, world);
    const V along = whole(V{ leafNow.v[0], 0.0f, leafNow.v[2] });
    s_door.hinge = { leafNow.v[12], 0.0f, leafNow.v[14] };
    static float s_sign;                                    /* the leaf lies to that side of its bone */
    if (since == 0)
    {
        const V middle = V{ who->m_trans[0], 0.0f, who->m_trans[2] } - s_door.hinge;
        s_sign = dot(along, middle) < 0.0f ? -1.0f : 1.0f;
        /* seen along the way through it, however she comes */
        const V through_ = V{ along.z, 0.0f, -along.x }, to = V{ who->m_trans[0] - she->m_trans[0], 0.0f, who->m_trans[2] - she->m_trans[2] };
        const V way = through_ * (dot(through_, to) < 0.0f ? -1.0f : 1.0f);
        s_door.knob = dot(middle, right(std::atan2(way.x, way.z))) > 0.0f ? 0 : 1;
        s_door.side = g_gamMan.m_equipItem != 0xa00 ? 1 : s_door.knob;             /* the right hand holds the weapon */
    }
    s_door.along = along * s_sign;
    if (s_log)
        std::fprintf(stderr, "ror15leaf %d since %d leaf %d hinge %.0f %.0f along %.2f %.2f knob %d hand %d\n", gameStep(), since, leaf, s_door.hinge.x, s_door.hinge.z, s_door.along.x, s_door.along.z, s_door.knob, s_door.side);
    s_door.held[0] = s_door.held[1] = s_door.known = true;
}

void steps(DogActor *she, bool goes)
{
    if (feel().own_moves == 0.0f || feel().feet_stand == 0.0f)
        return;
    const int frame = gameStep();
    if (s_toDoor.she != she || frame - s_toDoor.frame > 2)
        s_toDoor = {}, s_toDoor.on = true;
    s_toDoor.she = she, s_toDoor.frame = frame, s_toDoor.goes = goes;
}

void shape(DogActor *she)
{
    const bool toDoor = s_toDoor.on && she == s_toDoor.she && gameStep() - s_toDoor.frame <= 1;
    if (feel().own_moves == 0.0f || (she != g_magSystem.m_scene.m_pc.m_actor && !(s_door.on && she == s_door.she) && !toDoor) || she->m_mat_model == nullptr)
        return;
    learn(she);
    if (!s_knows)
        return;
    const int  frame = gameStep();
    const bool again = s_shown.frame == frame;
    static std::vector<M> s_bones;
    M                     world;
    std::memcpy(&world, she->m_matrix, sizeof(world));
    s_bones.resize(s_parent.size());
    for (std::size_t i = 0; i < s_bones.size(); i++)
    {
        M one;
        std::memcpy(&one, she->m_mat_model[i], sizeof(one));
        s_bones[i] = times(one, world);
    }
    std::vector<M> &bones = s_bones;
    const auto      node = [&](int i) -> M & { return bones[(std::size_t)i]; };
    const float     ground = she->m_trans[1], heading = she->m_rotate[1];

    if (!again)
        settles();
    if (const int state = g_magSystem.m_scene.m_pc.m_state; !again && s_on && state != s_state && !(s_stance && state == 6))
        stops();                                            /* a blow has hit her: her feet are no longer where the step wanted them */
    const V    plain[2] = { node(s_ankleNode[0]).at(), node(s_ankleNode[1]).at() };
    const bool shapes = s_on || s_after > 0, guard = shapes && !s_on && guards();     /* her feet are those of the guard at once */
    if (s_door.on && !shapes)
    {
        through(she, bones, again);
        gives(she, bones, world);
    }
    else if (toDoor && !shapes)
    {
        goesTo(she, bones, again);
        gives(she, bones, world);
    }
    else
    {
        s_door.on = false;
        const int state = g_magSystem.m_scene.m_pc.m_state;
        if (!shapes && own())
        {
            bool other = sways(she, bones, again);
            if (state == 5 || state == 6)
                treads(she, bones, again, true), other = true;
            else if (holds(she, bones, again) || leaves(she, bones))
                other = true;
            other = sinks(she, bones, again) || other;
            if (other)
                gives(she, bones, world);
        }
        else if (!shapes && holds(she, bones, again))
            gives(she, bones, world);
    }
    if (shapes)
    {
        if (own())
            sways(she, bones, again);
        const V    hipsBase = node(s_hip).at();
        const float t = (float)s_t, much = s_on || s_carries ? 1.0f : 1.0f - ease(std::min((float)s_after / (float)AFTER, 1.0f));
        if (s_on && s_t == 1 && !again)                     /* from where she was a moment ago */
            s_fix = s_shown.hips - hipsBase + V{ s_way[1].x, 0.0f, s_way[1].z };
        if (s_on && !again)
            s_last = held(t);
        Held h = s_last;
        float      yaw;
        const bool own_eyes = feel().view == VIEW_EYES && viewRotY(&yaw);
        if (own_eyes && s_kind == ASIDE)                    /* the view stays level, so her arms have to: her legs do the step */
            h.low *= 0.08f, h.lean *= 0.2f, h.bend *= 0.1f;
        const V d = ahead(s_to);

        /* her hips and all that hangs on them */
        const float leaves = s_on ? 1.0f - ease((float)s_t / 6.0f) : 0.0f;
        V           shift = { s_fix.x * leaves, (s_on ? h.low - lift() : 0.0f) + s_fix.y * leaves, s_fix.z * leaves };
        if (!s_on)
        {
            if (s_after == 1 && !again)
                s_fix = s_shown.hips - hipsBase;
            shift = { 0.0f, s_fix.y * much, 0.0f };
        }
        const R leans = around(cross(UP, d), h.lean * GRAD * much), twists = around(DOWN, std::clamp(wrap(s_to - heading), -1.0f, 1.0f) * h.twist * GRAD * much);
        const R stoops = around(cross(UP, ahead(heading)), 0.35f * h.bend * GRAD * much);
        const V hips = hipsBase;
        const V ownFoot[2] = { node(s_ankleNode[0]).at(), node(s_ankleNode[1]).at() };         /* the motion's own, before she leans */
        const R ownTurn[2] = { upright(node(s_ankleNode[0]).turn()), upright(node(s_ankleNode[1]).turn()) };
        moves(bones, 0, hips, then(then(twists, stoops), leans), shift);

        /* how hard she is pulled: what hangs on her stays behind */
        const V now = node(s_hip).at();
        if (!again)
        {
            V pull = s_t >= 2 || !s_on ? now - s_hipsWere[0] * 2.0f + s_hipsWere[1] : V{ 0, 0, 0 };
            if (const float hard = length(pull); hard > 9.0f)
                pull = pull * (9.0f / hard);
            if (s_on && s_t == 1)
                s_lateChest = s_lateArms = s_lateCoat = {}, s_hipsWere[0] = now - V{ s_way[1].x, 0.0f, s_way[1].z };
            s_lateChest.step(pull * 0.55f, 0.30f, 0.62f);
            s_lateArms.step(pull * 1.0f, 0.16f, 0.42f);
            s_lateCoat.step(pull * 0.9f, 0.20f, 0.42f);
            s_hipsWere[1] = s_hipsWere[0];
            s_hipsWere[0] = now;
        }
        const auto level = [](V a, float most) { a.y = 0.0f; const float l = length(a); return l > most ? a * (most / l) : a; };

        /* her back, in two parts; her head stays upright on it */
        const V chestOff = level(s_lateChest.x, 14.0f) * (much * (own_eyes ? 0.35f : 1.0f));
        const R back = then(around(cross(UP, ahead(heading)), 0.5f * h.bend * GRAD * much), arc(UP, UP * 46.0f + chestOff, 0.5f));
        const R turnsBack = around(DOWN, -0.6f * std::clamp(wrap(s_to - heading), -1.0f, 1.0f) * h.twist * GRAD * much);
        moves(bones, s_spine, node(s_spine).at(), then(back, turnsBack));
        moves(bones, s_chest, node(s_chest).at(), back);
        const R up_ = around(cross(UP, ahead(heading)), -0.75f * h.bend * GRAD * much), up2 = around(cross(UP, d), -0.5f * h.lean * GRAD * much);
        moves(bones, s_neck, node(s_neck).at(), then(up_, up2));

        /* her arms */
        const R trunk = then(then(around(cross(UP, ahead(heading)), 1.2f * h.bend * GRAD * much), leans), arc(UP, UP * 46.0f + chestOff));
        const V f = ahead(heading), r = right(heading);
        for (int side = 0; side < 2; side++)
        {
            const int   role = side == s_first ? 0 : 1;
            const float weight = s_stance ? 0.0f : h.arms * much, away = side == 0 ? 1.0f : -1.0f;
            const auto  points = [&](float swing, float out) {
                const float cs = std::cos(swing * GRAD), ss = std::sin(swing * GRAD), co = std::cos(out * GRAD), so = std::sin(out * GRAD);
                return by(DOWN * (cs * co) + f * (ss * co) + r * (away * so), trunk);
            };
            const V hangs = level(s_lateArms.x, 26.0f) * (much * (!s_stance ? 1.0f : s_light && !own_eyes ? 0.45f : 0.18f));       /* weapon and arms come a little late; before her eyes they stay calm */
            const V a = node(s_upper[side]).at(), b = node(s_fore[side]).at(), c = node(s_hand[side]).at();
            V       upper = whole(b - a), fore = whole(c - b);
            const V wantsUpper = points(h.swing[role], h.out[role]), wantsFore = points(h.swing[role] + h.elbow[role], h.out[role] * 0.5f);
            V       toUpper = whole(mix(upper, wantsUpper, weight)), toFore = whole(mix(fore, wantsFore, weight));
            toUpper = whole(toUpper * 40.0f + hangs * 0.75f), toFore = whole(toFore * 40.0f + hangs * 0.9f);
            const V bent = cross(upper, fore), now_ = cross(toUpper, toFore);
            const V hingeWas = length(bent) > 0.15f ? whole(bent) : by(r, trunk), hinge = length(now_) > 0.15f ? whole(now_) : hingeWas;
            moves(bones, s_upper[side], a, onto(upper, hingeWas, toUpper, hinge));
            const V b2 = node(s_fore[side]).at(), c2 = node(s_hand[side]).at();
            moves(bones, s_fore[side], b2, onto(c2 - b2, hinge, toFore, hinge));
        }

        /* her legs: each foot where it is to be */
        const Rest &rest = rests(she, s_on ? restMotion(she) : -1);
        V           thighWas[2], thighIs[2];
        for (int side = 0; side < 2; side++)
        {
            Foot   &foot = s_foot[side];
            const M ankleBase = node(s_ankleNode[side]), toeBase = node(s_toe[side]);
            const V top = node(s_thigh[side]).at();
            thighWas[side] = whole(node(s_calf[side]).at() - top);
            V       to = ankleBase.at();
            R       turn = upright(ankleBase.turn());
            float   toes = 0.0f;                            /* her toes stay on the ground while the heel comes up */
            const auto onToes = [&] {                       /* it stands. When she goes too far for the leg, the heel comes up and she is on her toes */
                const float reach = (length(node(s_calf[side]).at() - top) + length(ankleBase.at() - node(s_calf[side]).at())) * 0.994f;
                const V     heel = foot.at - foot.ball, tips = whole(cross(UP, V{ -heel.x, 0.0f, -heel.z }));
                for (float a = 0.0f; a <= 66.0f && length(tips) > 0.5f; a += 3.0f)
                {
                    const R up = around(tips, a * GRAD);
                    to = foot.ball + by(heel, up);
                    turn = then(foot.turn, up);
                    toes = a;
                    if (length(to - top) <= reach)
                        return true;
                }
                return false;
            };
            if (s_on)
            {
                if (foot.now + 1 < foot.count && t >= foot.goes[foot.now + 1].off && !again)
                {
                    foot.now++;
                    foot.at = s_t == 1 ? foot.at : s_shown.ankle[side];
                    foot.turn = s_t == 1 ? foot.turn : s_shown.turn[side];
                    foot.down = false;
                }
                const Swing *goes = foot.now >= 0 ? &foot.goes[foot.now] : nullptr;
                V            target = goes != nullptr ? goes->to + s_slip : foot.at;
                if (goes != nullptr)
                    target.y = floorAt(target, ground) - s_ankle;           /* the floor isn't level everywhere */
                const float under = std::max(ground, target.y + s_ankle);
                const R      flat = goes != nullptr ? footed(rest, side, goes->heading) : foot.turn;
                if (goes != nullptr && t >= goes->on)
                {
                    if (!foot.down && !again)
                    {
                        foot.down = true;
                        foot.at = target;
                        foot.turn = flat;
                        foot.ball = target + (toeBase.at() - ankleBase.at());
                        foot.ball = { target.x + ahead(goes->heading).x * 13.0f, target.y + s_ankle - 1.5f, target.z + ahead(goes->heading).z * 13.0f };
                    }
                    to = foot.at, turn = foot.turn;
                }
                else if (goes != nullptr)
                {
                    const float u = std::clamp((t - goes->off) / (goes->on - goes->off), 0.0f, 1.0f);
                    if (goes->flies)
                    {
                        const float air = std::clamp((t - (float)upAt()) / (float)(downAt() - upAt()), 0.0f, 1.0f);
                        const V     p = airs(side, air), hung = now + right(s_to) * p.x + DOWN * p.y + d * p.z;
                        const float soon = ease((t - goes->off) / 4.0f), late = ease((t - (goes->on - 5.0f)) / 5.0f);
                        to = mix(mix(foot.at, hung, soon), target, late);
                        if (goes->off < (float)upAt() - 0.6f && t < (float)upAt() + 1.0f)       /* it swings through while the other one still pushes: over the ground */
                            to.y = std::min(to.y, ground - s_ankle - 14.0f * std::sin(PI * 0.75f * std::clamp((t - goes->off) / ((float)upAt() + 1.0f - goes->off), 0.0f, 1.0f)));
                        if (goes->on > (float)downAt() + 0.5f && late > 0.0f)       /* it passes the one that stands: over the ground, not along it */
                            to.y = std::min(to.y, ground - s_ankle - 11.0f * std::sqrt(1.0f - late));
                        const float tip = side == s_first ? -14.0f + 34.0f * std::sin(PI * std::min(u * 1.3f, 1.0f)) : 58.0f * std::sin(PI * std::min(0.25f + u * 0.75f, 1.0f));
                        const R     tipped = then(flat, around(cross(UP, d), tip * GRAD * (1.0f - late)));
                        turn = mix(mix(foot.turn, tipped, soon), flat, late);
                    }
                    else
                    {
                        /* up at once, there a little early, and then down */
                        const float there = ease(s_light ? (u - 0.04f) / 0.96f : u * 1.12f);           /* light feet: off the ground first */
                        to = mix(foot.at, target, there);
                        to.y = foot.at.y + (target.y - foot.at.y) * there - goes->high * std::pow(std::sin(PI * u), 0.6f);
                        to.y = std::min(to.y, floorAt(to, ground) - s_ankle - (s_back && !s_light ? 9.0f : 6.0f) * std::sqrt(std::sin(PI * u)));        /* over what lies between */
                        turn = mix(foot.turn, flat, ease(u));
                        turn = then(turn, around(cross(UP, whole(target - foot.at)), (s_light ? 8.0f : s_back ? -14.0f : 20.0f) * GRAD * std::sin(PI * u) * (u < 0.6f ? 1.0f : 0.6f)));
                    }
                    to.y = std::min(to.y, under - s_ankle);
                }
                else
                    to = foot.at, turn = foot.turn;
                if (foot.down || goes == nullptr)
                    onToes();
            }
            else                                            /* it is over: from where they were into the motion */
            {
                const V    own = ownFoot[side];
                const bool running = g_magSystem.m_scene.m_pc.m_state == 2 || g_magSystem.m_scene.m_pc.m_state == 3;
                if (!again)
                {
                    s_ownWent[side] = s_after == 1 ? 0.0f : std::hypot(own.x - s_ownWas[side].x, own.z - s_ownWas[side].z);
                    s_ownWas[side] = own;
                    const bool held_ = s_holds[side];
                    const auto off = [&](int k) { const V d = s_shown.ankle[k] - ownFoot[k]; return std::hypot(d.x, d.z); };
                    if (s_after == 1)
                    {
                        if (side == 0)                      /* she stops: one foot closes up after the other */
                            s_closes = running ? -1 : off(0) > off(1) ? 0 : 1;
                        s_holds[side] = foot.down && (running || (side != s_closes && off(side) > 3.0f)), s_freed[side] = 0;
                    }
                    else if (s_holds[side] && !running && s_closes >= 0 && s_after < AFTER)
                        ;
                    else if (s_holds[side] && (!running || ground - own.y > s_ankle + 4.0f || s_after > LONGEST - 6))
                        s_holds[side] = false;
                    if (s_holds[side] && !onToes())
                        s_holds[side] = false;
                    if (!s_holds[side] && (s_after == 1 || held_))
                    {
                        s_fixFoot[side] = s_shown.ankle[side] - own;
                        s_fixTurn[side] = s_shown.turn[side];
                        s_freed[side] = 0;
                    }
                    s_freed[side] += s_holds[side] ? 0 : 1;
                }
                toes = 0.0f;
                if (guard)
                    to = own, turn = ownTurn[side], s_holds[side] = false, s_freed[side] = AFTER;
                else if (!s_holds[side] || !onToes())
                {
                    const float still = 1.0f - ease((float)s_freed[side] / (float)AFTER);
                    toes = 0.0f;
                    to = own + s_fixFoot[side] * still;
                    if (s_freed[side] < AFTER)              /* a foot that goes is off the ground */
                        to.y -= (running ? std::max(std::min(std::hypot(s_fixFoot[side].x, s_fixFoot[side].z) * 0.3f, 8.0f), s_ownWent[side] > 5.0f ? 6.0f : 0.0f) : std::min(std::hypot(s_fixFoot[side].x, s_fixFoot[side].z) * 0.55f, 13.0f)) * std::sin(PI * (float)s_freed[side] / (float)AFTER);
                    to.y = std::min(to.y, ground - s_ankle);
                    turn = mix(ownTurn[side], s_fixTurn[side], still);
                }
            }
            const V knee = whole(ahead(heading) * 1.0f + whole(V{ turn.x.x, 0.0f, turn.x.z }) * 0.0f + right(heading) * (side == 0 ? 0.12f : -0.12f));
            const V kneeWay = whole(node(s_calf[side]).at() - (top + node(s_ankleNode[side]).at()) * 0.5f);
            V       out = whole(knee + (dot(kneeWay, knee) > 0.0f ? kneeWay * 0.5f : V{ 0, 0, 0 })), hinge = by(right(heading) * -1.0f, leans);
            if (!s_on)                                      /* the motion that has her now knows better: she may be falling */
            {
                const V shin = whole(ankleBase.at() - node(s_calf[side]).at()), own = cross(whole(node(s_calf[side]).at() - top), shin);
                if (length(own) > 0.1f)
                    hinge = whole(own), out = kneeWay;
            }
            bends(bones, s_thigh[side], s_calf[side], s_ankleNode[side], to, out, hinge);
            thighIs[side] = whole(node(s_calf[side]).at() - top);
            /* the foot itself, and its toes as they were on it */
            const V sole = node(s_ankleNode[side]).at();
            const R had = upright(ankleBase.turn());
            const R back_ = { { had.x.x, had.y.x, had.z.x }, { had.x.y, had.y.y, had.z.y }, { had.x.z, had.y.z, had.z.z } };
            const R whole_ = then(back_, turn);
            node(s_ankleNode[side]).turn(turn);
            for (std::size_t i = (std::size_t)s_ankleNode[side] + 1; i < bones.size(); i++)
                if (under((int)i, s_ankleNode[side]))
                {
                    const M &base = (int)i == s_toe[side] ? toeBase : bones[i];
                    R        r2 = then(upright(base.turn()), whole_);
                    const V  p = sole + by(base.at() - ankleBase.at(), whole_);
                    if (toes > 0.0f)
                        r2 = then(r2, around(whole(cross(UP, V{ foot.ball.x - foot.at.x, 0.0f, foot.ball.z - foot.at.z })), -toes * GRAD));
                    bones[i].turn(r2);
                    bones[i].put(p);
                }
        }

        hem(bones, thighWas, thighIs, heading, level(s_lateCoat.x, 26.0f) * much);
        if (own())
            sinks(she, bones, again);

        if (guard && own() && g_magSystem.m_scene.m_pc.m_state != 10 && g_magSystem.m_scene.m_pc.m_state != 4 && g_magSystem.m_scene.m_pc.m_state != 1)
            treads(she, bones, again, false);
        else if (guard)
            holds(she, bones, again);
        gives(she, bones, world);
        if (s_carries && !again && !s_on)
        {
            float from = 0.0f, to = 0.0f;
            MagLifePC &pc = g_magSystem.m_scene.m_pc;
            if (pc.m_state == 10)
                pc.getHitFrameRange(&from, &to);
            s_after = 1;                                    /* it stays at its second step, and fades from there */
            s_carries = pc.m_state == 10 && she->getMotionFrame() <= to;
        }
        if (!s_on && !again && ++s_after > AFTER && ((s_freed[0] >= AFTER && s_freed[1] >= AFTER) || s_after > LONGEST))
            s_after = 0;
    }

    /* what a foot on the ground slides; and how she was drawn, for the next step */
    const bool firm = shapes || guards();
    for (int side = 0; side < 2; side++)
    {
        const V    ball = node(s_toe[side]).at();
        const float under = firm ? floorAt(ball, ground) : ground;
        const bool  stands_ = under - node(s_ankleNode[side]).at().y < s_ankle + 2.5f && under - ball.y < 5.0f;
        if (!again)
        {
            if (stands_ && s_stood[side] && firm)
                s_slidNow[side] += std::hypot(ball.x - s_stoodAt[side].x, ball.z - s_stoodAt[side].z);
            else
                s_slidNow[side] = 0.0f;
            s_slid = std::max(s_slid, s_slidNow[side]);
            s_stood[side] = stands_;
            s_stoodAt[side] = ball;
        }
        s_shown.ankle[side] = node(s_ankleNode[side]).at();
        s_shown.ball[side] = ball;
        s_shown.turn[side] = upright(node(s_ankleNode[side]).turn());
    }
    s_shown.hips = node(s_hip).at();
    for (int side = 0; side < 2; side++)
    {
        const V f = ahead(heading), r = right(heading), a = node(s_upper[side]).at(), b = node(s_fore[side]).at(), c = node(s_hand[side]).at(), way[2] = { whole(b - a), whole(c - b) };
        for (int k = 0; k < 2; k++)
            s_shown.arm[side][k] = { dot(way[k], r), dot(way[k], DOWN), dot(way[k], f) };
    }
    if (!again)
    {
        const V root = { she->m_trans[0], 0.0f, she->m_trans[2] };
        s_went = s_shown.frame == frame - 1 ? root - s_was : V{ 0.0f, 0.0f, 0.0f };
        s_was = root;
        const float chest = wrap(yawOf(upright(node(s_chest).turn())) - heading) / GRAD;
        s_chestMost[0] = std::min(s_chestMost[0], chest), s_chestMost[1] = std::max(s_chestMost[1], chest);
        s_wide = std::max(s_wide, std::hypot(s_shown.ankle[0].x - s_shown.ankle[1].x, s_shown.ankle[0].z - s_shown.ankle[1].z));
        s_stoodNow = length(s_went) < 0.6f ? s_stoodNow + 1 : 0;
        s_stoodMost = std::max(s_stoodMost, s_stoodNow);
    }
    if (!shapes)
        s_hipsWere[1] = s_hipsWere[0], s_hipsWere[0] = s_shown.hips;
    if (!shapes && !she->isBlendIn() && g_magSystem.m_scene.m_pc.m_state == 1)
        s_ankle += (std::clamp(ground - (plain[0].y + plain[1].y) * 0.5f, 2.0f, 12.0f) - s_ankle) * 0.2f;
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (s_log && shapes && !again)
        std::fprintf(stderr, "ror15shape %d act %d step %d after %d floor %.1f under %.1f %.1f hips %.1f high | R %.1f up %s slid %.1f | L %.1f up %s slid %.1f\n", frame, (int)s_kind, s_t, s_after, ground, floorAt(s_shown.ankle[0], ground), floorAt(s_shown.ankle[1], ground), ground - s_shown.hips.y, ground - s_shown.ankle[0].y - s_ankle,
                     s_stood[0] ? "stands" : "-", s_slidNow[0], ground - s_shown.ankle[1].y - s_ankle, s_stood[1] ? "stands" : "-", s_slidNow[1]);
    s_shown.frame = frame;
}

/* ---- the same, for the game's own walk ---- */
bool light(MagLifePC *pc)
{
    if (!own() || pc->m_actor == nullptr)
        return false;
    learn(pc->m_actor);
    return s_knows;
}

bool lonely(DogActor *she)                                  /* and that for a moment already, so that she doesn't turn her back on somebody who steps behind a corner */
{
    static int  s_asked = -100, s_since;
    static bool s_somebody;
    const int   frame = gameStep();
    if (frame - s_asked >= 4 || frame < s_asked)
    {
        s_since = frame - s_asked > 12 ? 0 : s_since;
        s_somebody = someNear(she);
        s_since = s_somebody ? 0 : s_since + frame - s_asked;
        s_asked = frame;
    }
    return !s_somebody && s_since >= 0;
}

void turnsAlong(DogActor *she, float way)
{
    const float off = wrap(way - she->m_rotate[1]), step = std::clamp(off * 0.28f, -11.0f * GRAD, 11.0f * GRAD);
    if (std::fabs(off) < 0.5f * GRAD)
        return;
    const float now = wrap(she->m_rotate[1] + step);
    she->m_rotate[1] = now >= PI ? -PI : now;
    she->m_dirty = 1;
    she->addBaseRotY(step);
}

bool walks(MagLifePC *pc, float way)
{
    if (!light(pc))
        return false;
    const int frame = gameStep();
    const bool fresh = frame - s_walkedAt > 1;
    if (fresh)                                              /* out of a step, a blow or a run: what she had goes on */
    {
        const float had = length(s_went), most = (feel().armed_walk != 0.0f ? QUICK : 1.4f) * PACE;
        s_wish = had > most ? s_went * (most / had) : s_went;
    }
    s_walkedAt = frame;
    /* she sees where she goes: forwards as quick as ever, sideways a little slower, backwards slowest */
    const float along = std::cos(wrap(way - pc->m_actor->m_rotate[1])), sees = feel().way_paces != 0.0f ? 0.9f + 0.1f * along : 1.0f;
    /* the stick a little: as slow as ever. All the way: twice that forwards, half as much more aside, and back hardly more */
    const float push = feel().armed_walk != 0.0f && pc->m_health < 2 ? std::clamp((pc->m_stick_mag - 0.45f) / 0.45f, 0.0f, 1.0f) : 0.0f, quick = 1.0f + push * (QUICK - 1.0f) * (0.575f + 0.425f * along);
    static float s_kept = NAN;                              /* half a turn was asked for with the stick held: she faces that way until it is let go or points somewhere else */
    if (frame - s_round.at <= 18 && frame >= s_round.at)
        s_kept = way;
    else if (fresh || !(std::fabs(wrap(way - s_kept)) < 0.7f))
        s_kept = NAN;
    if (feel().armed_turns != 0.0f && feel().view != VIEW_EYES && s_eager >= 1.0f && std::isnan(s_kept) && lonely(pc->m_actor))      /* nobody to keep an eye on: she turns to where she goes */
        turnsAlong(pc->m_actor, way);
    s_wish = mix(s_wish, ahead(way) * (PACE * s_eager * sees * quick), feel().armed_walk != 0.0f ? 0.35f : 0.55f);
    const float move[4] = { s_wish.x, 0.0f, s_wish.z, 1.0f };
    pc->moveBy(move, pc->m_actor->m_trans_ofs[1], 0.0f);
    return true;
}

float low()
{
    return s_low;
}

void eager(float much)
{
    s_eager = much;
}

void rounds(int step, float by, float left)
{
    if (step == 1)
        s_round = {}, s_round.on = own();
    s_round.at = gameStep();
    s_round.t = step;
    s_round.by = by, s_round.left = left;
}

/* What she had of a pace runs out, and she comes over the foot that has landed. */
void shifts(MagLifePC *pc, int steps)
{
    V goes_ = { 0, 0, 0 };
    if (length(s_wish) > 0.1f && gameStep() - s_walkedAt <= 12)
        goes_ = s_wish = s_wish * 0.45f;
    if (s_round.on)
        goes_ = goes_ + s_round.needs * (1.0f / (float)std::max(steps, 1));
    if (const float far = length(goes_); far > 4.5f)
        goes_ = goes_ * (4.5f / far);
    const float move[4] = { goes_.x, 0.0f, goes_.z, 1.0f };
    pc->moveBy(move, pc->m_actor->m_trans_ofs[1], 0.0f);
}

void glides(MagLifePC *pc, float *move)
{
    static int s_at = -10;
    const int  frame = gameStep();
    if (pc->m_state != 5 || s_on || !light(pc) || (frame - s_walkedAt > 2 && frame - s_at > 2) || length(s_wish) < 0.1f)
        return;
    s_at = frame;
    s_wish = s_wish * 0.45f;
    move[0] += s_wish.x;
    move[2] += s_wish.z;
}

bool trod(const void *who)
{
    if (who != &g_magSystem.m_scene.m_pc)
        return false;
    const bool now = s_trod;
    s_trod = false;
    return now;
}

float slides()
{
    return s_slid;
}

float leaf()
{
    return s_leaf;
}

int   falls() { return s_falls; }
int   hops() { return s_same; }
bool  somebody()
{
    DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    return she == nullptr || !lonely(she);
}
float chestWent() { return std::max(s_chestMost[1] - s_chestMost[0], 0.0f); }
float wide()
{
    return s_wide;
}

int stood()
{
    return s_stoodMost;
}

void mark()
{
    s_slid = s_wide = 0.0f;
    s_falls = s_same = 0, s_chestMost[0] = 90.0f, s_chestMost[1] = -90.0f;
    s_stoodNow = s_stoodMost = 0;
    s_slidNow[0] = s_slidNow[1] = 0.0f;                     /* what was before it doesn't count */
    s_leaf = 999.0f;
}
} // namespace ror15::acts
