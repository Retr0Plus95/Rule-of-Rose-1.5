/* What of her head and her shoulders would be in a wall (leans.h).
 *
 * Walking, running and turning, her own way keeps her far enough from everything. It is the falls: the game asks only whether where she stands is free, and thrown on her face her head
 * lies 90 cm before that, 30 cm deep in a wall, for as long as she lies there. In 2006 as well, but there only a blow throws her down; here she also dives and trips.
 *
 *   - Falling, lying, rolling, getting up: all of her is drawn that much further back, and in the next step she really goes there (backs()), asked as every step of hers. So
 *     nothing has to slide back when she stands, and what is behind her stops her as always.
 *   - On her feet, where a blow or a hit bends her forward: her back and her neck straighten that much, and her feet stay.
 *
 * What counts is what stops her steps and the camera, and is seen there too; how far she has to go says the picture of the room, often some cm behind it. Softly: from SPARE cm before
 * it she gives way a little already. In a scene nothing is done. */
#include "ror15/leans.h"

#include "ror15/bones.h"
#include "ror15/clash.h"
#include "ror15/figure.h"
#include "ror15/feel.h"
#include "ror15/furnish.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/tumble.h"
#include "ror15/tuned.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_i3dmesh.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <vector>

namespace ror15::leans
{
namespace
{
using namespace bones;

struct Point { int bone; V at; };               /* in the space of that bone */
const void        *s_root;
std::vector<Point> s_points;
const figure::Figure *s_her;

V through(const float *m, V p) { return { p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12], p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13], p.x * m[2] + p.y * m[6] + p.z * m[10] + m[14] }; }

/* What stands out furthest of her head, and of her shoulders. */
void learn(DogActor *she, const float *nodes)
{
    if (s_root == she->m_i3r_root)
        return;
    s_root = she->m_i3r_root;
    s_points.clear();
    s_her = figure::of(she);
    if (s_her == nullptr)
        return;
    const int count = (int)s_her->tree.parent.size();
    const auto takes = [&](const std::vector<bool> &whose, int bone, int most, float apart, float along) {
        std::vector<V> all;
        const M       &m = reinterpret_cast<const M *>(nodes)[bone];
        const R        turn = upright(m.turn());
        RosePan_I3dMeshTriangles(she->m_i3r_root, nodes, [&](const RosePan_I3dTriangle &t) {
            for (int k = 0; k < 3; k++)
            {
                const int of = t.node >= 0 ? t.node : t.bone[k];
                if (of < 0 || of >= count || !whose[(std::size_t)of])
                    continue;
                const V p = t.node >= 0 ? through(nodes + t.node * 16, { t.at[k][0], t.at[k][1], t.at[k][2] }) : V{ t.at[k][0], t.at[k][1], t.at[k][2] };
                if (const V at = back(p - m.at(), turn); at.x < along)
                    all.push_back(at);
            }
        });
        if (all.empty())
            return;
        V middle = {};
        for (const V &p : all)
            middle = middle + p * (1.0f / (float)all.size());
        const std::size_t first = s_points.size();
        for (int i = 0; i < most; i++)
        {
            const auto far = [&](const V &p) {
                float least = first == s_points.size() ? length(p - middle) : 1e9f;
                for (std::size_t k = first; k < s_points.size(); k++)
                    least = std::min(least, length(p - s_points[k].at));
                return least;
            };
            const V p = *std::max_element(all.begin(), all.end(), [&](const V &a, const V &b) { return far(a) < far(b); });
            if (s_points.size() > first && far(p) < apart)
                break;
            s_points.push_back({ bone, p });
            if (std::getenv("ROR15_LOG") != nullptr)
                std::fprintf(stderr, "ror15lean point %d of bone %d at %.1f %.1f %.1f, %zu corners\n", i, bone, p.x, p.y, p.z, all.size());
        }
    };
    std::vector<bool> head((std::size_t)count), arm[2] = { head, head };
    for (int i = 0; i < count; i++)
    {
        head[(std::size_t)i] = s_her->tree.under(i, s_her->head);
        for (int side = 0; side < 2; side++)
            arm[side][(std::size_t)i] = i == s_her->arm[side].upper;
    }
    takes(head, s_her->head, 12, 4.0f, 1e9f);
    for (int side = 0; side < 2; side++)
        takes(arm[side], s_her->arm[side].upper, 6, 4.0f, 13.0f);         /* the upper half of the arm: where her hands go is another matter */
}

bool crosses(const std::array<float, 9> &t, V from, V way, float *at, V *normal)
{
    const V     a = { t[0], t[1], t[2] }, e = V{ t[3], t[4], t[5] } - a, f = V{ t[6], t[7], t[8] } - a, p = cross(way, f);
    const float d = dot(e, p);
    if (std::fabs(d) < 1e-6f)
        return false;
    const V     s = from - a, q = cross(s, e);
    const float u = dot(s, p) / d, v = dot(way, q) / d;
    *at = dot(f, q) / d;
    if (u < 0.0f || v < 0.0f || u + v > 1.0f || *at < 0.0f || *at > 1.0f)
        return false;
    *normal = whole(cross(e, f));
    if (dot(*normal, way) > 0.0f)
        *normal = *normal * -1.0f;
    return true;
}

/* ---- what is there ---- */

TUNED float SPARE = 4.0f;                       /* cm before a wall she begins to give way */
TUNED float BEFORE = 8.0f, BEHIND = 30.0f;      /* cm: so far before and behind what stops her steps a thing that is seen belongs to it */
TUNED float BENDS = 20.0f;                      /* degrees, at most */
TUNED float COMES = 16.0f, GOES = 2.0f;         /* cm in a step */
TUNED float PUSHES = 14.0f;                     /* cm in a step that she really goes */
constexpr int   AFTER = 12;                     /* steps */
constexpr float FAR = 170.0f;                   /* nothing of her is further from where she stands */

/* The triangles round her, collected anew only now and then. */
const std::vector<std::array<float, 9>> &pictured(const float *me)
{
    static std::vector<std::array<float, 9>> s_near;
    static float s_at[3];
    static int   s_step = -1000, s_room = -1;
    const int    now = gameStep();
    if (now < s_step || now - s_step > 20 || s_room != g_gamMan.m_wrdNo || std::hypot(me[0] - s_at[0], me[2] - s_at[2]) > 25.0f || std::fabs(me[1] - s_at[1]) > 15.0f)
    {
        const float wide = FAR + 60.0f, low[3] = { me[0] - wide, me[1] - 230.0f, me[2] - wide }, high[3] = { me[0] + wide, me[1] + 30.0f, me[2] + wide };
        furnish::nearBy(low, high, &s_near);
        std::copy_n(me, 3, s_at), s_step = now, s_room = g_gamMan.m_wrdNo;
    }
    return s_near;
}

/* How far that point is in a wall, seen from where she stands, or how near before one, up to `more` cm: then it is less than 0. */
bool in(const float *me, V point, float more, float *deep, V *normal)
{
    const V from = { me[0], std::min(point.y, me[1] - 3.0f), me[2] }, there = { point.x, from.y, point.z }, way = there - from;
    const float far = length(way);
    if (far < 1.0f)
        return false;
    const V to = there + way * ((more + BEFORE) / far);
    V    met;
    bool door;
    if (!clash::wall(from, to, &met, normal, &door))
        return false;
    const float solid = -dot(there - met, *normal);
    float       least = 1e9f;
    const V     end = from + (to - from) * ((far + more + BEHIND) / (far + more + BEFORE));
    for (const auto &t : pictured(me))
    {
        float at;
        V     n;
        if (!crosses(t, from, end - from, &at, &n) || dot(n, *normal) < 0.6f)
            continue;
        const float off = dot(met - (from + (end - from) * at), *normal);              /* it is seen so far behind what stops her */
        if (off > -BEFORE && off < BEHIND)
            least = std::min(least, off);
    }
    if (least > 1e8f)
    {
        if (!door)                              /* nothing is seen there: over a low table */
            return false;
        least = 0.0f;                           /* the leaf of a door isn't in the room's picture */
    }
    *deep = solid - least;
    return *deep > -more;
}

/* Is anything near enough at all? In the open all of it costs no more than this, now and then. */
bool close(const float *me)
{
    static bool  s_close;
    static float s_at[3];
    static int   s_step = -1000;
    const int    now = gameStep();
    if (now >= s_step && now - s_step < 6 && std::hypot(me[0] - s_at[0], me[2] - s_at[2]) < 15.0f && std::fabs(me[1] - s_at[1]) < 15.0f)
        return s_close;
    s_step = now;
    std::copy_n(me, 3, s_at);
    s_close = false;
    for (int i = 0; i < 24 && !s_close; i++)
    {
        const float a = (float)(i / 2) * PI / 6.0f;
        const V     from = { me[0], me[1] - (i % 2 != 0 ? 110.0f : 20.0f), me[2] };
        V           at, n;
        bool        door;
        s_close = clash::wall(from, from + V{ std::sin(a), 0.0f, std::cos(a) } * FAR, &at, &n, &door);
    }
    return s_close;
}

/* ---- she gives way ---- */

struct Gives { int step = -1000; V much = { 0, 0, 0 }, was = { 0, 0, 0 }, at = { 0, 0, 0 }; float pushed = 0.0f; bool falls = false; } s_gives;
const Forgets s_forgets([] { s_gives = {}; });

/* She falls, lies, rolls, gets up; and the steps after it, in which that move still goes over into the next one. */
bool fallen()
{
    static int       s_fell = -1000;
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    const int        now = gameStep();
    const char *move = pc.m_actor->getMotionName(pc.m_actor->m_motion.getNo());         /* a blow that only makes her stagger is state 14 too */
    const bool  down = move != nullptr && (std::strstr(move, "dmgb_") != nullptr || std::strstr(move, "dmgf_") != nullptr || std::strstr(move, "dmg_death") != nullptr);
    if ((pc.m_state == 14 && (down || tumble::rolls())) || (pc.m_state == 3 && moves::dives()))
        s_fell = now;
    return now >= s_fell && now - s_fell <= AFTER && (now == s_fell || (pc.m_state >= 1 && pc.m_state <= 3));
}

/* So much further a bone goes when her back bends: against her head. */
struct Bend { int bone; float part; };

/* for tests */
struct Deep { float most = 0.0f; int steps = 0; std::string where = "nowhere"; };
Deep  s_head, s_shoulders;
int   s_lookedAt = -1;
float s_now[2], s_most;
} // namespace

void shape(DogActor *she)
{
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (feel().head_room == 0.0f || she == nullptr || she != pc.m_actor || she->m_mat_model == nullptr)
        return;
    static int s_room = -1;                     /* the first look at a room takes 20 ms: while it is still dark, not in her first fall there */
    if (s_room != g_gamMan.m_wrdNo)
        s_room = g_gamMan.m_wrdNo, pictured(she->m_trans);
    if (sceneRuns())
        return;
    M *nodes = reinterpret_cast<M *>(she->m_mat_model);
    learn(she, &nodes[0].v[0]);
    if (s_her == nullptr || s_points.empty())
        return;
    const int  now = gameStep();
    const bool falls = fallen();
    static const int FIGHTS[] = { 5, 6, 8, 10, 12, 13, 14 };                    /* walking and standing she never needs it; and so the story lays her down, eyes shut, without a scene */
    if (!falls && std::find(std::begin(FIGHTS), std::end(FIGHTS), (int)pc.m_state) == std::end(FIGHTS))
        return;
    const bool goesOn = now - s_gives.step == 1 || now == s_gives.step, again = now == s_gives.step;
    const float *me = she->m_trans, *world = &she->m_matrix[0][0];
    V          was = goesOn && s_gives.falls == falls ? (again ? s_gives.was : s_gives.much) : V{ 0, 0, 0 }, need = { 0, 0, 0 };
    if (!again && s_gives.pushed > 0.0f && length(was) > 0.0f)                  /* what she has really gone back is done */
    {
        const V n = whole(was);
        was = was - n * std::min(std::clamp(dot(V{ me[0], 0.0f, me[2] } - V{ s_gives.at.x, 0.0f, s_gives.at.z }, n), 0.0f, s_gives.pushed), length(was));
    }
    const Bend bends[3] = { { s_her->spine, 0.4f }, { s_her->chest, 0.35f }, { s_her->neck, 0.25f } };
    const float top = nodes[s_her->head].at().y;
    const auto lever = [&](int bone, float y) {
        float all = 0.0f;
        for (const Bend &b : bends)
            if (s_her->tree.under(bone, b.bone))
                all += b.part * std::max(nodes[b.bone].at().y - y, 0.0f);
        return all;
    };
    const float whole_ = std::max(lever(s_her->head, top), 10.0f);
    if (close(me))
        for (int round = 0; round < 3; round++)
        {
            float worst = 0.05f;
            V     more = { 0, 0, 0 };
            for (const Point &p : s_points)
            {
                const M    &m = nodes[p.bone];
                const V     at = m.at() + by(p.at, upright(m.turn()));
                const float goes = falls ? 1.0f : std::clamp(lever(p.bone, at.y) / whole_, 0.2f, 1.2f);
                float       deep;
                V           n;
                if (!in(me, through(world, at) + need * goes, SPARE, &deep, &n))
                    continue;
                const float d = deep + SPARE, gives = (round > 0 ? std::max(deep, 0.0f) : d < 2.0f * SPARE ? d * d / (4.0f * SPARE) : d - SPARE) / goes;
                if (gives > worst)
                    worst = gives, more = n * gives;
            }
            if (length(more) == 0.0f)
                break;
            need = need + more;
        }
    /* what she met may end from one step to the next, at the corner of a wall: she comes back slowly */
    const V     change = need - was;
    const float size = length(change), most = dot(change, need) > 0.0f && length(need) > length(was) ? COMES : GOES;
    const V     much = size > most ? was + change * (most / size) : need;
    s_gives = { now, much, was, { me[0], me[1], me[2] }, 0.0f, falls };
    s_most = std::max(s_most, length(much));
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (s_log && !again && (length(much) > 1.0f || length(need) > 1.0f))
        std::fprintf(stderr, "ror15gives %d %s needs %.1f %.1f gives %.1f %.1f, she at %.1f %.1f\n", now, falls ? "falls" : "stands", need.x, need.z, much.x, much.z, me[0], me[2]);
    if (length(much) < 0.02f)
        return;
    const R turn = upright(reinterpret_cast<const M *>(world)->turn());
    const V shift = back(much, turn);
    if (falls)
    {
        for (std::size_t i = 0; i < s_her->tree.parent.size(); i++)
            nodes[i].put(nodes[i].at() + shift);
        return;
    }
    const float angle = std::min(length(much) / whole_, BENDS * GRAD);
    const V     axis = whole(cross({ 0.0f, -1.0f, 0.0f }, shift));
    for (const Bend &b : bends)
        s_her->tree.moves(nodes, b.bone, nodes[b.bone].at(), around(axis, angle * b.part));
}

void backs(const MagLifePC *pc, const float *move, float *out)
{
    std::copy_n(move, 4, out);
    if (pc != &g_magSystem.m_scene.m_pc || !s_gives.falls || !fallen() || gameStep() - s_gives.step > 1 || gameStep() < s_gives.step || feel().head_room == 0.0f)
        return;
    const float l = length(s_gives.much), go = std::min(l, PUSHES);
    if (l < 0.3f)
        return;
    const V n = s_gives.much * (1.0f / l);
    const float into = std::min(move[0] * n.x + move[2] * n.z, 0.0f);           /* and what she still goes on toward it */
    s_gives.pushed = go;
    out[0] += n.x * (go - into), out[2] += n.z * (go - into);
}

void look(const DogActor *she, const float *nodes)
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (s_lookedAt == gameStep() || she == nullptr || she != pc.m_actor)
        return;
    s_lookedAt = gameStep();
    learn(const_cast<DogActor *>(she), nodes);
    s_now[0] = s_now[1] = 0.0f;
    if (s_her == nullptr || s_points.empty() || !close(she->m_trans))
        return;
    const float *me = she->m_trans;
    for (const Point &p : s_points)
    {
        const M  &m = reinterpret_cast<const M *>(nodes)[p.bone];
        float     deep;
        V         n;
        const int part = p.bone == s_her->head ? 0 : 1;
        if (in(me, through(&she->m_matrix[0][0], m.at() + by(p.at, upright(m.turn()))), 0.0f, &deep, &n))
            s_now[part] = std::max(s_now[part], deep);
    }
    const char *move = const_cast<DogActor *>(she)->getMotionName(const_cast<DogActor *>(she)->m_motion.getNo());
    for (int part = 0; part < 2; part++)
    {
        Deep &d = part == 0 ? s_head : s_shoulders;
        d.steps += s_now[part] > 1.0f;
        if (s_now[part] > d.most)
        {
            char text[160];
            std::snprintf(text, sizeof(text), "step %d %s state %d at %.0f %.0f", gameStep(), move != nullptr ? move : "?", (int)pc.m_state, me[0], me[2]);
            d.most = s_now[part], d.where = text;
        }
    }
    if (s_log && (s_now[0] > 1.0f || s_now[1] > 1.0f))
        std::fprintf(stderr, "ror15lean %d %s state %d head %.1f shoulders %.1f gives %.1f room %d at %.0f %.0f\n", gameStep(), move != nullptr ? move : "?", (int)pc.m_state, s_now[0], s_now[1],
                     length(s_gives.much), g_gamMan.m_wrdNo, me[0], me[2]);
}

void mark() { s_head = s_shoulders = {}, s_most = 0.0f; }

float now(int part) { return s_now[part]; }

void facts(std::map<std::string, std::string> *f)
{
    const auto number = [&](const char *name, float value) {
        char text[32];
        std::snprintf(text, sizeof(text), "%.2f", value);
        (*f)[name] = text;
    };
    number("head.in", s_head.most);                 /* how deep her head was in a wall, a shut door or furniture since "mark", at most, cm; in how many steps more than one; and where */
    number("head.in.steps", (float)s_head.steps);
    (*f)["head.in.where"] = s_head.where;
    number("head.in.now", s_now[0]);
    number("head.gives", s_most);                   /* so far she gave way for it, at most, cm */
    number("shoulders.in", s_shoulders.most);       /* the same for her shoulders and upper arms */
    number("shoulders.in.steps", (float)s_shoulders.steps);
    (*f)["shoulders.in.where"] = s_shoulders.where;
}
} // namespace ror15::leans
