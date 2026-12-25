/* The map: the first time a room is loaded, its walls and floor are written down as seen from above, and every door with the
 * two rooms it joins. The tester walks through all rooms, so the map draws itself. ROR15_MAP names the folder; it lies on this
 * PC only, beside ROR's other files: the shapes come from the disc. */
#include "ror15/furnish.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "dog/dogmodel.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "i3d/i3cquery.h"
#include "i3d/i3croot.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_renderer.h"
#include "rosepan/rosepan_eventtest.h"
#include "sequence/sequence.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace ror15
{
namespace
{
struct Shape
{
    std::vector<std::array<float, 6>> walls;        // x z, x z, top, bottom (up is minus)
    std::vector<std::array<float, 7>> floor;        // x z, x z, x z, height
};

void triangle(const float (&p)[3][4], Shape *out)
{
    const float a[3] = { p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2] }, b[3] = { p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2] };
    const float n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
    const float size = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (size < 1.0f)
        return;
    if (std::fabs(n[1]) > 0.5f * size)
    {
        out->floor.push_back({ p[0][0], p[0][2], p[1][0], p[1][2], p[2][0], p[2][2], (p[0][1] + p[1][1] + p[2][1]) / 3.0f });
        return;
    }
    int   from = 0;                                 /* a wall from above is its longest side */
    float best = -1.0f;
    for (int i = 0; i < 3; i++)
        if (const float way = std::hypot(p[(i + 1) % 3][0] - p[i][0], p[(i + 1) % 3][2] - p[i][2]); way > best)
        {
            best = way;
            from = i;
        }
    const float *c = p[from], *d = p[(from + 1) % 3];
    if (best < 4.0f)
        return;
    const bool turn = c[0] > d[0] || (c[0] == d[0] && c[2] > d[2]);         /* the same wall is made of two triangles */
    if (turn)
        std::swap(c, d);
    out->walls.push_back({ c[0], c[2], d[0], d[2], std::min({ p[0][1], p[1][1], p[2][1] }), std::max({ p[0][1], p[1][1], p[2][1] }) });
}

void walk(const I3cRoot *root, const I3cTree *tree, const float *points, sceVu0FMATRIX *mat, Shape *out)
{
    const int count = tree->m_info & 0x7fff;
    if ((tree->m_info & I3C_TREE_LEAF) == 0)
    {
        const I3cTree *child = (const I3cTree *)i3cPtr(root, tree->m_child);
        for (int i = 0; i < count; i++)
            walk(root, &child[i], points, mat, out);
        return;
    }
    const I3cTri *tri = (const I3cTri *)i3cPtr(root, tree->m_child);
    for (int i = 0; i < count; i++)
    {
        float p[3][4];
        for (int k = 0; k < 3; k++)
        {
            alignas(16) float in[8] = {}, there[8] = {};
            std::copy_n(&points[tri[i].m_vtx[k] * 4], 3, in);
            i3cTransformShape(there, *mat, in);
            std::copy_n(there, 4, p[k]);
        }
        triangle(p, out);
    }
}

Shape shapeOf(const DogModel &model)
{
    Shape          out;
    const I3cRoot *root = model.m_i3c_root;
    const I3cNode *nodes = (const I3cNode *)i3cPtr(root, root->m_node);
    for (int i = 0; i < root->m_num_node; i++)
    {
        if (nodes[i].m_enable == 0 || model.m_colli_tbl[i] == 0xffff)
            continue;
        const I3cPart *part = (const I3cPart *)i3cPtr(root, nodes[i].m_part);
        for (int j = 0; j < nodes[i].m_num_part; j++)
            walk(root, (const I3cTree *)i3cPtr(root, part[j].m_tree), (const float *)i3cPtr(root, part[j].m_vertex), &model.m_mat_model[model.m_colli_tbl[i]], &out);
    }
    std::sort(out.walls.begin(), out.walls.end());
    out.walls.erase(std::unique(out.walls.begin(), out.walls.end(),
                                [](const auto &a, const auto &b) {
                                    return std::equal(a.begin(), a.begin() + 4, b.begin(), [](float x, float y) { return std::fabs(x - y) < 2.0f; });
                                }),
                    out.walls.end());
    return out;
}

const std::string &folder()
{
    static const std::string s_folder = [] {
        const char *name = std::getenv("ROR15_MAP");
        std::error_code ec;
        if (name != nullptr && name[0] != '\0')
            std::filesystem::create_directories(name, ec);
        return std::string(name != nullptr && !ec ? name : "");
    }();
    return s_folder;
}

void writeRoom(int chapter, int room, const DogModel &model)
{
    const std::string file = folder() + "/" + std::to_string(chapter) + "-" + std::to_string(room) + ".txt";
    std::error_code   ec;
    if (std::filesystem::exists(file, ec))
        return;
    const Shape shape = shapeOf(model);
    if (shape.walls.empty() && shape.floor.empty())
        return;
    const std::string fresh = file + "." + std::to_string((unsigned long)std::hash<const void *>()(&model) % 100000);
    FILE             *out = std::fopen(fresh.c_str(), "w");
    if (out == nullptr)
        return;
    for (const auto &w : shape.walls)
        std::fprintf(out, "w %.0f %.0f %.0f %.0f %.0f %.0f\n", w[0], w[1], w[2], w[3], w[4], w[5]);
    for (const auto &f : shape.floor)
        std::fprintf(out, "f %.0f %.0f %.0f %.0f %.0f %.0f %.0f\n", f[0], f[1], f[2], f[3], f[4], f[5], f[6]);
    const bool whole = std::fclose(out) == 0;
    if (whole)
        std::filesystem::rename(fresh, file, ec);
    else
        std::filesystem::remove(fresh, ec);
}

/* Added to the end: the tester and ROR may both write. Whoever reads it leaves out what stands there twice. */
void addLine(int chapter, const char *what, const std::string &line)
{
    static std::set<std::string> s_known;
    if (!s_known.insert(std::string(what) + std::to_string(chapter) + ":" + line).second)
        return;
    if (FILE *out = std::fopen((folder() + "/" + what + "-" + std::to_string(chapter) + ".txt").c_str(), "a"))
    {
        std::fputs(line.c_str(), out);
        std::fclose(out);
    }
}

/* Is there a floor of this background under her? */
bool under(DogModel &model, const MapFigure &at)
{
    float          pos[4] = { at.x, at.height - 90.0f, at.z, 1.0f }, dir[4] = { 0.0f, 400.0f, 0.0f, 1.0f };
    MagSceneRayHit hit = {};
    const float    t = model.castRay(&hit, pos, dir);
    return t >= 0.0f && t <= 1.0f;
}

/* One line a door: the room it is seen from, its own number, the two rooms it joins, and its place in the coordinates of the
 * room it is seen from (every room has its own). Added to the end: the tester and ROR may both write. Whoever reads it leaves out what stands there twice. */
void writeDoors(int chapter, int here)
{
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        if (gamOidType(node->m_data->m_oid) != 9)
            continue;
        int   param[4] = {}, room[2] = {};
        float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        node->m_data->getParam(0x41, param);
        g_gamMan.ctlObjParam((u_int)param[0], 0xc, room, 0);
        node->m_data->getPos(at);
        char line[96];
        if (room[0] != here && room[1] != here)
            continue;
        std::snprintf(line, sizeof(line), "%d %d %d %d %.0f %.0f %.0f\n", here, param[0], room[0], room[1], at[0], at[2], at[1]);
        addLine(chapter, "doors", line);
    }
}
/* tools/maps.py walk: one hidden game goes to every room that isn't on the map yet, and ends when there is none left. */
void nextRoom(int chapter, int here, bool there)
{
    static const bool                    s_walk = std::getenv("ROR15_MAP_WALK") != nullptr;
    static std::set<std::pair<int, int>> s_asked;
    static int                           s_waited;
    static std::string                   s_going;
    if (!s_walk || (!there && ++s_waited < 25))         /* 25 looks are about 19 seconds: that room doesn't open */
        return;
    if (!there && !s_going.empty())
        std::ofstream(s_going + ".none") << "it didn't open\n";
    s_waited = 0;
    if (there)
        s_asked.insert({ chapter, here });
    std::error_code ec;
    for (int i = 0; i < RosePanEventTest_ChapterCount(); i++)
    {
        const RosePanEventChapter *c = RosePanEventTest_Chapter(i);
        if (c == nullptr)
            continue;
        for (const RosePanEventRoom &r : c->rooms)
        {
            const std::string file = folder() + "/" + std::to_string(c->stage) + "-" + std::to_string(r.room);
            if (!s_asked.insert({ c->stage, r.room }).second || std::filesystem::exists(file + ".png", ec) || std::filesystem::exists(file + ".none", ec))
                continue;
            s_going = file;
            RosePanEventJump jump;
            jump.stage = c->stage;
            jump.room = r.room;
            jump.label = r.name;
            std::fprintf(stderr, "ror15map to %d %d\n", c->stage, r.room);
            RosePanEventTest_Request(jump);
            return;
        }
    }
    std::fprintf(stderr, "ror15map all rooms seen\n");
    std::_Exit(0);
}
} // namespace

void mapTick()
{
    static int                           s_frames;
    static std::set<std::pair<int, int>> s_known;
    static int                           s_here, s_calm;
    const DogActor *her = g_magSystem.m_scene.m_pc.m_actor;
    if (folder().empty() || ++s_frames % 45 != 0)
        return;
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    if (her == nullptr || !her->isAlive() || RosePanEventTest_ChapterOfStage(status.stage) < 0 || status.busy)
        return nextRoom(0, 0, false);
    const int chapter = status.stage, here = status.room;
    s_calm = here == s_here ? s_calm + 1 : 0;       /* on the way through a door both rooms are there for a moment */
    s_here = here;
    if (s_calm < 2)
        return nextRoom(0, 0, false);
    for (const MagSceneTenkyu &map : g_magSystem.m_scene.m_tenkyu)              /* the room and its neighbours */
    {
        DogModel &model = const_cast<DogModel &>(map.m_model[2]);
        if (map.m_id < 0 || !model.isAlive() || model.m_i3c_root == nullptr || model.m_mat_model == nullptr || model.m_colli_tbl == nullptr)
            continue;
        if (s_known.insert({ chapter, map.m_id }).second)
            writeRoom(chapter, map.m_id, model);
        const MapFigure at = { her->m_trans[0], her->m_trans[2], her->m_trans[1], 0.0f, true };
        addLine(chapter, "rooms", std::to_string(here) + " " + std::to_string(map.m_id) + (under(model, at) ? " 1\n" : " 0\n"));
    }
    writeDoors(chapter, here);
    const std::string picture = folder() + "/" + std::to_string(chapter) + "-" + std::to_string(here) + ".png";
    std::error_code   ec;
    if (s_calm == 2 && !std::filesystem::exists(picture, ec))
        RosePan_RendererKeepPicture(picture.c_str());
    if (s_calm >= 3)
        nextRoom(chapter, here, true);
}

std::vector<MapFigure> mapFigures()
{
    std::vector<MapFigure> out;
    const DogActor        *her = g_magSystem.m_scene.m_pc.m_actor;
    if (her == nullptr || !her->isAlive())
        return out;
    out.push_back({ her->m_trans[0], her->m_trans[2], her->m_trans[1], her->m_rotate[1], true });
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || !g_emyManager.testEmyHittable(emy->GetOid()))
            continue;
        float at[4] = {};
        emy->getBasePos(at);
        out.push_back({ at[0], at[2], at[1], 0.0f, false });
    }
    return out;
}

static std::vector<const I3cRoot *> s_of;

void furnish::wallsForget()
{
    s_of.assign(1, nullptr);
}

const std::vector<std::array<float, 6>> &wallsHere()
{
    static std::vector<std::array<float, 6>> s_walls;
    std::vector<const DogModel *>            models;
    std::vector<const I3cRoot *>             now;
    for (const MagSceneTenkyu &map : g_magSystem.m_scene.m_tenkyu)
    {
        DogModel &model = const_cast<DogModel &>(map.m_model[2]);
        if (map.m_id < 0 || !model.isAlive() || model.m_i3c_root == nullptr || model.m_mat_model == nullptr || model.m_colli_tbl == nullptr)
            continue;
        models.push_back(&model);
        now.push_back(model.m_i3c_root);
    }
    if (now != s_of)
    {
        s_of = now;
        s_walls.clear();
        for (const DogModel *model : models)
        {
            const Shape shape = shapeOf(*model);
            s_walls.insert(s_walls.end(), shape.walls.begin(), shape.walls.end());
        }
    }
    return s_walls;
}
} // namespace ror15
