/* The floor map with our own things on it (no ROM counterpart).
 *
 * What Brown and the enemies walk on is a map of rectangles (sector.sec), each knowing its neighbours. In 2006 a cupboard was a hole in it. The
 * rectangles are as big as the room allows, so a chair in the middle of one needs it cut: along the sides of the chair, and on through the
 * neighbours, so that every cell still has one neighbour on each side. The cells under the chair are left out, as the disc does it. A
 * triangle (half a cell) is cut along x and z where its long side is crossed, which gives smaller triangles and whole cells.
 *
 * The disc's own map is never changed: ours is made from it anew each time and takes its place until the room is left. */
#include "ror15/floorcut.h"

#include "game/gamman.h"
#include "mag/magsystem.h"
#include "sct/sctlayer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <queue>

namespace ror15::floorcut
{
namespace
{
constexpr float NEAR_CUT = 7.0f;                /* cm: two cuts closer than that are one */
constexpr float FINE = 28.0f;                   /* a slanting side is followed in steps of this */
constexpr int   MOST_CUTS = 24;                 /* through one cell, along each side */
constexpr float COVERED = 0.3f;                 /* this share of a cell under something, and nobody walks there */
constexpr int   DIAGONAL[4][2] = { { 0, 1 }, { 0, 3 }, { 2, 1 }, { 2, 3 } };      /* directions 4 to 7: +z +x, +z -x, -z +x, -z -x */

struct Own                                      /* a layer as the disc has it */
{
    SctLayerHead *head = nullptr;
    SctSector    *sectors = nullptr;
    GamSecta     *cells = nullptr;
    SctGroup     *groups = nullptr;
};
Own                                 s_own[4];
bool                                s_ours;
int                                 s_old;          /* steps since the start of the game, see old() */
std::vector<int>                    s_from[4];      /* each cell of ours: which one of the disc's it was cut from */
std::deque<std::vector<long long>>  s_kept;         /* somebody may still be on his way over the map before */

SctLayer &layer(int i)
{
    return g_magSystem.m_scene.m_8542c.m_list[i];
}

/* The height of a cell at a place, also a little outside of it. */
float heightAt(const GamSecta &c, float x, float z)
{
    const float fz = (z - c.m_z0) / std::max(c.m_z1 - c.m_z0, 0.01f), fx = (x - c.m_x0) / std::max(c.m_x1 - c.m_x0, 0.01f);
    switch (c.m_flags & (SCT_CELL_SLOPE_Z | SCT_CELL_SLOPE_X))
    {
    case SCT_CELL_SLOPE_Z: return c.m_y_z0 + (c.m_y - c.m_y_z0) * fz;
    case SCT_CELL_SLOPE_X: return c.m_y_x0 + (c.m_y - c.m_y_x0) * fx;
    case SCT_CELL_SLOPE_Z | SCT_CELL_SLOPE_X: return c.m_y_z0 + (c.m_y - c.m_y_z0) * fz + (c.m_y - c.m_y_x0) * fx;
    default: return c.m_y;
    }
}

/* A cut through a triangle at a share u of its width meets the long side at the share v = 1 - u of its depth, both seen from the corner that is missing. */
bool fromLowX(const GamSecta &c) { return (c.m_flags & (0x10 | 0x40)) != 0; }
bool fromLowZ(const GamSecta &c) { return (c.m_flags & (0x10 | 0x20)) != 0; }
bool half(const GamSecta &c) { return (c.m_flags & SCT_CELL_HALF_MASK) != 0; }

struct Cuts
{
    std::vector<float> x, z;
};

bool adds(std::vector<float> *list, float low, float high, float at)
{
    if (at < low + NEAR_CUT || at > high - NEAR_CUT || (int)list->size() >= MOST_CUTS)
        return false;
    for (const float there : *list)
        if (std::fabs(there - at) < NEAR_CUT)
            return false;
    list->push_back(at);
    return true;
}

/* Through this cell and on through those beside it. */
void cutAlong(const Own &own, std::vector<Cuts> *cuts, int first, bool alongX, float at)
{
    std::vector<std::array<float, 3>> todo = { { (float)first, alongX ? 1.0f : 0.0f, at } };
    while (!todo.empty())
    {
        const int   n = (int)todo.back()[0];
        const bool  x = todo.back()[1] > 0.0f;
        const float where = todo.back()[2];
        todo.pop_back();
        const GamSecta &c = own.cells[n];
        Cuts           &mine = (*cuts)[(std::size_t)n];
        if (half(c))                            /* both or none: the long side has to go through the corners */
        {
            const float wide = c.m_x1 - c.m_x0, deep = c.m_z1 - c.m_z0;
            const float u = x ? (fromLowX(c) ? where - c.m_x0 : c.m_x1 - where) / wide : 1.0f - (fromLowZ(c) ? where - c.m_z0 : c.m_z1 - where) / deep;
            const float at_x = fromLowX(c) ? c.m_x0 + u * wide : c.m_x1 - u * wide, at_z = fromLowZ(c) ? c.m_z0 + (1.0f - u) * deep : c.m_z1 - (1.0f - u) * deep;
            std::vector<float> try_x = mine.x, try_z = mine.z;
            if (!adds(&try_x, c.m_x0, c.m_x1, at_x) || !adds(&try_z, c.m_z0, c.m_z1, at_z))
                continue;
            mine.x = try_x;
            mine.z = try_z;
            for (const int side : { 0, 2 })
                if (c.m_next[side] >= 0)
                    todo.push_back({ (float)c.m_next[side], 1.0f, at_x });
            for (const int side : { 1, 3 })
                if (c.m_next[side] >= 0)
                    todo.push_back({ (float)c.m_next[side], 0.0f, at_z });
            continue;
        }
        if (!adds(x ? &mine.x : &mine.z, x ? c.m_x0 : c.m_z0, x ? c.m_x1 : c.m_z1, where))
            continue;
        for (const int side : { x ? 0 : 1, x ? 2 : 3 })
            if (c.m_next[side] >= 0)
                todo.push_back({ (float)c.m_next[side], x ? 1.0f : 0.0f, where });
    }
}

/* How much of a rectangle lies under it. */
float covered(const Shape &shape, float x0, float z0, float x1, float z1)
{
    std::vector<std::array<float, 2>> now = shape.points, next;
    for (const auto &[axis, bound, sign] : { std::array<float, 3>{ 0, x0, 1 }, { 0, x1, -1 }, { 1, z0, 1 }, { 1, z1, -1 } })
    {
        next.clear();
        for (std::size_t i = 0; i < now.size(); i++)
        {
            const auto &p = now[i], &q = now[(i + 1) % now.size()];
            const float a = (p[(std::size_t)axis] - bound) * sign, b = (q[(std::size_t)axis] - bound) * sign;
            if (a >= 0.0f)
                next.push_back(p);
            if ((a < 0.0f) != (b < 0.0f))
                next.push_back({ p[0] + (q[0] - p[0]) * a / (a - b), p[1] + (q[1] - p[1]) * a / (a - b) });
        }
        now = next;
        if (now.size() < 3)
            return 0.0f;
    }
    float twice = 0.0f;
    for (std::size_t i = 0; i < now.size(); i++)
        twice += now[i][0] * now[(i + 1) % now.size()][1] - now[(i + 1) % now.size()][0] * now[i][1];
    return std::fabs(twice) * 0.5f / std::max((x1 - x0) * (z1 - z0), 1.0f);
}

struct Child
{
    GamSecta cell;
    int      from, i, j;                        /* the cell of the disc, and which of its pieces */
    bool     gone;
};

void make(int which, const std::vector<Shape> &shapes)
{
    const Own &own = s_own[which];
    if (own.head == nullptr || own.cells == nullptr || own.head->m_cell_num <= 0)
        return;
    const int         count = own.head->m_cell_num;
    std::vector<Cuts> cuts((std::size_t)count);
    for (const Shape &s : shapes)
    {
        float low[2] = { 1e9f, 1e9f }, high[2] = { -1e9f, -1e9f };
        bool  square = true;                    /* along the walls */
        for (std::size_t i = 0; i < s.points.size(); i++)
            for (int k = 0; k < 2; k++)
            {
                low[k] = std::min(low[k], s.points[i][(std::size_t)k]);
                high[k] = std::max(high[k], s.points[i][(std::size_t)k]);
                const auto &q = s.points[(i + 1) % s.points.size()];
                square = square && std::min(std::fabs(q[0] - s.points[i][0]), std::fabs(q[1] - s.points[i][1])) < 6.0f;
            }
        for (int n = 0; n < count; n++)
        {
            const GamSecta &c = own.cells[n];
            const float     mx = std::clamp((low[0] + high[0]) * 0.5f, c.m_x0, c.m_x1), mz = std::clamp((low[1] + high[1]) * 0.5f, c.m_z0, c.m_z1);
            if (c.m_x1 < low[0] || c.m_x0 > high[0] || c.m_z1 < low[1] || c.m_z0 > high[1] || std::fabs(heightAt(c, mx, mz) - s.height) > 90.0f)
                continue;
            for (int k = 0; k < 2; k++)
            {
                cutAlong(own, &cuts, n, k == 0, low[k]);
                cutAlong(own, &cuts, n, k == 0, high[k]);
                const int steps = square ? 1 : (int)std::ceil((high[k] - low[k]) / FINE);
                for (int i = 1; i < steps; i++)
                    cutAlong(own, &cuts, n, k == 0, low[k] + (high[k] - low[k]) * (float)i / (float)steps);
            }
        }
    }
    /* the pieces of every cell, those of one sector beside each other as the disc has them */
    std::vector<Child>            all;
    std::vector<std::vector<int>> pieces((std::size_t)count);       /* nx * nz of them, -1: there is none */
    for (int n = 0; n < count; n++)
    {
        const GamSecta    &c = own.cells[n];
        std::vector<float> xs = cuts[(std::size_t)n].x, zs = cuts[(std::size_t)n].z;
        xs.insert(xs.end(), { c.m_x0, c.m_x1 });
        zs.insert(zs.end(), { c.m_z0, c.m_z1 });
        std::sort(xs.begin(), xs.end());
        std::sort(zs.begin(), zs.end());
        const int nx = (int)xs.size() - 1, nz = (int)zs.size() - 1;
        pieces[(std::size_t)n].assign((std::size_t)(nx * nz), -1);
        for (int j = 0; j < nz; j++)
            for (int i = 0; i < nx; i++)
            {
                Child child{ c, n, i, j, false };
                GamSecta &p = child.cell;
                p.m_x0 = xs[(std::size_t)i], p.m_x1 = xs[(std::size_t)i + 1], p.m_z0 = zs[(std::size_t)j], p.m_z1 = zs[(std::size_t)j + 1];
                float in = 1.0f;                /* the share of the rectangle that belongs to the floor */
                if (half(c))
                {
                    const float wide = c.m_x1 - c.m_x0, deep = c.m_z1 - c.m_z0;
                    float u0 = (p.m_x0 - c.m_x0) / wide, u1 = (p.m_x1 - c.m_x0) / wide, v0 = (p.m_z0 - c.m_z0) / deep, v1 = (p.m_z1 - c.m_z0) / deep;
                    if (!fromLowX(c))
                        std::swap(u0, u1), u0 = 1.0f - u0, u1 = 1.0f - u1;
                    if (!fromLowZ(c))
                        std::swap(v0, v1), v0 = 1.0f - v0, v1 = 1.0f - v1;
                    if (u1 + v1 <= 1.001f)
                        continue;
                    if (u0 + v0 >= 0.999f)
                        p.m_flags &= ~(u_int)SCT_CELL_HALF_MASK;
                    else
                        in = 0.5f;
                }
                float under = 0.0f;
                for (const Shape &s : shapes)
                    if (std::fabs(heightAt(c, (p.m_x0 + p.m_x1) * 0.5f, (p.m_z0 + p.m_z1) * 0.5f) - s.height) < 90.0f)
                        under = std::max(under, covered(s, p.m_x0, p.m_z0, p.m_x1, p.m_z1));
                child.gone = under > COVERED * in;
                if (nx > 1 || nz > 1)           /* its own heights and middle */
                {
                    const float a = heightAt(c, p.m_x0, p.m_z0), bx = heightAt(c, p.m_x1, p.m_z0) - a, bz = heightAt(c, p.m_x0, p.m_z1) - a;
                    const float third = 1.0f / 6.0f, mx = in < 1.0f ? (fromLowX(c) ? third : -third) : 0.0f, mz = in < 1.0f ? (fromLowZ(c) ? third : -third) : 0.0f;
                    switch (c.m_flags & (SCT_CELL_SLOPE_Z | SCT_CELL_SLOPE_X))
                    {
                    case SCT_CELL_SLOPE_Z: p.m_y_z0 = a, p.m_y = a + bz; break;
                    case SCT_CELL_SLOPE_X: p.m_y_x0 = a, p.m_y = a + bx; break;
                    case SCT_CELL_SLOPE_Z | SCT_CELL_SLOPE_X: p.m_y_z0 = a, p.m_y = a + bz, p.m_y_x0 = p.m_y - bx; break;
                    default: break;
                    }
                    p.m_pos[0] = (p.m_x0 + p.m_x1) * 0.5f + mx * (p.m_x1 - p.m_x0);
                    p.m_pos[2] = (p.m_z0 + p.m_z1) * 0.5f + mz * (p.m_z1 - p.m_z0);
                    p.m_pos[1] = heightAt(c, p.m_pos[0], p.m_pos[2]);
                }
                pieces[(std::size_t)n][(std::size_t)(j * nx + i)] = (int)all.size();
                all.push_back(child);
            }
    }
    std::vector<int> number(all.size(), -1);
    int              left = 0;
    for (std::size_t k = 0; k < all.size(); k++)
        if (!all[k].gone)
            number[k] = left++;
    if (left == 0)
        return;
    const auto beside = [&](int k, int side) -> int {       /* the piece on that side, -1: none */
        const Child &c = all[(std::size_t)k];
        const Cuts  &mine = cuts[(std::size_t)c.from];
        const int    nx = (int)mine.x.size() + 1, nz = (int)mine.z.size() + 1, i = c.i + (side == 1) - (side == 3), j = c.j + (side == 0) - (side == 2);
        if (i >= 0 && i < nx && j >= 0 && j < nz)
            return pieces[(std::size_t)c.from][(std::size_t)(j * nx + i)];
        const int n = own.cells[c.from].m_next[side];
        if (n < 0 || n >= count)
            return -1;
        const int ox = (int)cuts[(std::size_t)n].x.size() + 1, oz = (int)cuts[(std::size_t)n].z.size() + 1;
        int       best = -1;
        float     most = 0.0f;
        for (int o = 0; o < (side == 0 || side == 2 ? ox : oz); o++)
        {
            const int   it = pieces[(std::size_t)n][(std::size_t)(side == 0 ? o : side == 2 ? (oz - 1) * ox + o : side == 1 ? o * ox : o * ox + ox - 1)];
            if (it < 0)
                continue;
            const GamSecta &p = c.cell, &q = all[(std::size_t)it].cell;
            const float     common = side == 0 || side == 2 ? std::min(p.m_x1, q.m_x1) - std::max(p.m_x0, q.m_x0) : std::min(p.m_z1, q.m_z1) - std::max(p.m_z0, q.m_z0);
            if (common > most)
                most = common, best = it;
        }
        return best;
    };
    std::vector<int> member(1, 0);
    int              words = 0;
    for (int g = 0; g < own.head->m_group_num; g++)
        words += own.groups[g].m_cell_num;
    /* every piece of a cell belongs to the cell's groups */
    std::vector<std::vector<int>> groups((std::size_t)std::max(own.head->m_group_num, 0));
    for (int g = 0; g < own.head->m_group_num; g++)
        for (int w = 0; w < own.groups[g].m_cell_num; w++)
            for (const int k : pieces[(std::size_t)((const int *)((const u_char *)&own.groups[g] + own.groups[g].m_cells))[w]])
                if (k >= 0 && number[(std::size_t)k] >= 0)
                    groups[(std::size_t)g].push_back(number[(std::size_t)k]);
    std::size_t size = sizeof(SctLayerHead) + (std::size_t)own.head->m_sector_num * sizeof(SctSector) + (std::size_t)left * sizeof(GamSecta) +
                       (std::size_t)std::max(own.head->m_group_num, 0) * sizeof(SctGroup);
    for (const std::vector<int> &g : groups)
        size += g.size() * 4;
    s_kept.emplace_back((size + 15) / 16 * 2 + 2);
    u_char *raw = (u_char *)s_kept.back().data();
    raw += (16 - (uintptr_t)raw % 16) % 16;
    auto *head = (SctLayerHead *)raw;
    auto *sectors = (SctSector *)(head + 1);
    auto *cells = (GamSecta *)(sectors + own.head->m_sector_num);
    auto *names = (SctGroup *)(cells + left);
    auto *lists = (int *)(names + std::max(own.head->m_group_num, 0));
    *head = *own.head;
    head->m_cell_num = left;
    std::copy_n(own.sectors, own.head->m_sector_num, sectors);
    s_from[which].assign((std::size_t)left, 0);
    std::vector<int> in((std::size_t)own.head->m_sector_num, 0);
    for (std::size_t k = 0; k < all.size(); k++)
    {
        if (number[k] < 0)
            continue;
        GamSecta &c = cells[number[k]] = all[k].cell;
        c.m_id = number[k];
        c.m_mark = 0;
        s_from[which][(std::size_t)number[k]] = all[k].from;
        in[(std::size_t)c.m_sector]++;
        const bool whole = cuts[(std::size_t)all[k].from].x.empty() && cuts[(std::size_t)all[k].from].z.empty();
        int        next[8];
        for (int side = 0; side < 4; side++)
            next[side] = beside((int)k, side);
        for (int d = 0; d < 4; d++)
        {
            const int a = next[DIAGONAL[d][0]], b = next[DIAGONAL[d][1]];
            const int ab = a >= 0 && !all[(std::size_t)a].gone ? beside(a, DIAGONAL[d][1]) : -1, ba = b >= 0 && !all[(std::size_t)b].gone ? beside(b, DIAGONAL[d][0]) : -1;
            next[4 + d] = ab >= 0 && ab == ba && (!whole || all[k].cell.m_next[4 + d] >= 0) ? ab : -1;
        }
        for (int d = 0; d < 8; d++)
        {
            c.m_next[d] = next[d] >= 0 ? number[(std::size_t)next[d]] : -1;
            c.m_cost[d] = 0.0f;
            if (c.m_next[d] >= 0)
            {
                const float *p = all[k].cell.m_pos, *q = all[(std::size_t)next[d]].cell.m_pos;
                c.m_cost[d] = std::hypot(p[0] - q[0], p[1] - q[1], p[2] - q[2]);
            }
        }
    }
    int first = 0;
    for (int s = 0; s < own.head->m_sector_num; s++)
    {
        /* the disc has the cells of a sector in one piece, in the order of the sectors */
        while (first < left && cells[first].m_sector != s && in[(std::size_t)s] > 0)
            first++;
        sectors[s].m_cells = (u_int)((u_char *)(cells + std::min(first, left)) - (u_char *)&sectors[s]);
        sectors[s].m_cell_num = in[(std::size_t)s];
        first += in[(std::size_t)s];
    }
    sectors[0].m_cells = (u_int)((u_char *)cells - (u_char *)&sectors[0]);
    for (std::size_t g = 0; g < groups.size(); g++)
    {
        names[g] = own.groups[g];
        names[g].m_cells = (u_int)((u_char *)lists - (u_char *)&names[g]);
        names[g].m_cell_num = (int)groups[g].size();
        lists = std::copy(groups[g].begin(), groups[g].end(), lists);
    }
    SctLayer &l = layer(which);
    l.m_head = head;
    l.m_sectors = sectors;
    l.m_cells = cells;
    l.m_groups = groups.empty() ? nullptr : names;
}

/* What a script has marked on our map in between belongs to the disc's as well. */
void takesMarks(int which)
{
    const Own      &own = s_own[which];
    const SctLayer &l = layer(which);
    if (own.cells == nullptr || l.m_cells == own.cells || l.m_head == nullptr)
        return;
    for (int n = 0; n < l.m_head->m_cell_num && n < (int)s_from[which].size(); n++)
        own.cells[s_from[which][(std::size_t)n]].m_flags =
            (l.m_cells[n].m_flags & ~(u_int)SCT_CELL_HALF_MASK) | (own.cells[s_from[which][(std::size_t)n]].m_flags & SCT_CELL_HALF_MASK);
}

void back(int which)
{
    SctLayer &l = layer(which);
    takesMarks(which);
    l.m_head = s_own[which].head;
    l.m_sectors = s_own[which].sectors;
    l.m_cells = s_own[which].cells;
    l.m_groups = s_own[which].groups;
    s_from[which].clear();
}

/* Everybody looks anew on which cell he stands. */
void forgetPlaces()
{
    MagScene &scene = g_magSystem.m_scene;
    g_gamMan.clearChrSectaPtrs();
    for (GamSecta *&cell : scene.m_pc.m_secta)
        cell = nullptr;
    for (GamSecta *&cell : scene.m_bwn.m_secta)
        cell = nullptr;
}
} // namespace

bool ours()
{
    return s_ours;
}

bool extent(float *box)
{
    const Own      now = s_ours ? s_own[0] : Own{ layer(0).m_head, layer(0).m_sectors, layer(0).m_cells, layer(0).m_groups };
    if (now.head == nullptr || now.cells == nullptr || now.head->m_cell_num <= 0)
        return false;
    box[0] = box[1] = 1e9f, box[2] = box[3] = -1e9f;
    for (int i = 0; i < now.head->m_cell_num; i++)
    {
        const GamSecta &c = now.cells[i];
        box[0] = std::min(box[0], c.m_x0), box[1] = std::min(box[1], c.m_z0), box[2] = std::max(box[2], c.m_x1), box[3] = std::max(box[3], c.m_z1);
    }
    return true;
}

/* No room is there, and still a floor map: that of a room whose memory has been given back. Whoever looks for his place on it reads what isn't his. */
bool old()
{
    for (const MagSceneTenkyu &t : g_magSystem.m_scene.m_tenkyu)
        if (t.m_id >= 0)
            return false;
    for (int i = 0; i < 4; i++)
        if (layer(i).m_head != nullptr)
            return true;
    return false;
}

void watches()
{
    s_old += old();
}

int oldSteps()
{
    return s_old;
}

int cells()
{
    const SctLayer &l = layer(0);
    return l.m_head != nullptr && l.m_cells != nullptr ? l.m_head->m_cell_num : 0;
}

void cut(const std::vector<Shape> &shapes)
{
    if (!s_ours && shapes.empty())
        return;
    for (int i = 0; i < 4; i++)
        if (s_ours)
            back(i);
        else
            s_own[i] = { layer(i).m_head, layer(i).m_sectors, layer(i).m_cells, layer(i).m_groups };
    s_ours = !shapes.empty();
    if (s_ours)
        for (int i = 0; i < 4; i++)
            make(i, shapes);
    while (s_kept.size() > 24)
        s_kept.pop_front();
    forgetPlaces();
}

void leaves()
{
    if (!s_ours)
        return;
    for (int i = 0; i < 4; i++)
        back(i);
    s_ours = false;
    forgetPlaces();
    g_magSystem.m_scene.m_bwn.m_search_path.m_num = 0;
    s_kept.clear();
}

bool path(SctLayer *l, SctPathReq *req)
{
    const GamSecta *from = req->m_from[req->m_list], *to = req->m_to[req->m_list];
    const int       all = l->m_head != nullptr ? l->m_head->m_cell_num : 0;
    if (from == nullptr || to == nullptr || from < l->m_cells || from >= l->m_cells + all || to < l->m_cells || to >= l->m_cells + all)
        return false;
    const int                                                                              start = from->m_id, end = to->m_id;
    static std::vector<float>                                                              far;
    static std::vector<int>                                                                before;
    std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<>> next;
    far.assign((std::size_t)all, 1e9f);
    before.assign((std::size_t)all, -1);
    const auto guess = [&](int n) { return std::hypot(l->m_cells[n].m_pos[0] - to->m_pos[0], l->m_cells[n].m_pos[2] - to->m_pos[2]); };
    far[(std::size_t)start] = 0.0f;
    next.push({ guess(start), start });
    while (!next.empty() && next.top().second != end)
    {
        const auto [cost, n] = next.top();
        next.pop();
        if (cost > far[(std::size_t)n] + guess(n) + 0.01f)
            continue;
        for (int d = 0; d < 8; d++)
        {
            const int m = l->m_cells[n].m_next[d];
            if (m < 0 || m >= all || (l->m_cells[m].m_flags & SCT_CELL_BLOCKED) != 0)
                continue;
            if (const float there = far[(std::size_t)n] + l->m_cells[n].m_cost[d]; there < far[(std::size_t)m] - 0.01f)
            {
                far[(std::size_t)m] = there;
                before[(std::size_t)m] = n;
                next.push({ there + guess(m), m });
            }
        }
    }
    if (start != end && before[(std::size_t)end] < 0)
        return false;
    std::vector<int> way = { end };
    while (way.back() != start)
        way.push_back(before[(std::size_t)way.back()]);
    std::reverse(way.begin(), way.end());
    /* only the corners: from cell to cell he would go in a zigzag */
    std::vector<int> kept = { way[0] };
    for (std::size_t i = 0; i + 1 < way.size();)
    {
        std::size_t to_there = i + 1;
        for (std::size_t j = i + 2; j < way.size() && j < i + 40; j++)
            if (l->canWalkStraight(l->m_cells[way[i]].m_pos, l->m_cells[way[j]].m_pos, 60.0f) != 0)
                to_there = j;
        kept.push_back(way[to_there]);
        i = to_there;
    }
    if (kept.size() > GAM_SECTA_PATH_MAX - 2)
        kept.resize(GAM_SECTA_PATH_MAX - 2);
    for (std::size_t i = 0; i < kept.size(); i++)
        req->m_path->m_cell[i] = &l->m_cells[kept[i]];
    req->m_path->m_num = (int)kept.size();
    return true;
}
} // namespace ror15::floorcut
