/* The room behind an open door looks as it will look when she is in it (no ROM counterpart).
 *
 * beyond.cpp draws its walls. Each room has an ambient light and a fog of its own, both lie in its file; drawn with those of the room she
 * stands in, all of its colours changed in the moment she was over the doorstep. And its doors are no part of the walls: where one stands
 * there was a black hole. doors_leafs.inc says which door stands where (tools/doors.py leaves). The scripts change light and fog: a room
 * she has been in is remembered as she left it. The same with what lies about in it: rooms_loose.inc says what stands there when a chapter
 * begins (tools/doors.py loose). What still differs, and the light on herself, goes over in half a second. */
#include "ror15/nextroom.h"
#include "ror15/feel.h"
#include "ror15/furnish.h"
#include "ror15/ror15.h"

#include "bed/bedpfh.h"
#include "dog/dogactor.h"
#include "game/gamman.h"
#include "i3d/i3dctx.h"
#include "i3d/i3denv.h"
#include "i3d/i3dlayer.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "utl/utlmisc.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ror15::nextroom
{
namespace
{
constexpr int BLENDS = 16;                      /* steps from the light of one room to that of the other */
const bool    s_log = std::getenv("ROR15_LOG") != nullptr;

struct Leaf
{
    short    chapter, room;
    unsigned oid;
    short    model, at[3];
    float    turn;
};
const Leaf LEAFS[] = {
#include "ror15/doors_leafs.inc"
    { -1, -1, 0, 0, { 0, 0, 0 }, 0.0f },
};

/* What lies and stands about in a room besides its walls: baskets, clothes, chests, what can be taken. The room's scripts set it there when she comes in. */
struct Loose
{
    short chapter, room;
    Lying is;
};
const Loose LOOSE[] = {
#include "ror15/rooms_loose.inc"
    { -1, -1, { 0, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } } },
};
constexpr int       MOST = 60;                  /* figures of the next room */
constexpr int       SPARE = 10 << 20;           /* what must stay free in the game's memory */
std::map<int, std::vector<Lying>> s_left;       /* as she left it; a room she hasn't been in: as the table has it, at the beginning of the chapter */
std::vector<Lying>  s_coming;                   /* still to be loaded, one figure a step, so that no picture waits for them */

std::map<int, Look> s_known;                    /* chapter * 1000 + room: as it was when she was there last */
Look                s_next, s_was;              /* the room behind the door; what the picture showed of this one before she was in it */
bool                s_has = false;
struct Shown
{
    int   no, model;
    float x, z;
};
std::vector<Shown>  s_leafs;                    /* its doors: figures of the scene, hidden there and drawn with the walls */
int                 s_since = BLENDS;           /* steps since she came */

struct Lamp
{
    float at[4], color[4];
};
std::vector<Lamp> s_oldPoint, s_oldDirect;      /* that lit her in the room before */

int key(int room)
{
    return g_gamMan.m_chapter * 1000 + room;
}

int hers()
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor != nullptr ? g_magSystem.m_scene.m_pc.m_actor : doorOpener();
    return she != nullptr ? std::clamp(she->getLightID(), 0, 7) : 1;
}

DogAmbientLight *ambient()
{
    DogLightPool &pool = g_magSystem.m_scene.m_light_pool;
    return pool.m_light[DOG_LIGHT_AMBIENT] != nullptr && pool.m_num[DOG_LIGHT_AMBIENT] > 0 && pool.m_set_mask[0][DOG_LIGHT_AMBIENT] != 0 ? pool.getAmbientLight(0, 0) : nullptr;
}

bool now(Look *look)
{
    const DogAmbientLight *light = ambient();
    if (light == nullptr)
        return false;
    std::copy_n(light->m_color, 3, look->ambient);
    look->fog = g_magSystem.m_scene.m_fog[0];
    return true;
}

/* Has this room a door there too? */
bool stands(float x, float z, float y)
{
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (gamOidType(node->m_data->m_oid) != 9)
            continue;
        node->m_data->getPos(at);
        if (std::hypot(at[0] - x, at[2] - z) < 70.0f && std::fabs(at[1] - y) < 120.0f)
            return true;
    }
    return false;
}

/* Still the figure that was made for it? A new chapter throws all figures away. */
bool ours(const Shown &leaf)
{
    DogActor &actor = g_magSystem.m_scene.m_actors[leaf.no];
    return actor.isAlive() && actor.getId() == leaf.model && actor.m_trans[0] == leaf.x && actor.m_trans[2] == leaf.z;
}

/* A figure of the scene that the game itself doesn't know: hidden, and drawn with the next room. */
bool sets(int model, const float *at, const float *turn, int pose = -1, float moment = 0.0f)
{
    const int no = g_magSystem.loadModel(model, -1);
    if (no < 0)
        return false;
    DogActor &actor = g_magSystem.m_scene.m_actors[no];
    std::copy_n(at, 3, actor.m_trans);
    std::copy_n(turn, 3, actor.m_rotate);
    if (const int n = pose < 0 ? -1 : actor.findMotionById(pose); n >= 0)            /* coats on a rail that were pushed aside, a lid that is open: held in that moment */
    {
        actor.resetMotion(n);
        actor.m_motion.m_frame = std::clamp(moment, 0.0f, std::max(actor.getMotionLength(pose) - 0.001f, 0.0f));       /* what has come to its end stands there: a moment before it, for at the very end the move
                                                                                                                            would begin anew, and in every step the game says so in the log */
        actor.m_motion.m_speed = 0.0f;
    }
    actor.m_dirty = 1;
    actor.setHide(1);
    s_leafs.push_back({ no, model, actor.m_trans[0], actor.m_trans[2] });
    return true;
}

float part()
{
    const float t = std::clamp((float)s_since / (float)BLENDS, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
} // namespace

std::vector<Lying> looseNow()
{
    std::vector<Lying> all;
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        const FCHRstat *thing = node->m_data;
        if (gamOidType(thing->m_oid) == 9 || thing->m_actor < 0)
            continue;
        DogActor &actor = g_magSystem.m_scene.m_actors[thing->m_actor];
        if (!actor.isAlive() || actor.isHide() || actor.getParent() != nullptr)
            continue;
        Lying l = { (short)actor.getId(), {}, {} };
        std::copy_n(actor.m_trans, 3, l.at);
        std::copy_n(actor.m_rotate, 3, l.turn);
        if (const int no = actor.m_motion.getNo(); no >= 0 && no < actor.m_max_motion)
            l.pose = actor.m_motion_data[no].m_no, l.moment = actor.m_motion.m_frame;
        all.push_back(l);
    }
    return all;
}

int sameDoor(int here, const float *at, int model, const std::function<bool(int, float *)> &moved)
{
    for (const Leaf &leaf : LEAFS)
    {
        float by[3];
        if (leaf.room < 0 || leaf.room == here || leaf.model != model || !moved(leaf.room, by))
            continue;
        if (std::hypot((float)leaf.at[0] + by[0] - at[0], (float)leaf.at[1] + by[1] - at[1], (float)leaf.at[2] + by[2] - at[2]) < 40.0f)
            return leaf.room;
    }
    return -1;
}

bool looks(int room, const BedPfh &files, Look *look)
{
    if (!now(look))
        return false;
    if (const auto found = s_known.find(key(room)); found != s_known.end())
        *look = found->second;
    else
    {
        const std::string name = files.getFileName(0);                                   /* its model's, as MagScene::load takes it */
        if (const int no = files.getFileIndex((name.substr(0, name.find('.')) + "_l.bin").c_str()); no >= 0 && files.getFileSize(no) > 0)
            std::copy_n(((const MagLightFile *)files.getFile(no))->m_ambient, 3, look->ambient);
        if (const int no = files.getFileIndex("mapparam.bbb"); no >= 0)     /* as MagScene::load reads it */
        {
            const int *mp = (const int *)files.getFile(no);
            if ((unsigned)(mp[0] - 1) < 0xffff)
                look->fog = I3dFog{ { (float)mp[1] / 255.0f, (float)mp[2] / 255.0f, (float)mp[3] / 255.0f, 0.0f },
                                     { (float)mp[4], (float)mp[5] / 100.0f, (float)mp[6], (float)mp[7] / 100.0f } };
        }
    }
    return true;
}

void comes(int room, DogModel &model, const BedPfh &files)
{
    const float *shift = model.m_trans;
    MagScene &scene = g_magSystem.m_scene;
    goes();
    if (feel().door_one == 0.0f || !looks(room, files, &s_next))
        return;
    s_has = true;
    for (const Leaf &leaf : LEAFS)
    {
        if (leaf.chapter != g_gamMan.m_chapter || leaf.room != room)
            continue;
        const float x = (float)leaf.at[0] + shift[0], z = (float)leaf.at[2] + shift[2];
        if (stands(x, z, (float)leaf.at[1] + shift[1]))                             /* the same door, seen from here */
            continue;
        const float at[3] = { x, (float)leaf.at[1] + shift[1], z }, turn[3] = { 0.0f, leaf.turn, 0.0f };
        sets(leaf.model, at, turn);
    }
    if (feel().door_things != 0.0f)
    {
        furnish::besideComes(g_gamMan.m_chapter, room, model, files);
        if (const auto left = s_left.find(key(room)); left != s_left.end())
            s_coming = left->second;
        else
            for (const Loose &l : LOOSE)
                if (l.chapter == g_gamMan.m_chapter && l.room == room)
                    s_coming.push_back(l.is);
        for (Lying &l : s_coming)
            for (int i = 0; i < 3; i++)
                l.at[i] += shift[i];
    }
    if (s_log)
        std::fprintf(stderr, "ror15next %d: light %.2f %.2f %.2f, fog %.2f %.2f %.2f from %.0f %.2f to %.0f %.2f, %zu doors, %s\n", room, s_next.ambient[0], s_next.ambient[1], s_next.ambient[2],
                     s_next.fog.m_color[0], s_next.fog.m_color[1], s_next.fog.m_color[2], s_next.fog.m_param[0], s_next.fog.m_param[1], s_next.fog.m_param[2], s_next.fog.m_param[3],
                     s_leafs.size(), s_known.count(key(room)) != 0 ? "known" : "from its file");
}

void goes()
{
    for (const Shown &leaf : s_leafs)
        if (ours(leaf))
            g_magSystem.m_scene.releaseActor((u_int)leaf.no);
    s_leafs.clear();
    s_coming.clear();
    furnish::besideGoes();
    s_has = false;
}

int figures()
{
    return (int)s_leafs.size();
}

void forgets()
{
    s_left.clear();
}

void draw(I3dLayer *layer)
{
    MagScene &scene = g_magSystem.m_scene;
    for (const Shown &leaf : s_leafs)
        if (ours(leaf))
        {
            DogActor &actor = scene.m_actors[leaf.no];
            actor.setHide(0);
            actor.draw(layer, scene.m_camera_entity.m_rotate, scene.m_camera_entity.m_trans);
            actor.setHide(1);
        }
    furnish::besideDraw(layer);
}

I3dLayer *layer(i3dContext *ctx, I3dLayer *other, const I3dView *view)
{
    return s_has ? layer(ctx, other, view, s_next) : other;
}

I3dLayer *layer(i3dContext *ctx, I3dLayer *other, const I3dView *view, const Look &look)
{
    if (g_magSystem.m_scene.m_sepia != 0)
        return other;
    I3dLightDesc desc;
    i3dLightDescInit(&desc);
    std::copy_n(look.ambient, 3, desc.m_ambient);
    desc.m_ambient[3] = 1.0f;
    I3dLayer *own = i3dCtxCreateLayer(ctx, 499.0f);              /* before everything of this room: the panes of a door are drawn over what is behind them, and nothing gets behind them later */
    i3dLayerSetLight(own, i3dCtxCreateLight(ctx, &desc));
    i3dLayerSetView(own, const_cast<I3dView *>(view));
    if (g_magSystem.m_scene.m_2aa84 != 0)
        i3dLayerSetFog(own, i3dCtxSetFog(ctx, const_cast<I3dFog *>(&look.fog)));
    u_long *pkt = i3dLayerBeginPacket(own);             /* these six lines are RosePan's, by wagrenier: as MagScene::draw begins its own (src/mag/magscenerender.cpp) */
    pkt = i3dPktSetReg(pkt, SCE_GS_FBA_1, 0);
    pkt = i3dPktSetReg(pkt, SCE_GS_ALPHA_1, 0);
    pkt = i3dPktSetReg(pkt, SCE_GS_TEST_1, 0x5001d);
    pkt = i3dPktSetReg(pkt, SCE_GS_TEXA, 0x8000000000UL);
    pkt = i3dPktSetReg(pkt, SCE_GS_PABE, 0);
    i3dLayerEndPacket(own, pkt);
    return own;
}

void step()
{
    s_since = std::min(s_since + 1, BLENDS);
    if (g_magSystem.m_scene.m_pc.m_actor != nullptr && g_gamMan.getWrdNo() >= 0 && gameStep() % 10 == 0)
        s_left[key(g_gamMan.getWrdNo())] = looseNow();
    furnish::besideStep();
    for (bool read = false; !read && !s_coming.empty() && (int)s_leafs.size() < MOST;)          /* a figure that is there already costs nothing */
    {
        const Lying l = s_coming.back();
        s_coming.pop_back();
        BEDMEMINFO memory;
        g_utlMemory.getInfo(&memory);
        read = g_magSystem.m_scene.findActorById(l.model) < 0;
        const bool came = (!read || memory.m_max_free > SPARE) && sets(l.model, l.at, l.turn, l.pose, l.moment);
        if (s_log)
            std::fprintf(stderr, "ror15loose %d: figure %x %s, %s, %d kB free, %zu to come\n", gameStep(), l.model, came ? "came" : "didn't come", read ? "read" : "there already", memory.m_max_free >> 10, s_coming.size());
    }
    if (Look look; g_magSystem.m_scene.m_pc.m_actor != nullptr && g_gamMan.getWrdNo() >= 0 && now(&look))
        s_known[key(g_gamMan.getWrdNo())] = look;
}

void leaves()
{
    DogLightPool &pool = g_magSystem.m_scene.m_light_pool;
    const int     set = hers();
    s_was = s_next;
    s_since = s_has ? 0 : BLENDS;
    s_oldPoint.clear();
    s_oldDirect.clear();
    for (int i = 0; i < 16; i++)
        if ((pool.m_set_mask[set][DOG_LIGHT_POINT] >> i & 1u) != 0)
        {
            Lamp lamp;
            std::copy_n(pool.getPointLight(i)->m_pos, 4, lamp.at);
            std::copy_n(pool.getPointLight(i)->m_color, 4, lamp.color);
            s_oldPoint.push_back(lamp);
        }
    for (int i = 0; i < 8; i++)
        if ((pool.m_set_mask[set][DOG_LIGHT_DIRECT] >> i & 1u) != 0)
        {
            Lamp lamp;
            std::copy_n(pool.getDirectLight(i)->m_dir, 4, lamp.at);
            std::copy_n(pool.getDirectLight(i)->m_color, 4, lamp.color);
            s_oldDirect.push_back(lamp);
        }
}

void arrives(const float *over)
{
    if (s_since < BLENDS)
        s_since = 0;
    for (Lamp &lamp : s_oldPoint)
        for (int i = 0; i < 3; i++)
            lamp.at[i] += over[i];
}

/* ------------------------------------------------------------------ the picture */

static struct
{
    float           ambient[4], fogWas[8];
    int             set;
    std::map<int, Lamp> point, direct;          /* the room's own lamps on her, as they are */
    std::vector<int> addedPoint, addedDirect;
} s_kept;

Light::Light()
{
    MagScene     &scene = g_magSystem.m_scene;
    DogLightPool &pool = scene.m_light_pool;
    DogAmbientLight *light = ambient();
    if (light == nullptr || feel().door_one == 0.0f || s_since >= BLENDS)
        return;
    m_on = true;
    const float u = part();
    std::copy_n(light->m_color, 4, s_kept.ambient);
    std::copy_n(scene.m_fog[0].m_color, 4, s_kept.fogWas);
    std::copy_n(scene.m_fog[0].m_param, 4, s_kept.fogWas + 4);
    for (int i = 0; i < 3; i++)
        light->m_color[i] = s_was.ambient[i] + (light->m_color[i] - s_was.ambient[i]) * u;
    for (int i = 0; i < 4; i++)
    {
        scene.m_fog[0].m_color[i] = s_was.fog.m_color[i] + (scene.m_fog[0].m_color[i] - s_was.fog.m_color[i]) * u;
        scene.m_fog[0].m_param[i] = s_was.fog.m_param[i] + (scene.m_fog[0].m_param[i] - s_was.fog.m_param[i]) * u;
    }
    /* on her: the lamps of the old room go down while those of the new one come up */
    s_kept.set = hers();
    s_kept.point.clear(), s_kept.direct.clear(), s_kept.addedPoint.clear(), s_kept.addedDirect.clear();
    for (int i = 0; i < 16; i++)
        if ((pool.m_set_mask[s_kept.set][DOG_LIGHT_POINT] >> i & 1u) != 0)
        {
            std::copy_n(pool.getPointLight(i)->m_color, 4, s_kept.point[i].color);
            for (int k = 0; k < 3; k++)
                pool.getPointLight(i)->m_color[k] *= u;
        }
    for (int i = 0; i < 8; i++)
        if ((pool.m_set_mask[s_kept.set][DOG_LIGHT_DIRECT] >> i & 1u) != 0)
        {
            std::copy_n(pool.getDirectLight(i)->m_color, 4, s_kept.direct[i].color);
            for (int k = 0; k < 3; k++)
                pool.getDirectLight(i)->m_color[k] *= u;
        }
    const auto add = [&](int type, int most, const Lamp &lamp, std::vector<int> &added) {
        for (int i = 0; i < most && i < pool.m_num[type]; i++)
            if ((pool.m_used[type] >> i & 1u) == 0)
            {
                pool.addToSet(s_kept.set, type, i);
                float *at = type == DOG_LIGHT_POINT ? pool.getPointLight(i)->m_pos : pool.getDirectLight(i)->m_dir;
                float *color = type == DOG_LIGHT_POINT ? pool.getPointLight(i)->m_color : pool.getDirectLight(i)->m_color;
                std::copy_n(lamp.at, 4, at);
                for (int k = 0; k < 3; k++)
                    color[k] = lamp.color[k] * (1.0f - u);
                color[3] = lamp.color[3];
                added.push_back(i);
                return;
            }
    };
    for (const Lamp &lamp : s_oldPoint)
        add(DOG_LIGHT_POINT, 16, lamp, s_kept.addedPoint);
    for (const Lamp &lamp : s_oldDirect)
        add(DOG_LIGHT_DIRECT, 8, lamp, s_kept.addedDirect);
}

Light::~Light()
{
    if (!m_on)
        return;
    MagScene     &scene = g_magSystem.m_scene;
    DogLightPool &pool = scene.m_light_pool;
    if (DogAmbientLight *light = ambient())
        std::copy_n(s_kept.ambient, 4, light->m_color);
    std::copy_n(s_kept.fogWas, 4, scene.m_fog[0].m_color);
    std::copy_n(s_kept.fogWas + 4, 4, scene.m_fog[0].m_param);
    for (const int i : s_kept.addedPoint)
        pool.removeLight(DOG_LIGHT_POINT, i);
    for (const int i : s_kept.addedDirect)
        pool.removeLight(DOG_LIGHT_DIRECT, i);
    for (const auto &[i, lamp] : s_kept.point)
        std::copy_n(lamp.color, 4, pool.getPointLight(i)->m_color);
    for (const auto &[i, lamp] : s_kept.direct)
        std::copy_n(lamp.color, 4, pool.getDirectLight(i)->m_color);
}
} // namespace ror15::nextroom
