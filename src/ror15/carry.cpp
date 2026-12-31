/* What she holds, beside her own body (carry.h).
 *
 * A point is in a body when the body is all round it: the angles under which it sees all its triangles add up to a whole sphere. That holds for a
 * model with small gaps too, and hers has some, at her wrists and under her coat. How deep it is in there is how far the nearest triangle is. */
#include "ror15/acts.h"
#include "ror15/carry.h"
#include "ror15/skirt.h"
#include "ror15/ask.h"
#include "ror15/eyes.h"
#include "ror15/feel.h"
#include "ror15/fingers.h"
#include "ror15/ror15.h"
#include "ror15/tuned.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <vector>

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_i3dmesh.h"

namespace ror15::carry
{
namespace
{
constexpr float NEAR_PALM = 14.0f;              /* cm: so much of it is the handle */
constexpr float FINE = 2.5f;                    /* cm between two points of what she holds */
constexpr float SLEEVE = 1.5f;                  /* cm between two points of a sleeve, for the watcher */
constexpr float DEEP = 1.0f, AWAY = 6.0f;       /* cm: less can't be seen; her palm is a few cm over the middle of a handle */
constexpr float PALM = 8.0f;                    /* cm from her wrist */
constexpr int   BOTH = 3;                       /* the kind of weapon that is held with both hands (getWeaponType) */

using P = std::array<float, 3>;
struct Tri
{
    P     a, b, c;
    int   bone;
    P     middle = {};                          /* and how far its corners are from there: most triangles are left out by that */
    float size = 0.0f;
};
enum Piece { TRUNK, ARM, NOTHING };

const I3rRoot     *s_root, *s_thing;
int                s_item = -1;
Thing              s_shape;
std::vector<Piece> s_piece;                     /* of each bone */
std::vector<char>  s_head;                      /* her head and what hangs on it */
std::vector<P>     s_points;                    /* of what she holds, in its own space */
std::vector<Tri>   s_faces;                     /* and its triangles there */
bool               s_on;
float              s_skinIn;                    /* her own hands in her body: how deep, and what of them */
std::string        s_skinWhere = "nowhere";
int                s_frame = -1, s_steps, s_armSteps, s_handSteps, s_seen;
float              s_in, s_arm, s_hand, s_limb;
int                s_limbSteps;
std::string        s_where = "nowhere", s_limbWhere = "nowhere", s_lies = "nothing";
float              s_strikes;                      /* its edge beside the way it goes, while a blow counts: added up over */
TUNED float        SCISSORS_FIT = 0.55f;           /* of a metre */
TUNED float        TURNS_IN = 0.25f, TURNS_BACK = 0.1f;        /* of the way, in a step: into her blow, and out of it */
float              s_turned = 0.0f, s_shapeTurned;             /* degrees round its handle: now, and when its points were asked for */
float              s_turn[2];                      /* the same as a turn round its handle, with its sign: cos and sin, added up */
int                s_struck;                       /* so many steps */
P                  s_headWas;
int                s_headAt = -10;

P     operator-(const P &a, const P &b) { return { a[0] - b[0], a[1] - b[1], a[2] - b[2] }; }
P     along(const P &a, const P &b, float t) { return { a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t }; }
float dot(const P &a, const P &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float length(const P &a) { return std::sqrt(dot(a, a)); }
P     cross(const P &a, const P &b) { return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] }; }

P times(const float *p, const float *m)
{
    P out;
    for (int i = 0; i < 3; i++)
        out[(std::size_t)i] = p[0] * m[i] + p[1] * m[4 + i] + p[2] * m[8 + i] + m[12 + i];
    return out;
}

/* The nearest point of a triangle, and how far it is there. */
P nearest(const P &p, const Tri &t)
{
    const P     ab = t.b - t.a, ac = t.c - t.a, ap = p - t.a;
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f)
        return t.a;
    const P     bp = p - t.b;
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3)
        return t.b;
    if (const float vc = d1 * d4 - d3 * d2; vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f)
        return along(t.a, t.b, d1 / std::max(d1 - d3, 1e-9f));
    const P     cp = p - t.c;
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6)
        return t.c;
    if (const float vb = d5 * d2 - d1 * d6; vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)
        return along(t.a, t.c, d2 / std::max(d2 - d6, 1e-9f));
    if (const float va = d3 * d6 - d5 * d4; va <= 0.0f && d4 - d3 >= 0.0f && d5 - d6 >= 0.0f)
        return along(t.b, t.c, (d4 - d3) / std::max(d4 - d3 + d5 - d6, 1e-9f));
    const P     n = cross(ab, ac);
    const float off = dot(n, ap) / std::max(dot(n, n), 1e-9f);
    return { p[0] - n[0] * off, p[1] - n[1] * off, p[2] - n[2] * off };
}

/* Does the way from eye along `to`, up to that part of it, go through this triangle? */
bool stands(const P &eye, const P &to, const Tri &t, float part)
{
    const P     e = t.b - t.a, f = t.c - t.a, h = cross(to, f), s = eye - t.a, q = cross(s, e);
    const float flat = dot(e, h);
    if (std::fabs(flat) < 1.0e-7f)
        return false;
    const float u = dot(s, h) / flat, v = dot(to, q) / flat, w = dot(f, q) / flat;
    return u >= 0.0f && v >= 0.0f && u + v <= 1.0f && w > 0.0f && w < part;
}

float away(const P &p, const Tri &t)
{
    return length(p - nearest(p, t));
}

/* Is anything of the body on both sides of p, along x or along z? Quick, and only what may be in there is looked at closely. */
bool between(const P &p, const std::vector<Tri> &body)
{
    int sides[4] = {};
    for (const Tri &t : body)
    {
        if (std::max({ t.a[1], t.b[1], t.c[1] }) < p[1] || std::min({ t.a[1], t.b[1], t.c[1] }) > p[1])
            continue;
        for (std::size_t k = 0; k < 2; k++)
        {
            const std::size_t way = k * 2, side = 2 - way;
            if (std::max({ t.a[side], t.b[side], t.c[side] }) >= p[side] && std::min({ t.a[side], t.b[side], t.c[side] }) <= p[side])
            {
                sides[k * 2] += std::max({ t.a[way], t.b[way], t.c[way] }) >= p[way];
                sides[k * 2 + 1] += std::min({ t.a[way], t.b[way], t.c[way] }) <= p[way];
            }
        }
    }
    return (sides[0] > 0 && sides[1] > 0) || (sides[2] > 0 && sides[3] > 0);
}

/* The part of a whole sphere that is body, seen from p: 1 in it, 0 outside. */
float round(const P &p, const std::vector<Tri> &body)
{
    double sum = 0.0;
    for (const Tri &t : body)
    {
        const P     a = t.a - p, b = t.b - p, c = t.c - p;
        const float la = length(a), lb = length(b), lc = length(c);
        sum += std::atan2(dot(a, cross(b, c)), la * lb * lc + dot(a, b) * lc + dot(b, c) * la + dot(c, a) * lb);
    }
    return (float)(sum / 6.2831853);
}

Piece pieceOf(std::string name)
{
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    for (const char *word : { "hand", "finger", "b_fg", "p_hn" })
        if (name.find(word) != name.npos)
            return NOTHING;
    return name.find("upperarm") != name.npos || name.find("forearm") != name.npos ? ARM : TRUNK;
}

Tri turned(const RosePan_I3dTriangle &t, const std::array<P, 3> &at, const float *m)
{
    Tri     one = { at[0], at[1], at[2], t.bone[0] };
    P       looks = {};
    const P n = cross(one.b - one.a, one.c - one.a);
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < 3; i++)
            looks[(std::size_t)i] += m == nullptr ? t.facing[k][i] : t.facing[k][0] * m[i] + t.facing[k][1] * m[4 + i] + t.facing[k][2] * m[8 + i];
    if (dot(n, looks) < 0.0f)                   /* all of them look out of the body */
        std::swap(one.b, one.c);
    return one;
}

/* What she holds, once it has been drawn: before that its bones aren't placed. The watcher has a memory of its own, so that nothing hangs on whether it looks. */
struct Came
{
    const I3rRoot *root = nullptr;
    int            since = 0, item = 0;
};

DogActor *held(DogActor *her, Came &came)
{
    const int             no = g_magSystem.m_scene.m_pc.getEquipItemChrNo();
    if (her != g_magSystem.m_scene.m_pc.m_actor || no < 0 || no >= 0x80)
        return nullptr;
    DogActor      &thing = g_magSystem.m_scene.m_actors[no];
    const I3rRoot *root = thing.getI3rRootPtr();
    if (root != came.root || g_gamMan.m_equipItem != came.item || gameStep() < came.since)
        came = { root, gameStep(), g_gamMan.m_equipItem };
    return root != nullptr && thing.m_parent == her && thing.m_mat_model != nullptr && gameStep() - came.since >= 3 ? &thing : nullptr;
}

DogActor *held(DogActor *her)
{
    static Came s_came;
    return held(her, s_came);
}

Piece pieceOf(const int *bone);
RosePan_I3dBatches s_trunk = { [](const int *bone) { return pieceOf(bone) == TRUNK; }, {} };       /* her head, her arms and her legs are most of her triangles */

void learnBones(DogActor *her)
{
    if (s_root == her->m_i3r_root)
        return;
    s_root = her->m_i3r_root;
    s_piece.clear(), s_head.clear(), s_trunk.knows.clear();
    for (int i = 0; i < (int)s_root->m_item.getChildren()[3].getNumChild(); i++)
    {
        const char *name = i3rGetNodeNameByIndex(s_root, i);
        const int   above = ((const I3rNodeData *)s_root->m_item.getChildren()[3].getChildren()[i].getData())->m_parent;
        s_piece.push_back(pieceOf(name != nullptr ? name : ""));
        s_head.push_back((name != nullptr && std::strcmp(name, "Bip01 Head") == 0) || (above >= 0 && above < i && s_head[(std::size_t)above]));
    }
}

Piece pieceOf(const int *bone)
{
    Piece piece = TRUNK;
    for (int k = 0; k < 3; k++)
        piece = std::max(piece, bone[k] >= 0 && bone[k] < (int)s_piece.size() ? s_piece[(std::size_t)bone[k]] : NOTHING);
    return piece;
}

Piece pieceOf(const RosePan_I3dTriangle &t) { return pieceOf(t.bone); }

/* The points of a thing, FINE apart, and its triangles. */
void gather(DogActor &thing, std::vector<P> &points, std::vector<Tri> *faces)
{
    const float *nodes = (const float *)thing.m_mat_model;
    RosePan_I3dMeshTriangles(thing.getI3rRootPtr(), nodes, [&](const RosePan_I3dTriangle &t) {
        std::array<P, 3> at;
        for (int k = 0; k < 3; k++)
            at[(std::size_t)k] = t.node >= 0 ? times(t.at[k], nodes + t.node * 16) : P{ t.at[k][0], t.at[k][1], t.at[k][2] };
        const Tri   one = turned(t, at, t.node >= 0 ? nodes + t.node * 16 : nullptr);
        const float longest = std::max({ length(at[1] - at[0]), length(at[2] - at[1]), length(at[0] - at[2]) });
        const int   parts = std::clamp((int)std::ceil(longest / FINE), 1, 40);
        if (faces != nullptr)
            faces->push_back(one);
        for (int i = 0; i <= parts; i++)
            for (int k = 0; k <= parts - i; k++)
            {
                const P edge = along(at[0], at[1], (float)i / (float)parts);
                P       p;
                for (std::size_t c = 0; c < 3; c++)
                    p[c] = edge[c] + (at[2][c] - at[0][c]) * (float)k / (float)parts;
                if (std::none_of(points.begin(), points.end(), [&](const P &q) { return length(q - p) < FINE * 0.6f; }))
                    points.push_back(p);
            }
    });
}

void learnThing(DogActor &thing)
{
    if (s_thing == thing.getI3rRootPtr() && s_item == g_gamMan.m_equipItem)
        return;
    s_thing = thing.getI3rRootPtr(), s_item = g_gamMan.m_equipItem;
    s_points.clear(), s_faces.clear(), s_shape.points.clear();
    gather(thing, s_points, &s_faces);
}

/* The deepest of these points in this body. headless: her head isn't drawn. */
float deepest(const std::vector<P> &points, const std::vector<Tri> &body, int *bone, bool headless = false, Within *where = nullptr)
{
    float most = where != nullptr ? DEEP : 0.0f;        /* the watcher asks for nothing that can't be seen: most of the time goes there */
    P     low = { 1e9f, 1e9f, 1e9f }, high = { -1e9f, -1e9f, -1e9f };
    for (const Tri &t : body)
        for (const P *p : { &t.a, &t.b, &t.c })
            for (std::size_t i = 0; i < 3; i++)
                low[i] = std::min(low[i], (*p)[i]), high[i] = std::max(high[i], (*p)[i]);
    for (const P &p : points)
    {
        if (p[0] < low[0] || p[1] < low[1] || p[2] < low[2] || p[0] > high[0] || p[1] > high[1] || p[2] > high[2])
            continue;
        if (!between(p, body))
            continue;
        float      near_ = 1e9f;
        int        its = -1;
        const Tri *skin = nullptr;
        for (const Tri &t : body)
        {
            const P     to = p - t.middle;
            const float far = near_ + t.size;
            if (dot(to, to) > far * far)
                continue;
            if (const float d = away(p, t); d < near_)
                near_ = d, its = t.bone, skin = &t;
            if (near_ <= most)
                break;
        }
        if (near_ > most && !(headless && its >= 0 && s_head[(std::size_t)its]) && round(p, body) > 0.5f)
        {
            most = near_, *bone = its;
            if (where != nullptr)
                where->at = p, where->out = nearest(p, *skin);
        }
    }
    return *bone >= 0 ? most : 0.0f;
}
} // namespace

float           s_plain[16];                   /* what she holds as the disc hangs it into her hand, and whose that is */
const DogModel *s_whose;

/* How it lies in her hand now: `strikes` is 0 while she only holds it, and 1 before a blow counts. */
void edgeFirst(const DogModel *thing, const DogModel *holder, float *local, bool fresh)
{
    static const struct { int item; const char *name; float turn, rest, axis[3], through[3]; } EDGES[] = {
#define EDGE(item, name, turn, rest, ax, ay, az, x, y, z) { item, name, turn, rest, { ax, ay, az }, { x, y, z } },
#include "ror15/edges_held.def"
#undef EDGE
    };
    static float s_strikes_;
    static int   s_step = -10;
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    const int        no = g_gamMan.m_pcEquipItemChrID;
    if (holder != pc.m_actor || no < 0 || no >= 0x80 || thing != &g_magSystem.m_scene.m_actors[no])
        return;
    if (fresh)
        std::copy_n(local, 16, s_plain), s_whose = thing;
    if (s_whose != thing)
        return;
    const auto *e = std::find_if(std::begin(EDGES), std::end(EDGES), [](const auto &one) { return one.item == g_gamMan.m_equipItem; });
    if (e == std::end(EDGES))
        return;
    if (const int now = gameStep(); s_step != now)
    {
        const bool strikes = pc.m_state == 10;
        s_strikes_ = s_step < now - 1 || now < s_step ? (strikes ? 1.0f : 0.0f) : std::clamp(s_strikes_ + (strikes ? TURNS_IN : -TURNS_BACK), 0.0f, 1.0f);
        s_step = now;
    }
    const float turn = feel().edge_first == 0.0f ? 0.0f : e->turn + e->rest * (1.0f - s_strikes_ * s_strikes_ * (3.0f - 2.0f * s_strikes_));
    if (!fresh && turn == s_turned)
        return;
    s_turned = turn;
    const float l = std::sqrt(e->axis[0] * e->axis[0] + e->axis[1] * e->axis[1] + e->axis[2] * e->axis[2]), n[3] = { e->axis[0] / l, e->axis[1] / l, e->axis[2] / l };
    const float c = std::cos(turn / 57.29578f), s = std::sin(turn / 57.29578f);
    for (int i = 0; i < 4; i++)                     /* where its three axes go, and then its middle: round the line of its handle */
    {
        float v[3] = { i == 0 ? 1.0f : 0.0f, i == 1 ? 1.0f : 0.0f, i == 2 ? 1.0f : 0.0f }, to[3];
        if (i == 3)
            for (int k = 0; k < 3; k++)
                v[k] = -e->through[k];
        const float along = v[0] * n[0] + v[1] * n[1] + v[2] * n[2], x[3] = { n[1] * v[2] - n[2] * v[1], n[2] * v[0] - n[0] * v[2], n[0] * v[1] - n[1] * v[0] };
        for (int k = 0; k < 3; k++)
            to[k] = v[k] * c + x[k] * s + n[k] * along * (1.0f - c) + (i == 3 ? e->through[k] : 0.0f);
        for (int k = 0; k < 3; k++)
            local[i * 4 + k] = to[0] * s_plain[k] + to[1] * s_plain[4 + k] + to[2] * s_plain[8 + k] + (i == 3 ? s_plain[12 + k] : 0.0f);
    }
}

/* The big scissors are the goats': a metre long on the disc, and our list of weapons puts them into her hands (mark 747). Hers are as long as an ax. Where her
 * palm lies on them stays where it is. The goats keep theirs, and a model of our own has the size it was made with. */
float fits(int item)
{
    return item == 0xa2e && !ownModelTaken("scissors") ? SCISSORS_FIT : 1.0f;
}

void fitted(const DogModel *thing, const DogModel *holder, float *local, bool fresh)
{
    const int no = g_gamMan.m_pcEquipItemChrID;
    if (!fresh || holder != g_magSystem.m_scene.m_pc.m_actor || no < 0 || no >= 0x80 || thing != &g_magSystem.m_scene.m_actors[no])
        return;
    const float size = fits(g_gamMan.m_equipItem);
    if (size == 1.0f)
        return;
    static const float PALM_ON[3] = { 0.2f, 0.1f, -1.2f };         /* where her palm is on them, measured, in the space of the whole figure (HELD in tools/models.py is in that of a blade) */
    for (int k = 0; k < 3; k++)
    {
        local[12 + k] += (1.0f - size) * (PALM_ON[0] * local[k] + PALM_ON[1] * local[4 + k] + PALM_ON[2] * local[8 + k]);
        for (int i = 0; i < 3; i++)
            local[i * 4 + k] *= size;
    }
}

/* A sickle's point stands ahead now, and its quick blow would reach a hand further than in 2006: it counts where the disc has it. */
bool countsAsHung(DogModel *thing, bool hung)
{
    static float s_turnedNow[16];
    if (feel().edge_first == 0.0f || (g_gamMan.m_equipItem != 0xa2f && g_gamMan.m_equipItem != 0xa34))
        return false;
    if (hung)
    {
        thing->transform();
        if (s_whose != thing)
            return false;
        std::copy_n(&thing->m_local_matrix[0][0], 16, s_turnedNow);
        std::copy_n(s_plain, 16, &thing->m_local_matrix[0][0]);
    }
    else
        std::copy_n(s_turnedNow, 16, &thing->m_local_matrix[0][0]);
    thing->transform();
    return true;
}

bool comes(DogActor *her)
{
    return g_gamMan.m_equipItem != 0xa00 && held(her) == nullptr;
}

void anew()
{
    s_shape.points.clear();
}

const Thing *thing(DogActor *her, const float *palm, const float *up)
{
    DogActor *its = held(her);
    if (its == nullptr)
        return nullptr;
    learnThing(*its);
    if (!s_shape.points.empty() && s_shapeTurned != s_turned)       /* it turns in her hand: its handle stays where it is */
    {
        its->transform();
        for (std::size_t i = 0; i < s_points.size() && i < s_shape.points.size(); i++)
            s_shape.points[i] = times(s_points[i].data(), &its->m_local_matrix[0][0]);
        s_shapeTurned = s_turned;
    }
    if (s_shape.points.empty() && !s_points.empty())
    {
        s_shapeTurned = s_turned;
        its->transform();                       /* the first time it turns that matrix into the axes of her hand */
        const float *hangs = &its->m_local_matrix[0][0];
        for (const P &p : s_points)
            s_shape.points.push_back(times(p.data(), hangs));
        /* the way the points near her palm lie: that is the handle, whatever is at its end */
        const P     at = { palm[0], palm[1], palm[2] };
        const float near = NEAR_PALM * fits(g_gamMan.m_equipItem);            /* made smaller, its blades aren't suddenly a part of the handle */
        double  spread[3][3] = {}, middle[3] = {}, count = 0.0;
        for (const P &p : s_shape.points)
            if (length(p - at) < near)
            {
                count += 1.0;
                for (std::size_t i = 0; i < 3; i++)
                    middle[i] += p[i];
            }
        for (double &m : middle)
            m /= std::max(count, 1.0);
        for (const P &p : s_shape.points)
            if (length(p - at) < near)
                for (std::size_t i = 0; i < 3; i++)
                    for (std::size_t k = 0; k < 3; k++)
                        spread[i][k] += (p[i] - middle[i]) * (p[k] - middle[k]);
        P axis = { up[0], up[1], up[2] };
        for (int n = 0; n < 60 && count >= 4.0; n++)
        {
            P next;
            for (std::size_t i = 0; i < 3; i++)
                next[i] = (float)(spread[i][0] * axis[0] + spread[i][1] * axis[1] + spread[i][2] * axis[2]);
            const float l = std::max(length(next), 1e-6f);
            for (std::size_t i = 0; i < 3; i++)
                axis[i] = next[i] / l;
        }
        const P   half = { (float)middle[0], (float)middle[1], (float)middle[2] };
        const float t = dot(at - half, axis);
        s_shape.axis = axis, s_shape.butt = 0.0f;
        for (std::size_t i = 0; i < 3; i++)
            s_shape.middle[i] = count >= 4.0 ? half[i] + axis[i] * t : at[i];
        for (const P &p : s_shape.points)
            s_shape.butt = std::max(s_shape.butt, -dot(p - s_shape.middle, axis));
    }
    return &s_shape;
}

constexpr float CELL = 2.0f, NOWHERE = -1.0e6f;

/* All of them in one go through her triangles: that is what takes the time. */
void shells(DogActor *her, const float *middle, const float *const *to, Shell *const *out, int count)
{
    learnBones(her);
    for (int i = 0; i < count; i++)
    {
        std::copy_n(middle, 3, out[i]->middle);
        std::copy_n(to[i], 3, out[i]->to);
        out[i]->side[0] = to[i][2], out[i]->side[1] = 0.0f, out[i]->side[2] = -to[i][0];
        std::fill_n(&out[i]->front[0][0], Shell::HIGH * Shell::WIDE, NOWHERE);
        std::fill_n(&out[i]->back[0][0], Shell::HIGH * Shell::WIDE, -NOWHERE);
    }
    const float *nodes = (const float *)her->m_mat_model, *world = &her->m_matrix[0][0];
    const auto   draws = [](Shell *o, const P (&lies)[3]) {
        if (std::max({ lies[0][1], lies[1][1], lies[2][1] }) < -o->over || std::min({ lies[0][1], lies[1][1], lies[2][1] }) > o->under)
            return;
        float at[3][3];                         /* across, down, towards: in cells, in cells, in cm */
        for (int k = 0; k < 3; k++)
        {
            const P &p = lies[k];
            at[k][0] = (p[0] * o->side[0] + p[2] * o->side[2]) / CELL + Shell::WIDE * 0.5f;
            at[k][1] = p[1] / CELL + Shell::HIGH * 0.6f;
            at[k][2] = p[0] * o->to[0] + p[2] * o->to[2];
        }
        /* The cells whose middle it can lie over, with a hair more on each side. Most triangles are smaller than a cell and lie over none: they end here */
        const float     low_x = std::max(std::min({ at[0][0], at[1][0], at[2][0] }) - 0.5f - 1e-3f, 0.0f), high_x = std::min(std::max({ at[0][0], at[1][0], at[2][0] }) - 0.5f + 1e-3f, Shell::WIDE - 1.0f);
        const float     low_y = std::max(std::min({ at[0][1], at[1][1], at[2][1] }) - 0.5f - 1e-3f, 0.0f), high_y = std::min(std::max({ at[0][1], at[1][1], at[2][1] }) - 0.5f + 1e-3f, Shell::HIGH - 1.0f);
        if (high_x < 0.0f || high_y < 0.0f || low_x > high_x || low_y > high_y)
            return;
        const int left = (int)low_x + ((float)(int)low_x < low_x), right = (int)high_x, top = (int)low_y + ((float)(int)low_y < low_y), low = (int)high_y;
        if (left > right || top > low)
            return;
        const float area = (at[1][0] - at[0][0]) * (at[2][1] - at[0][1]) - (at[2][0] - at[0][0]) * (at[1][1] - at[0][1]);
        if (std::fabs(area) < 1e-4f)
            return;
        const float one = 1.0f / area, ux = (at[2][1] - at[0][1]) * one, uy = -(at[2][0] - at[0][0]) * one, vx = -(at[1][1] - at[0][1]) * one, vy = (at[1][0] - at[0][0]) * one;
        const float fu = at[1][2] - at[0][2], fv = at[2][2] - at[0][2];
        for (int y = top; y <= low; y++)
            for (int x = left; x <= right; x++)
            {
                const float px = (float)x + 0.5f - at[0][0], py = (float)y + 0.5f - at[0][1], u = px * ux + py * uy, v = px * vx + py * vy;
                if (u >= 0.0f && v >= 0.0f && u + v <= 1.0f)
                {
                    const float far = at[0][2] + fu * u + fv * v;
                    o->front[y][x] = std::max(o->front[y][x], far), o->back[y][x] = std::min(o->back[y][x], far);
                }
            }
    };
    const auto takes = [&](const RosePan_I3dTriangle &t) {
        if (pieceOf(t) != TRUNK)
            return;
        P lies[3];
        for (int k = 0; k < 3; k++)
            lies[k] = times((t.node >= 0 ? times(t.at[k], nodes + t.node * 16) : P{ t.at[k][0], t.at[k][1], t.at[k][2] }).data(), world) - P{ middle[0], middle[1], middle[2] };
        for (int i = 0; i < count; i++)
            draws(out[i], lies);
    };
    RosePan_I3dMeshTriangles(s_root, nodes, takes, &s_trunk);
}

void shell(DogActor *her, const float *middle, const float *to, Shell *out)
{
    shells(her, middle, &to, &out, 1);
}

float inside(const Shell &shell, const float *p, float more, bool other)
{
    const float d[3] = { p[0] - shell.middle[0], p[1] - shell.middle[1], p[2] - shell.middle[2] };
    const int   x = (int)std::floor((d[0] * shell.side[0] + d[2] * shell.side[2]) / CELL + Shell::WIDE * 0.5f), y = (int)std::floor(d[1] / CELL + Shell::HIGH * 0.6f);
    if (x < 0 || y < 0 || x >= Shell::WIDE || y >= Shell::HIGH || shell.front[y][x] <= NOWHERE)
        return 0.0f;
    const float far = d[0] * shell.to[0] + d[2] * shell.to[2];
    if (other)
        return far > shell.front[y][x] ? 0.0f : std::max(far + more - shell.back[y][x], 0.0f);
    return far < shell.back[y][x] ? 0.0f : std::max(shell.front[y][x] + more - far, 0.0f);
}

/* Her arms, down their middle: from the lower part of the upper arm to the wrist. A sleeve lies on her side; its middle is in her only when the arm goes through her. */
template <class Seen> void arms_(DogActor *her, const float *nodes, const float *world, const std::vector<Tri> &trunk, Seen seen)
{
    static const char *const NAMES[2][3] = { { "Bip01 R UpperArm", "Bip01 R Forearm", "Bip01 R Hand" }, { "Bip01 L UpperArm", "Bip01 L Forearm", "Bip01 L Hand" } };
    static const bool        s_log = std::getenv("ROR15_LOG") != nullptr;
    float                    in_[2] = {};
    for (int side = 0; side < 2; side++)
    {
        P joint[3];
        for (int k = 0; k < 3; k++)
        {
            const int    i = her->getNodeIndexByName(NAMES[side][k]);
            const float *m = nodes + std::max(i, 0) * 16;
            joint[k] = seen(times(P{ m[12], m[13], m[14] }.data(), world));
        }
        std::vector<P> points;
        for (int i = 0; i <= 12; i++)
            points.push_back(i < 4 ? along(joint[0], joint[1], 0.6f + 0.1f * (float)i) : along(joint[1], joint[2], (float)(i - 3) / 9.0f));
        int bone = -1, most = 0;
        for (int i = 0; i < (int)points.size(); i++)
        {
            int         its = -1;
            const float one = deepest({ points[(std::size_t)i] }, trunk, &its);
            if (one > in_[side])
                in_[side] = one, bone = its, most = i;
        }
        if (in_[side] > s_limb)
        {
            const char *n = bone >= 0 ? i3rGetNodeNameByIndex(s_root, bone) : nullptr;
            char        text[160];
            std::snprintf(text, sizeof(text), "%s %s arm %d%% %.1f in %s, step %d, state %d", side == 0 ? "right" : "left", most < 4 ? "upper" : "fore", most < 4 ? 60 + most * 10 : (most - 3) * 100 / 9, in_[side], n != nullptr ? n : "-", gameStep(), (int)g_magSystem.m_scene.m_pc.m_state);
            s_limb = in_[side], s_limbWhere = text;
        }
    }
    s_limbSteps += std::max(in_[0], in_[1]) > DEEP;
    if (s_log)
        std::fprintf(stderr, "ror15arms %d state %d right %.1f left %.1f\n", gameStep(), (int)g_magSystem.m_scene.m_pc.m_state, in_[0], in_[1]);
}

/* Which way its tip and its edge are. The edge: where the end of it stands out furthest from the line of its handle, as an ax head does. */
void lies(DogActor &thing, const float *holds, MagLifePC &pc, float heading)
{
    if (static const char *const s_file = std::getenv("ROR15_THING"); s_file != nullptr)     /* its points, to look at them outside the game */
        if (static int s_told = -1; s_told != s_item)
        {
            s_told = s_item;
            if (std::FILE *f = std::fopen(s_file, "a"); f != nullptr)
            {
                std::fprintf(f, "item %x\n", s_item);
                for (const P &p : s_points)
                    std::fprintf(f, "%.2f %.2f %.2f\n", p[0], p[1], p[2]);
                std::fclose(f);
            }
        }
    const float *hangs = &thing.m_local_matrix[0][0];
    const auto   back = [&](const P &v) { return P{ v[0] * hangs[0] + v[1] * hangs[1] + v[2] * hangs[2], v[0] * hangs[4] + v[1] * hangs[5] + v[2] * hangs[6], v[0] * hangs[8] + v[1] * hangs[9] + v[2] * hangs[10] }; };
    const float  size = length(P{ hangs[0], hangs[1], hangs[2] });           /* smaller than its model, when it was made to fit her */
    P            axis = back(s_shape.axis), middle = back(s_shape.middle - P{ hangs[12], hangs[13], hangs[14] });
    for (std::size_t i = 0; i < 3; i++)
        axis[i] /= size, middle[i] /= size * size;
    float        top = 0.0f, far = 0.0f, other = 0.0f;
    for (const P &p : s_points)
        top = std::max(top, dot(p - middle, axis));
    P edge = {}, head = {};
    for (const P &p : s_points)
        if (const float t = dot(p - middle, axis); t > top * 0.6f)
        {
            const P out = { p[0] - middle[0] - axis[0] * t, p[1] - middle[1] - axis[1] * t, p[2] - middle[2] - axis[2] * t };
            if (length(out) > far)
                far = length(out), edge = out, head = p;
        }
    for (const P &p : s_points)
        if (dot(p - middle, axis) > top * 0.6f)
            other = std::max(other, -dot(p - middle, edge) / std::max(far, 1e-3f));
    const auto way = [&](const P &v) {
        P o;
        for (std::size_t i = 0; i < 3; i++)
            o[i] = v[0] * holds[i] + v[1] * holds[4 + i] + v[2] * holds[8 + i];
        const float l = std::max(length(o), 1e-6f);
        return P{ o[0] / l, o[1] / l, o[2] / l };
    };
    const P    tip = way(axis), cuts = way(edge), at = times(head.data(), holds);
    const auto said = [&](const P &v) {
        char        text[64];
        const float ahead = v[0] * std::sin(heading) + v[2] * std::cos(heading), side = -v[0] * std::cos(heading) + v[2] * std::sin(heading);
        std::snprintf(text, sizeof(text), "%.0f up %.0f round", std::asin(std::clamp(-v[1], -1.0f, 1.0f)) * 57.3f, std::atan2(side, ahead) * 57.3f);
        return std::string(text);
    };
    char out[160];
    std::snprintf(out, sizeof(out), ", stands out %.0f and %.0f cm; its own handle %.2f %.2f %.2f through %.1f %.1f %.1f", far * size, other * size, axis[0], axis[1], axis[2], middle[0], middle[1], middle[2]);
    s_lies = "tip " + said(tip) + ", edge " + said(cuts) + out;
    float from = 0.0f, to = 0.0f;
    if (pc.m_state == 10)
        pc.getHitFrameRange(&from, &to);
    const float frame = pc.m_actor->getMotionFrame();
    const P     went = at - s_headWas;
    if (pc.m_state == 10 && s_headAt == gameStep() - 1 && frame >= from && frame <= to && length(went) > 2.0f)
    {
        P flat = went;
        for (std::size_t i = 0; i < 3; i++)
            flat[i] -= tip[i] * dot(went, tip);
        const float turn = std::atan2(dot(cross(cuts, flat), tip), dot(cuts, flat));
        s_strikes += std::fabs(turn) * 57.3f, s_struck++;
        s_turn[0] += std::cos(turn), s_turn[1] += std::sin(turn);
    }
    s_headWas = at, s_headAt = gameStep();
}

/* ---- for the watcher (witness.cpp) ---- */
namespace
{
/* A quick look from ahead and from the side, in one go through her triangles: what isn't covered by her on all four sides can't be in her. */
struct Cover
{
    static constexpr int MOST = 96;
    float                low[3], cell;
    float                from[2][MOST][MOST], to[2][MOST][MOST];         /* along x, seen by z and y; along z, seen by x and y */

    void of(const std::vector<Tri> &body)
    {
        float high[3] = { -1e9f, -1e9f, -1e9f };
        std::fill_n(low, 3, 1e9f);
        for (const Tri &t : body)
            for (int i = 0; i < 3; i++)
                low[i] = std::min(low[i], t.middle[(std::size_t)i] - t.size), high[i] = std::max(high[i], t.middle[(std::size_t)i] + t.size);
        cell = std::max({ 2.0f, (high[0] - low[0]) / (MOST - 1), (high[1] - low[1]) / (MOST - 1), (high[2] - low[2]) / (MOST - 1) });
        std::fill_n(&from[0][0][0], 2 * MOST * MOST, 1e9f), std::fill_n(&to[0][0][0], 2 * MOST * MOST, -1e9f);
        for (const Tri &t : body)
            for (std::size_t k = 0; k < 2; k++)
            {
                const std::size_t way = k * 2, side = 2 - way;
                const float       a[3] = { t.a[side], t.b[side], t.c[side] }, b[3] = { t.a[1], t.b[1], t.c[1] }, w[3] = { t.a[way], t.b[way], t.c[way] };
                const float       least = std::min({ w[0], w[1], w[2] }), most = std::max({ w[0], w[1], w[2] });
                /* all cells of its frame: a little more than itself, never less */
                const int x0 = cellOf(std::min({ a[0], a[1], a[2] }), side), x1 = cellOf(std::max({ a[0], a[1], a[2] }), side);
                const int y0 = cellOf(std::min({ b[0], b[1], b[2] }), 1), y1 = cellOf(std::max({ b[0], b[1], b[2] }), 1);
                for (int y = y0; y <= y1; y++)
                    for (int x = x0; x <= x1; x++)
                        from[k][y][x] = std::min(from[k][y][x], least), to[k][y][x] = std::max(to[k][y][x], most);
            }
    }
    int  cellOf(float at, std::size_t axis) const { return std::clamp((int)((at - low[axis]) / cell), 0, MOST - 1); }
    bool may(const P &p) const
    {
        for (std::size_t i = 0; i < 3; i++)
            if (p[i] < low[i] || p[i] > low[i] + cell * MOST)
                return false;
        const int x = cellOf(p[0], 0), y = cellOf(p[1], 1), z = cellOf(p[2], 2);
        return from[0][y][z] <= p[0] && to[0][y][z] >= p[0] && from[1][y][x] <= p[2] && to[1][y][x] >= p[2];
    }
};

struct Drawn                                    /* her, as she was drawn last */
{
    DogActor          *who = nullptr;
    const I3rRoot     *root = nullptr;
    std::vector<float> nodes;
    float              world[16], kinds[3][16];
    bool               moved[3] = {};           /* through her own eyes: that kind is drawn elsewhere */
    bool               fresh = false;
} s_drawn;
} // namespace

void drawn(DogActor *her, const float *nodes)
{
    static const int KINDS[3] = { eyes::BODY, eyes::ARMS, eyes::WEAPON };
    const int        state = g_magSystem.m_scene.m_pc.m_state;
    const bool       shown = eyes::placed() && (state == 5 || state == 6);
    s_drawn.who = her, s_drawn.root = her->m_i3r_root, s_drawn.fresh = true;
    s_drawn.nodes.assign(nodes, nodes + (std::size_t)her->m_i3r_root->m_item.getChildren()[3].getNumChild() * 16);
    std::copy_n(&her->m_matrix[0][0], 16, s_drawn.world);
    for (int k = 0; k < 3; k++)
        if (const float *m = shown ? eyes::body(KINDS[k]) : nullptr; (s_drawn.moved[k] = m != nullptr))
            std::copy_n(m, 16, s_drawn.kinds[k]);
}

/* For the watcher: how long the thing in her hand is by itself, and its two ends. Looked up once for each thing; how large it hangs there says its place. */
namespace
{
struct Long
{
    const I3rRoot *root = nullptr;
    int            item = 0;
    float          far = 0.0f;
    P              ends[2] = {};
} s_long;
Came s_longCame;

DogActor *measuredThing()
{
    DogActor *her = g_magSystem.m_scene.m_pc.m_actor, *its = her != nullptr ? held(her, s_longCame) : nullptr;
    if (its == nullptr)
        return nullptr;
    if (s_long.root != its->getI3rRootPtr() || s_long.item != g_gamMan.m_equipItem)
    {
        s_long = { its->getI3rRootPtr(), g_gamMan.m_equipItem };
        std::vector<P> all;
        const float   *nodes = (const float *)its->m_mat_model;
        RosePan_I3dMeshTriangles(its->getI3rRootPtr(), nodes, [&](const RosePan_I3dTriangle &t) {
            for (int k = 0; k < 3; k++)
                all.push_back(t.node >= 0 ? times(t.at[k], nodes + t.node * 16) : P{ t.at[k][0], t.at[k][1], t.at[k][2] });
        });
        std::sort(all.begin(), all.end()), all.erase(std::unique(all.begin(), all.end()), all.end());
        for (std::size_t i = 0; i < all.size(); i++)
            for (std::size_t k = i + 1; k < all.size(); k++)
                if (const float far = length(all[i] - all[k]); far > s_long.far)
                    s_long.far = far, s_long.ends[0] = all[i], s_long.ends[1] = all[k];
    }
    return its;
}
} // namespace

float longNow()
{
    const DogActor *its = measuredThing();
    return its != nullptr ? length(times(s_long.ends[0].data(), &its->m_matrix[0][0]) - times(s_long.ends[1].data(), &its->m_matrix[0][0])) : 0.0f;
}

bool tipNow(float *at)
{
    const DogActor *its = measuredThing();
    if (its == nullptr)
        return false;
    const P  a = times(s_long.ends[0].data(), &its->m_matrix[0][0]), b = times(s_long.ends[1].data(), &its->m_matrix[0][0]), hand = { its->m_matrix[3][0], its->m_matrix[3][1], its->m_matrix[3][2] };
    const P &far = length(a - hand) > length(b - hand) ? a : b;
    std::copy(far.begin(), far.end(), at);
    return true;
}

bool within(Within (&out)[EYES], bool *was)
{
    for (Within &one : out)
        one = Within();
    *was = s_drawn.fresh;
    if (!s_drawn.fresh)
        return false;
    s_drawn.fresh = false;
    DogActor    *her = s_drawn.who;
    const float *nodes = s_drawn.nodes.data();
    if (!her->isAlive() || her->m_i3r_root == nullptr || her->m_i3r_root != s_drawn.root || (std::size_t)her->m_i3r_root->m_item.getChildren()[3].getNumChild() * 16 != s_drawn.nodes.size())
        return false;
    learnBones(her);
    const auto               seen = [](const P &p, int kind) { return s_drawn.moved[kind] ? times(p.data(), s_drawn.kinds[kind]) : p; };
    static std::vector<Tri>  s_trunk, s_arms;
    static std::vector<P>    s_sleeve[2];
    static Cover             s_cover;
    static std::vector<P>    s_at, s_may, s_held;
    static const I3rRoot    *s_its, *s_joints;
    static int               s_which = -1, s_joint[2][3];
    static Came              s_came;
    s_trunk.clear(), s_arms.clear(), s_sleeve[0].clear(), s_sleeve[1].clear();
    skirt::begins(her);
    RosePan_I3dMeshTriangles(s_root, nodes, [&](const RosePan_I3dTriangle &t) {
        const Piece piece = pieceOf(t);
        if (piece == NOTHING)
            return;
        skirt::takes(t);
        std::array<P, 3> at;
        for (int k = 0; k < 3; k++)
            at[(std::size_t)k] = t.node >= 0 ? times(t.at[k], nodes + t.node * 16) : P{ t.at[k][0], t.at[k][1], t.at[k][2] };
        Tri one = turned(t, at, t.node >= 0 ? nodes + t.node * 16 : nullptr);
        for (P *p : { &one.a, &one.b, &one.c })
            *p = seen(times(p->data(), s_drawn.world), piece == ARM);
        for (std::size_t i = 0; i < 3; i++)
            one.middle[i] = (one.a[i] + one.b[i] + one.c[i]) / 3.0f;
        one.size = std::max({ length(one.a - one.middle), length(one.b - one.middle), length(one.c - one.middle) });
        (piece == ARM ? s_arms : s_trunk).push_back(one);
        for (int side = 0; side < 2 && piece == ARM; side++)            /* of her forearm alone: under her shoulder the sleeve always lies on her */
            if (const int its = s_joints == s_root ? s_joint[side][1] : -1; its >= 0 && t.bone[0] == its && t.bone[1] == its && t.bone[2] == its)
                for (const P &p : { one.a, one.b, one.c })
                    if (std::none_of(s_sleeve[side].rbegin(), s_sleeve[side].rend(), [&](const P &q) { return length(q - p) < SLEEVE; }))
                        s_sleeve[side].push_back(p);
    });
    s_cover.of(s_trunk);
    const auto in = [&](const std::vector<P> &points, const std::vector<Tri> &body, bool headless, Within &its) {
        s_may.clear();
        if (&body != &s_trunk)
            s_may = points;
        else
            std::copy_if(points.begin(), points.end(), std::back_inserter(s_may), [](const P &p) { return s_cover.may(p); });
        if (!s_may.empty())
            its.bone = -1, its.deep = deepest(s_may, body, &its.bone, headless, &its);
    };
    if (s_joints != s_root)
    {
        static const char *const NAMES[2][3] = { { "Bip01 R UpperArm", "Bip01 R Forearm", "Bip01 R Hand" }, { "Bip01 L UpperArm", "Bip01 L Forearm", "Bip01 L Hand" } };
        s_joints = s_root;
        for (int side = 0; side < 2; side++)
            for (int k = 0; k < 3; k++)
                s_joint[side][k] = her->getNodeIndexByName(NAMES[side][k]);
    }
    for (int side = 0; side < 2; side++)
    {
        if (std::min({ s_joint[side][0], s_joint[side][1], s_joint[side][2] }) < 0)
            continue;
        P joint[3];
        for (int k = 0; k < 3; k++)
            joint[k] = seen(times(nodes + s_joint[side][k] * 16 + 12, s_drawn.world), 1);
        s_at.clear();
        for (int i = 0; i <= 12; i++)           /* the same points as arms_ */
            s_at.push_back(i < 4 ? along(joint[0], joint[1], 0.6f + 0.1f * (float)i) : along(joint[1], joint[2], (float)(i - 3) / 9.0f));
        in(s_at, s_trunk, false, out[side]);
        in(s_sleeve[side], s_trunk, false, out[RIGHT_SLEEVE + side]);
    }
    if (float leg[3]; (out[LEG].deep = skirt::through(nodes, leg)) > 0.0f)
        out[LEG].at = out[LEG].out = seen(times(leg, s_drawn.world), 0), out[LEG].bone = her->getNodeIndexByName("Bip01 Pelvis");
    /* the eye of the camera, and is anything of her before it? What is within 3 cm of the place is the place itself */
    const float *eye = viewAt();
    const auto   opens = [&] {
        for (Within &one : out)
        {
            const P to = one.out - P{ eye[0], eye[1], eye[2] };
            one.open = one.deep > 0.0f && std::none_of(s_trunk.begin(), s_trunk.end(), [&](const Tri &t) { return stands(P{ eye[0], eye[1], eye[2] }, to, t, 1.0f - 3.0f / std::max(length(to), 3.1f)); });
        }
        return true;
    };
    DogActor *its = held(her, s_came);
    if (its == nullptr)
        return opens();
    if (s_its != its->getI3rRootPtr() || s_which != g_gamMan.m_equipItem)
        s_its = its->getI3rRootPtr(), s_which = g_gamMan.m_equipItem, s_held.clear(), gather(*its, s_held, nullptr);
    s_at.clear();
    for (const P &p : s_held)
        s_at.push_back(seen(times(p.data(), &its->m_matrix[0][0]), 2));
    in(s_at, s_trunk, s_drawn.moved[0], out[HELD]);
    in(s_at, s_arms, false, out[ACROSS]);
    return opens();
}

const char *boneName(int bone)
{
    const char *n = bone >= 0 && s_root != nullptr ? i3rGetNodeNameByIndex(s_root, bone) : nullptr;
    return n != nullptr ? n : "-";
}

void measure(bool on)
{
    s_on = on;
}

void look(DogActor *her, const float *nodes)
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (!s_on || s_frame == gameStep())
        return;
    s_frame = gameStep();
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    DogActor  *its = held(her);
    learnBones(her);
    if (its != nullptr)
        learnThing(*its), its->transform();
    const float *world = &her->m_matrix[0][0];
    /* through her own eyes her arms are drawn somewhat nearer, and the ax leans back while it is down. What is down is beside the picture: there it is
     * measured where it is for everybody else */
    const bool   shown = eyes::placed() && (pc.m_state == 5 || pc.m_state == 6);
    const auto   seen = [shown](P p, int kind) { const float *m = shown ? eyes::body(kind) : nullptr; return m != nullptr ? times(p.data(), m) : p; };
    static std::vector<Tri> s_trunk, s_arms;
    static std::vector<P>   s_at;
    s_trunk.clear(), s_arms.clear(), s_at.clear();
    RosePan_I3dMeshTriangles(s_root, nodes, [&](const RosePan_I3dTriangle &t) {
        const Piece piece = pieceOf(t);
        if (piece == NOTHING)
            return;
        std::array<P, 3> at;
        for (int k = 0; k < 3; k++)
            at[(std::size_t)k] = t.node >= 0 ? times(t.at[k], nodes + t.node * 16) : P{ t.at[k][0], t.at[k][1], t.at[k][2] };
        Tri one = turned(t, at, t.node >= 0 ? nodes + t.node * 16 : nullptr);
        for (P *p : { &one.a, &one.b, &one.c })
            *p = seen(times(p->data(), world), piece == ARM ? eyes::ARMS : eyes::BODY);
        for (std::size_t i = 0; i < 3; i++)
            one.middle[i] = (one.a[i] + one.b[i] + one.c[i]) / 3.0f;
        one.size = std::max({ length(one.a - one.middle), length(one.b - one.middle), length(one.c - one.middle) });
        (piece == ARM ? s_arms : s_trunk).push_back(one);
    });
    arms_(her, nodes, world, s_trunk, [&](P p) { return seen(p, eyes::ARMS); });
    for (int side = 0; side < 2 && fingers::own(); side++)          /* and the skin of her own hands */
    {
        const fingers::Hand *hand = fingers::drawn(side);
        static std::vector<P> s_skinOf[6];
        for (auto &one : s_skinOf)
            one.clear();
        for (int i = 0; hand != nullptr && i < hand->points; i++)
            s_skinOf[fingers::fingerOf(i)].push_back(seen(times(&hand->place[(std::size_t)i * 3], world), eyes::ARMS));
        for (int f = 0; f < 6; f++)
        {
            int its_ = -1;
            if (const float deep = deepest(s_skinOf[f], s_trunk, &its_); deep > s_skinIn)
            {
                static const char *const NAMES[6] = { "hand", "thumb", "first finger", "middle finger", "third finger", "little finger" };
                char text[120];
                std::snprintf(text, sizeof(text), "%s %s %.1f, step %d", side == 0 ? "right" : "left", NAMES[f], deep, gameStep());
                s_skinIn = deep, s_skinWhere = text;
            }
        }
    }
    if (its == nullptr)                         /* empty hands: only her arms are measured */
        return;
    DogActor    &thing = *its;
    const float *holds = &thing.m_matrix[0][0];
    for (const P &p : s_points)
        s_at.push_back(seen(times(p.data(), holds), eyes::WEAPON));
    if (!s_shape.points.empty())
        lies(thing, holds, pc, her->m_rotate[1]);
    int         bone = -1, armBone = -1;
    const float in_ = deepest(s_at, s_trunk, &bone, shown), arm_ = deepest(s_at, s_arms, &armBone);
    float       hand_ = 0.0f;
    if (const int wrist = her->getNodeIndexByName("Bip01 L Hand"); wrist >= 0 && pc.m_weapon_type == BOTH)
    {
        const float palm[3] = { PALM, 0.0f, 0.0f };
        const P     lies = times(times(palm, nodes + wrist * 16).data(), world);
        P           p = seen(lies, eyes::ARMS);
        if (const float grips = shown ? acts::grips() : 0.0f; grips > 0.0f)         /* on a short handle it goes round with what she holds */
            for (std::size_t i = 0; i < 3; i++)
                p[i] += (seen(lies, eyes::WEAPON)[i] - p[i]) * grips;
        hand_ = 1e9f;
        for (Tri t : s_faces)
        {
            for (P *q : { &t.a, &t.b, &t.c })
                *q = seen(times(q->data(), holds), eyes::WEAPON);
            hand_ = std::min(hand_, away(p, t));
        }
        if (static const I3rRoot *s_said; s_log && s_said != s_thing)
            s_said = s_thing, std::fprintf(stderr, "ror15carry points %d triangles %d and %d\n", (int)s_points.size(), (int)s_trunk.size(), (int)s_arms.size());
    }
    const auto name = [](int i) { const char *n = i >= 0 ? i3rGetNodeNameByIndex(s_root, i) : nullptr; return n != nullptr ? n : "-"; };
    s_seen++;
    s_steps += in_ > DEEP, s_armSteps += arm_ > DEEP, s_handSteps += hand_ > AWAY;
    if (in_ > s_in)
    {
        char text[160];
        std::snprintf(text, sizeof(text), "%.1f in %s, step %d, state %d", in_, name(bone), s_frame, (int)pc.m_state);
        s_where = text;
    }
    s_in = std::max(s_in, in_), s_arm = std::max(s_arm, arm_), s_hand = std::max(s_hand, hand_);
    if (s_log)
        std::fprintf(stderr, "ror15carry %d state %d in %.1f %s arm %.1f %s hand %.1f\n", s_frame, (int)pc.m_state, in_, name(bone), arm_, name(armBone), hand_);
}

void mark()
{
    s_in = s_arm = s_hand = s_limb = 0.0f, s_limbSteps = 0, s_limbWhere = "nowhere", s_strikes = 0.0f, s_struck = 0, s_turn[0] = s_turn[1] = 0.0f;
    s_steps = s_armSteps = s_handSteps = s_seen = 0;
    s_where = "nowhere";
    s_skinIn = 0.0f, s_skinWhere = "nowhere";
}

float       in() { return s_in; }
int         steps() { return s_steps; }
float       arm() { return s_arm; }
int         armSteps() { return s_armSteps; }
float       hand() { return s_hand; }
int         handSteps() { return s_handSteps; }
float       skin() { return s_skinIn; }
const char *skinWhere() { return s_skinWhere.c_str(); }
int         seen() { return s_seen; }
std::string where() { return s_where; }
std::string lieWay() { return s_lies; }
float       strikes() { return s_struck > 0 ? s_strikes / (float)s_struck : -1.0f; }
float       strikesTurn() { return s_struck > 0 ? std::atan2(s_turn[1], s_turn[0]) * 57.3f : 0.0f; }
float       limb() { return s_limb; }
int         limbSteps() { return s_limbSteps; }
std::string limbWhere() { return s_limbWhere; }

float longest(int no)
{
    if (no < 0 || no >= 0x80)
        return 0.0f;
    DogActor &one = g_magSystem.m_scene.m_actors[no];
    if (one.getI3rRootPtr() == nullptr || one.m_mat_model == nullptr)
        return 0.0f;
    one.transform();
    const float   *nodes = (const float *)one.m_mat_model;
    std::vector<P> at;
    RosePan_I3dMeshTriangles(one.getI3rRootPtr(), nodes, [&](const RosePan_I3dTriangle &t) {
        for (int k = 0; k < 3; k++)
        {
            const P p = t.node >= 0 ? times(t.at[k], nodes + t.node * 16) : P{ t.at[k][0], t.at[k][1], t.at[k][2] };
            at.push_back(times(p.data(), &one.m_matrix[0][0]));
        }
    });
    float most = 0.0f;
    for (std::size_t i = 0; i < at.size(); i++)
        for (std::size_t k = i + 1; k < at.size(); k++)
            most = std::max(most, length(at[i] - at[k]));
    return most;
}

float longest()
{
    DogActor *her = g_magSystem.m_scene.m_pc.m_actor;
    const int no = g_magSystem.m_scene.m_pc.getEquipItemChrNo();
    return her != nullptr && no >= 0 && no < 0x80 && g_magSystem.m_scene.m_actors[no].m_parent == her ? longest(no) : 0.0f;
}
} // namespace ror15::carry
