/* Our own things in the rooms (furnish.h). A thing is a model of the disc, a piece cut out of one of its rooms (oldthings.cpp) or one of ours. It is drawn with the room's light, stands on the floor, and blocks with the same upright walls that the
 * scripts of 2006 put round their chests; the floor map is cut round it, so Brown and the enemies walk past.
 *
 * Nothing here runs while the switch is off or a room has no file: then the game is as before. */
#include "ror15/home.h"
#include "ror15/furnish.h"

#include "ror15/feel.h"
#include "ror15/floorcut.h"
#include "ror15/moves.h"
#include "ror15/oldthings.h"
#include "ror15/ror15.h"
#include "ror15/timed.h"
#include "ror15/yard.h"

#include "bed/bedpfh.h"
#include "dog/dogactor.h"
#include "dog/dogtexinfo.h"
#include "game/gamman.h"
#include "i3d/i3denv.h"
#include "i3d/i3dlayer.h"
#include "i3d/i3rmodel.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_i3dmesh.h"
#include "rosepan/rosepan_eventtest.h"
#include "utl/utlmath.h"
#include "utl/utlmisc.h"
#include "wrd/wrdsrv.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>

namespace ror15::furnish
{
float bright = 1.0f;

namespace
{
namespace fs = std::filesystem;
constexpr float DEGREE = 0.017453293f;
constexpr float SHE_NEEDS = 28.0f;              /* cm between a thing and the middle of somebody who walks */
constexpr float WALL = 112.0f;                  /* a wall is tested between 95 and 145 cm over the floor, whatever stands there; in a leap higher */
constexpr float FLAT = 14.0f, HANGS = 130.0f;   /* flatter than that, or higher over the floor: no hindrance */
constexpr int   SPARE = 24;                     /* names that stay free in the table of textures, for the story */

struct Model
{
    std::string                       what;
    std::vector<long long>            pack;             /* the file; the textures and the model stay in it */
    std::unique_ptr<DogModel>         model;
    std::vector<std::array<float, 9>> triangles;        /* in its own space, cm, y down */
    float                             low[3] = {}, high[3] = {};
    float                             back = 180.0f;    /* the way its back looks, degrees: to the wall */
};

struct Stands
{
    Thing                             thing;
    Model                            *model = nullptr;
    alignas(16) float                 matrix[16] = {};
    float                             low[3] = {}, high[3] = {};       /* in the room */
    std::vector<std::array<float, 2>> round;                            /* its outline from above, no dents */
    std::vector<int>                  walls;
    bool                              hides = false;                    /* a scene needs the place */
};

std::map<std::string, std::unique_ptr<Model>> s_models;
std::map<std::string, std::pair<std::unique_ptr<Model>, int>> s_resting;       /* not used any more, but a picture that is on its way may still show them; the number: until this draw */
int                                           s_draws;
std::vector<std::unique_ptr<Stands>>          s_stands;
Room                                          s_room, s_kept;           /* as it is now; as the file has it */
std::vector<Room>                             s_undo, s_redo;
std::vector<std::string>                      s_wanted;
const void                                   *s_key;                    /* the model of the room this is for */
int                                           s_chapter = -1, s_number = -1;
std::string                                   s_unit, s_folder;
fs::file_time_type                            s_time;
int                                           s_ticks;
unsigned                                      s_yard;                   /* the backyard as it was when this room was set up */
std::pair<int, std::vector<int>>              s_riders;                 /* what stands on the thing that is dragged now */
Uint64                                        s_looked;
double                                        s_cost;
struct { std::string what; float round = 0.0f; std::unique_ptr<Stands> stands; } s_show;
struct { int chapter = -1, room = -1; float shift[3] = {}; std::vector<Thing> has, coming; std::vector<Stands> all; int gone = 0; unsigned yard = 0; } s_beside;       /* ours in the room behind a door; still to be loaded */

MagScene &scene()
{
    return g_magSystem.m_scene;
}

std::string env(const char *name)
{
    const char *value = home::setting(name);
    return value != nullptr ? value : "";
}

std::string things()                            /* what is made from the disc on this PC */
{
    static const std::string s_things = env("ROR15_THINGS");
    return s_things;
}

/* ---- numbers ---- */

void times(const float *a, const float *b, float *out)
{
    float r[16];
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++)
            r[i * 4 + k] = a[i * 4] * b[k] + a[i * 4 + 1] * b[4 + k] + a[i * 4 + 2] * b[8 + k] + a[i * 4 + 3] * b[12 + k];
    std::copy_n(r, 16, out);
}

void through(const float *m, const float *p, float *out)
{
    float r[3];
    for (int k = 0; k < 3; k++)
        r[k] = p[0] * m[k] + p[1] * m[4 + k] + p[2] * m[8 + k] + m[12 + k];
    std::copy_n(r, 3, out);
}

/* The middle of its foot goes to `at`: size, lean and nod, round, and there. */
void place(Stands *s)
{
    const Thing &t = s->thing;
    const Model &m = *s->model;
    const float  a = t.turn[0] * DEGREE, b = t.turn[1] * DEGREE, c = t.turn[2] * DEGREE;
    const float  foot[16] = { t.size, 0, 0, 0, 0, t.size, 0, 0, 0, 0, t.size, 0, -(m.low[0] + m.high[0]) * 0.5f * t.size, -m.high[1] * t.size, -(m.low[2] + m.high[2]) * 0.5f * t.size, 1 };
    const float  lean[16] = { std::cos(c), std::sin(c), 0, 0, -std::sin(c), std::cos(c), 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    const float  nod[16] = { 1, 0, 0, 0, 0, std::cos(b), std::sin(b), 0, 0, -std::sin(b), std::cos(b), 0, 0, 0, 0, 1 };
    const float  turn[16] = { std::cos(a), 0, -std::sin(a), 0, 0, 1, 0, 0, std::sin(a), 0, std::cos(a), 0, t.at[0], t.at[1], t.at[2], 1 };
    times(foot, lean, s->matrix);
    times(s->matrix, nod, s->matrix);
    times(s->matrix, turn, s->matrix);
    std::fill_n(s->low, 3, 1e9f);
    std::fill_n(s->high, 3, -1e9f);
    float far[8] = { -1e9f, -1e9f, -1e9f, -1e9f, -1e9f, -1e9f, -1e9f, -1e9f }, dirs[8][2];
    for (int i = 0; i < 8; i++)
        dirs[i][0] = std::sin(a + (float)i * 0.785398f), dirs[i][1] = std::cos(a + (float)i * 0.785398f);
    const float knee = t.at[1] - 160.0f;        /* a lamp over her head doesn't widen what stands on the floor */
    for (const auto &tri : m.triangles)
        for (int v = 0; v < 3; v++)
        {
            float p[3];
            through(s->matrix, &tri[(std::size_t)v * 3], p);
            for (int k = 0; k < 3; k++)
                s->low[k] = std::min(s->low[k], p[k]), s->high[k] = std::max(s->high[k], p[k]);
            if (p[1] > knee)
                for (int i = 0; i < 8; i++)
                    far[i] = std::max(far[i], p[0] * dirs[i][0] + p[2] * dirs[i][1]);
        }
    s->round.clear();
    if (far[0] < -1e8f)
        return;
    for (int i = 0; i < 8; i++)                 /* where each side meets the next */
    {
        const int   n = (i + 1) % 8;
        const float d = dirs[i][0] * dirs[n][1] - dirs[i][1] * dirs[n][0];
        const float x = (far[i] * dirs[n][1] - far[n] * dirs[i][1]) / d, z = (far[n] * dirs[i][0] - far[i] * dirs[n][0]) / d;
        if (s->round.empty() || std::hypot(x - s->round.back()[0], z - s->round.back()[1]) > 3.0f)
            s->round.push_back({ x, z });
    }
    while (s->round.size() > 3 && std::hypot(s->round.front()[0] - s->round.back()[0], s->round.front()[1] - s->round.back()[1]) <= 3.0f)
        s->round.pop_back();
}

/* Wider by so much all round. */
std::vector<std::array<float, 2>> wider(const std::vector<std::array<float, 2>> &shape, float by)
{
    std::vector<std::array<float, 2>> out;
    const std::size_t                 n = shape.size();
    float                             twice = 0.0f;
    for (std::size_t i = 0; i < n; i++)
        twice += shape[i][0] * shape[(i + 1) % n][1] - shape[(i + 1) % n][0] * shape[i][1];
    const float side = twice > 0.0f ? 1.0f : -1.0f;
    for (std::size_t i = 0; i < n; i++)
    {
        const auto &p = shape[i], &q = shape[(i + 1) % n];
        const float dx = q[0] - p[0], dz = q[1] - p[1], far = std::max(std::hypot(dx, dz), 0.01f);
        const float nx = dz / far * side * by, nz = -dx / far * side * by;
        out.push_back({ p[0] + nx, p[1] + nz });            /* a corner becomes two: it is cut off, not pointed */
        out.push_back({ q[0] + nx, q[1] + nz });
    }
    return out;
}

bool inside(const std::vector<std::array<float, 2>> &shape, float x, float z)
{
    int side = 0;
    for (std::size_t i = 0; i < shape.size(); i++)
    {
        const auto &p = shape[i], &q = shape[(i + 1) % shape.size()];
        const float d = (q[0] - p[0]) * (z - p[1]) - (q[1] - p[1]) * (x - p[0]);
        if (d > 0.01f)
            side |= 1;
        else if (d < -0.01f)
            side |= 2;
    }
    return !shape.empty() && side != 3;
}

/* ---- models ---- */

/* A texture of ours may have the name of one the story loads, and two rooms have different pictures of one name. So the names of every room we take
 * something from get a sign of their own that no name on the disc has: the highest bit of some letters, `mark` says which. */
void ownNames(u_char *file, unsigned mark)
{
    const auto sign = [&](char *name) {
        for (unsigned i = 0; name[i] != '\0' && mark >> i != 0; i++)
            if ((mark >> i & 1) != 0)
                name[i] = (char)(name[i] | 0x80);
    };
    const BedPfh pack(file);
    if (pack.getNumFile() < 2 || std::memcmp(pack.getFile(1), "I3D_BIN", 8) != 0)
        return;
    const BedPfh pictures(pack.getFile(0));
    char        *name = const_cast<char *>(pictures.m_name);
    for (int i = 0; name != nullptr && i < pictures.getNumFile(); i++, name += std::strlen(name) + 1)
        sign(name);
    auto *const root = (I3rRoot *)pack.getFile(1);
    if (i3rRelocate(root) != I3D_OK || root->m_relocated != 1)
        return;
    std::set<char *>   all;                     /* several materials may share one */
    const I3rRootData *data = (const I3rRootData *)root->m_item.getData();
    const auto        *names = (const u_int *)i3rPtr(&data->m_tex_name);
    for (int i = 0; names != nullptr && i < data->m_num_tex; i++)
        all.insert((char *)i3rPtr(&names[i]));
    const I3rItem &materials = root->m_item.getChildren()[0];
    for (u_int m = 0; m < materials.getNumChild(); m++)
        if (materials.getChildren()[m].getNumChild() != 0)
        {
            const I3rItem &layers = materials.getChildren()[m].getChildren()[0];
            for (u_int l = 0; l < layers.getNumChild(); l++)
                if (const auto *layer = (const I3rLayerData *)layers.getChildren()[l].getData(); layer != nullptr)
                    all.insert((char *)i3rPtr(&layer->m_tex_name));
        }
    for (char *one : all)
        if (one != nullptr)
            sign(one);
}

unsigned markOf(const std::string &what)
{
    static std::map<std::string, unsigned> s_marks_of;
    const std::size_t                      cut = what.find('/');
    return s_marks_of.try_emplace(cut == what.npos ? "" : what.substr(0, cut), (unsigned)s_marks_of.size() + 1).first->second;
}

std::vector<long long> onDisk(const std::string &path)              /* a model of ours */
{
    std::vector<long long> out;
    std::ifstream          in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return out;
    const std::streamsize size = in.tellg();
    out.resize((std::size_t)(size + 7) / 8 + 8);
    in.seekg(0);
    in.read((char *)out.data() + (64 - (std::uintptr_t)out.data() % 64) % 64, size);
    return out;
}

std::string fileOf(const std::string &what)     /* "own/lamp" -> .../models/lamp.mdl */
{
    return things() + "/models/" + what.substr(what.find('/') + 1) + ".mdl";
}

int freeNames()
{
    const DogTexInfo &all = scene().m_tex_info;
    int               empty = 0;
    for (int i = 0; i < all.m_max_tex; i++)
        empty += all.m_tex_info[i].pszTexName == nullptr || *all.m_tex_info[i].pszTexName == '\0';
    return empty;
}

/* Which way its back looks: who built it left out what nobody sees, so the fewest triangles look that way. */
float backOf(const Model &m)
{
    float looks[4] = {};
    for (const auto &t : m.triangles)
    {
        const float a[3] = { t[3] - t[0], t[4] - t[1], t[5] - t[2] }, b[3] = { t[6] - t[0], t[7] - t[1], t[8] - t[2] };
        const float n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
        const float size = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (size < 0.01f)
            continue;
        const float x = n[0] / size, z = n[2] / size;
        looks[0] += z > 0.7f, looks[1] += x > 0.7f, looks[2] += z < -0.7f, looks[3] += x < -0.7f;
    }
    int best = 2;
    for (int i = 0; i < 4; i++)
        if (looks[i] < looks[best] * 0.7f)
            best = i;
    return (float)best * 90.0f;
}

Model *modelOf(const std::string &what)
{
    if (const auto it = s_models.find(what); it != s_models.end())
        return it->second.get();
    if (const auto it = s_resting.find(what); it != s_resting.end())
    {
        Model *back = (s_models[what] = std::move(it->second.first)).get();
        s_resting.erase(it);
        return back;
    }
    const Timed timed("our own thing");
    auto        made = std::make_unique<Model>();
    made->what = what;
    u_char *file = nullptr;
    std::vector<std::size_t> idle;
    if (const std::size_t slash = what.find('/'); slash != what.npos)
    {
        if (what.compare(0, slash, "own") == 0)
            made->pack = onDisk(fileOf(what));
        else
        {
            Cut cut = cutOut(what.substr(0, slash), std::atoi(what.c_str() + slash + 1));
            made->pack = std::move(cut.file);
            idle = std::move(cut.idle);
        }
        if (!made->pack.empty())
            file = packStart(made->pack);
    }
    else if (const int no = scene().m_chara_loader.m_index.find(what.c_str()); no >= 0)
    {
        const int size = scene().m_chara_loader.m_index.m_size[no];
        BEDMEMINFO memory;
        g_utlMemory.getInfo(&memory);
        if (size > 0 && memory.m_max_free > size + (2 << 20))
            if (void *disc = scene().m_chara_loader.load(no); disc != nullptr)
            {
                const BedPfh pack(disc);
                const int    all = std::max(pack.getTotalSize(), size);
                made->pack.resize((std::size_t)(all + 7) / 8 + 8);
                std::memcpy(packStart(made->pack), disc, (std::size_t)all);
                g_utlMemory.free(disc);
                file = packStart(made->pack);
            }
    }
    if (file != nullptr && std::memcmp(file, "RTPK", 4) == 0)
    {
        BedPfh pack(file);
        if (what.find('/') == what.npos)        /* a thing of the disc has its moves beside the model */
            pack = BedPfh(pack.getFile(0));
        const BedPfh pictures(pack.getFile(0));
        if (pack.getNumFile() >= 2 && std::memcmp(pack.getFile(1), "I3D_BIN", 8) == 0 && freeNames() > pictures.getNumFile() + SPARE)
        {
            ownNames((u_char *)pack.m_top, markOf(what));
            made->model = std::make_unique<DogModel>();
            if (made->model->loadPack(&scene().m_tex_info, pack, scene().m_sepia, 0) != 0 || made->model->m_mat_model == nullptr)
                made->model.reset();
            else
                for (const std::size_t at : idle)
                {
                    auto *batch = (I3rItem *)((u_char *)made->model->m_i3r_root + at);
                    batch->m_info = (batch->m_info & 0x80ffffffu) | 0x01000000u;
                }
        }
        else
            std::fprintf(stderr, "ror15furnish %s: no room for its pictures, or not a model\n", what.c_str());
    }
    if (made->model != nullptr)
    {
        const float *nodes = (const float *)made->model->m_mat_model;
        RosePan_I3dMeshTriangles(made->model->m_i3r_root, nodes, [&](const RosePan_I3dTriangle &tri) {
            std::array<float, 9> t;
            for (int v = 0; v < 3; v++)
            {
                float p[3] = { tri.at[v][0], tri.at[v][1], tri.at[v][2] };
                if (tri.node >= 0)
                    through(nodes + (std::size_t)tri.node * 16, tri.at[v], p);
                std::copy_n(p, 3, &t[(std::size_t)v * 3]);
            }
            made->triangles.push_back(t);
        });
        std::fill_n(made->low, 3, 1e9f);
        std::fill_n(made->high, 3, -1e9f);
        for (const auto &t : made->triangles)
            for (int i = 0; i < 9; i++)
                made->low[i % 3] = std::min(made->low[i % 3], t[(std::size_t)i]), made->high[i % 3] = std::max(made->high[i % 3], t[(std::size_t)i]);
        if (made->triangles.empty())
        {
            made->model->release(1);
            made->model.reset();
        }
    }
    if (made->model != nullptr)
        made->back = backOf(*made);
    if (made->model == nullptr && std::find(s_wanted.begin(), s_wanted.end(), what) == s_wanted.end())
        s_wanted.push_back(what);
    return (s_models[what] = std::move(made)).get();
}

/* The room stays: what was drawn a moment ago may still wait for the graphics card, and is let go a few pictures later. */
void restModels()
{
    s_beside.all.clear();                       /* they are made anew */
    s_beside.coming = s_beside.has;
    for (auto &[what, m] : s_models)
        if (m->model != nullptr)
            s_resting[what] = { std::move(m), s_draws + 4 };
    s_models.clear();
    s_wanted.clear();
}

void wakeOrGo(bool all)
{
    for (auto it = s_resting.begin(); it != s_resting.end();)
        if (all || s_draws >= it->second.second)
        {
            it->second.first->model->release(1);
            it = s_resting.erase(it);
        }
        else
            ++it;
}

void forgetModels()                             /* the room goes, and with it all pictures of it */
{
    restModels();
    wakeOrGo(true);
}

/* ---- standing there ---- */

Stands *standing(int id)
{
    for (const auto &s : s_stands)
        if (s->thing.id == id)
            return s.get();
    return nullptr;
}

/* The nearest floor below a place, also the top of a table that the room's walls know. */
bool floorBelow(const float *at, float *y)
{
    MagSceneRayHit hit = {};
    float          pos[4] = { at[0], at[1] - 12.0f, at[2], 1.0f }, dir[4] = { 0.0f, 900.0f, 0.0f, 1.0f };
    const float    t = scene().castRay(&hit, pos, dir, 0);
    if (t < 0.0f || t > 1.0f)
        return false;
    *y = pos[1] + t * 900.0f;
    return true;
}

float floorOf(const Stands &s)
{
    float at[3] = { (s.low[0] + s.high[0]) * 0.5f, s.high[1], (s.low[2] + s.high[2]) * 0.5f }, y;
    if (g_gamMan.m_pcPtr != nullptr)
    {
        const float p[4] = { at[0], at[1], at[2], 1.0f };
        if (const GamSecta *cell = g_gamMan.pickSectaCell(p, 0); cell != nullptr)
            return g_gamMan.getFloorY(p);
    }
    return floorBelow(at, &y) ? y : s.high[1];
}

bool stops(const Stands &s)
{
    if (s.thing.blocks != BY_SIZE)
        return s.thing.blocks == BLOCKS;
    const float floor = floorOf(s);
    return s.low[1] < floor - FLAT && s.high[1] > floor - HANGS;
}

bool sceneRunsNow()
{
    return sceneRuns() || RosePanEventTest_Loading();
}

void unblock()
{
    for (const auto &s : s_stands)
    {
        for (const int wall : s->walls)
            scene().removePrivateColli(wall);
        s->walls.clear();
    }
}

void block()
{
    unblock();
    std::vector<floorcut::Shape> shapes;
    int                          left = 0;
    for (const MagSceneVecPair &w : scene().m_vec_pair)
        left += w.m_a[1] == w.m_b[1];
    for (const auto &s : s_stands)
    {
        if (s->model == nullptr || s->model->model == nullptr || s->hides || s->round.size() < 3 || !stops(*s))
            continue;
        const float floor = floorOf(*s), top = std::min(s->low[1], floor - WALL);
        if (left < (int)s->round.size() + 40)                                   /* the scripts need some for their chests and gates */
        {
            std::fprintf(stderr, "ror15furnish too many things that block in %d %d\n", s_chapter, s_number);
            continue;
        }
        for (std::size_t i = 0; i < s->round.size(); i++, left--)
        {
            const auto &p = s->round[i], &q = s->round[(i + 1) % s->round.size()];
            const float a[4] = { p[0], floor + 4.0f, p[1], 0.0f }, b[4] = { q[0], top, q[1], 0.0f };
            s->walls.push_back(scene().addPrivateColli(a, b));
        }
        shapes.push_back({ wider(s->round, SHE_NEEDS), floor });
    }
    floorcut::cut(shapes);
}

/* Nobody stands in a thing. The nearest place with floor and without one. */
void freesPeople()
{
    if (g_gamMan.m_pcPtr == nullptr || scene().m_pc.m_actor == nullptr || sceneRunsNow())
        return;
    for (SeqNode<ACHRstat *> *node = g_gamMan.m_achrList.m_used.begin(); node != g_gamMan.m_achrList.m_used.end(); node = node->m_next)
    {
        ACHRstat *who = node->m_data;
        if (who->m_actor < 0)
            continue;
        float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        who->getPos(at);
        const auto within = [&](float x, float z, float by) {
            for (const auto &s : s_stands)
                if (!s->walls.empty() && s->high[1] > at[1] - 150.0f && s->low[1] < at[1] - 5.0f && inside(wider(s->round, by), x, z))
                    return true;
            return false;
        };
        if (!within(at[0], at[2], 6.0f))
            continue;
        bool there = false;
        for (float far = 10.0f; far < 500.0f && !there; far += 10.0f)
            for (int i = 0; i < 24 && !there; i++)
            {
                const float a = (float)i * 0.261799f;
                float       to[4] = { at[0] + std::sin(a) * far, at[1], at[2] + std::cos(a) * far, 1.0f };
                if (within(to[0], to[2], 20.0f) || g_gamMan.pickSectaCell(to, 0) == nullptr || (who == g_gamMan.m_pcPtr && freeSteps(to) < 4))
                    continue;
                to[1] = g_gamMan.getFloorY(to);
                g_gamMan.setObjPos(who->m_oid, to);
                std::fprintf(stderr, "ror15furnish %x is moved out of a thing, from %.0f %.0f to %.0f %.0f\n", who->m_oid, at[0], at[2], to[0], to[2]);
                there = true;
            }
    }
}

/* A test asks: how often did somebody stand in one of our things? */
int s_within;
void countsWithin()
{
    static int s_step;
    if (s_step == gameStep() || sceneRunsNow())
        return;
    s_step = gameStep();
    for (SeqNode<ACHRstat *> *node = g_gamMan.m_achrList.m_used.begin(); node != g_gamMan.m_achrList.m_used.end(); node = node->m_next)
    {
        float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (node->m_data->m_actor < 0)
            continue;
        node->m_data->getPos(at);
        for (const auto &s : s_stands)
            s_within += !s->walls.empty() && s->high[1] > at[1] - 150.0f && s->low[1] < at[1] - 5.0f && inside(s->round, at[0], at[2]);
    }
}

/* A scene goes its own ways: what stands where one of its people is, isn't there until it is over. */
void yieldsToScene()
{
    bool change = false;
    const bool runs = sceneRunsNow();
    for (const auto &s : s_stands)
    {
        bool hides = runs && s->hides;
        if (runs && !hides)
            for (const DogActor &a : scene().m_actors)
                if (a.isAlive() && a.m_hide == 0 && const_cast<DogActor &>(a).getParent() == nullptr && a.m_trans[1] < s->high[1] + 40.0f && a.m_trans[1] > s->low[1] - 5.0f &&
                    a.m_motion_data != nullptr && inside(wider(s->round, 12.0f), a.m_trans[0], a.m_trans[2]))
                    hides = true;
        change = change || hides != s->hides;
        s->hides = hides;
    }
    if (change)
        block();
}

std::set<int> withOurs(int chapter, int number, std::set<int> hidden)      /* what our own story has moved, on top of what the player's room file hides */
{
    hidden.merge(yard::gone(chapter, number));
    return hidden;
}

std::set<int> hiddenNow() { return withOurs(s_chapter, s_number, s_room.hidden); }

/* Everything as s_room has it. */
void apply()
{
    unblock();
    std::vector<std::unique_ptr<Stands>> now;
    std::vector<Thing>                   all = s_room.things, more = yard::things(s_chapter, s_number);
    s_yard = yard::state();
    all.insert(all.end(), more.begin(), more.end());                /* what belongs to a story of ours isn't in the room's file */
    for (const Thing &t : all)
    {
        auto s = std::make_unique<Stands>();
        s->thing = t;
        s->model = modelOf(t.what);
        if (s->model->model != nullptr)
            place(s.get());
        now.push_back(std::move(s));
    }
    s_stands = std::move(now);
    oldHides(hiddenNow());
    block();
    s_riders = {};
    s_ticks = 0;
}

bool s_oneStep;

void step()                                     /* before a change */
{
    if (s_oneStep)
        return;
    s_undo.push_back(s_room);
    if (s_undo.size() > 200)
        s_undo.erase(s_undo.begin());
    s_redo.clear();
}

std::string number(float v)
{
    char out[32];
    std::snprintf(out, sizeof(out), "%.1f", (double)v);
    std::string s = out;
    if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0)
        s.resize(s.size() - 2);
    return s == "-0" ? "0" : s;
}

std::string loads(const std::string &path)
{
    std::ifstream      in(path);
    std::ostringstream all;
    all << in.rdbuf();
    return all.str();
}

void fromFile()
{
    Room              old = s_room;
    std::error_code   ec;
    const std::string path = file();
    s_time = fs::last_write_time(path, ec);
    std::string wrong;
    if (ec)
        s_room = Room();
    else if (!read(loads(path), &wrong))
    {
        std::fprintf(stderr, "ror15furnish %s: %s\n", path.c_str(), wrong.c_str());
        s_room = old;
    }
    if (!s_room.hidden.empty())                 /* a file from elsewhere, or an older one: what the story needs is there all the same */
        for (const Piece &p : pieces())
            if (!p.why.empty() && s_room.hidden.erase(p.number) != 0)
            {
                std::erase_if(s_room.things, [&](const Thing &t) { return t.old == p.number; });
                std::fprintf(stderr, "ror15furnish %s: piece %d stays, the story needs it\n", path.c_str(), p.number);
            }
    s_kept = s_room;
}

bool present()
{
    MagSceneTenkyu &t = scene().m_tenkyu[0];
    return t.m_id >= 0 && t.m_model[0].isAlive() && g_gamMan.getWrdNo() >= 0;
}
} // namespace

/* ---- the file ---- */

void folder(const std::string &path)
{
    s_folder = path;
    s_key = nullptr;
    tick();                                     /* at once: the next order of the test already sets something down */
}

static std::string fileOf(int chapter, int number)
{
    if (s_folder.empty())
        s_folder = !env("ROR15_ROOMS").empty() ? env("ROR15_ROOMS") : env("ROR15_PROJECT") + "/mods/ror15/rooms";
    return s_folder + "/" + std::to_string(chapter) + "-" + std::to_string(number) + ".txt";
}

std::string file()
{
    return fileOf(s_chapter, s_number);
}

std::string text()
{
    std::string out = "# Chapter " + std::to_string(s_chapter) + ", room " + std::to_string(s_number) + ". Made with the Build tab of ROR. The game's things are only named here; they come from your own disc.\n";
    out += s_room.name.empty() ? "" : "name " + s_room.name + "\n";
    for (const Thing &t : s_room.things)
    {
        out += "thing " + std::to_string(t.id) + " " + t.what + " at " + number(t.at[0]) + " " + number(t.at[2]) + " high " + number(-t.at[1]) + " turned " + number(t.turn[0]);
        if (t.turn[1] != 0.0f || t.turn[2] != 0.0f)
            out += " " + number(t.turn[1]) + " " + number(t.turn[2]);
        if (t.size != 1.0f)
        {
            char s[24];
            std::snprintf(s, sizeof(s), " size %.2f", (double)t.size);
            out += s;
        }
        if (t.light != 1.0f)
        {
            char s[24];
            std::snprintf(s, sizeof(s), " light %.2f", (double)t.light);
            out += s;
        }
        out += t.blocks == BLOCKS ? " blocks" : t.blocks == PASSES ? " passes" : "";
        out += t.free ? " free" : "";
        out += t.old >= 0 ? " old " + std::to_string(t.old) : "";
        out += t.name.empty() ? "" : " called " + t.name;
        out += "\n";
    }
    for (const int piece : s_room.hidden)
        out += "gone " + std::to_string(piece) + "\n";
    return out;
}

static bool read(const std::string &all, Room *room, std::string *wrong)
{
    Room               now;
    std::istringstream lines(all);
    int                at = 0;
    for (std::string line; std::getline(lines, line);)
    {
        at++;
        std::istringstream in(line);
        std::string        word;
        if (!(in >> word) || word[0] == '#')
            continue;
        const auto bad = [&](const char *what) {
            *wrong = "line " + std::to_string(at) + ": " + what;
            return false;
        };
        if (word == "gone")
        {
            int piece;
            if (!(in >> piece) || piece < 0)
                return bad("which piece is gone?");
            now.hidden.insert(piece);
            continue;
        }
        if (word == "name")
        {
            std::getline(in, now.name);
            now.name.erase(0, now.name.find_first_not_of(' '));
            now.name.resize(std::min(now.name.size(), (std::size_t)40));
            continue;
        }
        if (word != "thing")
            return bad("only \"name\", \"thing\" and \"gone\" are known");
        Thing t;
        if (!(in >> t.id >> t.what) || t.id <= 0)
            return bad("a thing needs its number and what it is");
        while (in >> word)
        {
            bool good = true;
            if (word == "at")
                good = (bool)(in >> t.at[0] >> t.at[2]);
            else if (word == "high")
            {
                good = (bool)(in >> t.at[1]);
                t.at[1] = -t.at[1];
            }
            else if (word == "turned")
            {
                good = (bool)(in >> t.turn[0]);
                const std::streampos here = in.tellg();
                if (good && here != std::streampos(-1) && !(in >> t.turn[1] >> t.turn[2]))
                {
                    t.turn[1] = t.turn[2] = 0.0f;
                    in.clear();
                    in.seekg(here);
                }
            }
            else if (word == "size")
                good = (bool)(in >> t.size) && t.size >= 0.05f && t.size <= 20.0f;
            else if (word == "light")
                good = (bool)(in >> t.light) && t.light >= 0.0f && t.light <= 8.0f;
            else if (word == "old")
                good = (bool)(in >> t.old);
            else if (word == "blocks" || word == "passes")
                t.blocks = word == "blocks" ? BLOCKS : PASSES;
            else if (word == "free")
                t.free = true;
            else if (word == "called")
            {
                std::getline(in, t.name);
                t.name.erase(0, t.name.find_first_not_of(' '));
            }
            else
                return bad(("\"" + word + "\" isn't known here").c_str());
            if (!good)
                return bad(("the numbers after \"" + word + "\" are wrong").c_str());
        }
        for (const float v : { t.at[0], t.at[1], t.at[2], t.turn[0], t.turn[1], t.turn[2] })
            if (!std::isfinite(v) || std::fabs(v) > 100000.0f)
                return bad("a number is out of reach");
        for (const Thing &other : now.things)
            if (other.id == t.id)
                return bad("two things have the same number");
        now.next = std::max(now.next, t.id + 1);
        now.things.push_back(t);
    }
    *room = now;
    return true;
}

bool read(const std::string &all, std::string *wrong)
{
    return read(all, &s_room, wrong);
}

void saved()
{
    s_kept = s_room;
    std::error_code ec;
    s_time = fs::last_write_time(file(), ec);
}

bool keep()
{
    if (!changed())
        return true;
    std::error_code ec;
    const fs::path  path = file();
    if (s_room.empty())
    {
        char when[24];
        std::snprintf(when, sizeof(when), "%lld", (long long)std::time(nullptr));
        const fs::path before = path.parent_path() / "before" / (path.stem().string() + "-" + when + ".txt");
        fs::create_directories(before.parent_path(), ec);
        if (fs::exists(path, ec))
            fs::rename(path, before, ec);
    }
    else
    {
        fs::create_directories(path.parent_path(), ec);
        fs::path now = path;
        now += ".new";
        std::ofstream(now) << text();
        fs::rename(now, path, ec);
    }
    if (ec)
        std::fprintf(stderr, "ror15furnish %s: %s\n", path.c_str(), ec.message().c_str());
    else
        saved();
    return !ec;
}

static std::string textOf(const Room &room)
{
    const Room now = s_room;
    s_room = room;
    const std::string words = text();
    s_room = now;
    return words;
}

bool changed()
{
    return textOf(s_kept) != text();
}

/* ---- the room ---- */

int within()
{
    return s_within;
}

bool ready()
{
    return s_key != nullptr && feel().own_rooms != 0.0f;
}

const Room &room()
{
    return s_room;
}

std::string unit()
{
    return s_unit;
}

static void leaves(bool stays)
{
    s_within = 0;
    if (s_key == nullptr && s_models.empty() && stays)
        return;
    floorcut::leaves();
    unblock();
    s_stands.clear();
    s_show = {};
    stays ? restModels() : forgetModels();
    oldLeaves(stays);
    s_room = s_kept = Room();
    s_undo.clear();
    s_redo.clear();
    s_key = nullptr;
}

void leaves()
{
    leaves(false);
}

void tick()
{
    wakeOrGo(false);
    if (feel().own_rooms == 0.0f || !present())
    {
        if (s_key != nullptr)
        {
            s_room = Room();                    /* the old furniture comes back, the walls go */
            oldHides({});
            leaves(true);
        }
        return;
    }
    if (const void *now = scene().m_tenkyu[0].m_model[0].m_i3r_root; now != s_key || g_gamMan.m_chapter != s_chapter || g_gamMan.getWrdNo() != s_number)
    {
        leaves(true);
        s_key = now;
        s_chapter = g_gamMan.m_chapter;
        s_number = g_gamMan.getWrdNo();
        const WrdEntry *entry = g_wrdSrv.get(s_number);
        s_unit = entry != nullptr && entry->m_name != nullptr ? entry->m_name : "";
        oldComes();
        reachComes();
        fromFile();
        s_yard = yard::state();
        if (!s_room.empty() || !yard::things(s_chapter, s_number).empty())
            apply();
        return;
    }
    if (const Uint64 now = SDL_GetTicks(); now > s_looked + 1000)               /* somebody wrote the file: what is there now shows at once */
    {
        s_looked = now;
        std::error_code ec;
        const auto      time = fs::last_write_time(file(), ec);
        if ((ec ? fs::file_time_type() : time) != s_time && !changed())
        {
            fromFile();
            if (ec)
                s_time = fs::file_time_type();
            apply();
        }
        for (const std::string &what : std::vector<std::string>(s_wanted))      /* a model that was made meanwhile */
            if (what.compare(0, 4, "own/") == 0 && fs::exists(fileOf(what), ec))
            {
                s_models.erase(what);
                s_wanted.erase(std::find(s_wanted.begin(), s_wanted.end(), what));
                apply();
                break;
            }
    }
    if (s_yard != yard::state())
        apply();
    if (s_stands.empty())
        return;
    countsWithin();
    if (sceneRunsNow() || s_ticks % 15 == 0)
        yieldsToScene();
    if (s_ticks++ % 30 == 5)
        freesPeople();
}

/* The room as it was in 2006 for a moment: what reach.cpp compares with. */
void withoutOurs(const std::function<void()> &what)
{
    if (s_room.empty())
    {
        what();
        return;
    }
    unblock();
    oldHides({});
    what();
    oldHides(hiddenNow());
    block();
}

/* ---- changing it ---- */

int add(const std::string &what, const float *at, float round)
{
    if (!ready() || modelOf(what)->model == nullptr)
        return 0;
    step();
    Thing t;
    t.id = s_room.next++;
    t.what = what;
    std::copy_n(at, 3, t.at);
    t.turn[0] = round;
    s_room.things.push_back(t);
    apply();
    return t.id;
}

void called(const std::string &name)
{
    if (!ready() || s_room.name == name)
        return;
    step();
    s_room.name = name;
}

/* The caption is written before the room is there, so the file is asked. */
std::string nameOf(int number)
{
    if (feel().own_rooms == 0.0f)
        return "";
    if (s_key != nullptr && number == s_number && g_gamMan.m_chapter == s_chapter)
        return s_room.name;
    std::ifstream in(fileOf(g_gamMan.m_chapter, number));
    for (std::string line; std::getline(in, line);)
        if (line.compare(0, 5, "name ") == 0)
            return line.substr(5, 40);
    return "";
}

/* What it stands on: a thing (1), an old piece (2), or neither. */
static int standsOn(float x, float foot, float z, int id, int old, int *number)
{
    const float eye[3] = { x, foot - 4.0f, z }, way[3] = { 0.0f, 1.0f, 0.0f };
    const Hit   hit = look(eye, way, id, old);
    *number = hit.number;
    return hit.far > 12.0f ? 0 : hit.kind == Hit::THING ? 1 : hit.kind == Hit::OLD ? 2 : 0;
}

/* All that stands on this thing, and on what stands on it. */
static std::vector<int> riders(int id)
{
    std::vector<int> all = { id };
    for (std::size_t i = 0; i < all.size(); i++)
        for (const auto &s : s_stands)
        {
            int on = 0;
            if (s->model->model != nullptr && std::find(all.begin(), all.end(), s->thing.id) == all.end() &&
                standsOn((s->low[0] + s->high[0]) * 0.5f, s->high[1], (s->low[2] + s->high[2]) * 0.5f, s->thing.id, -1, &on) == 1 && on == all[i])
                all.push_back(s->thing.id);
        }
    all.erase(all.begin());
    return all;
}

/* From `was` to `is`, and this one with it. */
static void goesAlong(const Thing &was, const Thing &is, Thing *t)
{
    const float a = (is.turn[0] - was.turn[0]) * DEGREE, x = t->at[0] - was.at[0], z = t->at[2] - was.at[2];
    t->at[0] = is.at[0] + x * std::cos(a) + z * std::sin(a);
    t->at[1] += is.at[1] - was.at[1];
    t->at[2] = is.at[2] - x * std::sin(a) + z * std::cos(a);
    t->turn[0] = std::remainder(t->turn[0] + is.turn[0] - was.turn[0], 360.0f);
}

bool change(const Thing &thing)
{
    const auto of = [](int id) { return std::find_if(s_room.things.begin(), s_room.things.end(), [&](const Thing &t) { return t.id == id; }); };
    const auto it = of(thing.id);
    if (it == s_room.things.end())
        return false;
    shows(*it);                                 /* back to where it is, to see what stands on it */
    const std::vector<int> along = s_riders.first == thing.id ? s_riders.second : riders(thing.id);
    step();
    for (const int id : along)
        if (const auto other = of(id); other != s_room.things.end())
            goesAlong(*it, thing, &*other);
    *it = thing;
    apply();
    return true;
}

bool remove(int id)
{
    const auto it = std::find_if(s_room.things.begin(), s_room.things.end(), [&](const Thing &t) { return t.id == id; });
    if (it == s_room.things.end())
        return false;
    step();
    s_room.things.erase(it);                    /* a moved piece of 2006 is only gone now: "back" brings it to its old place */
    apply();
    return true;
}

/* This piece and the small ones that stand on it. */
static std::vector<int> oldRiders(int piece)
{
    std::vector<int> all = { piece };
    for (std::size_t i = 0; i < all.size(); i++)
        for (const Piece &p : pieces())
        {
            int on = 0;
            if (p.why.empty() && s_room.hidden.count(p.number) == 0 && std::find(all.begin(), all.end(), p.number) == all.end() &&
                standsOn((p.low[0] + p.high[0]) * 0.5f, p.high[1], (p.low[2] + p.high[2]) * 0.5f, 0, p.number, &on) == 2 && on == all[i])
                all.push_back(p.number);
        }
    return all;
}

bool hideOld(int piece, bool hide)
{
    if (!ready() || (s_room.hidden.count(piece) != 0) == hide)
        return false;
    for (const Piece &p : pieces())
        if (p.number == piece)
        {
            if (hide && !p.why.empty())
                return false;
            step();
            if (hide)
                for (const int one : oldRiders(piece))
                    s_room.hidden.insert(one);
            else
            {
                s_room.hidden.erase(piece);     /* and what was made of it isn't needed any more */
                std::erase_if(s_room.things, [&](const Thing &t) { return t.old == piece; });
            }
            apply();
            return true;
        }
    return false;
}

static Thing thingOf(const Piece &p)
{
    Thing t;
    t.id = s_room.next++;
    t.what = s_unit + "/" + std::to_string(p.number);
    t.name = p.words;
    t.old = p.number;
    t.free = true;
    t.at[0] = (p.low[0] + p.high[0]) * 0.5f;
    t.at[1] = p.high[1];
    t.at[2] = (p.low[2] + p.high[2]) * 0.5f;
    return t;
}

int moveOld(int piece)
{
    for (const Piece &p : pieces())
        if (p.number == piece && p.why.empty() && s_room.hidden.count(piece) == 0)
        {
            step();
            const int first = s_room.next;
            for (const int one : oldRiders(piece))      /* itself first */
                for (const Piece &other : pieces())
                    if (other.number == one)
                    {
                        s_room.things.push_back(thingOf(other));
                        s_room.hidden.insert(one);
                    }
            apply();
            return first;
        }
    return 0;
}

void original()
{
    if (s_room.empty())
        return;
    step();
    const int next = s_room.next;
    s_room = Room();
    s_room.next = next;
    apply();
}

bool undo()
{
    if (s_undo.empty())
        return false;
    s_redo.push_back(s_room);
    s_room = s_undo.back();
    s_undo.pop_back();
    apply();
    return true;
}

bool redo()
{
    if (s_redo.empty())
        return false;
    s_undo.push_back(s_room);
    s_room = s_redo.back();
    s_redo.pop_back();
    apply();
    return true;
}

void takeBack()
{
    if (undo())
        s_redo.pop_back();
}

/* Until it is let go: what the mouse does in one go is one step back. */
void oneStep(bool on)
{
    if (on && !s_oneStep)
        step();
    else if (!on && s_oneStep && !s_undo.empty() && textOf(s_undo.back()) == text())
        s_undo.pop_back();                      /* nothing came of it */
    s_oneStep = on;
}

bool canUndo()
{
    return !s_undo.empty();
}

bool canRedo()
{
    return !s_redo.empty();
}

void shows(const Thing &thing)
{
    Stands *s = standing(thing.id);
    if (s == nullptr || s->model->model == nullptr)
        return;
    if (s_riders.first != thing.id)
        s_riders = { thing.id, riders(thing.id) };
    for (const int id : s_riders.second)
        if (Stands *other = standing(id); other != nullptr)
        {
            goesAlong(s->thing, thing, &other->thing);
            place(other);
        }
    s->thing = thing;
    place(s);
}

bool stops(int id)
{
    const Stands *s = standing(id);
    return s != nullptr && s->model->model != nullptr && stops(*s);
}

bool hangs(int id)
{
    const Stands *s = standing(id);
    if (s == nullptr || s->model->model == nullptr)
        return false;
    const float *a = s->model->low, *b = s->model->high;
    return std::min(b[0] - a[0], b[2] - a[2]) * s->thing.size < 25.0f && (b[1] - a[1]) * s->thing.size < 150.0f;
}

float backTo(int id, float round)
{
    const Stands *s = standing(id);
    return std::remainder(round - (s != nullptr && s->model != nullptr ? s->model->back : 180.0f), 360.0f);
}

Thing settled(const Thing &thing, const float *normal)
{
    Thing         t = thing;
    const Stands *s = standing(thing.id);
    if (s == nullptr || s->model->model == nullptr)
        return t;
    Stands try_it;
    try_it.model = s->model;
    const float back = s->model->back;
    float       y;
    if (normal != nullptr && std::fabs(normal[1]) < 0.5f)                       /* onto a wall: its back there, at the height of the mouse */
        t.turn[0] = std::atan2(-normal[0], -normal[2]) / DEGREE - back;
    else
    {
        if (floorBelow(t.at, &y) && y > t.at[1] - 13.0f && y < t.at[1] + 400.0f && normal == nullptr)
            t.at[1] = y;
        /* the nearest wall beside it, within half a metre of its edge */
        float least = 1e9f, facing = 0.0f;
        try_it.thing = t;
        place(&try_it);
        const float reach = 0.5f * std::max(try_it.high[0] - try_it.low[0], try_it.high[2] - try_it.low[2]) + 45.0f;
        for (int i = 0; i < 16; i++)
        {
            const float a = (float)i * 0.392699f;
            Hit         hit;
            const float eye[3] = { t.at[0], t.at[1] - 60.0f, t.at[2] }, way[3] = { std::sin(a), 0.0f, std::cos(a) };
            hit = look(eye, way, t.id);
            if (hit.kind != Hit::ROOM || hit.far > reach || std::fabs(hit.normal[1]) > 0.3f)
                continue;
            const float straight = -(hit.normal[0] * way[0] + hit.normal[2] * way[2]);
            if (straight < 0.9f || hit.far * straight >= least)
                continue;
            least = hit.far * straight;
            facing = std::atan2(-hit.normal[0], -hit.normal[2]);
        }
        if (least < 1e8f)
        {
            t.turn[0] = facing / DEGREE - back;
            try_it.thing = t;
            place(&try_it);
            float deep = 0.0f;                  /* how far its back sticks out from its middle */
            for (const auto &p : try_it.round)
                deep = std::max(deep, (p[0] - t.at[0]) * std::sin(facing) + (p[1] - t.at[2]) * std::cos(facing));
            t.at[0] += std::sin(facing) * (least - deep - 1.0f);
            t.at[2] += std::cos(facing) * (least - deep - 1.0f);
        }
    }
    t.turn[0] = std::remainder(t.turn[0], 360.0f);
    return t;
}

/* ---- looking ---- */

static bool crosses(const float *a, const float *b, const float *c, const float *eye, const float *way, float *far)
{
    float e[3], f[3], p[3], s[3], q[3];
    for (int k = 0; k < 3; k++)
        e[k] = b[k] - a[k], f[k] = c[k] - a[k], s[k] = eye[k] - a[k];
    p[0] = way[1] * f[2] - way[2] * f[1], p[1] = way[2] * f[0] - way[0] * f[2], p[2] = way[0] * f[1] - way[1] * f[0];
    const float d = e[0] * p[0] + e[1] * p[1] + e[2] * p[2];
    if (std::fabs(d) < 1e-7f)
        return false;
    const float u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) / d;
    if (u < 0.0f || u > 1.0f)
        return false;
    q[0] = s[1] * e[2] - s[2] * e[1], q[1] = s[2] * e[0] - s[0] * e[2], q[2] = s[0] * e[1] - s[1] * e[0];
    const float v = (way[0] * q[0] + way[1] * q[1] + way[2] * q[2]) / d;
    if (v < 0.0f || u + v > 1.0f)
        return false;
    *far = (f[0] * q[0] + f[1] * q[1] + f[2] * q[2]) / d;
    return *far > 0.5f;
}

bool inBox(const float *t, const float *low, const float *high)
{
    for (int k = 0; k < 3; k++)
        if (std::min({ t[k], t[k + 3], t[k + 6] }) > high[k] || std::max({ t[k], t[k + 3], t[k + 6] }) < low[k])
            return false;
    return true;
}

void meets(const float *a, const float *b, const float *c, const float *eye, const float *way, Hit::Kind kind, int number, Hit *hit)
{
    float far;
    if (!crosses(a, b, c, eye, way, &far) || (hit->kind != Hit::NOTHING && far >= hit->far))
        return;
    hit->kind = kind;
    hit->number = number;
    hit->far = far;
    for (int k = 0; k < 3; k++)
        hit->at[k] = eye[k] + way[k] * far;
    float n[3], e[3], f[3];
    for (int k = 0; k < 3; k++)
        e[k] = b[k] - a[k], f[k] = c[k] - a[k];
    n[0] = e[1] * f[2] - e[2] * f[1], n[1] = e[2] * f[0] - e[0] * f[2], n[2] = e[0] * f[1] - e[1] * f[0];
    const float size = std::max(std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), 1e-6f), side = n[0] * way[0] + n[1] * way[1] + n[2] * way[2] > 0.0f ? -1.0f : 1.0f;
    for (int k = 0; k < 3; k++)
        hit->normal[k] = n[k] / size * side;
}

void nearBy(const float *low, const float *high, std::vector<std::array<float, 9>> *out)
{
    out->clear();
    oldNear(low, high, out);
    for (const auto &s : s_stands)
    {
        if (s->model->model == nullptr || s->hides || s->low[0] > high[0] || s->high[0] < low[0] || s->low[1] > high[1] || s->high[1] < low[1] || s->low[2] > high[2] || s->high[2] < low[2])
            continue;
        for (const auto &t : s->model->triangles)
        {
            std::array<float, 9> p;
            for (int v = 0; v < 3; v++)
                through(s->matrix, &t[(std::size_t)v * 3], &p[(std::size_t)v * 3]);
            if (inBox(p.data(), low, high))
                out->push_back(p);
        }
    }
}

Hit look(const float *eye, const float *way, int without, int withoutOld)
{
    Hit hit;
    oldLook(eye, way, &hit, withoutOld);
    for (const auto &s : s_stands)
    {
        if (s->thing.id == without || s->model->model == nullptr || s->hides)
            continue;
        const float middle[3] = { (s->low[0] + s->high[0]) * 0.5f, (s->low[1] + s->high[1]) * 0.5f, (s->low[2] + s->high[2]) * 0.5f };
        const float radius = 0.5f * std::hypot(s->high[0] - s->low[0], s->high[1] - s->low[1], s->high[2] - s->low[2]);
        const float along = (middle[0] - eye[0]) * way[0] + (middle[1] - eye[1]) * way[1] + (middle[2] - eye[2]) * way[2];
        if (std::hypot(eye[0] + way[0] * along - middle[0], eye[1] + way[1] * along - middle[1], eye[2] + way[2] * along - middle[2]) > radius)
            continue;
        for (const auto &t : s->model->triangles)
        {
            float p[3][3];
            for (int v = 0; v < 3; v++)
                through(s->matrix, &t[(std::size_t)v * 3], p[v]);
            meets(p[0], p[1], p[2], eye, way, Hit::THING, s->thing.id, &hit);
        }
    }
    return hit;
}

Outline outline(int id)
{
    Outline       out;
    const Stands *s = standing(id);
    if (s == nullptr || s->model->model == nullptr)
        return out;
    const Model &m = *s->model;
    for (int i = 0; i < 8; i++)
    {
        const float p[3] = { (i & 1) != ((i >> 1) & 1) ? m.high[0] : m.low[0], i < 4 ? m.high[1] : m.low[1], (i & 2) != 0 ? m.high[2] : m.low[2] };
        through(s->matrix, p, out.corners[(std::size_t)i].data());
    }
    out.there = true;
    return out;
}

Outline outlineOld(int piece)
{
    Outline out;
    for (const Piece &p : pieces())
        if (p.number == piece)
        {
            for (int i = 0; i < 8; i++)
                out.corners[(std::size_t)i] = { (i & 1) != ((i >> 1) & 1) ? p.high[0] : p.low[0], i < 4 ? p.high[1] : p.low[1], (i & 2) != 0 ? p.high[2] : p.low[2] };
            out.there = true;
        }
    return out;
}

bool missing(int id)
{
    const Stands *s = standing(id);
    return s != nullptr && s->model->model == nullptr;
}

const std::vector<std::string> &wanted()
{
    return s_wanted;
}

int triangles()
{
    int all = 0;
    for (const auto &s : s_stands)
        all += (int)s->model->triangles.size();
    return all;
}

double cost()
{
    return s_cost;
}

/* ---- the picture ---- */

/* A piece of a room has its light painted on and gets what the walls get; a model of the disc is lit like the people. */
static I3dLayer *layerOf(I3dLayer **stages, const Stands &s)
{
    const DogActor *she = scene().m_pc.m_actor;
    const int       light = she != nullptr ? she->getLightID() : 0;
    const bool      piece = s.thing.what.find('/') != std::string::npos && s.thing.what.compare(0, 4, "own/") != 0;
    return stages[!piece && light >= 0 && light < 8 ? light : 0];
}

static void drawOne(I3dLayer *layer, const Stands &s)
{
    alignas(16) float world[16];
    std::copy_n(s.matrix, 16, world);
    if (s.thing.id >= yard::FIRST_THING)
        yard::moves(s.thing.id, world);
    if (world[13] > s.matrix[13] + 3000.0f)                     /* put out of sight: a footprint that isn't there, a thing still in her hand */
        return;
    bright = s.thing.light;
    utlDrawI3r(layer, s.model->model->m_i3r_root, s.model->model->m_mat_model, (sceVu0FVECTOR *)world, NULL);
    bright = 1.0f;
}

bool alone(I3dLayer **stages)
{
    if (s_show.stands == nullptr)
        return false;
    I3dLightDesc light;                         /* even, so that it can be seen in the darkest room */
    i3dLightDescInit(&light);
    for (float &v : light.m_ambient)
        v = 1.0f;
    i3dLayerSetLight(stages[0], i3dCtxCreateLight(stages[0]->m_ctx, &light));
    i3dLayerSetFog(stages[0], nullptr);
    if (s_show.stands->model->model != nullptr)
        drawOne(stages[0], *s_show.stands);
    return true;
}

void draw(I3dLayer **stages)
{
    s_draws++;
    if (s_stands.empty())
        return;
    const Uint64 then = SDL_GetTicksNS();
    for (const auto &s : s_stands)
    {
        if (s->model->model == nullptr || s->hides || (s->thing.views && !moves::viewTurns()))
            continue;
        drawOne(layerOf(stages, *s), *s);
    }
    s_cost = s_cost * 0.95 + (double)(SDL_GetTicksNS() - then) * 1e-6 * 0.05;
}

/* Our things of the room behind a door. */
void besideComes(int chapter, int number, DogModel &model, const BedPfh &files)
{
    besideGoes();
    if (feel().own_rooms == 0.0f)
        return;
    Room        room;
    std::string wrong;
    if (!read(loads(fileOf(chapter, number)), &room, &wrong))
        return;
    s_beside.chapter = chapter;
    s_beside.room = number;
    std::copy_n(model.m_trans, 3, s_beside.shift);
    const std::vector<Thing> more = yard::things(chapter, number, true);
    s_beside.has = room.things;
    s_beside.has.insert(s_beside.has.end(), more.begin(), more.end());
    s_beside.coming = s_beside.has;
    s_beside.yard = yard::state();
    s_beside.gone = oldHidesNext(model, files, withOurs(chapter, number, room.hidden));
}

/* One a step, so that no picture waits for all of them. */
void besideStep()
{
    if (s_beside.room >= 0 && s_beside.yard != yard::state())   /* the switch, or something she has done: what belongs to our own story comes and goes there as well */
    {
        const auto ours = [](const Thing &t) { return t.id >= yard::FIRST_THING; };
        s_beside.yard = yard::state();
        std::erase_if(s_beside.all, [&](const Stands &s) { return ours(s.thing); });
        std::erase_if(s_beside.has, ours);
        std::erase_if(s_beside.coming, ours);
        for (const Thing &t : yard::things(s_beside.chapter, s_beside.room, true))
            s_beside.has.push_back(t), s_beside.coming.push_back(t);
    }
    if (s_beside.coming.empty())
        return;
    Stands s;
    s.thing = s_beside.coming.front();
    s_beside.coming.erase(s_beside.coming.begin());
    for (int i = 0; i < 3; i++)
        s.thing.at[i] += s_beside.shift[i];
    s.model = modelOf(s.thing.what);
    if (s.model->model == nullptr)
        return;
    place(&s);
    s_beside.all.push_back(s);
}

void besideGoes()
{
    s_beside = {};
    oldNextGoes();
}

int beside()
{
    return (int)s_beside.all.size();
}

int besideGone()
{
    return s_beside.gone;
}

void besideDraw(I3dLayer *layer)
{
    for (const Stands &s : s_beside.all)
        drawOne(layer, s);
}

void showcase(const std::string &what, float round)
{
    s_show = {};
    if (what.empty() || !present())
        return;
    s_show.what = what;
    s_show.stands = std::make_unique<Stands>();
    s_show.stands->model = modelOf(what);
        s_show.stands->thing.turn[0] = round;
    if (s_show.stands->model->model != nullptr)
        place(s_show.stands.get());
}

Outline shown()
{
    Outline out;
    if (s_show.stands == nullptr)
        return out;
    const Model &m = *s_show.stands->model;
    for (int i = 0; i < 8; i++)
        out.corners[(std::size_t)i] = { (i & 1) != 0 ? m.high[0] : m.low[0], i < 4 ? m.high[1] : m.low[1], (i & 2) != 0 ? m.high[2] : m.low[2] };
    out.there = true;
    return out;
}

bool showcase(float *eye, float *at, float *lens)
{
    if (s_show.stands == nullptr || s_show.stands->model->model == nullptr)
        return false;
    const Stands &s = *s_show.stands;
    const float   radius = std::max(0.5f * std::hypot(s.high[0] - s.low[0], s.high[1] - s.low[1], s.high[2] - s.low[2]), 2.0f);
    *lens = 0.6f;
    const float far = radius * 4.2f + 12.0f;
    for (int k = 0; k < 3; k++)
        at[k] = (s.low[k] + s.high[k]) * 0.5f;
    eye[0] = at[0] + far * 0.42f;
    eye[1] = at[1] - far * 0.36f;
    eye[2] = at[2] + far * 0.83f;
    return true;
}
} // namespace ror15::furnish
