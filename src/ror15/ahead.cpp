/* The rooms next door are made ready while she walks about (no ROM counterpart).
 *
 * What made the picture stand still at a door was not the reading but the unpacking of some fifty textures in one picture. Here each room
 * behind a door of this one is loaded in turn, its textures are unpacked a few at a time and stay on the graphics card, and the room is
 * let go again. A room she has been in, or that was made ready once, is known by its packed pictures (rosepan_draw2d.cpp) and opens at
 * once. Nothing is loaded while a door, a scene or a page is open. */
#include "ror15/ask.h"
#include "ror15/tuned.h"
#include "ror15/feel.h"
#include "ror15/ror15.h"
#include "ror15/timed.h"

#include "bed/bedpfh.h"
#include "dog/dogmodel.h"
#include "dog/dogtexinfo.h"
#include "game/gamman.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_i3dmesh.h"
#include "utl/utlmisc.h"
#include "wrd/wrdsrv.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace ror15
{
namespace
{
constexpr int    SPARE = 6 << 20;               /* what must stay free in the game's memory */
constexpr int    NAMES = 90;                    /* places that must be free in the table of textures */
constexpr int    PAUSE = 10;                     /* steps she could move, before the next room is read */
TUNED double MOST = 2.0;                    /* ms of a picture that go into unpacking */

struct Room
{
    std::string               name;
    void                     *pack = nullptr;
    std::unique_ptr<DogModel> model;
} s_room;

std::set<std::string>    s_ready;               /* for good: textures stay on the card */
std::vector<std::string> s_next;
int                      s_here = -1, s_seen = -1, s_calm;
const bool               s_log = std::getenv("ROR15_LOG") != nullptr;

double since(Uint64 then)
{
    return (double)(SDL_GetTicksNS() - then) * 1e-6;
}

void drop()
{
    if (s_room.model)
    {
        s_room.model->release(1);
        g_utlMemory.free(s_room.pack);
    }
    s_room = Room{};
}

/* The rooms behind the doors of this one. */
void lists(int here)
{
    s_next.clear();
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        if (gamOidType(node->m_data->m_oid) != 9)
            continue;
        int param[4] = {}, room[2] = { -1, -1 };
        node->m_data->getParam(0x41, param);
        g_gamMan.ctlObjParam((u_int)param[0], 0xc, room, 0);
        for (const int there : room)
            if (const WrdEntry *entry = there >= 0 && there != here ? g_wrdSrv.get(there) : nullptr; entry != nullptr && s_ready.count(entry->m_name) == 0 &&
                std::find(s_next.begin(), s_next.end(), entry->m_name) == s_next.end())
                s_next.push_back(entry->m_name);
    }
}

bool reads(const std::string &name)
{
    MagScene  &scene = g_magSystem.m_scene;
    const int  unit = scene.m_map_loader.m_index.find(name.c_str());
    int        empty = 0;
    BEDMEMINFO memory;
    g_utlMemory.getInfo(&memory);
    for (int i = 0; i < scene.m_tex_info.m_max_tex; i++)
        empty += scene.m_tex_info.m_tex_info[i].pszTexName == nullptr;
    if (unit < 0 || scene.m_map_loader.m_index.m_size[unit] <= 0 || memory.m_max_free < 2 * scene.m_map_loader.m_index.m_size[unit] + SPARE || empty < NAMES)
        return false;
    s_room.pack = scene.m_map_loader.loadByName(name.c_str());
    if (s_room.pack == nullptr)
        return false;
    s_room.model = std::make_unique<DogModel>();
    if (s_room.model->loadPack(&scene.m_tex_info, BedPfh(BedPfh(s_room.pack).getFile(0)), scene.m_sepia, 0) != 0)
    {
        s_room.model.reset();
        g_utlMemory.free(s_room.pack);
        s_room.pack = nullptr;
        return false;
    }
    s_room.name = name;
    return true;
}
} // namespace

/* The room she is in goes away, or a door opens: it needs the memory. */
void aheadStops()
{
    drop();
    s_calm = 0;
}

int roomsWaiting()
{
    return (int)s_next.size() + (s_room.model ? 1 : 0);
}

bool aheadReads()
{
    return s_room.model != nullptr;
}

/* Once a step. */
void aheadStep()
{
    const int here = g_gamMan.getWrdNo();
    if (feel().rooms_ahead == 0.0f || here < 0)
    {
        if (s_room.model)
            drop();
        s_here = -1;
        return;
    }
    if (here != s_here)
    {
        drop();
        s_here = here;
        s_calm = 0;
        s_next.clear();
    }
    s_calm = controlFrame() != s_seen && !atDoor() ? s_calm + 1 : 0;
    s_seen = controlFrame();
    if (s_calm < PAUSE)
        return;
    if (s_calm == PAUSE)
        lists(here);
    const Timed  timed("rooms next door");
    const Uint64 then = SDL_GetTicksNS();
    if (!s_room.model)
    {
        if (s_next.empty())
            return;
        const std::string name = s_next.back();
        s_next.pop_back();
        s_ready.insert(name);                   /* also when it can't: not again and again */
        if (!reads(name) && s_log)
        {
            BEDMEMINFO memory;
            g_utlMemory.getInfo(&memory);
            std::fprintf(stderr, "ror15ahead %s can't be made ready: %d kB free, %d of %d pictures\n", name.c_str(), memory.m_max_free >> 10, g_magSystem.m_scene.m_tex_info.m_num_tex, g_magSystem.m_scene.m_tex_info.m_max_tex);
        }
        return;
    }
    const DogTexInfo &all = g_magSystem.m_scene.m_tex_info;
    for (int i = 0; i < all.m_num_tex; i++)
    {
        const I3dTexEntry &e = all.m_tex_info[i];
        if (e.pszTexName == nullptr || e.pPicture == nullptr || RosePan_I3dTextureReady(e.pPicture, e.m_clut, e.m_0c, 1))
            continue;
        if (since(then) > MOST && !askHurries())        /* a test counts in steps: how busy the PC is may not decide how a door opens */
            return;
        RosePan_I3dTextureFor(e.pPicture, e.m_clut, e.m_0c, 1);
    }
    if (s_log)
        std::fprintf(stderr, "ror15ahead %s is ready, %zu to go\n", s_room.name.c_str(), s_next.size());
    drop();
}
} // namespace ror15
