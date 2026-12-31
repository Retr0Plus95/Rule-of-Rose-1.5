/* She throws herself out of the way (sprawl.h). The roll before it, over her shoulder and up into the run, looked like a warrior's (838). Everything here is a piece of the
 * disc: she falls as in 2006 when a blow strikes her down from behind, and gets up as she does there: onto her hands, onto her knees, one foot under her, and up, her eyes ahead last.
 * For a day two scenes of 2006 were in it, in which she looks round for him who is after her. They turn her whole body, there and back, in the time she needs to get up here: with her
 * head over her shoulder it "looked demonic" (907). So she has one direction now, the one she threw herself in. */
#include "ror15/sprawl.h"
#include "ror15/carry.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/figure.h"
#include "ror15/heavy.h"
#include "ror15/moves.h"
#include "ror15/poses.h"
#include "ror15/ror15.h"
#include "ror15/tuned.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ror15::sprawl
{
using namespace bones;
using poses::Body;

namespace
{
#define PART(name, number, text) TUNED float name = number;
#include "ror15/sprawl.def"
#undef PART

constexpr V SIDE_WAY = { 1.0f, 0.0f, 0.0f }, AHEAD = { 0.0f, 0.0f, 1.0f }, UP = { 0.0f, -1.0f, 0.0f };       /* y is the smaller the higher */
constexpr float HEAVY = 12.0f, HEAVIEST = 18.0f;

struct Key { float at, frame; };                /* at this step of the move that picture of the motion */
using Track = std::array<Key, 7>;
TUNED Track FALLS = { { { 0, 4 }, { 3, 9 }, { 6, 13 }, { 8, 15 }, { 10, 18 }, { 13, 22 }, { 16, 24 } } };
constexpr const char *RISE = "dmgb_out__x";      /* every dress of hers has this one */
TUNED Track RISES = { { { 13, 4 }, { 17, 13 }, { 21, 22 }, { 25, 32 }, { 30, 50 }, { 36, 74 }, { 45, 104 } } };
TUNED float FROM = 13.0f, WHOLE = 18.0f;         /* the fall goes over into it between these steps */

struct Throw
{
    bool  on = false, weak = false, flips = false, landed = false;
    int   t = 0;
    float p = 0.0f, slower = 1.0f, hurries = 0.0f;              /* where in the move she is, in steps of the plain one; from the floor on it goes slower with what she holds */
    float to = 0.0f, low = 0.0f, comes = 0.0f;
    Body  lay, stands;
    V     owes = { 0, 0, 0 };                   /* she crawls: so far her hands and knees push her on, in the next step */
    std::array<V, 6> touch{};                   /* her hands, knees and feet in the last step */
    V     points = { 1, 0, 0 };                 /* the way of what she holds */
    int   touched = -1, shaped = -1, pointed = -1;
} s;
int   s_end = -1000, s_lasted;
bool  s_right;

const bool s_log = std::getenv("ROR15_LOG") != nullptr;

float wrap(float a) { return std::remainder(a, 2.0f * PI); }
R     heading(float a) { return { { std::cos(a), 0.0f, -std::sin(a) }, { 0.0f, 1.0f, 0.0f }, { std::sin(a), 0.0f, std::cos(a) } }; }

float frame(const Track &track, float p)
{
    if (p <= track[0].at)
        return track[0].frame;
    for (std::size_t i = 1; i < track.size(); i++)
        if (p <= track[i].at)
            return track[i - 1].frame + (track[i].frame - track[i - 1].frame) * (p - track[i - 1].at) / std::max(track[i].at - track[i - 1].at, 0.01f);
    return track.back().frame;
}

bool lies(DogActor *who, const char *motion, float at, Body *out)
{
    if (!poses::of(who, motion, at, out))
        return false;
    if (s.flips)
        *out = poses::otherSide(*out);
    return true;
}

/* Which way it points from her hand, so that neither end of it goes into her: of all level ways and some that rise, the one that is furthest from her body and her legs.
 * Of two that are as good the one nearer to where it points already, and it swings there, it doesn't jump. */
V keepsOff(const figure::Figure &f, const M *all, V was, const carry::Thing &thing, V axis, const R &hangs, V grip)
{
    struct Part { V a, b; float thick; };
    const Part body[] = { { all[f.pelvis].at(), all[f.chest].at(), 14.0f }, { all[f.chest].at(), all[f.head].at() + whole(all[f.head].at() - all[f.neck].at()) * 12.0f, 12.0f },
                          { all[f.leg[0].upper].at(), all[f.leg[0].lower].at(), 10.0f }, { all[f.leg[1].upper].at(), all[f.leg[1].lower].at(), 10.0f },
                          { all[f.leg[0].lower].at(), all[f.leg[0].end].at(), 7.0f },    { all[f.leg[1].lower].at(), all[f.leg[1].end].at(), 7.0f },
                          { all[f.arm[1].upper].at(), all[f.arm[1].lower].at(), 5.0f },  { all[f.arm[1].lower].at(), all[f.arm[1].end].at(), 5.0f } };
    float      from = 0.0f, to = 0.0f;
    for (const std::array<float, 3> &q : thing.points)
    {
        const float along = dot(by(V{ q[0] - thing.middle[0], q[1] - thing.middle[1], q[2] - thing.middle[2] }, hangs), axis);
        from = std::min(from, along), to = std::max(to, along);
    }
    V     best = was;
    float most = -1.0e6f;
    for (const float up : { 0.0f, 0.3f, 0.7f })
        for (int i = 0; i < 24; i++)
        {
            const float a = 2.0f * PI * (float)i / 24.0f;
            const V     way = whole({ std::sin(a), -up, std::cos(a) });
            float       off = 1.0e6f;
            for (int k = 0; k <= 8; k++)
                for (const Part &part : body)
                {
                    const V     p = grip + way * (from + (to - from) * (float)k / 8.0f), along = part.b - part.a;
                    const float t = std::clamp(dot(p - part.a, along) / std::max(dot(along, along), 1.0f), 0.0f, 1.0f);
                    off = std::min(off, length(p - part.a - along * t) - part.thick);
                }
            const float turns = std::acos(std::clamp(dot(way, was), -1.0f, 1.0f)) / GRAD, good = std::min(off, OFF) - turns * 0.03f - up * 4.0f;
            if (good > most)
                most = good, best = way;
        }
    const float turns = std::acos(std::clamp(dot(best, was), -1.0f, 1.0f)) / GRAD;
    return whole(by(was, arc(was, best, std::min(1.0f, SWINGS / std::max(turns, 0.1f)))));
}

/* What she holds is turned that way in her hand. How low it reaches: y of her model, down is more. */
float bears(DogActor *who, M *all, float much)
{
    constexpr float NOTHING_THERE = -1.0e6f;
    constexpr V     PALM = { 7.2f, 1.8f, 0.0f }, PALM_UP = { 0.07f, 0.15f, 0.985f };
    const figure::Figure *const f = figure::of(who);
    const int                   holds_ = who->getNodeIndexByName("p_hn_r");
    if (f == nullptr || holds_ < 0 || g_gamMan.m_equipItem == 0xa00 || g_gamMan.m_equipItem <= 0)
        return NOTHING_THERE;
    const int hand = f->arm[0].end;
    const R   right_ = upright(all[hand].turn()), hangs = upright(all[holds_].turn());
    const V   palm = back(all[hand].at() + by(PALM, right_) - all[holds_].at(), hangs), up = back(by(PALM_UP, right_), hangs);
    const carry::Thing *thing = carry::thing(who, &palm.x, &up.x);
    if (thing == nullptr)
        return NOTHING_THERE;
    const V axis = by({ thing->axis[0], thing->axis[1], thing->axis[2] }, hangs);
    if (s.pointed != s.t)
    {
        s.points = keepsOff(*f, all, s.t < 2 ? axis : s.points, *thing, axis, hangs, all[holds_].at() + by({ thing->middle[0], thing->middle[1], thing->middle[2] }, hangs));
        s.pointed = s.t;
    }
    f->tree.moves(all, hand, all[hand].at(), arc(axis, s.points, much));
    const R lies_ = upright(all[holds_].turn());
    float   low = NOTHING_THERE;
    for (const std::array<float, 3> &q : thing->points)
        low = std::max(low, by(V{ q[0], q[1], q[2] }, lies_).y + all[holds_].at().y);
    return low;
}

float lowestOf(DogActor *who, const M *all)
{
    float low = poses::lowest(who, all);
    for (const char *const toe : { "Bip01 R Toe0", "Bip01 L Toe0" })
        if (const int no = who->getNodeIndexByName(toe); no >= 0)
            low = std::max(low, all[no].at().y + 1.5f);
    return low;
}

void heard(const char *name, float loud, int lasts = 0)
{
    ears::plays(name, g_magSystem.m_scene.m_pc.m_actor->m_trans, { loud, 300.0f, 1500.0f, 0.0f, 0.0f, 1.0f, lasts });
}

/* Her dress, through all of it: before her it goes with the thigh that is further ahead, behind her with the one that is further back, at her sides with that leg.
 * As the scenes have it a knee comes through, for there she takes her time; and skirt.cpp only lifts what already lies right. */
void drapes(Body &b, float much, float behind = 1.0f)
{
    using namespace poses;
    const R &stood = s.stands.turn[PELVIS], &is = b.turn[PELVIS];
    const V  ahead = back(AHEAD, stood), down = back(UP * -1.0f, stood);
    V        leg[2];                            /* the way of each thigh, seen from her hips */
    float    out[2];
    for (int side = 0; side < 2; side++)
    {
        leg[side] = back(by(back(UP * -1.0f, s.stands.turn[THIGH_R + side]), b.turn[THIGH_R + side]), is);
        out[side] = std::atan2(dot(leg[side], ahead), dot(leg[side], down));
        if (out[side] < -2.0f)
            out[side] += 2.0f * PI;
    }
    const int before = out[0] > out[1] ? 0 : 1;
    for (int i = 0; i < CLOTH; i++)
    {
        const int   own = i < 6 ? i / 3 : (i - 6) / 2 % 2, like = i < 6 ? before : 1 - before;
        const float part = i < 6 ? DRAPES_FRONT : i < 10 ? 0.0f : DRAPES_BEHIND;
        const V     goes_ = whole(mix(leg[own], leg[like], part));
        const R     hangs = { back(s.stands.cloth[i].x, stood), back(s.stands.cloth[i].y, stood), back(s.stands.cloth[i].z, stood) };
        const V     across = back(SIDE_WAY, stood);
        const R     falls = i < 6 ? NONE : i < 10 ? around(ahead, (own == 0 ? 1.0f : -1.0f) * DRAPES_IN * GRAD) : around(across, DRAPES_DOWN * GRAD);     /* she lies on her face: it falls onto her legs */
        const float so = i < 6 ? much : i < 10 ? much * (0.4f + 0.6f * behind) : much * behind;
        b.cloth[i] = mix(b.cloth[i], then(then(then(hangs, falls), arc(down, goes_, i < 6 ? 1.0f : i < 10 ? DRAPES_SIDE : DRAPES_BACK)), is), so);
    }
}

/* In the air and as she lies there she keeps her knees together: in 2006 they fly apart. */
void closes(Body &b, float much)
{
    using namespace poses;
    const V side_ = by(back(SIDE_WAY, s.stands.turn[PELVIS]), b.turn[PELVIS]);
    for (int side = 0; side < 2; side++)
    {
        const V way = by(back(UP * -1.0f, s.stands.turn[THIGH_R + side]), b.turn[THIGH_R + side]);
        const float out = dot(way, side_), may = std::clamp(out, -0.05f, 0.05f);
        const R     r = arc(way, way - side_ * ((out - may) * much));
        for (const int i : { THIGH_R, CALF_R, FOOT_R })
            b.turn[i + side] = then(b.turn[i + side], r);
    }
}

/* On the floor her body goes as her hands, knees and feet push it: what is down stays where it is. */
void pushes(const figure::Figure &f, const M *all, float floor)
{
    constexpr float NEAR = 9.0f;
    const std::array<V, 6> is = { all[f.arm[0].end].at(), all[f.arm[1].end].at(), all[f.leg[0].lower].at(), all[f.leg[1].lower].at(), all[f.leg[0].end].at(), all[f.leg[1].end].at() };
    static std::array<V, 6> s_before;
    if (s.touched != s.t)
        s_before = s.touch, s.touched = s.t;
    s.touch = is;
    if (s.t < 2)
        return;
    V     sum = { 0, 0, 0 };
    float all_ = 0.0f;
    for (std::size_t i = 0; i < is.size(); i++)
    {
        const float high = std::max(floor - is[i].y, floor - s_before[i].y), w = 1.0f - share(high, NEAR, NEAR + 9.0f);
        sum = sum + (s_before[i] - is[i]) * w, all_ += w;
    }
    s.owes = all_ > 0.01f ? V{ sum.x / all_, 0.0f, sum.z / all_ } * share(s.p, LANDS, LIES) : V{ 0, 0, 0 };
    if (const float far = length(s.owes); far > 9.0f)
        s.owes = s.owes * (9.0f / far);
}
} // namespace

bool  on() { return s.on && moves::throws(); }
bool  safe() { return on() && s.t <= (int)(s.weak ? SAFE_WEAK : SAFE); }
float view() { return on() && s.p > 2.0f && s.p < 30.0f ? VIEW : 0.0f; }
float holds() { return on() ? 1.0f - share(s.p, LASTS - 5.0f, LASTS) : 0.0f; }
int   lasted() { return s_lasted; }
const char *how() { return s_right ? "right" : "left"; }

const char *does()
{
    return !on() ? "no" : s.p < LANDS ? "flies" : s.p < LIES ? "slides" : s.p < 23.0f ? "lies" : "up";
}

void rested()
{
    s = {};
    s_end = -1000, s_lasted = 0;
}

bool begins(MagLifePC *pc, float to, bool weak)
{
    DogActor &who = *pc->m_actor;
    Throw     n;
    s.flips = false;
    if (who.getNodeMatrixPtr(0) == nullptr || !poses::ready(&who) || !poses::of(&who, "wait", 0.0f, &n.stands))
        return false;
    const M *all = reinterpret_cast<const M *>(who.getNodeMatrixPtr(0));
    n.on = true;
    n.weak = weak || pc->m_health >= 2;
    n.to = to;
    n.lay = poses::seen(&who, all);
    n.low = poses::lowest(&who, all) + who.m_trans_ofs[1];
    /* to that side she comes down on that hip; straight on, over the foot that stands ahead */
    const float turn = wrap(to - who.m_rotate[1]);
    const bool  right = std::fabs(turn) > 0.4f ? turn > 0.0f : n.lay.foot[0].z > n.lay.foot[1].z;
    n.flips = !right;
    s_right = right;
    for (R &r : n.lay.turn)
        r = then(r, heading(-turn));
    for (R &r : n.lay.cloth)
        r = then(r, heading(-turn));
    const float pulls = heavy::weighs();
    n.slower = (n.weak ? WEAK_UP : 1.0f) * (pulls >= HEAVIEST ? HEAVIEST_UP : pulls >= HEAVY ? HEAVY_UP : 1.0f) * (gameStep() - s_end < (int)AGAIN ? AGAIN_UP : 1.0f);
    n.comes = std::hypot(moves::pace()[0], moves::pace()[1]);
    who.m_rotate[1] = to >= PI ? -PI : to;
    who.addBaseRotY(turn);
    pc->changeMotion(0.5f / 60.0f, "wait", 0, nullptr, 0);      /* there she will stand at the end of it */
    s = n;
    if (s_log)
        std::fprintf(stderr, "ror15sprawl %d throws herself, on her %s side, %.2f slower up%s\n", gameStep(), right ? "right" : "left", (double)s.slower, s.weak ? ", weak" : "");
    return true;
}

bool goes(MagLifePC *pc)
{
    s.t++;
    s.hurries += ((pc->m_stick_mag > 0.0f ? 1.0f : 0.0f) - s.hurries) * 0.3f;
    s.p += s.p < LIES ? 1.0f : 1.0f / s.slower;
    if (s.t == 2)
        heard("SE_PC_BREATH_EMPTY", 90.0f, 19);      /* one gasp: by itself this one goes on and on */
    const float flies = s.weak ? FLIES_WEAK : FLIES, u = std::clamp((s.p - LANDS) / std::max(LIES - LANDS, 1.0f), 0.0f, 1.0f);
    const float pace = s.p <= LANDS ? s.comes + (flies - s.comes) * share(s.p, 0.0f, 3.0f) : SLIDES * (s.weak ? 0.6f : 1.0f) * (1.0f - u) * (1.0f - u);
    const V     way = by(AHEAD * pace + s.owes, heading(s.to));
    const float move[4] = { way.x, 0.0f, way.z, 1.0f };
    pc->moveBy(move, pc->m_actor->m_trans_ofs[1], 0.0f);
    s.owes = { 0, 0, 0 };
    if (!s.landed && s.p >= LANDS)
        s.landed = true, heard("hoff_bodyfall|SE_FALL", 100.0f, 24);
    if (s.p < (pc->m_stick_mag > 0.0f ? OFF_SHE_GOES : LASTS))
        return true;
    s.on = false;
    s_end = gameStep(), s_lasted = s.t;
    return false;
}

bool lands() { return on() && s.landed && s.p < LANDS + 1.0f; }

void shape(DogActor *who)
{
    using namespace poses;
    const figure::Figure *const f = figure::of(who);
    if (f == nullptr)
        return;
    M          *all = reinterpret_cast<M *>(who->getNodeMatrixPtr(0));
    const Body  up = seen(who, all);
    const float p = s.p, ends = lowest(who, all) + who->m_trans_ofs[1], turns_ = s.flips ? -1.0f : 1.0f;        /* 1: her right hip goes down */
    Body        fall, rises;
    if (!lies(who, "dmgb_in__x", frame(FALLS, p), &fall) || !lies(who, RISE, frame(RISES, p), &rises))
        return;
    const auto over = [](const Body &a, const Body &b, float t) { return t <= 0.0f ? a : t >= 1.0f ? b : jointly(a, b, t, mix(a.turn[ROOT], b.turn[ROOT], t)); };
    /* in the air: her arms out before her, and that hip on its way down */
    const float reaches = share(p, 0.0f, 4.0f) * (1.0f - share(p, 7.0f, LANDS + 1.0f));
    for (int i = UPPER_R; i <= FINGERS_L; i++)
        fall.turn[i] = then(fall.turn[i], around(SIDE_WAY, REACH * GRAD * reaches));
    closes(fall, CLOSES);
    drapes(fall, DRAPES);
    fall = over(s.lay, fall, share(p, 0.0f, 4.0f));
    drapes(rises, DRAPES_UP * (1.0f - share(p, LASTS - 10.0f, LASTS - 2.0f)), 0.0f);          /* behind her it falls as in 2006: pulled along, it tore open there on her hands and knees */
    Body        b = over(fall, rises, share(p, FROM, WHOLE));
    const float rolls = turns_ * SIDE * GRAD * share(p, 2.0f, LANDS) * (1.0f - share(p, LANDS + 1.0f, LIES + 2.0f));
    if (rolls != 0.0f)
        b = jointly(b, b, 0.0f, then(b.turn[ROOT], around(AHEAD, rolls)));
    b = over(b, up, share(p, LASTS - 9.0f, LASTS) * (1.0f - 0.8f * s.hurries));
    if (g_gamMan.m_equipItem > 0 && g_gamMan.m_equipItem != 0xa00)      /* her right hand stays closed round what she holds */
        b.turn[FINGERS_R] = then(then(up.turn[FINGERS_R], R{ { up.turn[HAND_R].x.x, up.turn[HAND_R].y.x, up.turn[HAND_R].z.x }, { up.turn[HAND_R].x.y, up.turn[HAND_R].y.y, up.turn[HAND_R].z.y }, { up.turn[HAND_R].x.z, up.turn[HAND_R].y.z, up.turn[HAND_R].z.z } }), b.turn[HAND_R]);
    b.root = up.root;
    wears(who, all, b);
    walksOn(who, all, b);
    const float much = share(p, 0.0f, 5.0f) * holds();
    const float thing = bears(who, all, much), floor = s.low + (ends - s.low) * share(p, 0.0f, 8.0f);
    b.root.y += floor - HOP * (s.weak ? 0.5f : 1.0f) * std::sin(PI * std::clamp(p / LANDS, 0.0f, 1.0f)) - std::max(lowestOf(who, all), thing) - who->m_trans_ofs[1];
    wears(who, all, b);
    walksOn(who, all, b);
    pushes(*f, all, floor - who->m_trans_ofs[1]);
    b.root = b.root + s.owes;
    wears(who, all, b);
    walksOn(who, all, b);
    bears(who, all, much);
    if (s_log && s.shaped != s.t)
        std::fprintf(stderr, "ror15sprawl %d step %d at %.1f, %s, root %.1f, thing %.1f, crawls %.1f %.1f\n", gameStep(), s.shaped = s.t, (double)p, does(), (double)b.root.y, (double)thing, (double)s.owes.x, (double)s.owes.z);
}
} // namespace ror15::sprawl
