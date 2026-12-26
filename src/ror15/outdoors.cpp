/* Three rooms, one yard (outdoors.h).
 *
 * All three lie in the same measure of the world. Two fences divide them: one from the garden wall to the corner of the house (z 1100), one from the garden wall to
 * the shed (x 1050). What is beyond a fence belongs to the room there, up to the sky; ground that reaches under a fence ends at it. The fences themselves are the
 * side path's. The house is each room's own: from where one stands one sees the side of it that this room has. */
#include "ror15/outdoors.h"

#include "ror15/feel.h"
#include "ror15/nextroom.h"
#include "ror15/ror15.h"
#include "ror15/twins.h"

#include "bed/bedmemory.h"
#include "dog/dogmodel.h"
#include "game/gamman.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "utl/utlmisc.h"
#include "wrd/wrdsrv.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace ror15::outdoors
{
namespace
{
constexpr int   FRONT = 168, PATH = 169, BACK = 170, HOUSE = 0;
constexpr int   ROOMS[] = { FRONT, PATH, BACK };
constexpr const char *NAMES[] = { "og_gate_f", "og_fence", "og_gate_b" };       /* only where these numbers are these places */
constexpr float FENCE_Z = 1100.0f, FENCE_X = 1050.0f;           /* where the two fences stand */
constexpr float CORNER_X = 1300.0f, SHED_Z = -1540.0f;          /* and where they meet the house */
constexpr float FACE_X = 1435.0f, FACE_Z = 1070.0f;             /* the front of the house: up to its corner, with its windows */
constexpr float CHANGES = 500.0f;                               /* so far before and behind the first fence the fog changes */
constexpr float BOARDS = 32.0f;                                 /* a fence with its posts: so far to each side */
constexpr int   SPARE = 8 << 20;                                /* what must stay free in the game's memory */

struct Other
{
    int                       room = -1;
    void                     *pack = nullptr;
    std::unique_ptr<DogModel> model;
    nextroom::Look            look;
    bool                      lit = false;
};
Other      s_others[2];
int        s_here = -1;                                         /* the room they stand beside. The game counts her in the next one already while the picture still is this one */
int        s_loads, s_wait, s_late;
float      s_cost;
I3dFog     s_fog;                                               /* one for all of it */
const bool s_log = std::getenv("ROR15_LOG") != nullptr;

bool among(int room)
{
    const WrdEntry *entry = room >= FRONT && room <= BACK ? g_wrdSrv.get(room) : nullptr;
    return entry != nullptr && std::strcmp(entry->m_name, NAMES[room - FRONT]) == 0;
}
bool on() { return feel().door_view != 0.0f && feel().door_one != 0.0f; }

void goes(Other &o)
{
    if (o.model)
    {
        o.model->release(1);
        g_utlMemory.free(o.pack);
        s_loads++;
    }
    o = Other{};
}

bool comes(Other &o, int here, int room)
{
    MagScene       &scene = g_magSystem.m_scene;
    const WrdEntry *mine = g_wrdSrv.get(here), *its = g_wrdSrv.get(room);
    const int       unit = its != nullptr ? scene.m_map_loader.m_index.find(its->m_name) : -1;
    if (mine == nullptr || unit < 0 || scene.m_map_loader.m_index.m_size[unit] <= 0)
        return false;
    BEDMEMINFO memory;
    g_utlMemory.getInfo(&memory);
    if (memory.m_max_free < scene.m_map_loader.m_index.m_size[unit] + SPARE)
        return false;
    const Uint64 since = SDL_GetTicksNS();
    o.pack = scene.m_map_loader.loadByName(its->m_name);
    if (o.pack == nullptr)
        return false;
    o.model = std::make_unique<DogModel>();
    const twins::Beside beside;
    if (o.model->loadPack(&scene.m_tex_info, BedPfh(BedPfh(o.pack).getFile(0)), scene.m_sepia, 0) != 0)
    {
        o.model.reset();
        g_utlMemory.free(o.pack);
        o.pack = nullptr;
        return false;
    }
    o.model->setupNodeFlags();
    for (int i = 0; i < 3; i++)
        o.model->m_trans[i] = its->m_ofs[i] - mine->m_ofs[i];
    o.room = room;
    o.lit = nextroom::looks(room, BedPfh(o.pack), &o.look);
    scene.m_tex_info.setTexTable(&g_magSystem.m_i3d);
    s_loads++;
    if (s_log)
        std::fprintf(stderr, "ror15outdoors %d %s beside %s, %d kB in %.1f ms, moved %.0f %.0f %.0f, light %.2f %.2f %.2f, %d kB free\n", gameStep(), its->m_name, mine->m_name,
                     scene.m_map_loader.m_index.m_size[unit] >> 10, (double)(SDL_GetTicksNS() - since) * 1e-6, (double)o.model->m_trans[0], (double)o.model->m_trans[1],
                     (double)o.model->m_trans[2], (double)o.look.ambient[0], (double)o.look.ambient[1], (double)o.look.ambient[2], memory.m_max_free >> 10);
    return true;
}

/* Those that should be there, and no other. */
void stands(int here)
{
    const bool now = on() && among(here);
    if (s_here >= 0 && (!now || s_here != here))
        leaves();
    if (!now || g_magSystem.m_scene.m_tenkyu[0].m_id < 0)       /* her own room first: whoever comes later takes the pictures that are there by their names */
        return;
    s_here = here;
    for (const int room : ROOMS)
    {
        if (room == here || !among(room) || std::any_of(std::begin(s_others), std::end(s_others), [&](const Other &o) { return o.room == room; }))
            continue;
        Other &free = s_others[s_others[0].room < 0 ? 0 : 1];
        if (!comes(free, here, room))
            s_wait = 60;
    }
}

/* In the measure of the world all three share. The front of the house stands a hand's breadth behind the line of the fence, and is the front's all the same. */
int owner(float x, float z)
{
    if (z > FENCE_Z || (z > FACE_Z && x < FACE_X))
        return FRONT;
    if (x < FENCE_X && z < SHED_Z)
        return BACK;
    return x > (z > -200.0f ? CORNER_X : FENCE_X) ? PATH : HOUSE;
}
} // namespace

void step()
{
    if (s_wait > 0)
        s_wait--;
    else if ((g_gamMan.m_flags2 & 3) == 0 && (s_here < 0 || s_here == g_gamMan.getWrdNo() || !among(g_gamMan.getWrdNo()) || ++s_late > 60))
        s_late = 0, stands(g_gamMan.getWrdNo());
}

void arrives()
{
    s_wait = 0;
    stands(g_gamMan.getWrdNo());
}

void leaves()
{
    for (Other &o : s_others)
        goes(o);
    s_here = -1;
}

bool joined(int here, int there)
{
    return among(there) && here == s_here && here == g_gamMan.getWrdNo() && std::any_of(std::begin(s_others), std::end(s_others), [&](const Other &o) { return o.room == there; });
}

void draw(i3dContext *ctx, I3dLayer *layer, const I3dView *view)
{
    if (s_here < 0)
        return;
    const Uint64 since = SDL_GetTicksNS();
    for (Other &o : s_others)
        if (o.model)
        {
            nextroom::Look look = o.look;
            look.fog = s_fog;
            I3dLayer *own = o.lit ? nextroom::layer(ctx, layer, view, look) : layer;
            o.model->m_dirty = 1;
            o.model->draw(own, nullptr, nullptr);
        }
    s_cost += ((float)((double)(SDL_GetTicksNS() - since) * 1e-6) - s_cost) * 0.05f;
}

/* Before the house the fog begins far away, beside and behind it near. In the cameras of 2006 it is that of her room, for all that is in the picture. In the views that go with
 * her it changes with the place of the camera, on its way past the gate, and not with the room. */
const I3dFog *fog(const I3dFog *its)
{
    if (s_here < 0)
        return its;
    s_fog = *its;
    const Other *front = nullptr, *back = nullptr;
    for (const Other &o : s_others)
        if (o.lit)
            (o.room == FRONT ? front : back) = &o;
    const WrdEntry *mine = g_wrdSrv.get(s_here), *first = g_wrdSrv.get(FRONT);
    if (feel().view == VIEW_ORIGINAL || back == nullptr || (s_here != FRONT && front == nullptr) || mine == nullptr || first == nullptr)
        return &s_fog;
    const float   z = g_magSystem.m_scene.m_camera_entity.m_trans[2] + (float)(mine->m_ofs[2] - first->m_ofs[2]);
    const float   way = std::clamp((z - (FENCE_Z - CHANGES)) / (2.0f * CHANGES), 0.0f, 1.0f), t = way * way * (3.0f - 2.0f * way);
    const I3dFog &far = s_here == FRONT ? *its : front->look.fog, &near = s_here == FRONT ? back->look.fog : *its;
    for (int i = 0; i < 4; i++)
    {
        s_fog.m_color[i] = near.m_color[i] + (far.m_color[i] - near.m_color[i]) * t;
        s_fog.m_param[i] = near.m_param[i] + (far.m_param[i] - near.m_param[i]) * t;
    }
    return &s_fog;
}

int side(const void *root)
{
    const int here = s_here;
    if (root == nullptr || here < 0 || s_others[0].room < 0)
        return 0;
    for (const Other &o : s_others)
        if (o.model && root == o.model->m_i3r_root)
            return o.room;
    for (const auto &map : g_magSystem.m_scene.m_tenkyu)
        for (const DogModel &model : map.m_model)
            if (root == model.m_i3r_root)
                return here;
    return 0;
}

int cut(int side, const float corner[3][3], float planes[2][4])
{
    const int       here = s_here;
    const WrdEntry *mine = g_wrdSrv.get(here), *front = g_wrdSrv.get(FRONT);
    if (mine == nullptr || front == nullptr)
        return 0;
    const float ox = (float)(mine->m_ofs[0] - front->m_ofs[0]), oz = (float)(mine->m_ofs[2] - front->m_ofs[2]);
    int         whose[3], own = 0, house = 0;
    bool        boards = true, sheds = true, fence = false;
    for (int i = 0; i < 3; i++)
    {
        const float x = corner[i][0] + ox, z = corner[i][2] + oz;
        whose[i] = owner(x, z);
        own += whose[i] == side, house += whose[i] == HOUSE;
        boards &= std::fabs(z - FENCE_Z) < BOARDS && x > CORNER_X;
        fence |= x > FACE_X + 10.0f;                            /* what ends at the corner is the last piece of the wall, with its ledges */
        sheds &= std::fabs(x - FENCE_X) < BOARDS && z < SHED_Z;
    }
    if ((boards && fence) || sheds)                                        /* a fence is there once, and it is the side path's */
        return side == PATH ? 0 : -1;
    if (own == 3 || (side == here && own + house == 3))
        return 0;
    if (own == 0)
        return -1;
    int many = 0;
    const auto foreign = [&](int room) { return whose[0] == room || whose[1] == room || whose[2] == room; };
    const auto plane = [&](float nx, float nz, float at) {
        float *p = planes[many++];
        p[0] = nx, p[1] = 0.0f, p[2] = nz, p[3] = nx * (ox) + nz * (oz) - at;
    };
    if (side == FRONT && foreign(PATH))
        plane(0.0f, 1.0f, FENCE_Z);
    if (side == PATH && foreign(FRONT))
        plane(0.0f, -1.0f, -FENCE_Z);
    if (side == PATH && foreign(BACK))
        plane(1.0f, 0.0f, FENCE_X);
    if (side == BACK && foreign(PATH))
        plane(-1.0f, 0.0f, -FENCE_X);
    return many;
}

int count()
{
    return (s_others[0].room >= 0) + (s_others[1].room >= 0);
}

int loads()
{
    return s_loads;
}

float cost()
{
    return s_cost;
}
} // namespace ror15::outdoors
