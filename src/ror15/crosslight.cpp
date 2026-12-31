/* The lamps of the room before go out and those of this one come up, for her, for what she holds and for the leaf (crosslight.h). The lamps of a room stand where they stood: seen from
 * the next room that is the same place in other numbers. */
#include "ror15/crosslight.h"

#include "ror15/feel.h"
#include "ror15/launcher.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "i3d/i3dctx.h"
#include "i3d/i3denv.h"
#include "i3d/i3dlayer.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

namespace ror15::crosslight
{
namespace
{
constexpr int   SETS = 8;
constexpr float STEPS = 24.0f;                                  /* four fifths of a second */

struct Lamps
{
    float                         ambient[3] = {};
    std::vector<I3dParallelLight> far;
    std::vector<I3dPointLight>    near;
};
struct Room
{
    Lamps set[SETS];                                            /* a figure belongs to one of these: she, the leaves and the things have different ones */
};
std::map<int, Room> s_rooms;                                    /* as each one was in its last picture */
Room                s_before, s_now;
int                 s_since = -1, s_room = -1;
unsigned            s_door;
float               s_share = 1.0f, s_warm;                     /* s_warm: the lamp of the start page, 0 to 1 */
I3dLayer           *s_layer[SETS];                              /* made when the first figure asks for it */
i3dContext         *s_ctx;                                      /* of this picture, while the light goes over */
const I3dView      *s_view;
void               *s_fog;

Lamps lampsOf(const I3dLight &light)
{
    Lamps its;
    std::copy_n(light.m_ambient, 3, its.ambient);
    its.far.assign(light.m_parallel, light.m_parallel + light.m_parallel_count);
    its.near.assign(light.m_point, light.m_point + light.m_point_count);
    return its;
}

template <class Lamp> void adds(std::vector<Lamp> &all, const std::vector<Lamp> &these, float share)
{
    for (Lamp lamp : these)
    {
        for (int i = 0; i < 3; i++)
            lamp.m_color[i] *= share;
        all.push_back(lamp);
    }
}
} // namespace

void begins(int from, const float over[3], unsigned door)
{
    const auto old = s_rooms.find(from);
    s_since = -1;
    if (old == s_rooms.end() || feel().view == VIEW_ORIGINAL)
        return;
    s_before = old->second;
    for (Lamps &set : s_before.set)
        for (I3dPointLight &lamp : set.near)
            for (int i = 0; i < 3; i++)
                lamp.m_pos[i] += over[i];
    s_since = gameStep();
    s_room = g_gamMan.getWrdNo();
    s_door = door;
}

void frame(i3dContext *ctx, I3dLight *const figures[], const I3dView *view, void *fog)
{
    const int room = g_gamMan.getWrdNo();
    s_ctx = nullptr;
    s_share = 1.0f;
    std::fill_n(s_layer, SETS, nullptr);
    if (room < 0)
        return;
    for (int i = 0; i < SETS; i++)
        s_now.set[i] = lampsOf(*figures[i]);
    const float way = s_since < 0 ? 1.0f : std::clamp((float)(gameStep() - s_since) / STEPS, 0.0f, 1.0f);
    s_warm = launcher::warmth();
    if (way >= 1.0f || room != s_room || feel().view == VIEW_ORIGINAL)
    {
        s_since = -1;
        s_rooms[room] = s_now;
        if (s_warm <= 0.0f)
            return;
    }
    else
        s_share = way * way * (3.0f - 2.0f * way);
    s_ctx = ctx;
    s_view = view;
    s_fog = fog;
}

namespace
{
/* The lamp of the start page: from beside the camera, on the side away from the words, and a little from above; so much of it as the room itself leaves her in the dark. */
void warms(I3dLightDesc *desc, std::vector<I3dParallelLight> *far)
{
    constexpr float WARM[3] = { 1.0f, 0.80f, 0.56f }, ENOUGH = 1.2f, LEAST = 0.2f, MOST = 1.0f;
    const MagScene &scene = g_magSystem.m_scene;
    const DogActor *she = scene.m_pc.m_actor;
    const float     how = std::clamp(ENOUGH - lightOnHer(), LEAST, MOST) * s_warm;
    const float     x = scene.m_camera_entity.m_trans[0] - she->m_trans[0], z = scene.m_camera_entity.m_trans[2] - she->m_trans[2], far_ = std::max(1.0f, std::hypot(x, z));
    const float     dx = x / far_, dz = z / far_;
    I3dParallelLight lamp = {};
    lamp.m_dir[0] = dx * 0.72f + dz * 0.55f, lamp.m_dir[1] = -0.42f, lamp.m_dir[2] = dz * 0.72f - dx * 0.55f;
    for (int i = 0; i < 3; i++)
    {
        lamp.m_color[i] = WARM[i] * how;
        desc->m_ambient[i] += WARM[i] * how * 0.28f;
    }
    far->insert(far->begin(), lamp);
}

I3dLayer *between(const Lamps &before, const Lamps &now)
{
    std::vector<I3dParallelLight> far;
    std::vector<I3dPointLight>    near;
    if (s_share < 1.0f)
        adds(far, before.far, 1.0f - s_share);
    adds(far, now.far, s_share);
    if (s_share < 1.0f)
        adds(near, before.near, 1.0f - s_share);
    adds(near, now.near, s_share);
    I3dLightDesc desc;
    i3dLightDescInit(&desc);
    for (int i = 0; i < 3; i++)
        desc.m_ambient[i] = s_share < 1.0f ? before.ambient[i] + (now.ambient[i] - before.ambient[i]) * s_share : now.ambient[i];
    if (s_warm > 0.0f)
        warms(&desc, &far);
    desc.m_ambient[3] = 1.0f;
    desc.m_parallel_count = std::min((int)far.size(), 8);
    desc.m_parallel = far.data();
    desc.m_point_count = std::min((int)near.size(), 16);
    desc.m_point = near.data();
    I3dLayer *layer = i3dCtxCreateLayer(s_ctx, 500.0f);
    i3dLayerSetLight(layer, i3dCtxCreateLight(s_ctx, &desc));
    i3dLayerSetView(layer, const_cast<I3dView *>(s_view));
    if (s_fog != nullptr)
        i3dLayerSetFog(layer, s_fog);
    u_long *pkt = i3dLayerBeginPacket(layer);           /* these six lines are RosePan's, by wagrenier: as MagScene::draw begins its own (src/mag/magscenerender.cpp) */
    pkt = i3dPktSetReg(pkt, SCE_GS_FBA_1, 0);
    pkt = i3dPktSetReg(pkt, SCE_GS_ALPHA_1, 0);
    pkt = i3dPktSetReg(pkt, SCE_GS_TEST_1, 0x5001d);
    pkt = i3dPktSetReg(pkt, SCE_GS_TEXA, 0x8000000000UL);
    pkt = i3dPktSetReg(pkt, SCE_GS_PABE, 0);
    i3dLayerEndPacket(layer, pkt);
    return layer;
}
} // namespace

I3dLayer *layerOf(DogActor *who, I3dLayer *own)
{
    if (s_ctx == nullptr)
        return own;
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    FCHRstat       *door = s_door != 0 ? g_gamMan.getFchr(s_door) : nullptr;
    const bool      leaf = door != nullptr && s_share < 1.0f && door->m_actor >= 0 && who == &g_magSystem.m_scene.m_actors[door->m_actor];
    const int       set = who->getLightID();
    if ((!leaf && who != she && (she == nullptr || who->m_parent != she)) || set < 0 || set >= SETS)
        return own;
    if (s_layer[set] == nullptr)
        s_layer[set] = between(s_before.set[set], s_now.set[set]);
    return s_layer[set];
}

float share()
{
    return s_share;
}
} // namespace ror15::crosslight
