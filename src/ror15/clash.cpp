/* A blow of hers that meets a wall.
 *
 * In 2006 the weapon went through it as if nothing was there, and through whoever stood behind it. Since then a wall stops what a blow does (hits.cpp), but
 * one didn't notice. Here it sounds, stands where it has met the wall, swings back a little, and for a moment she can do nothing: long with a big hammer,
 * hardly with a knife. So in a narrow hallway the narrow blow is the right one.
 *
 *   - Somebody who stands before that wall is hit first, and then nothing stops: the weapon slides down along it.
 *   - A stamp, the finishing blow and a blow the story asks for never stop. Bare hands know the walls already (brawl.cpp).
 *   - What is still behind a wall in a blow is turned round her hand until it is before it (before()).
 *
 * The walls are the ones that stop her steps and the camera, and the doors that are shut. Some of them stand where one sees nothing, over a low table: so once
 * for each blow the picture of the room is asked too. */
#include "ror15/clash.h"
#include "ror15/balance.h"
#include "ror15/blows.h"
#include "ror15/bones.h"
#include "ror15/brawl.h"
#include "ror15/cuts.h"
#include "ror15/deep.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/fights.h"
#include "ror15/furnish.h"
#include "ror15/hits.h"
#include "ror15/ror15.h"
#include "ror15/tuned.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_i3dmesh.h"
#include "utl/utlgame.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace ror15::clash
{
namespace
{
using namespace bones;

enum Made { METAL, WOOD };
struct Clash
{
    int         item;
    const char *name;
    Made        made;
    int         moment;
    float       back, loud, pitch, jolts;
    int         buzzes;
};
constexpr Clash CLASHES[] = {
#define CLASH(item, name, made, moment, back, loud, pitch, jolts, buzzes) { item, name, made, moment, back, loud, pitch, jolts, buzzes },
#define PART(name, number, text)
#include "ror15/clash.def"
#undef PART
};
#undef CLASH
#define CLASH(item, name, made, moment, back, loud, pitch, jolts, buzzes)
#define PART(name, number, text) TUNED float name = number;
#include "ror15/clash.def"
#undef PART
#undef CLASH

constexpr int KNIFE = 2, AX = 3, BLOW = 10, STAMP = 4;
constexpr int WOODEN = 1, CARPET = 10;           /* floors, as the sound of her steps has them: there the walls are of wood or papered; elsewhere stone */
const bool    s_log = std::getenv("ROR15_LOG") != nullptr;

struct Met                                      /* where a line meets a wall */
{
    V    at, normal;                            /* the normal looks to her */
    bool door;
};

int   s_goes = -1, s_moment;                    /* steps since it met the wall; how many it takes */
int   s_since = -1000, s_last = -1000;          /* the step in which the blow began, and the last one of it */
int   s_lookedAt = -1000, s_turnedAt = -1000;   /* steps: when close() has looked last, and before() */
float s_much;                                   /* 0 to 1: how far the weapon is kept out of the walls now */
bool  s_measures;
int   s_nothing;                                /* so often what was met couldn't be seen: a third time isn't asked for in the same blow */
float s_speed;
V     s_was[8];                                 /* the ends of the weapon a step ago, and the frame of the blow */
float s_wasFrame;
int   s_wasAt = -1000;
int   s_walls, s_lasted;
float s_in;
std::string s_said = "nothing";
const Forgets s_forgets([] { s_goes = -1, s_since = s_last = s_wasAt = s_lookedAt = s_turnedAt = -1000, s_much = 0.0f, s_nothing = 0; });

MagLifePC &pc_() { return g_magSystem.m_scene.m_pc; }

const Clash &held()
{
    const int item = pc_().getEquipItem();
    for (const Clash &c : CLASHES)
        if (c.item == item || c.item == 0)
            return c;
    return CLASHES[0];
}

DogActor *weapon()
{
    MagLifePC &pc = pc_();
    const int  no = pc.getEquipItemChrNo();
    if (pc.m_actor == nullptr || (pc.m_weapon_type != KNIFE && pc.m_weapon_type != AX) || no < 0 || no >= 0x80 || g_magSystem.m_scene.m_actors[no].getI3rRootPtr() == NULL)
        return nullptr;
    return &g_magSystem.m_scene.m_actors[no];
}

/* The points of a weapon that stand out furthest, eight ways: enough to know whether any of it is behind a wall. */
std::vector<V> reach(DogModel &thing)
{
    std::vector<V> ends;
    std::vector<V> all;
    const float   *nodes = (const float *)thing.m_mat_model;
    RosePan_I3dMeshTriangles(thing.m_i3r_root, nodes, [&](const RosePan_I3dTriangle &t) {
        for (int k = 0; k < 3; k++)
        {
            const float *p = t.at[k], *m = t.node >= 0 ? nodes + t.node * 16 : nullptr;
            all.push_back(m == nullptr ? V{ p[0], p[1], p[2] } : V{ p[0] * m[0] + p[1] * m[4] + p[2] * m[8] + m[12], p[0] * m[1] + p[1] * m[5] + p[2] * m[9] + m[13],
                                                                    p[0] * m[2] + p[1] * m[6] + p[2] * m[10] + m[14] });
        }
    });
    if (all.empty())
        return ends;
    V middle = {};
    for (const V &p : all)
        middle = middle + p * (1.0f / (float)all.size());
    for (int i = 0; i < 8; i++)                 /* each one as far as can be from those that are there */
    {
        const auto far = [&](const V &p) {
            float least = ends.empty() ? length(p - middle) : 1e9f;
            for (const V &e : ends)
                least = std::min(least, length(p - e));
            return least;
        };
        const V p = *std::max_element(all.begin(), all.end(), [&](const V &a, const V &b) { return far(a) < far(b); });
        if (!ends.empty() && far(p) < 5.0f)
            break;
        ends.push_back(p);
    }
    return ends;
}

const std::vector<V> &ends(DogModel &thing)
{
    static std::vector<V> s_ends;
    static const void    *s_of;
    static int            s_item;
    if (s_of != thing.m_i3r_root || s_item != g_gamMan.m_equipItem)
        s_of = thing.m_i3r_root, s_item = g_gamMan.m_equipItem, s_ends = reach(thing);
    return s_ends;
}

V through(const float (*m)[4], V p)
{
    return { p.x * m[0][0] + p.y * m[1][0] + p.z * m[2][0] + m[3][0], p.x * m[0][1] + p.y * m[1][1] + p.z * m[2][1] + m[3][1], p.x * m[0][2] + p.y * m[1][2] + p.z * m[2][2] + m[3][2] };
}

/* Her middle at the height of that place: from there to it nothing may be in the way. Both level: over the walls, at the height where they still are. */
void line(V p, V *from, V *to)
{
    const float *me = pc_().m_actor->m_trans, y = std::clamp(p.y, me[1] - HIGHEST, me[1] - 20.0f);
    *from = { me[0], y, me[2] };
    *to = { p.x, y, p.z };
}

bool meets(V from, V to, Met *met)
{
    MagScene   &scene = g_magSystem.m_scene;
    const V     way = to - from;
    const float pos[4] = { from.x, from.y, from.z, 1.0f }, dir[4] = { way.x, way.y, way.z, 1.0f };
    float       best = 1.0f;
    const auto  takes = [&](float t, const MagSceneRayHit &hit, bool door) {
        if (t < 0.0f || t >= best)
            return;
        V n = { hit.m_vec[1][0], 0.0f, hit.m_vec[1][2] };
        if (std::fabs(hit.m_vec[1][1]) > 0.7f || length(n) < 0.1f)          /* a floor, a step */
            return;
        n = whole(n);
        best = t;
        *met = { from + way * t, dot(n, way) > 0.0f ? n * -1.0f : n, door };
    };
    for (const MagSceneTenkyu &map : scene.m_tenkyu)
        if (DogModel *walls = const_cast<DogModel *>(&map.m_model[2]); map.m_id >= 0 && walls->isAlive())
        {
            MagSceneRayHit hit = {};
            takes(walls->castRay(&hit, pos, dir), hit, false);
        }
    MagSceneRayHit hit = {};
    const float    level[4] = { way.x, 0.0f, way.z, 1.0f };
    takes(scene.castWalls(&hit, pos, level), hit, true);
    return best < 1.0f;
}

/* Is anything near enough at all? In the open a blow costs nothing more than this, and only once in a few steps. */
bool close()
{
    static bool  s_close;
    static float s_at[3];
    const float *me = pc_().m_actor->m_trans;
    const int    now = gameStep();
    if (now >= s_lookedAt && now - s_lookedAt < 5 && std::hypot(me[0] - s_at[0], me[2] - s_at[2]) < 15.0f && std::fabs(me[1] - s_at[1]) < 15.0f)
        return s_close;
    s_lookedAt = now;
    std::copy_n(me, 3, s_at);
    s_close = false;
    Met met;
    for (int i = 0; i < 12 && !s_close; i++)
    {
        const float a = (float)i * PI / 6.0f;
        for (const float high : { 120.0f, 60.0f })
        {
            const V from = { me[0], me[1] - high, me[2] };
            s_close = s_close || meets(from, from + V{ std::sin(a), 0.0f, std::cos(a) } * 240.0f, &met);
        }
    }
    return s_close;
}

bool stopsNow()                                 /* a blow that a wall can stop */
{
    const MagLifePC &pc = pc_();
    return feel().wall_blows != 0.0f && pc.m_state == BLOW && pc.m_1b0 < 0 && pc.m_atk_height != STAMP && !blows::shoves() && !brawl::doing() && !balance::near() && weapon() != nullptr;
}

/* Somebody stands before this wall, and she can reach him, or this blow has hit him already: then it is his. */
bool somebody(const Met &met)
{
    const float *me = pc_().m_actor->m_trans;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || g_emyManager.testEmyHittable(emy->GetOid()) == 0)
            continue;
        if (hits::touched(emy->GetOid()).frame >= s_since)
            return true;
        float at[4] = {};
        emy->getBasePos(at);
        const V     to = { at[0] - me[0], 0.0f, at[2] - me[2] };
        const float gap = dot(V{ at[0], 0.0f, at[2] } - V{ met.at.x, 0.0f, met.at.z }, met.normal);
        if (std::fabs(at[1] - me[1]) < 80.0f && length(to) < REACHES && gap > -5.0f && gap < STANDS_BEFORE && dot(whole(to), met.normal) < -0.45f && !wallBetween(me, at))
            return true;
    }
    return false;
}

/* A door that is shut for good is a wall for the game, and where its leaf stands the picture of the room has a hole. */
bool leaf(V at)
{
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        float place[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (gamOidType(node->m_data->m_oid) != 9 || node->m_data->m_actor < 0)
            continue;
        node->m_data->getPos(place);
        if (std::hypot(place[0] - at.x, place[2] - at.z) < LEAF && std::fabs(place[1] - pc_().m_actor->m_trans[1]) < 60.0f)
            return true;
    }
    return false;
}

/* Seen there too? */
bool seen(const Met &met, V from)
{
    if (met.door)
        return true;
    const V     way = whole(met.at - from);
    const float eye[3] = { from.x, from.y, from.z }, to[3] = { way.x, way.y, way.z };
    const furnish::Hit hit = furnish::look(eye, to);
    return hit.kind != furnish::Hit::NOTHING && hit.far < length(met.at - from) + 25.0f;
}

bool stone()
{
    const MagScene &scene = g_magSystem.m_scene;
    GamSecta      **cells = pc_().getSectaCells();
    int             kind = -1;
    if (const SctLayer &floor = scene.m_8542c.m_list[0]; cells != nullptr && cells[0] != nullptr && floor.m_head && floor.m_sectors)
        kind = floor.m_sectors[cells[0]->m_sector].m_snd;
    if (kind < 0)
        kind = scene.m_854a4;
    return kind != WOODEN && kind != CARPET;
}

void sounds(const Clash &c, bool door)
{
    const bool        wood = door || !stone();
    const char *const name = c.made == METAL ? (wood ? "emy_z_drop_metal_w" : "emy_z_drop_metal_c") : wood ? "emy_z_drop_wood_w" : "emy_z_drop_wood_c";
    const int         loud = (int)std::lround(c.loud), id = cuts::plays(name, loud, loud, c.pitch);
    deep::walls(name, wood, c.loud, c.pitch);
    s_said = std::string(c.name) + (door ? " on a door" : wood ? " on wood" : " on stone");
    if (s_log)
        std::fprintf(stderr, "ror15clash %d %s: %s loud %d as %d\n", gameStep(), s_said.c_str(), name, loud, id);
}
} // namespace

bool wall(const V &from, const V &to, V *at, V *normal, bool *door)
{
    Met met;
    if (!meets(from, to, &met))
        return false;
    *at = met.at, *normal = met.normal, *door = met.door;
    return true;
}

void begins()
{
    s_goes = -1;
    s_nothing = 0;
    s_since = gameStep();
    s_wasAt = s_lookedAt = -1000;
}

void step(MagLifePC *pc)
{
    s_last = gameStep();
    if (s_goes >= 0 || s_nothing > 2 || !stopsNow() || blows::heldBack() || !close())
        return;
    float from = 0.0f, to = 0.0f;
    pc->getHitFrameRange(&from, &to);
    DogActor   &its = *weapon();
    const float frame = pc->m_actor->getMotionFrame();
    /* where it would be without a wall: what is drawn is turned away from it already */
    const std::vector<V> &points = ends(its);
    const bool            counts = frame >= from - FROM && frame <= to + UNTIL;
    static V              s_plain[8];
    float                 first = 2.0f;
    Met                   met = {}, one;
    V                     start = {};
    const V               ahead = { std::sin(pc->m_actor->m_rotate[1]), 0.0f, std::cos(pc->m_actor->m_rotate[1]) };
    const DogModel *her = pc->m_actor;          /* reckoned here: transform() would set her own place anew too, and through her eyes the picture jumped by 26 cm */
    sceVu0FMATRIX   world;
    if (its.m_attach_node < 0)
        return;
    i3dMatMul(world, const_cast<DogModel *>(her)->m_mat_model[its.m_attach_node], its.m_local_matrix);
    i3dMatMul(world, const_cast<DogModel *>(her)->m_matrix, world);
    for (size_t i = 0; i < points.size() && i < 8; i++)
    {
        s_plain[i] = through(world, points[i]);
        V a, b;
        line(s_plain[i], &a, &b);
        if (!counts || !meets(a, b, &one))
            continue;
        if (dot(one.normal, ahead) > AT_HER_BACK)       /* drawn back against the wall behind her: that stops nothing, it only slides there */
            continue;
        /* the part of this step after which it was there */
        const float deep = dot(s_plain[i] - one.at, one.normal), was = s_wasAt == gameStep() - 1 ? dot(s_was[i] - one.at, one.normal) : -1.0f;
        const float share_ = was <= 0.0f ? 0.0f : was / std::max(was - deep, 0.01f);
        if (share_ < first)
            first = share_, met = one, start = a;
    }
    const float wasFrame = s_wasAt == gameStep() - 1 ? s_wasFrame : frame;
    std::copy_n(s_plain, 8, s_was);
    s_wasFrame = frame, s_wasAt = gameStep();
    if (s_log && first <= 1.0f)
        std::fprintf(stderr, "ror15clash %d frame %.1f of %.0f to %.0f meets, somebody %d\n", gameStep(), frame, from, to, somebody(met));
    if (first > 1.0f || somebody(met))
        return;
    met.door = met.door || leaf(met.at);
    if (!seen(met, start))
    {
        if (s_log)
            std::fprintf(stderr, "ror15clash %d nothing is seen at %.0f %.0f\n", gameStep(), met.at.x, met.at.z);
        s_nothing++;
        return;
    }
    const Clash &c = held();
    s_goes = 0, s_moment = c.moment;
    s_walls++;
    s_speed = pc->m_actor->m_motion.m_speed;
    pc->m_actor->setMotionTime(std::max(wasFrame + (frame - wasFrame) * first, 0.0f) / 60.0f);
    pc->m_actor->m_motion.m_speed = 0.0f;
    sounds(c, met.door);
    wallJolts(c.jolts, c.buzzes);
    debug::tell("Jennifer: her blow meets a wall");
}

/* So near to a wall that her own hands would go into it: until it has counted she makes room for them. Added to her way, so what is behind her stops her as always. */
void room(MagLifePC *pc, float *move)
{
    if (feel().wall_blows == 0.0f || pc->m_state != BLOW || pc->m_1b0 >= 0 || pc->m_atk_height == STAMP || s_goes >= 0 || blows::shoves() || weapon() == nullptr || !close())
        return;
    float from = 0.0f, to = 0.0f;
    pc->getHitFrameRange(&from, &to);
    if (pc->m_actor->getMotionFrame() > to)
        return;
    const float *me = pc->m_actor->m_trans, turn = pc->m_actor->m_rotate[1];
    V            back = {};
    for (int i = -2; i <= 2; i++)
    {
        const float a = turn + (float)i * PI / 4.0f, far = i == -2 || i == 2 ? ASIDE : pc->m_weapon_type == KNIFE ? (pc->m_atk_combo == 2 ? LUNGES : STABS) : AHEAD;
        const V     here = { me[0], me[1] - 110.0f, me[2] };
        Met         met;
        if (!meets(here, here + V{ std::sin(a), 0.0f, std::cos(a) } * far, &met))
            continue;
        const V     lacks = met.normal * std::max(far - dot(here - met.at, met.normal), 0.0f);
        const float more = dot(lacks, met.normal) - dot(back, met.normal);
        if (more > 0.0f)                        /* the same wall seen twice is one wall */
            back = back + met.normal * more;
    }
    const float l = length(back), go = std::min(l, QUICK);
    if (l < 0.5f)
        return;
    move[0] += back.x / l * go;
    move[2] += back.z / l * go;
}

int goes(MagLifePC *pc)
{
    if (s_goes < 0)
        return 0;
    if (pc->m_state != BLOW || gameStep() - s_last > 30)
        return s_goes = -1, 0;
    s_goes++;
    s_last = gameStep();
    s_lasted = s_goes;
    /* it stands for one step, swings back, slower and slower, and comes to rest */
    const float back = s_goes <= 1 ? 0.0f : std::max(0.0f, 1.0f - (float)(s_goes - 2) / std::max((float)s_moment * 0.6f, 2.0f));
    pc->m_actor->m_motion.m_speed = -s_speed * held().back * back;
    if (s_goes < s_moment)
        return 1;
    s_goes = -1;
    pc->m_actor->m_motion.m_speed = s_speed;
    return 2;
}

void before(DogModel *thing, const DogModel *holder, float (*world)[4])
{
    static float s_had[16], s_gives[16];
    const MagLifePC &pc = pc_();
    if (holder == nullptr || holder != pc.m_actor || (feel().wall_blows == 0.0f && !s_measures))
        return;
    const int now = gameStep();
    if (now - s_last > (int)GOES_OUT + 2 || now < s_last || thing != weapon())
        return;
    if (s_turnedAt == now && std::equal(s_had, s_had + 16, &world[0][0]))
    {
        std::copy_n(s_gives, 16, &world[0][0]);
        return;
    }
    if (s_turnedAt != now)
        s_much = std::clamp((now - s_turnedAt > 1 || now < s_turnedAt ? 0.0f : s_much) + (pc.m_state == BLOW ? 1.0f / COMES_IN : -1.0f / GOES_OUT), 0.0f, 1.0f);
    s_turnedAt = now;
    std::copy_n(&world[0][0], 16, s_had);
    const int node = thing->m_attach_node;
    if (s_much > 0.0f && node >= 0 && close())
    {
        const float *hand = &holder->m_mat_model[node][0][0], here[3] = { hand[12], hand[13], hand[14] };
        const V      grip = through(holder->m_matrix, { here[0], here[1], here[2] });
        const std::vector<V> &points = ends(*thing);
        for (int turns = 0; turns < 7; turns++)
        {
            float deepest = 0.0f;
            V     p = {};
            Met   met = {}, one;
            for (const V &end : points)
            {
                const V at = through(world, end);
                V       a, b;
                line(at, &a, &b);
                b = b + whole(b - a) * SPARE;
                if (!meets(a, b, &one))
                    continue;
                if (const float deep = SPARE - dot(V{ at.x, one.at.y, at.z } - one.at, one.normal); deep > deepest)
                    deepest = deep, p = at, met = one;
            }
            if (turns == 6 || deepest < 0.5f || feel().wall_blows == 0.0f)
            {
                if (s_much >= 1.0f && pc.m_state == BLOW)
                    s_in = std::max(s_in, deepest - SPARE);
                break;
            }
            /* round her hand, along the wall, until this end of it is before the wall: the hand itself stays where it is */
            const V     out = p - grip, n = met.normal;
            const float l = length(out), room = std::max(dot(V{ grip.x, met.at.y, grip.z } - met.at, n) - SPARE, 0.0f);
            V           flat = out - n * dot(out, n);
            if (length(flat) < l * 0.15f)       /* straight at it: up */
                flat = flat + V{ 0.0f, -l * 0.3f, 0.0f };
            const float into = std::min(room / std::max(l, 1.0f), 1.0f);
            const V     goal = whole(whole(flat) * std::sqrt(std::max(1.0f - into * into, 0.0f)) - n * into), was = whole(out), axis = cross(was, goal);
            if (length(axis) < 1e-4f)
                break;
            const R turn = around(whole(axis), std::atan2(length(axis), dot(was, goal)) * s_much);
            for (int i = 0; i < 4; i++)
            {
                const V v = V{ world[i][0], world[i][1], world[i][2] } - (i == 3 ? grip : V{}), to = by(v, turn) + (i == 3 ? grip : V{});
                world[i][0] = to.x, world[i][1] = to.y, world[i][2] = to.z;
            }
        }
    }
    std::copy_n(&world[0][0], 16, s_gives);
}

float behind(float *at, float *wall, bool *door)
{
    static std::vector<V> s_ends;                                  /* its own memory: when they are looked up says a hair where they are */
    static const void    *s_of;
    static int            s_item;
    DogActor             *thing = weapon();
    const DogActor       *she = pc_().m_actor;
    if (thing == nullptr || thing->m_parent != she || thing->m_mat_model == nullptr)
        return 0.0f;
    if (s_of != thing->m_i3r_root || s_item != g_gamMan.m_equipItem)
        s_ends = reach(*thing), s_of = thing->m_i3r_root, s_item = g_gamMan.m_equipItem;
    std::vector<V> now;
    for (const V &end : s_ends)
        now.push_back(through(thing->m_matrix, end));
    const auto far = [&](const V &p) { return std::hypot(p.x - she->m_trans[0], p.z - she->m_trans[2]); };
    std::sort(now.begin(), now.end(), [&](const V &a, const V &b) { return far(a) > far(b); });
    float deepest = 0.0f;
    for (std::size_t i = 0; i < std::min<std::size_t>(now.size(), 3); i++)
    {
        V   from, to;
        Met met;
        line(now[i], &from, &to);
        if (!meets(from, to, &met))
            continue;
        if (const float deep = -dot(V{ now[i].x, met.at.y, now[i].z } - met.at, met.normal); deep > deepest && (deep < 1.0f || seen(met, from)))
        {
            deepest = deep, *door = met.door;
            at[0] = now[i].x, at[1] = now[i].y, at[2] = now[i].z;
            wall[0] = met.at.x, wall[1] = now[i].y, wall[2] = met.at.z;
        }
    }
    return deepest;
}

bool going() { return s_goes >= 0; }
bool free() { return s_goes >= s_moment - 1; }

void mark() { s_measures = true, s_walls = s_lasted = 0, s_in = 0.0f, s_said = "nothing"; }
int  walls() { return s_walls; }
float in() { return s_in; }
std::string last() { return s_said; }
int  lasted() { return s_lasted; }
} // namespace ror15::clash
