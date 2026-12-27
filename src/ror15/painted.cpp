/* What is only painted stands before the camera, too (no ROM counterpart). See painted.h.
 *
 * The triangles of the room's picture are read once, when it is entered, and lie in squares of the floor plan, so that a look from the camera to her asks only the few under it.
 * What one sees through doesn't count: painted light, shadows, cloth that is mixed with what is behind it. */
#include "ror15/painted.h"

#include "ror15/timed.h"

#include "dog/dogmodel.h"
#include "game/gamman.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_i3dmesh.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>

namespace ror15::painted
{
namespace
{
constexpr float SQUARE = 60.0f;                 /* cm */
constexpr float FRONT = -1.0f;                  /* the side of a triangle one sees; the other one is never drawn */
constexpr float BODY[7][2] = { { 0.0f, 4.0f }, { 0.0f, -12.0f }, { -11.0f, 14.0f }, { 11.0f, 14.0f }, { 0.0f, 32.0f }, { -9.0f, 55.0f }, { 9.0f, 55.0f } };      /* on her: so far to the right in the picture, so far under her eyes. Two for her head */

struct Painted
{
    const I3rRoot                                    *root = nullptr;
    int                                               chapter = -1, number = -1;
    std::vector<std::array<float, 9>>                 at;
    std::unordered_map<long long, std::vector<int>>   squares;
};
Painted s_room;

long long square(int x, int z)
{
    return ((long long)x << 32) ^ (unsigned)z;
}

int in(float v)
{
    return (int)std::floor(v / SQUARE);
}

/* One sees through it: its name says so, or it is mixed with what is behind it. */
bool clear(const I3rRoot *root, int material)
{
    const I3rItem &all = root->m_item.getChildren()[0];
    if (material < 0 || (u_int)material >= all.getNumChild())
        return false;
    const I3rItem &one = all.getChildren()[material];
    if (one.m_name != 0)
        if (const char *name = one.getName(); name != nullptr)
        {
            std::string s = name;
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
            for (const char *w : { "shadow", "sdw", "kage", "ray", "light0", "hikari", "_sha0", "__sky", "fog", "kumo", "glass", "garasu" })
                if (s.find(w) != s.npos)
                    return true;
        }
    if (one.getNumChild() == 0)
        return false;
    const I3rItem &layers = one.getChildren()[0];
    const auto    *first = layers.getNumChild() != 0 ? (const I3rLayerData *)layers.getChildren()[0].getData() : nullptr;
    return first != nullptr && ((first->m_blend & 0xf0) == 0x10 || (first->m_blend & 0xf0) == 0x20) && (first->m_blend & 0xf) != 0;       /* adds light or takes it away (i3rPktLayerAlpha); 0x10 is the usual one, and most pictures are solid in it */
}

void read(DogModel &model)
{
    const Timed timed("reads the painted room");
    s_room = {};
    s_room.root = model.m_i3r_root;
    s_room.chapter = g_gamMan.m_chapter;
    s_room.number = g_gamMan.getWrdNo();
    const auto *nodes = (const float *)model.m_mat_model;
    std::unordered_map<int, bool> through;
    int                           count = 0, all = 0;
    RosePan_I3dMeshTriangles(model.m_i3r_root, nodes, [&](const RosePan_I3dTriangle &t) {
        const auto [see, fresh] = through.try_emplace(t.material, false);
        if (fresh)
            see->second = clear(model.m_i3r_root, t.material);
        count += !see->second;
        all++;
        if (see->second)
            return;
        std::array<float, 9> at;
        const bool           front = t.count == 0 || (t.marks[0][1] & 0x8000) != 0;         /* else its corners go the other way round */
        for (std::size_t v = 0; v < 3; v++)
            for (std::size_t k = 0; k < 3; k++)
            {
                const float      *m = t.node >= 0 && nodes != nullptr ? nodes + (std::size_t)t.node * 16 : nullptr;
                const std::size_t w = front || v == 0 ? v : 3 - v;
                at[v * 3 + k] = m == nullptr ? t.at[w][k] : t.at[w][0] * m[k] + t.at[w][1] * m[4 + k] + t.at[w][2] * m[8 + k] + m[12 + k];
            }
        const int x0 = in(std::min({ at[0], at[3], at[6] })), x1 = in(std::max({ at[0], at[3], at[6] })), z0 = in(std::min({ at[2], at[5], at[8] })), z1 = in(std::max({ at[2], at[5], at[8] }));
        if (x1 - x0 > 200 || z1 - z0 > 200)
            return;                             /* a sky, or the ground far outside */
        for (int x = x0; x <= x1; x++)
            for (int z = z0; z <= z1; z++)
                s_room.squares[square(x, z)].push_back((int)s_room.at.size());
        s_room.at.push_back(at);
    });
    static const bool says = std::getenv("ROR15_LOG") != nullptr;
    if (says)
        std::fprintf(stderr, "ror15: painted: %d of %d triangles, in %d squares\n", count, all, (int)s_room.squares.size());
}

/* Where the line from a, along way, goes through the triangle, 0..1; 2: it doesn't, or its end sees the back of it, which isn't drawn. */
float cut(const std::array<float, 9> &t, const float *a, const float *way)
{
    const float e[3] = { t[3] - t[0], t[4] - t[1], t[5] - t[2] }, f[3] = { t[6] - t[0], t[7] - t[1], t[8] - t[2] };
    const float p[3] = { way[1] * f[2] - way[2] * f[1], way[2] * f[0] - way[0] * f[2], way[0] * f[1] - way[1] * f[0] };
    const float det = e[0] * p[0] + e[1] * p[1] + e[2] * p[2];
    if (det * FRONT < 1e-6f)
        return 2.0f;
    const float s[3] = { a[0] - t[0], a[1] - t[1], a[2] - t[2] }, u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) / det;
    if (u < 0.0f || u > 1.0f)
        return 2.0f;
    const float q[3] = { s[1] * e[2] - s[2] * e[1], s[2] * e[0] - s[0] * e[2], s[0] * e[1] - s[1] * e[0] }, v = (way[0] * q[0] + way[1] * q[1] + way[2] * q[2]) / det;
    if (v < 0.0f || u + v > 1.0f)
        return 2.0f;
    const float w = (f[0] * q[0] + f[1] * q[1] + f[2] * q[2]) / det;
    return w >= 0.0f && w <= 1.0f ? w : 2.0f;
}

/* The first thing on the way from a to b, 0..1; 2: nothing. */
float first(const float *a, const float *b)
{
    const float way[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
    float       best = 2.0f;
    for (int x = in(std::min(a[0], b[0])); x <= in(std::max(a[0], b[0])); x++)
        for (int z = in(std::min(a[2], b[2])); z <= in(std::max(a[2], b[2])); z++)
            if (const auto it = s_room.squares.find(square(x, z)); it != s_room.squares.end())
                for (const int i : it->second)
                    best = std::min(best, cut(s_room.at[(std::size_t)i], a, way));
    return best;
}

/* How many of the places on her can't be seen from `to`, and where the nearest to her of what hides them begins. */
int looks(MagScene *scene, const float *from, const float *to, const float *beside, float *near)
{
    DogModel &model = scene->m_tenkyu[0].m_model[0];
    *near = 1.0f;
    if (scene->m_tenkyu[0].m_id < 0 || !model.isAlive() || model.m_i3r_root == nullptr)
        return 0;
    if (model.m_i3r_root != s_room.root || g_gamMan.m_chapter != s_room.chapter || g_gamMan.getWrdNo() != s_room.number)
        read(model);
    int hidden = 0, head = 0;
    for (int i = 0; i < 7; i++)
    {
        const float a[3] = { from[0] + beside[0] * BODY[i][0], from[1] + BODY[i][1], from[2] + beside[2] * BODY[i][0] };
        const float w = first(a, to);
        if (w > 1.0f)
            continue;
        hidden++;
        head += i < 2;
        *near = std::min(*near, w);
    }
    return head > 0 ? hidden : 0;
}
} // namespace

int hides(MagScene *scene, const float *from, const float *to, const float *beside)
{
    float near;
    return looks(scene, from, to, beside, &near);
}

float free(MagScene *scene, const float *from, const float *to, const float *beside)
{
    float near;
    return looks(scene, from, to, beside, &near) >= 5 ? near : 1.0f;
}
} // namespace ror15::painted
