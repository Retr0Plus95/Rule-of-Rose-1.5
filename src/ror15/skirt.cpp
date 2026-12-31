/* Her skirt lies on her legs (skirt.h).
 *
 * Its cloth hangs on six strips of bones: two before her, two behind, one at each side. From the hips down, each piece of a strip hangs as the motion has
 * it. When a leg is in the way of a place of the cloth, the strip of that place turns out until it lies on the leg: as little as it takes, and never
 * further than along the leg. What was lifted falls back like cloth, slowly at first. */
#include "ror15/skirt.h"
#include "ror15/bones.h"
#include "ror15/feel.h"
#include "ror15/ror15.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

#include "dog/dogactor.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_i3dmesh.h"

namespace ror15::skirt
{
using namespace bones;
namespace
{
/* ---- her model: which bones pull each corner of the cloth, and how much ---- */

constexpr int BONES = 14;
constexpr struct
{
    const char *name;
    int         above;                          /* the piece it hangs on; -1: her hips */
    float       ahead, left;                    /* its way out */
} PIECE[BONES] = { { "b_sk_fr1", -1, 1, 0 },  { "b_sk_fr2", 0, 1, 0 },    { "b_sk_fr3p", 1, 1, 0 }, { "b_sk_fl1", -1, 1, 0 },  { "b_sk_fl2", 3, 1, 0 },
                   { "b_sk_fl3p", 4, 1, 0 },  { "b_sk_br1", -1, -1, 0 },  { "b_sk_br2p", 6, -1, 0 }, { "b_sk_bl1", -1, -1, 0 }, { "b_sk_bl2p", 8, -1, 0 },
                   { "b_sk_sr1", -1, 0, -1 }, { "b_sk_sr2p", 10, 0, -1 }, { "b_sk_sl1", -1, 0, 1 }, { "b_sk_sl2p", 12, 0, 1 } };

struct Pull
{
    int   bone;
    float share;
    V     part;                                 /* that share of the corner's place beside the bone */
};
using Corner = std::vector<Pull>;
struct Place                                    /* of the cloth: a corner, or the middle between two */
{
    Corner pulls;
    int    piece;                               /* has the most of it */
    V      out;                                 /* its way out, seen from her hips */
    float  below;                               /* how far under them it hangs, cm */
};
struct Tri
{
    V a, b, c;
};

const I3rRoot     *s_root;
bool               s_knows, s_calm;             /* calm: its ways out are those of a girl who stands */
Tree               s_tree;
int                s_pelvis, s_piece[BONES], s_thigh[2], s_calf[2], s_foot[2];
std::vector<Place> s_places;

V at(const Corner &corner, const M *nodes)
{
    V p = { 0.0f, 0.0f, 0.0f };
    for (const Pull &k : corner)
        p = p + by(k.part, nodes[k.bone].turn()) + nodes[k.bone].at() * k.share;
    return p;
}

int count(const I3rRoot *root) { return (int)root->m_item.getChildren()[3].getNumChild(); }

/* Where a corner is, is a sum over the bones that pull it. So with all bones at nothing but one, what comes out is the part of that one. */
template <typename Take> void apart(const I3rRoot *root, int bone, Take take)
{
    std::vector<float> nodes((std::size_t)count(root) * 16, 0.0f);
    float             *m = &nodes[(std::size_t)bone * 16];
    for (int part = 0; part < 2; part++)        /* first its share times the place beside it, then its share */
    {
        m[0] = m[5] = m[10] = part == 0 ? 1.0f : 0.0f;
        m[12] = part == 0 ? 0.0f : 1.0f;
        int corner = 0;
        RosePan_I3dMeshTriangles(root, nodes.data(), [&](const RosePan_I3dTriangle &t) {
            for (int k = 0; k < 3; k++, corner++)
                if (t.node < 0)
                    take(corner, part, t.at[k]);
        });
    }
}

/* Which way out each place goes: away from the middle of her, level. */
void waysOut(const M *nodes)
{
    const R hips = upright(nodes[s_pelvis].turn());
    for (Place &p : s_places)
    {
        const V from = back(at(p.pulls, nodes) - nodes[s_pelvis].at(), hips);
        p.out = whole({ 0.0f, from.y, from.z * 0.75f });
        p.below = -from.x;
    }
}

void learn(DogActor *she, const M *nodes)
{
    if (s_root == she->m_i3r_root)
        return;
    s_root = she->m_i3r_root;
    s_knows = s_calm = false;
    s_places.clear();
    const auto node = [&](const char *name) { return she->getNodeIndexByName(name); };
    s_pelvis = node("Bip01 Pelvis");
    int least = s_pelvis;
    for (int i = 0; i < BONES; i++)
        least = std::min(least, s_piece[i] = node(PIECE[i].name));
    for (int side = 0; side < 2; side++)
    {
        const std::string a = side == 0 ? "Bip01 R " : "Bip01 L ";
        s_thigh[side] = node((a + "Thigh").c_str()), s_calf[side] = node((a + "Calf").c_str()), s_foot[side] = node((a + "Foot").c_str());
        least = std::min({ least, s_thigh[side], s_calf[side], s_foot[side] });
    }
    if (least < 0)                              /* another body, without this skirt */
        return;
    const int all = count(s_root);
    s_tree.parent.clear();
    for (int i = 0; i < all; i++)
        s_tree.parent.push_back(((const I3rNodeData *)s_root->m_item.getChildren()[3].getChildren()[i].getData())->m_parent);

    std::vector<std::array<int, 3>> owners;
    RosePan_I3dMeshTriangles(s_root, &nodes[0].v[0], [&](const RosePan_I3dTriangle &t) { owners.push_back(t.node >= 0 ? std::array{ -1, -1, -1 } : std::array{ t.bone[0], t.bone[1], t.bone[2] }); });
    std::vector<Corner> corners(owners.size() * 3);
    const auto          ofCloth = [&](int bone) { return bone == s_pelvis || std::find(s_piece, s_piece + BONES, bone) != s_piece + BONES; };
    for (int bone = 0; bone < all; bone++)
        apart(s_root, bone, [&](int corner, int part, const float *p) {
            const std::array<int, 3> &its = owners[(std::size_t)corner / 3];
            if (!std::all_of(its.begin(), its.end(), ofCloth))
                return;
            Corner &c = corners[(std::size_t)corner];
            if (part == 0)
                c.push_back({ bone, 0.0f, { p[0], p[1], p[2] } });
            else if (c.back().share = p[0]; c.back().share < 1.0e-5f)
                c.pop_back();
        });
    const R hips = upright(nodes[s_pelvis].turn());
    std::vector<V> known;
    const auto     add = [&](const Corner &a, const Corner &b) {
        Corner pulls = a;
        for (Pull &k : pulls)
            k.share *= 0.5f, k.part = k.part * 0.5f;
        for (const Pull &k : b)
            if (const auto same = std::find_if(pulls.begin(), pulls.end(), [&](const Pull &q) { return q.bone == k.bone; }); same != pulls.end())
                same->share += k.share * 0.5f, same->part = same->part + k.part * 0.5f;
            else
                pulls.push_back({ k.bone, k.share * 0.5f, k.part * 0.5f });
        int   piece = -1;
        float most = 0.12f;
        for (int i = 0; i < BONES; i++)
            for (const Pull &k : pulls)
                if (k.bone == s_piece[i] && k.share > most)
                    most = k.share, piece = i;
        const V p = at(pulls, nodes);
        if (piece < 0 || back(p - nodes[s_pelvis].at(), hips).x > -1.0f)           /* above her hips nothing lifts it, and the lining is there */
            return;
        if (std::any_of(known.begin(), known.end(), [&](V q) { return length(q - p) < 0.02f; }))
            return;
        known.push_back(p);
        s_places.push_back({ pulls, piece, {}, 0.0f });
    };
    for (std::size_t t = 0; t < owners.size(); t++)
        if (!corners[t * 3].empty())
            for (std::size_t k = 0; k < 3; k++)
                add(corners[t * 3 + k], corners[t * 3 + k]), add(corners[t * 3 + k], corners[t * 3 + (k + 1) % 3]);
    waysOut(nodes);
    s_knows = !s_places.empty();
}

/* ---- the cloth on her legs ---- */

/* cm: her thigh from its middle to its skin, in front, behind and beside, and a little air */
constexpr float FORE = 7.4f, AFT = 6.6f, BESIDE = 6.4f, AIR = 0.6f;
constexpr float CREASE = 1.0f, THIGH = 9.0f;    /* cm below the joint of her hip: there her leg begins to push, and there it does so fully */
constexpr float TENT = 6.0f;                    /* cm beside the leg in which the cloth hangs down from what lies on it */
constexpr float STIFF = 0.7f;                   /* so much of a piece's lift the next one below keeps, when nothing holds it up */
constexpr float EVEN = 0.5f;                    /* and so much the one above it has at least */
constexpr float HEM = 0.3f;                     /* radians beyond the way of the leg at most, when it begins on top of it */
constexpr float FASTER = 0.15f;                 /* radians a step more than in the step before, or than the leg that pushes it, on its way up */
constexpr float BEHIND = 0.6f;                  /* but never so far behind a leg that leaps */
constexpr float FALLS = 0.3f, BRAKES = 0.6f;    /* how it falls back */
constexpr float BESIDES = 0.45f;                /* and at her sides, where no leg goes far, less: a leg ahead of it would throw it out like a wing. Only with a leg that goes aside they go further */
constexpr float MOST = 1.6f, FINE = 0.12f;      /* never past level: beyond that the hem would stand up like a flag */
constexpr float PAST = 0.7f;                    /* from here to level a piece turns more and more around the line across her hips */

constexpr V UP = { 0.0f, -1.0f, 0.0f };         /* y is the smaller the higher */

struct Legs
{
    V hip[2], knee[2], ahead, up;
};
struct High
{
    float is, top, share;                       /* how high over the middle of the leg, along its way out; how high the leg is there; how much of that counts */
};

/* What of it is the same however the piece turns: worked out once for each leg and place, not at every try. */
struct Side
{
    V     hip, along, up;                       /* up: the side of the leg that looks out; of a thigh that is raised, its upper one, however high */
    float far, thick, below;
};

Side sideOf(V out, float below, const Legs &legs, int side)
{
    const V     hip = legs.hip[side], bone = legs.knee[side] - hip;
    const float far = length(bone);
    const V     along = bone * (1.0f / std::max(far, 0.1f));
    const V     up = beside(legs.up * dot(along, out) - out * dot(along, legs.up), along);
    const float facing = dot(out, legs.ahead);
    return { hip, along, up, far, BESIDE + ((facing > 0.0f ? FORE : AFT) - BESIDE) * facing * facing + AIR, ease((below - CREASE) / (THIGH - CREASE)) };
}

High over(V p, const Side &leg)
{
    const float t = dot(p - leg.hip, leg.along);
    const V     off = p - leg.hip - leg.along * t;
    const float is = dot(off, leg.up), aside = std::sqrt(std::max(dot(off, off) - is * is, 0.0f));
    return { is, std::sqrt(std::max(leg.thick * leg.thick - aside * aside, 0.0f)),
             (1.0f - ease((aside - leg.thick * 0.95f) / TENT)) * leg.below * (1.0f - ease((t - leg.far) / 8.0f)) };
}

struct Lifts
{
    float up[BONES] = {}, goes[BONES] = {};     /* radians out from where the motion has it; and in this step */
    float leg[BONES][2] = {};                   /* how far out each leg is, on the way of that piece */
};

/* One time through all the strips. least: no piece comes up less than this. */
Lifts lies(M *nodes, const Lifts &before, bool fresh, const float *least)
{
    struct Part
    {
        V     still, turns;                     /* what of its place this piece doesn't move, and what it does */
        Side  leg[2];
        float hangs[2];                         /* as high as it hangs by itself */
    };
    static std::vector<std::array<float, 2>> s_hangs;
    static std::vector<Part>                 s_parts;
    const R    hips = upright(nodes[s_pelvis].turn());
    const Legs legs = { { nodes[s_thigh[0]].at(), nodes[s_thigh[1]].at() }, { nodes[s_calf[0]].at(), nodes[s_calf[1]].at() }, hips.y, hips.x };
    s_hangs.clear();
    for (const Place &p : s_places)
    {
        const V is = at(p.pulls, nodes), out = by(p.out, hips);
        s_hangs.push_back({ over(is, sideOf(out, p.below, legs, 0)).is, over(is, sideOf(out, p.below, legs, 1)).is });
    }
    Lifts now;
    for (int i = 0; i < BONES; i++)
    {
        const int   above = PIECE[i].above, bone = s_piece[i];
        const V     joint = nodes[bone].at(), out = by({ 0.0f, PIECE[i].ahead, PIECE[i].left }, hips);
        const bool  goesOn = i + 1 < BONES && PIECE[i + 1].above == i;
        const V     goes = goesOn ? nodes[s_piece[i + 1]].at() - joint : joint - nodes[s_piece[above]].at(), down = whole(goes);
        /* it turns up from hanging towards its way out. Close to level, and past it, those two no longer say around what: there it is the line across her hips */
        const float past = dot(down, hips.x) >= 0.0f ? 1.0f : ease((dot(down, out) - PAST) / (1.0f - PAST));
        const V     axis = beside(cross(down, out) * (1.0f - past) + cross(hips.x * -1.0f, out) * past, down), away = cross(axis, down);
        const float bent = std::asin(std::clamp(dot(out, UP) * -1.0f, 0.0f, 1.0f));     /* bent forward, level is further from her hips */
        const float piece = std::max(length(goes), 5.0f);
        const float had = above >= 0 ? now.up[above] : 0.0f;                 /* it came up with the one above it, and hangs down again as far as nothing holds it */
        const float lets = had * STIFF;
        const float falls = fresh ? 0.0f : before.up[i] + std::clamp(before.goes[i] * (1.0f - BRAKES) - FALLS * before.up[i], -0.5f, 0.05f);
        const float from = std::max({ falls, lets, least[i], 0.0f });
        s_parts.clear();
        for (std::size_t k = 0; k < s_places.size(); k++)
        {
            const Place &p = s_places[k];
            if (p.piece != i)
                continue;
            Part q = { { 0, 0, 0 }, { 0, 0, 0 }, { sideOf(by(p.out, hips), p.below, legs, 0), sideOf(by(p.out, hips), p.below, legs, 1) }, { s_hangs[k][0], s_hangs[k][1] } };
            for (const Pull &pull : p.pulls)
            {
                const V turned = by(pull.part, nodes[pull.bone].turn());
                if (s_tree.under(pull.bone, bone))
                    q.turns = q.turns + turned + (nodes[pull.bone].at() - joint) * pull.share, q.still = q.still + joint * pull.share;
                else
                    q.still = q.still + turned + nodes[pull.bone].at() * pull.share;
            }
            s_parts.push_back(q);
        }
        const auto lacks = [&](float up) {      /* cm that the worst place of this piece is still too low then */
            const R r = around(axis, up - had);
            float   most = 0.0f;
            for (const Part &q : s_parts)
                for (int side = 0; side < 2; side++)
                {
                    const High h = over(q.still + by(q.turns, r), q.leg[side]);
                    most = std::max(most, q.hangs[side] + std::max(h.top - q.hangs[side], 0.0f) * h.share - h.is);
                }
            return most;
        };
        float up = from, furthest = from, aside = BESIDES, pushed = fresh ? 0.0f : std::max(before.goes[i], 0.0f);
        for (int side = 0; side < 2; side++)
        {
            const V way = whole(legs.knee[side] - legs.hip[side]);
            now.leg[i][side] = std::atan2(dot(way, by({ 0.0f, PIECE[i].ahead, PIECE[i].left }, hips)), -dot(way, hips.x));
            pushed = std::max(pushed, now.leg[i][side] - before.leg[i][side]);
            /* along the leg; and further, when it begins inside of it, as at the fold of her hip */
            const V     upper = beside(hips.x * dot(way, out) - out * dot(way, hips.x), way);
            const float inside = (FORE - dot(joint - legs.hip[side], upper)) / piece;
            furthest = std::max(furthest, had + std::atan2(dot(way, away), dot(way, down)) + std::max(std::asin(std::clamp(inside, 0.0f, 0.95f)), HEM));
            aside = std::max(aside, std::asin(std::clamp(dot(way, out), -1.0f, 1.0f)) + HEM);
        }
        if (lacks(from) > 0.0f)
        {
            float best = 1.0e9f;
            furthest = std::min(furthest, PIECE[i].ahead == 0.0f ? aside : MOST + bent);
            for (float x = from; x <= furthest && best > 0.0f; x += FINE)
                if (const float l = lacks(x); l < best - 0.01f)
                    best = std::max(l, 0.0f), up = x;
            if (best <= 0.0f)
            {
                float low = std::max(up - FINE, from);
                for (int k = 0; k < 6; k++)
                    (lacks((low + up) * 0.5f) > 0.0f ? low : up) = (low + up) * 0.5f;
            }
        }
        if (!fresh)
            up = std::min(up, std::max({ before.up[i] + pushed + FASTER, lets, furthest - BEHIND }));
        if (std::fabs(up - had) > 1.0e-4f)
            s_tree.moves(nodes, bone, joint, around(axis, up - had));
        now.up[i] = up;
        now.goes[i] = fresh ? 0.0f : up - before.up[i];
    }
    return now;
}

/* What the last step did, for her body and for the picture through her eyes, where a kick lifts her leg into view. */
struct Memory
{
    Lifts before, now;
    int   frame = -10;
    bool  fresh = true;

    void step()                                 /* drawn twice in one step: the same again */
    {
        if (frame != gameStep())
            fresh = gameStep() - frame > 3 || gameStep() < frame, frame = gameStep(), before = now;
    }
};
Memory         s_body, s_eyes;
std::vector<M> s_kept;                          /* her bones as the others left them */

void both(M *nodes, Memory &memory)
{
    static std::vector<M> s_start;
    s_start.assign(nodes, nodes + s_tree.parent.size());
    float least[BONES] = {};
    memory.now = lies(nodes, memory.before, memory.fresh, least);
    /* a strip that comes up at its end comes up further above as well, not with a kink */
    bool again = false;
    for (int i = BONES - 1; i >= 0; i--)
        if (const int above = PIECE[i].above; above >= 0)
            least[above] = std::max(memory.now.up[i], least[i]) * EVEN, again = again || least[above] > memory.now.up[above];
    if (again)
    {
        std::copy(s_start.begin(), s_start.end(), nodes);
        memory.now = lies(nodes, memory.before, memory.fresh, least);
    }
}

bool hers(const DogActor *she)
{
    return (she == g_magSystem.m_scene.m_pc.m_actor && !sceneRuns()) || (she != nullptr && she == doorOpener());        /* in a scene of 2006 the cloth is as somebody made it */
}
} // namespace

void shape(DogActor *she)
{
    if (feel().skirt_lies == 0.0f || !hers(she) || she->m_mat_model == nullptr)
        return;
    M *nodes = reinterpret_cast<M *>(she->m_mat_model);
    learn(she, nodes);
    if (!s_knows)
        return;
    const auto hangs = [&](int side) { return dot(whole(nodes[s_calf[side]].at() - nodes[s_thigh[side]].at()), whole(upright(nodes[s_pelvis].turn()).x * -1.0f)); };
    if (!s_calm && g_magSystem.m_scene.m_pc.m_state == 1 && hangs(0) > 0.95f && hangs(1) > 0.95f)
        waysOut(nodes), s_calm = true;
    s_kept.assign(nodes, nodes + s_tree.parent.size());
    s_body.step();
    both(nodes, s_body);
}

void inHerEyes(DogActor *she, float *drawn)
{
    M *nodes = reinterpret_cast<M *>(drawn);
    if (feel().skirt_lies != 0.0f && sceneRuns() && she == g_magSystem.m_scene.m_pc.m_actor && she->m_mat_model != nullptr)
    {                                           /* 2006 made the cloth of its scenes for a camera that stands away from her: from above, her knees came through it (938) */
        learn(she, nodes);
        if (s_knows)
            s_eyes.step(), both(nodes, s_eyes);
        return;
    }
    if (feel().skirt_lies == 0.0f || !s_knows || she->m_i3r_root != s_root || s_body.frame != gameStep() || s_kept.size() != s_tree.parent.size() || length(nodes[s_pelvis].at() - s_kept[s_pelvis].at()) > 0.01f)
        return;
    const auto moved = [&](int bone) { return length(nodes[bone].at() - s_kept[bone].at()) > 0.1f; };
    if (!moved(s_calf[0]) && !moved(s_calf[1]))
        return;
    for (std::size_t i = 0; i < s_kept.size(); i++)             /* the cloth as it hung before the leg went up */
        if (std::any_of(s_piece, s_piece + BONES, [&](int piece) { return s_tree.under((int)i, piece); }))
            nodes[i] = s_kept[i];
    if (gameStep() - s_eyes.frame > 1 || gameStep() < s_eyes.frame)
        s_eyes = s_body;                        /* it begins where her body has it */
    else
        s_eyes.step();
    both(nodes, s_eyes);
}

float lift() { return *std::max_element(s_body.now.up, s_body.now.up + BONES) / GRAD; }

/* ---- for tests: does a leg come through? ---- */

namespace
{
constexpr float SEEN = 0.5f;                    /* cm: less can't be seen */

bool        s_on;
int         s_look = -1, s_steps, s_seen;
float       s_through, s_thighs, s_goes, s_jerks;
std::string s_where = "nowhere";

/* Does the way from a by d go through this triangle? */
bool crosses(V a, V d, const Tri &t)
{
    const V     e = t.b - t.a, f = t.c - t.a, h = cross(d, f), s = a - t.a, q = cross(s, e);
    const float flat = dot(e, h);
    if (std::fabs(flat) < 1.0e-7f)
        return false;
    const float u = dot(s, h) / flat, v = dot(d, q) / flat, w = dot(f, q) / flat;
    return u >= 0.0f && v >= 0.0f && u + v <= 1.0f && w > 0.0f && w <= 1.0f;
}

int crossed(V a, V b, const std::vector<Tri> &cloth)
{
    const auto apart_ = [](float x, float y, float p, float q, float r) { return std::max({ p, q, r }) < std::min(x, y) || std::min({ p, q, r }) > std::max(x, y); };
    int        times = 0;
    for (const Tri &t : cloth)
        if (!apart_(a.y, b.y, t.a.y, t.b.y, t.c.y) && !apart_(a.x, b.x, t.a.x, t.b.x, t.c.x) && !apart_(a.z, b.z, t.a.z, t.b.z, t.c.z))
            times += crosses(a, b - a, t);
    return times;
}

V on(V p, V a, V b) { return a + (b - a) * std::clamp(dot(p - a, b - a) / std::max(dot(b - a, b - a), 1.0e-6f), 0.0f, 1.0f); }

float away(V p, const Tri &t)
{
    const V     n = cross(t.b - t.a, t.c - t.a);
    const float side[3] = { dot(cross(t.b - t.a, p - t.a), n), dot(cross(t.c - t.b, p - t.b), n), dot(cross(t.a - t.c, p - t.c), n) };
    if (*std::min_element(side, side + 3) >= 0.0f)
        return std::fabs(dot(p - t.a, n)) / std::max(length(n), 1.0e-6f);
    return std::min({ length(p - on(p, t.a, t.b)), length(p - on(p, t.b, t.c)), length(p - on(p, t.c, t.a)) });
}

/* The way to a point of her leg's skin goes down the middle of the leg from her hip or her knee, and then out to it. Does it cross the cloth an odd number
 * of times, the point is on the other side of it. A leg that comes out under the hem crosses nothing. */
float comesOut(const std::vector<V> &skin, const std::vector<Tri> &cloth, V hip, V knee, V foot, V *where, float *thigh)
{
    float most = 0.0f;
    for (const V &p : skin)
    {
        const V    high = on(p, hip, knee), low = on(p, knee, foot);
        const bool calf = length(p - low) < length(p - high);
        if ((crossed(calf ? knee : hip, calf ? low : high, cloth) + crossed(calf ? low : high, p, cloth)) % 2 == 0)
            continue;
        float far = 1.0e9f;
        for (const Tri &t : cloth)
            far = std::min(far, away(p, t));
        if (far > most)
            most = far, *where = p;
        if (!calf && thigh != nullptr)
            *thigh = std::max(*thigh, far);
    }
    return most;
}

/* How the places of the cloth go, seen from her hips. */
void goesOn(const M *nodes)
{
    static std::vector<V> s_was, s_went[2];     /* where, and how it went in the last two steps */
    static int            s_last = -10;
    const R               hips = upright(nodes[s_pelvis].turn());
    std::vector<V>        now, went;
    for (const Place &p : s_places)
        now.push_back(back(at(p.pulls, nodes) - nodes[s_pelvis].at(), hips));
    if (gameStep() - s_last != 1 || s_was.size() != now.size())
        s_was.clear(), s_went[0].clear(), s_went[1].clear();
    for (std::size_t i = 0; i < s_was.size(); i++)
    {
        went.push_back(now[i] - s_was[i]);
        s_goes = std::max(s_goes, length(went[i]));
        if (!s_went[0].empty() && !s_went[1].empty())
            s_jerks = std::max(s_jerks, std::min(length(s_went[1][i] - s_went[0][i]), length(s_went[1][i] - went[i])));
    }
    s_last = gameStep();
    s_was = std::move(now);
    s_went[0] = std::move(s_went[1]), s_went[1] = std::move(went);
}
} // namespace

namespace
{
struct Look                                     /* the watcher's own memory of her bones: learn() is for the cloth, and when it learns says how that hangs */
{
    const I3rRoot    *its = nullptr;
    std::vector<char> kind;                     /* of each bone. 1: cloth, 2 and 3: her right and her left leg. Empty: another dress, nothing is known about it */
    int               hip[2] = {}, knee[2] = {}, heel[2] = {};
    std::vector<Tri>  cloth;
    std::vector<V>    skin[2];
} s_sees;
} // namespace

void begins(DogActor *her)
{
    Look &l = s_sees;
    l.cloth.clear(), l.skin[0].clear(), l.skin[1].clear();
    if (l.its == her->m_i3r_root)
        return;
    l.its = her->m_i3r_root;
    l.kind.assign((std::size_t)count(l.its), 0);
    const auto is = [&](const std::string &name, char kind) {
        const int node = her->getNodeIndexByName(name.c_str());
        if (node >= 0 && node < (int)l.kind.size() && kind != 0)
            l.kind[(std::size_t)node] = kind;
        return node;
    };
    is("Bip01 Pelvis", 1);
    bool dress = true;
    for (const auto &p : PIECE)
        dress = is(p.name, 1) >= 0 && dress;
    for (int side = 0; side < 2; side++)
    {
        const std::string bip = side == 0 ? "Bip01 R " : "Bip01 L ";
        l.hip[side] = is(bip + "Thigh", (char)(2 + side)), l.knee[side] = is(bip + "Calf", (char)(2 + side)), l.heel[side] = is(bip + "Foot", 0);
        dress = dress && l.hip[side] >= 0 && l.knee[side] >= 0 && l.heel[side] >= 0;
    }
    if (!dress)
        l.kind.clear();
}

void takes(const RosePan_I3dTriangle &t)
{
    Look      &l = s_sees;
    const auto kind = [&](int bone) { return bone >= 0 && bone < (int)l.kind.size() ? l.kind[(std::size_t)bone] : (char)0; };
    const char first = t.node < 0 ? kind(t.bone[0]) : (char)0;
    if (first == 1 && kind(t.bone[1]) == 1 && kind(t.bone[2]) == 1)
        l.cloth.push_back({ { t.at[0][0], t.at[0][1], t.at[0][2] }, { t.at[1][0], t.at[1][1], t.at[1][2] }, { t.at[2][0], t.at[2][1], t.at[2][2] } });
    else if (first > 1)
        for (int k = 0; k < 3; k++)
            if (const V p = { t.at[k][0], t.at[k][1], t.at[k][2] }; std::none_of(l.skin[first - 2].rbegin(), l.skin[first - 2].rend(), [&](const V &q) { return q.x == p.x && q.y == p.y && q.z == p.z; }))
                l.skin[first - 2].push_back(p);
}

float through(const float *drawn, float *at)
{
    const Look &l = s_sees;
    const M    *nodes = reinterpret_cast<const M *>(drawn);
    float       most = SEEN;
    for (int side = 0; side < 2 && !l.kind.empty() && !l.cloth.empty(); side++)
    {
        V where = {};
        if (const float is = comesOut(l.skin[side], l.cloth, nodes[l.hip[side]].at(), nodes[l.knee[side]].at(), nodes[l.heel[side]].at(), &where, nullptr); is > most)
            most = is, at[0] = where.x, at[1] = where.y, at[2] = where.z;
    }
    return most > SEEN ? most : 0.0f;
}

void measure(bool on) { s_on = on; }

void mark()
{
    s_through = s_thighs = s_goes = s_jerks = 0.0f;
    s_steps = s_seen = 0;
    s_where = "nowhere";
}

float       through() { return s_through; }
float       thighs() { return s_thighs; }
int         steps() { return s_steps; }
int         seen() { return s_seen; }
float       goes() { return s_goes; }
float       jerks() { return s_jerks; }
std::string where() { return s_where; }

/* ---- the recorder ---- */

namespace
{
struct Closes
{
    void operator()(std::FILE *f) const { std::fclose(f); }
};
std::unique_ptr<std::FILE, Closes> s_file;
const I3rRoot                     *s_written;

void puts(const void *what, std::size_t size) { std::fwrite(what, 1, size, s_file.get()); }
void puts(int one) { puts(&one, sizeof(one)); }

void model(const I3rRoot *root)
{
    const int all = count(root);
    puts(-1), puts(all);
    for (int i = 0; i < all; i++)
    {
        char name[32] = {};
        std::snprintf(name, sizeof(name), "%s", i3rGetNodeNameByIndex(root, i));
        puts(name, sizeof(name));
        puts(((const I3rNodeData *)root->m_item.getChildren()[3].getChildren()[i].getData())->m_parent);
    }
    const std::vector<float> nothing((std::size_t)all * 16, 0.0f);
    int                      triangles = 0;
    RosePan_I3dMeshTriangles(root, nothing.data(), [&](const RosePan_I3dTriangle &) { triangles++; });
    puts(triangles);
    RosePan_I3dMeshTriangles(root, nothing.data(), [&](const RosePan_I3dTriangle &t) { puts(t.node), puts(t.material), puts(t.bone, 3 * sizeof(int)), puts(t.at, 9 * sizeof(float)); });
    for (int bone = 0; bone < all; bone++)
    {
        std::vector<float> parts[2] = { std::vector<float>((std::size_t)triangles * 9), std::vector<float>((std::size_t)triangles * 9) };
        apart(root, bone, [&](int corner, int part, const float *p) { std::copy_n(p, 3, &parts[part][(std::size_t)corner * 3]); });
        for (const std::vector<float> &part : parts)
            puts(part.data(), part.size() * sizeof(float));
    }
}

void record(DogActor *her, const float *nodes)
{
    if (s_written != her->m_i3r_root)
        s_written = her->m_i3r_root, model(s_written);
    puts(gameStep()), puts((int)g_magSystem.m_scene.m_pc.m_state);
    puts(&her->m_matrix[0][0], 16 * sizeof(float));
    puts(nodes, (std::size_t)count(her->m_i3r_root) * 16 * sizeof(float));
}
} // namespace

void records(const std::string &file)
{
    if (s_file != nullptr && file.starts_with("+"))
    {
        char name[32] = {};
        std::snprintf(name, sizeof(name), "%s", file.c_str() + 1);
        puts(-2), puts(name, sizeof(name));
        return;
    }
    s_file.reset(file.empty() ? nullptr : std::fopen(file.c_str(), "wb"));
    s_written = nullptr;
}

void look(DogActor *her, const float *drawn)
{
    if ((!s_on && s_file == nullptr) || s_look == gameStep())
        return;
    s_look = gameStep();
    if (s_file != nullptr)
        record(her, drawn);
    const M *nodes = reinterpret_cast<const M *>(drawn);
    learn(her, nodes);
    if (!s_on || !s_knows)
        return;
    static std::vector<Tri> s_cloth;
    static std::vector<V>   s_skin[2];              /* of each triangle its corners, the middles of its sides, and its own */
    s_cloth.clear(), s_skin[0].clear(), s_skin[1].clear();
    const auto ofCloth = [&](int bone) { return bone == s_pelvis || std::find(s_piece, s_piece + BONES, bone) != s_piece + BONES; };
    RosePan_I3dMeshTriangles(her->m_i3r_root, drawn, [&](const RosePan_I3dTriangle &t) {
        const auto all = [&](auto is) { return is(t.bone[0]) && is(t.bone[1]) && is(t.bone[2]); };
        const int  side = t.bone[0] == s_thigh[1] || t.bone[0] == s_calf[1];
        if (t.node >= 0)
            return;
        const Tri s = { { t.at[0][0], t.at[0][1], t.at[0][2] }, { t.at[1][0], t.at[1][1], t.at[1][2] }, { t.at[2][0], t.at[2][1], t.at[2][2] } };
        if (all(ofCloth))
            s_cloth.push_back(s);
        else if (t.bone[0] == s_thigh[side] || t.bone[0] == s_calf[side])
            for (const V p : { s.a, s.b, s.c, (s.a + s.b) * 0.5f, (s.b + s.c) * 0.5f, (s.c + s.a) * 0.5f, (s.a + s.b + s.c) * (1.0f / 3.0f) })
                s_skin[side].push_back(p);
    });
    float most = 0.0f;
    for (int side = 0; side < 2; side++)
    {
        V           where = {};
        const float is = comesOut(s_skin[side], s_cloth, nodes[s_thigh[side]].at(), nodes[s_calf[side]].at(), nodes[s_foot[side]].at(), &where, &s_thighs);
        if (is > s_through)
        {
            const V from = back(where - nodes[s_pelvis].at(), upright(nodes[s_pelvis].turn()));
            char    text[160];
            std::snprintf(text, sizeof(text), "%.1f, her %s leg, %.0f below her hips, %.0f ahead, %.0f to the right, step %d, state %d", is, side == 0 ? "right" : "left", -from.x, from.y, -from.z, s_look,
                          (int)g_magSystem.m_scene.m_pc.m_state);
            s_where = text;
            s_through = is;
        }
        most = std::max(most, is);
    }
    s_seen++;
    s_steps += most > SEEN;
    goesOn(nodes);
    if (static const bool s_log = std::getenv("ROR15_LOG") != nullptr; s_log)
        std::fprintf(stderr, "ror15skirt %d state %d out %.1f lift %.0f\n", s_look, (int)g_magSystem.m_scene.m_pc.m_state, most, lift());
}
} // namespace ror15::skirt
