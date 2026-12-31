/* The furniture that is baked into a room (no ROM counterpart). A room of 2006 is one model: a mesh for each picture, all on one bone. But the triangles of
 * a cupboard share no corner with the wall. So the model is put together again by its corners, what belongs to one piece of furniture is found by where
 * the parts lie, and each piece can be hidden (a mark in the file, "no triangle here", that the picture obeys at once) or cut out and set down anywhere.
 *
 * What stops her at an old piece are triangles of a second file, walls coarser than the picture. Those of a hidden piece are taken out of their lists and
 * come back with it; where only they kept her from the wall behind, the wall gets some of its own. */
#include "ror15/oldthings.h"

#include "ror15/floorcut.h"
#include "ror15/ror15.h"
#include "ror15/timed.h"

#include "bed/bedpfh.h"
#include "dog/dogmodel.h"
#include "game/gamman.h"
#include "i3d/i3croot.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_i3dmesh.h"
#include "utl/utlmisc.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <unordered_map>

namespace ror15::furnish
{
namespace
{
constexpr float WELD = 5.0f;                    /* corners closer than 1/5 cm are one */

struct Triangle
{
    unsigned short *marks[4];
    int             count;
};

struct Wall                                     /* a list of triangles in the tree of walls, as the disc has it */
{
    I3cTree            *leaf;
    u_short             info;
    std::vector<I3cTri> triangles;
};

const I3rRoot        *s_root;
bool                  s_apart;                  /* taken apart already: only when somebody asks for it */
Apart                 s_room;
std::vector<Triangle> s_marks;
std::set<int>         s_hidden;
std::vector<Wall>     s_walls;
const I3cRoot        *s_wallsOf;                /* the tree they are in */
std::vector<int>      s_own;                    /* our walls behind hidden pieces */
std::vector<void *>   s_lists;                  /* memory of the game that the room's model uses now */

DogModel &model(int i)
{
    return g_magSystem.m_scene.m_tenkyu[0].m_model[i];
}

void through(const float *m, const float *p, float *out)
{
    for (int k = 0; k < 3; k++)
        out[k] = p[0] * m[k] + p[1] * m[4 + k] + p[2] * m[8 + k] + m[12 + k];
}

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

std::string material(const I3rRoot *root, int i)
{
    const I3rItem &all = root->m_item.getChildren()[0];
    if (i < 0 || (u_int)i >= all.getNumChild() || all.getChildren()[i].m_name == 0)
        return "";
    const char *name = all.getChildren()[i].getName();
    return name != nullptr ? lower(name) : "";
}

bool has(const std::string &s, std::initializer_list<const char *> words)
{
    return std::any_of(words.begin(), words.end(), [&](const char *w) { return s.find(w) != s.npos; });
}

/* The materials have names of the workshop, half Japanese: what it is, in a word. */
std::string plain(const std::string &name)
{
    static const std::pair<const char *, const char *> WORDS[] = {
        { "irondai", "ironing board" }, { "iron", "iron" }, { "msin", "sewing desk" }, { "sewing", "sewing things" }, { "tukue", "desk" }, { "desk", "desk" }, { "table", "table" }, { "teburu", "table" },
        { "isu", "chair" }, { "chair", "chair" }, { "chir", "chair" }, { "tana", "shelf" }, { "shelf", "shelf" }, { "shlf", "shelf" }, { "locker", "locker" }, { "kago", "basket" }, { "hako", "box" },
        { "box", "box" }, { "doll", "doll" }, { "ningyo", "doll" }, { "curtain", "curtain" }, { "crtn", "curtain" }, { "katn", "curtain" }, { "lamp", "lamp" }, { "light", "lamp" }, { "heater", "heater" },
        { "stove", "stove" }, { "mop", "mop" }, { "thread", "thread" }, { "cloth", "cloth" }, { "nuno", "cloth" }, { "scissors", "scissors" }, { "paper", "paper" }, { "kabin", "vase" }, { "hapa", "plant" },
        { "bara", "roses" }, { "hana", "flowers" }, { "gaku", "picture" }, { "bed", "bed" }, { "book", "books" }, { "hon", "books" }, { "door", "door" }, { "tokei", "clock" }, { "kagami", "mirror" },
        { "piano", "piano" }, { "sofa", "sofa" }, { "taru", "barrel" }, { "baketu", "bucket" }, { "carpet", "carpet" }, { "pipe", "pipes" }, { "sara", "dishes" }, { "tisyu", "paper" },
    };
    for (const auto &[part, word] : WORDS)
        if (name.find(part) != name.npos)
            return word;
    return "piece";
}

struct Part                                     /* triangles that share corners */
{
    float low[3] = { 1e9f, 1e9f, 1e9f }, high[3] = { -1e9f, -1e9f, -1e9f };
    int   first = -1, count = 0, material = -1, one = 0;
    bool  shell = false, shadow = false;
    float size() const { return (high[0] - low[0] + 2.0f) * (high[1] - low[1] + 2.0f) * (high[2] - low[2] + 2.0f); }
};

/* The share of a that lies in b, both a centimetre wider. */
float shareIn(const Part &a, const Part &b)
{
    float v = 1.0f;
    for (int k = 0; k < 3; k++)
    {
        const float d = std::min(a.high[k], b.high[k]) - std::max(a.low[k], b.low[k]) + 2.0f;
        if (d <= 0.0f)
            return 0.0f;
        v *= d;
    }
    return v / a.size();
}

int top(std::vector<int> &of, int a)
{
    while (of[(std::size_t)a] != a)
        a = of[(std::size_t)a] = of[(std::size_t)of[(std::size_t)a]];
    return a;
}

} // namespace

Apart takeApart(const I3rRoot *root, const float *nodes, const float *floor)
{
    const Timed      timed("takes a room apart");
    Apart            out;
    std::vector<int> materials, corner;                     /* of each triangle; one of its corners */
    std::vector<int> group;                                 /* corners that hang together */
    std::unordered_map<unsigned long long, int> known;
    RosePan_I3dMeshTriangles(root, nodes, [&](const RosePan_I3dTriangle &t) {
        std::array<float, 9> at;
        int                  id[3];
        for (int v = 0; v < 3; v++)
        {
            float p[3] = { t.at[v][0], t.at[v][1], t.at[v][2] };
            if (t.node >= 0 && nodes != nullptr)
                through(nodes + (std::size_t)t.node * 16, t.at[v], p);
            std::copy_n(p, 3, &at[(std::size_t)v * 3]);
            unsigned long long key = 0;
            for (int k = 0; k < 3; k++)
                key = key << 21 | ((unsigned long long)(std::lround(p[k] * WELD) + (1 << 20)) & 0x1fffff);
            const auto [it, fresh] = known.try_emplace(key, (int)group.size());
            if (fresh)
                group.push_back(it->second);
            id[v] = it->second;
        }
        group[(std::size_t)top(group, id[1])] = top(group, id[0]);
        group[(std::size_t)top(group, id[2])] = top(group, id[0]);
        out.at.push_back(at);
        materials.push_back(t.material);
        corner.push_back(id[0]);
    });
    std::vector<Part>            parts;
    std::vector<int>             part(out.at.size());
    std::unordered_map<int, int> which;
    float                        low[3] = { 1e9f, 1e9f, 1e9f }, high[3] = { -1e9f, -1e9f, -1e9f };
    for (std::size_t i = 0; i < out.at.size(); i++)
    {
        const auto [it, fresh] = which.try_emplace(top(group, corner[i]), (int)parts.size());
        if (fresh)
        {
            parts.emplace_back();
            parts.back().first = (int)i;
            parts.back().material = materials[i];
        }
        part[i] = it->second;
        Part &p = parts[(std::size_t)it->second];
        p.count++;
        for (int v = 0; v < 9; v++)
        {
            p.low[v % 3] = std::min(p.low[v % 3], out.at[i][(std::size_t)v]), p.high[v % 3] = std::max(p.high[v % 3], out.at[i][(std::size_t)v]);
            low[v % 3] = std::min(low[v % 3], out.at[i][(std::size_t)v]), high[v % 3] = std::max(high[v % 3], out.at[i][(std::size_t)v]);
        }
    }
    if (floor != nullptr)                                   /* a garden behind the windows makes a room look bigger than it is */
        low[0] = floor[0] - 250.0f, low[2] = floor[1] - 250.0f, high[0] = floor[2] + 250.0f, high[2] = floor[3] + 250.0f;
    for (Part &p : parts)
    {
        const std::string name = material(root, p.material);
        const float       wide = p.high[0] - p.low[0], tall = p.high[1] - p.low[1], deep = p.high[2] - p.low[2];
        const float       most = std::max(wide, deep), flat = std::min(wide, deep);
        p.shadow = has(name, { "shadow", "sdw", "kage", "__ray", "light0", "hikari", "_sha0" });
        p.shell = p.shadow || has(name, { "wall", "floor", "__sky", "ceil", "tenjo", "yuka", "kabe", "tree", "ground", "__way", "stair", "kaidan", "pillar", "hasira", "doorframe", "window" }) ||
                  (wide > (high[0] - low[0]) * 0.6f && deep > (high[2] - low[2]) * 0.6f) || (tall > 230.0f && most > 260.0f) || most > 700.0f ||
                  p.high[0] < low[0] || p.low[0] > high[0] || p.high[2] < low[2] || p.low[2] > high[2] ||          /* outside */
                  (tall < 1.5f && most > 60.0f) ||                                                                /* painted on the floor, or a floorboard */
                  (most < 0.5f && tall < 0.5f) || (tall > 180.0f && flat < 3.0f && most > 120.0f);                /* a piece of wallpaper */
    }
    /* What belongs together: a leg is small beside its table, made of the same, and touches it; what lies in a drawer lies in it nearly whole. */
    struct Grown { Part box; std::set<int> materials; std::vector<int> members; float size; };
    std::vector<Grown> grown;
    for (std::size_t i = 0; i < parts.size(); i++)
        if (!parts[i].shell)
            grown.push_back({ parts[i], { parts[i].material }, { (int)i }, parts[i].size() });
    for (bool again = true; again;)
    {
        again = false;
        std::sort(grown.begin(), grown.end(), [](const Grown &a, const Grown &b) { return a.size != b.size ? a.size < b.size : a.box.first < b.box.first; });
        for (std::size_t i = 0; i < grown.size();)
        {
            const Grown &a = grown[i];
            Grown       *best = nullptr;
            float        most = 0.0f;
            for (Grown &b : grown)
            {
                if (&b == &a || b.size < a.size)
                    continue;
                const float share = shareIn(a.box, b.box);
                if (share <= 0.0f)
                    continue;
                const bool same = std::any_of(a.materials.begin(), a.materials.end(), [&](int m) { return b.materials.count(m) != 0; });
                bool       fits = share >= 0.7f || (same && (share >= 0.3f || a.size < 0.4f * b.size || a.size < 12000.0f));
                for (int k = 0; k < 3 && share < 0.7f; k++)         /* a row of things that touch isn't one thing */
                    fits = fits && std::max(a.box.high[k], b.box.high[k]) - std::min(a.box.low[k], b.box.low[k]) < 320.0f;
                if (fits && share + (same ? 1.0f : 0.0f) > most)
                    most = share + (same ? 1.0f : 0.0f), best = &b;
            }
            if (best == nullptr)
            {
                i++;
                continue;
            }
            for (int k = 0; k < 3; k++)
                best->box.low[k] = std::min(best->box.low[k], a.box.low[k]), best->box.high[k] = std::max(best->box.high[k], a.box.high[k]);
            best->materials.insert(a.materials.begin(), a.materials.end());
            best->members.insert(best->members.end(), a.members.begin(), a.members.end());
            best->size = best->box.size();
            grown.erase(grown.begin() + (long)i);
            again = true;
        }
    }
    std::vector<int> home(parts.size(), Apart::SHELL);
    for (const Grown &g : grown)
    {
        if (std::max(g.box.high[0] - g.box.low[0], g.box.high[2] - g.box.low[2]) > 450.0f)       /* it belongs to the house */
            continue;
        Piece piece;
        std::copy_n(g.box.low, 3, piece.low);
        std::copy_n(g.box.high, 3, piece.high);
        const int look = *std::max_element(g.members.begin(), g.members.end(), [&](int a, int b) { return parts[(std::size_t)a].size() < parts[(std::size_t)b].size(); });
        piece.words = plain(material(root, parts[(std::size_t)look].material));
        piece.number = parts[(std::size_t)g.members[0]].first;
        for (const int m : g.members)
            piece.number = std::min(piece.number, parts[(std::size_t)m].first);
        for (const int m : g.members)
            home[(std::size_t)m] = piece.number;
        out.pieces.push_back(piece);
    }
    out.of.resize(out.at.size());
    for (std::size_t i = 0; i < out.at.size(); i++)
        out.of[i] = parts[(std::size_t)part[i]].shadow ? (int)Apart::SHADOW : home[(std::size_t)part[i]];
    std::sort(out.pieces.begin(), out.pieces.end(), [](const Piece &a, const Piece &b) { return a.number < b.number; });
    /* a painted shadow belongs to the piece it is nearest to */
    out.under.assign(out.at.size(), Apart::SHELL);
    for (std::size_t i = 0; i < out.at.size(); i++)
    {
        if (out.of[i] != Apart::SHADOW)
            continue;
        const auto &t = out.at[i];
        const float p[3] = { (t[0] + t[3] + t[6]) / 3.0f, (t[1] + t[4] + t[7]) / 3.0f, (t[2] + t[5] + t[8]) / 3.0f };
        float       least = 45.0f;
        for (const Piece &g : out.pieces)
        {
            float d = 0.0f;
            for (int k = 0; k < 3; k++)
                d += std::pow(std::max({ 0.0f, g.low[k] - p[k], p[k] - g.high[k] }), 2.0f);
            d = std::sqrt(d) + (g.high[1] - g.low[1] < 12.0f ? 10.0f : 0.0f);
            if (d < least)
                least = d, out.under[i] = g.number;
        }
    }
    return out;
}

/* ---- the room she is in ---- */

namespace
{
/* The piece that has this triangle: the rules may have put it into a bigger one since the file was written. */
int home(int number)
{
    return number >= 0 && number < (int)s_room.of.size() && s_room.of[(std::size_t)number] >= 0 ? s_room.of[(std::size_t)number] : -1;
}

void opens()
{
    if (s_apart || s_root == nullptr)
        return;
    s_apart = true;
    float      box[4];
    const bool there = floorcut::extent(box);
    RosePan_I3dMeshUnshare(const_cast<I3rRoot *>(s_root), [](std::size_t size) {
        s_lists.push_back(g_utlMemory.alloc((int)size, 1));
        return s_lists.back();
    });
    s_room = takeApart(s_root, (const float *)model(0).m_mat_model, there ? box : nullptr);
    storyHolds(&s_room.pieces);
    RosePan_I3dMeshTriangles(s_root, (const float *)model(0).m_mat_model, [](const RosePan_I3dTriangle &t) {
        Triangle mine{ {}, t.count };
        std::copy_n(t.marks, t.count, mine.marks);
        s_marks.push_back(mine);
    });
}

void leavesOf(const I3cRoot *root, I3cTree *tree, const std::function<void(I3cTree *)> &take)
{
    const int count = tree->m_info & 0x7fff;
    if ((tree->m_info & 0x8000) != 0)
    {
        take(tree);
        return;
    }
    auto *child = (I3cTree *)i3cPtr(root, tree->m_child);
    for (int i = 0; child != nullptr && i < count; i++)
        leavesOf(root, &child[i], take);
}

void wallsBack()
{
    MagScene &scene = g_magSystem.m_scene;
    for (const int id : s_own)
        scene.removePrivateColli(id);
    s_own.clear();
    if (s_walls.empty())
        return;
    const I3cRoot *root = model(2).m_i3c_root;
    if (root != s_wallsOf)                      /* the whole chapter was thrown away, and this room with it: nothing is left to put right */
        s_walls.clear();
    for (const Wall &w : s_walls)
    {
        w.leaf->m_info = w.info;
        std::copy(w.triangles.begin(), w.triangles.end(), (I3cTri *)i3cPtr(root, w.leaf->m_child));
    }
    s_walls.clear();
    wallsForget();
}

struct Face { float at[3][3], n[3], middle[3]; };

Face faceOf(const float (&p)[3][3])
{
    Face  f;
    float a[3], b[3];
    std::memcpy(f.at, p, sizeof(f.at));
    for (int k = 0; k < 3; k++)
        a[k] = p[1][k] - p[0][k], b[k] = p[2][k] - p[0][k], f.middle[k] = (p[0][k] + p[1][k] + p[2][k]) / 3.0f;
    f.n[0] = a[1] * b[2] - a[2] * b[1], f.n[1] = a[2] * b[0] - a[0] * b[2], f.n[2] = a[0] * b[1] - a[1] * b[0];
    const float size = std::max(std::sqrt(f.n[0] * f.n[0] + f.n[1] * f.n[1] + f.n[2] * f.n[2]), 1e-6f);
    for (float &v : f.n)
        v /= size;
    return f;
}

/* Is there something to be seen where this wall is, that stays? */
bool explained(const Face &wall, const std::vector<Face> &seen)
{
    for (const Face &f : seen)
    {
        if (std::fabs(f.n[0] * wall.n[0] + f.n[1] * wall.n[1] + f.n[2] * wall.n[2]) < 0.9f)
            continue;
        const float far = (wall.middle[0] - f.middle[0]) * f.n[0] + (wall.middle[1] - f.middle[1]) * f.n[1] + (wall.middle[2] - f.middle[2]) * f.n[2];
        if (std::fabs(far) > 9.0f)
            continue;
        bool in = true;
        for (int k = 0; k < 3; k++)
            in = in && wall.middle[k] > std::min({ f.at[0][k], f.at[1][k], f.at[2][k] }) - 6.0f && wall.middle[k] < std::max({ f.at[0][k], f.at[1][k], f.at[2][k] }) + 6.0f;
        if (in)
            return true;
    }
    return false;
}

/* The walls that only stood for hidden furniture go. */
void wallsGo()
{
    MagScene &scene = g_magSystem.m_scene;
    DogModel &walls = model(2);
    if (!walls.isAlive() || walls.m_i3c_root == nullptr || walls.m_mat_model == nullptr || walls.m_colli_tbl == nullptr)
        return;
    std::vector<const Piece *> gone;
    for (const Piece &p : s_room.pieces)
        if (s_hidden.count(p.number) != 0 && p.high[1] - p.low[1] > 10.0f)
            gone.push_back(&p);
    if (gone.empty())
        return;
    const auto near = [](const Piece &p, const float *at, float by) {
        return at[0] > p.low[0] - by && at[0] < p.high[0] + by && at[2] > p.low[2] - by && at[2] < p.high[2] + by && at[1] < p.high[1] + 8.0f;     /* they reach higher than what is seen */
    };
    std::vector<Face> seen;                                 /* what stays and is near */
    for (std::size_t i = 0; i < s_room.at.size(); i++)
    {
        const int of = s_room.of[i];
        if (of == Apart::SHADOW || (of >= 0 && s_hidden.count(of) != 0))
            continue;
        float p[3][3];
        std::memcpy(p, s_room.at[i].data(), sizeof(p));
        const Face f = faceOf(p);
        for (const Piece *g : gone)
            if (std::max({ p[0][0], p[1][0], p[2][0] }) > g->low[0] - 70.0f && std::min({ p[0][0], p[1][0], p[2][0] }) < g->high[0] + 70.0f &&
                std::max({ p[0][2], p[1][2], p[2][2] }) > g->low[2] - 70.0f && std::min({ p[0][2], p[1][2], p[2][2] }) < g->high[2] + 70.0f)
            {
                seen.push_back(f);
                break;
            }
    }
    const I3cRoot *root = walls.m_i3c_root;
    s_wallsOf = root;
    const I3cNode *nodes = (const I3cNode *)i3cPtr(root, root->m_node);
    int            taken = 0;
    for (int i = 0; i < root->m_num_node; i++)
    {
        if (nodes[i].m_enable == 0 || walls.m_colli_tbl[i] == 0xffff)
            continue;
        const float   *matrix = (const float *)&walls.m_mat_model[walls.m_colli_tbl[i]];
        const I3cPart *part = (const I3cPart *)i3cPtr(root, nodes[i].m_part);
        for (int j = 0; j < nodes[i].m_num_part; j++)
        {
            const float *corners = (const float *)i3cPtr(root, part[j].m_vertex);
            leavesOf(root, (I3cTree *)i3cPtr(root, part[j].m_tree), [&](I3cTree *leaf) {
                auto               *list = (I3cTri *)i3cPtr(root, leaf->m_child);
                const int           count = leaf->m_info & 0x7fff;
                std::vector<I3cTri> stay, go;
                for (int t = 0; t < count; t++)
                {
                    float p[3][3];
                    for (int v = 0; v < 3; v++)
                        through(matrix, corners + (std::size_t)list[t].m_vtx[v] * 4, p[v]);
                    const Face f = faceOf(p);
                    bool       leaves = false;
                    for (const Piece *g : gone)
                        leaves = leaves || (near(*g, p[0], 12.0f) && near(*g, p[1], 12.0f) && near(*g, p[2], 12.0f) &&
                                            (std::fabs(f.n[1]) < 0.5f || f.middle[1] < g->high[1] - 10.0f));      /* the floor itself stays */
                    (leaves && !explained(f, seen) ? go : stay).push_back(list[t]);
                }
                if (go.empty())
                    return;
                s_walls.push_back({ leaf, leaf->m_info, std::vector<I3cTri>(list, list + count) });
                std::copy(stay.begin(), stay.end(), list);
                leaf->m_info = (u_short)((leaf->m_info & 0x8000) | stay.size());
                taken += (int)go.size();
            });
        }
    }
    wallsForget();
    /* the wall behind: it is seen, but perhaps only the furniture before it kept her away from it */
    std::vector<std::array<float, 5>> lines;                /* x z, x z, floor */
    for (const Face &f : seen)
        if (std::fabs(f.n[1]) < 0.3f)
            for (const Piece *g : gone)
            {
                const float at = g->high[1] - 112.0f;       /* where she is stopped (furnish.cpp) */
                float       cut[2][3];
                int         n = 0;
                for (int v = 0; v < 3 && n < 2; v++)
                {
                    const float *a = f.at[v], *b = f.at[(v + 1) % 3];
                    if ((a[1] < at) == (b[1] < at))
                        continue;
                    const float t = (at - a[1]) / (b[1] - a[1]);
                    for (int k = 0; k < 3; k++)
                        cut[n][k] = a[k] + (b[k] - a[k]) * t;
                    n++;
                }
                if (n < 2)
                    continue;
                float from = 0.0f, to = 1.0f;               /* only the part beside the piece */
                for (const int k : { 0, 2 })
                {
                    const float d = cut[1][k] - cut[0][k], lo = g->low[k] - 45.0f, hi = g->high[k] + 45.0f;
                    if (std::fabs(d) < 0.01f)
                    {
                        if (cut[0][k] < lo || cut[0][k] > hi)
                            to = -1.0f;
                        continue;
                    }
                    const float s = (lo - cut[0][k]) / d, e = (hi - cut[0][k]) / d;
                    from = std::max(from, std::min(s, e));
                    to = std::min(to, std::max(s, e));
                }
                const float x0 = cut[0][0] + (cut[1][0] - cut[0][0]) * from, z0 = cut[0][2] + (cut[1][2] - cut[0][2]) * from;
                const float x1 = cut[0][0] + (cut[1][0] - cut[0][0]) * to, z1 = cut[0][2] + (cut[1][2] - cut[0][2]) * to;
                if (to <= from || std::hypot(x1 - x0, z1 - z0) < 4.0f)
                    continue;
                float          pos[4] = { (x0 + x1) * 0.5f - f.n[0] * 22.0f, at, (z0 + z1) * 0.5f - f.n[2] * 22.0f, 1.0f }, dir[4] = { f.n[0] * 44.0f, 0.0f, f.n[2] * 44.0f, 1.0f };
                MagSceneRayHit hit = {};
                if (const float t = scene.castRay(&hit, pos, dir, 0); t >= 0.0f && t <= 1.0f)
                    continue;
                bool joined = false;                        /* on with the line before, when it is the same one */
                for (auto &l : lines)
                {
                    const float dx = l[2] - l[0], dz = l[3] - l[1], far = std::max(std::hypot(dx, dz), 0.01f);
                    const auto  off = [&](float x, float z) { return std::fabs((x - l[0]) * dz - (z - l[1]) * dx) / far; };
                    if (off(x0, z0) > 1.5f || off(x1, z1) > 1.5f)
                        continue;
                    const float s = ((x0 - l[0]) * dx + (z0 - l[1]) * dz) / far, e = ((x1 - l[0]) * dx + (z1 - l[1]) * dz) / far;
                    const float a = std::min(s, e), b = std::max(s, e);
                    if (b < -3.0f || a > far + 3.0f)
                        continue;
                    const float na = std::min(a, 0.0f), nb = std::max(b, far), ox = l[0], oz = l[1];
                    l = { ox + dx / far * na, oz + dz / far * na, ox + dx / far * nb, oz + dz / far * nb, l[4] };
                    joined = true;
                    break;
                }
                if (!joined)
                    lines.push_back({ x0, z0, x1, z1, g->high[1] });
            }
    int left = 0;
    for (const MagSceneVecPair &w : scene.m_vec_pair)
        left += w.m_a[1] == w.m_b[1];
    for (const auto &l : lines)
        if (left-- > 60)
        {
            const float a[4] = { l[0], l[4] + 4.0f, l[1], 0.0f }, b[4] = { l[2], l[4] - 180.0f, l[3], 0.0f };
            s_own.push_back(scene.addPrivateColli(a, b));
        }
    if (std::getenv("ROR15_LOG") != nullptr)
        std::fprintf(stderr, "ror15oldthings %zu pieces hidden: %d walls of theirs taken out, %zu put behind them\n", gone.size(), taken, s_own.size());
}
} // namespace

const std::vector<Piece> &pieces()
{
    opens();
    return s_room.pieces;
}

void oldComes()
{
    s_root = model(0).m_i3r_root;
}

void oldLeaves(bool stays)                      /* stays: only we go (the switch), and the room's model uses the lists for as long as it is there */
{
    wallsBack();
    if (!stays)
    {
        for (void *list : s_lists)
            g_utlMemory.free(list);
        s_lists.clear();
    }
    s_root = nullptr;
    s_apart = false;
    s_room = Apart();
    s_marks.clear();
    s_hidden.clear();
}

void oldHides(const std::set<int> &hidden)
{
    if (hidden.empty() && s_hidden.empty())
        return;
    if (s_root != model(0).m_i3r_root)          /* the room is gone already */
    {
        wallsBack();
        s_hidden.clear();
        s_marks.clear();
        return;
    }
    opens();
    std::set<int> now;
    for (const int number : hidden)
        if (const int piece = home(number); piece >= 0)
            now.insert(piece);
    if (now == s_hidden)
        return;
    wallsBack();
    s_hidden = now;
    for (std::size_t i = 0; i < s_room.of.size() && i < s_marks.size(); i++)
    {
        const int of = s_room.of[i];
        const int whose = of == Apart::SHADOW ? s_room.under[i] : of;                    /* the shadow that was painted under it goes too */
        const bool hide = whose >= 0 && now.count(whose) != 0;
        for (int k = 0; k < s_marks[i].count; k++)
            *s_marks[i].marks[k] = (unsigned short)((*s_marks[i].marks[k] & 0x7fff) | (hide ? 0x8000 : 0));
    }
    wallsGo();
}

bool oldGone(float x, float y, float z)
{
    for (const Piece &p : s_room.pieces)
        if (s_hidden.count(p.number) != 0 && x > p.low[0] - 40.0f && x < p.high[0] + 40.0f && z > p.low[2] - 40.0f && z < p.high[2] + 40.0f && std::fabs(y - p.high[1]) < 50.0f)
            return true;
    return false;
}

void oldNear(const float *low, const float *high, std::vector<std::array<float, 9>> *out)
{
    opens();
    for (std::size_t i = 0; i < s_room.at.size(); i++)
        if (const int of = s_room.of[i]; of != Apart::SHADOW && (of < 0 || s_hidden.count(of) == 0) && inBox(s_room.at[i].data(), low, high))
        {
            out->emplace_back();
            std::copy_n(s_room.at[i].data(), 9, out->back().data());
        }
}

bool oldLook(const float *eye, const float *way, Hit *hit, int without)
{
    opens();
    for (std::size_t i = 0; i < s_room.at.size(); i++)
    {
        const int of = s_room.of[i];
        if (of == Apart::SHADOW || (of >= 0 && (of == without || s_hidden.count(of) != 0)))
            continue;
        const float *t = s_room.at[i].data();
        meets(t, t + 3, t + 6, eye, way, of >= 0 ? Hit::OLD : Hit::ROOM, of, hit);
    }
    return hit->kind != Hit::NOTHING;
}

/* ---- a piece alone ---- */

u_char *packStart(std::vector<long long> &file)
{
    return (u_char *)file.data() + (64 - (std::uintptr_t)file.data() % 64) % 64;
}

/* Many packs don't say how long their files are: up to where the next one begins. */
static std::size_t sizeOf(const BedPfh &pack, int file)
{
    if (pack.m_size != nullptr)
        return (std::size_t)pack.m_size[file];
    int end = pack.getTotalSize();
    for (int i = 0; i < pack.getNumFile(); i++)
        if (pack.m_offset[i] > pack.m_offset[file])
            end = std::min(end, pack.m_offset[i]);
    return (std::size_t)(end - pack.m_offset[file]);
}

/* A room's model from the disc, ready to be looked at. */
struct Loaded
{
    void                      *disc = nullptr;
    BedPfh                     room, pictures;
    I3rRoot                   *root = nullptr;
    std::vector<I3dMatrixF4x4> pose;
    float                      floor[4];        /* where people walk; the same rules for a room she is in and one she isn't */
    bool                       walked = false;
    const char                *why = "";
    Apart apart() const { return takeApart(root, (const float *)pose.data(), walked ? floor : nullptr); }
    ~Loaded()
    {
        if (disc != nullptr)
            g_utlMemory.free(disc);
    }
};

/* Where people walk in a room that isn't there: x0 z0 x1 z1. */
static bool walkedBox(const BedPfh &all, float *box)
{
    const int map = all.getFileIndex("sector.sec");
    if (map < 0)
        return false;
    const auto *file = (const u_char *)all.getFile(map);
    u_int       at;
    std::memcpy(&at, file + 4, 4);                  /* the first of its four layers: a head, the sectors, the cells */
    const auto *head = (const SctLayerHead *)(file + at);
    const auto *cells = (const GamSecta *)((const u_char *)(head + 1) + sizeof(SctSector) * (std::size_t)std::max(head->m_sector_num, 0));
    const bool  walked = at != 0 && head->m_cell_num > 0;
    box[0] = box[1] = 1e9f, box[2] = box[3] = -1e9f;
    for (int i = 0; walked && i < head->m_cell_num; i++)
        box[0] = std::min(box[0], cells[i].m_x0), box[1] = std::min(box[1], cells[i].m_z0), box[2] = std::max(box[2], cells[i].m_x1), box[3] = std::max(box[3], cells[i].m_z1);
    return walked;
}

static bool load(const std::string &unit, Loaded *out)
{
    MagScene  &scene = g_magSystem.m_scene;
    const int  no = scene.m_map_loader.m_index.find(unit.c_str());
    BEDMEMINFO memory;
    g_utlMemory.getInfo(&memory);
    out->why = no < 0 || scene.m_map_loader.m_index.m_size[no] <= 0 ? "no such room" : memory.m_max_free < scene.m_map_loader.m_index.m_size[no] + (2 << 20) ? "no memory" : "";
    if (*out->why != '\0' || (out->disc = scene.m_map_loader.loadByName(unit.c_str())) == nullptr)
        return false;
    const BedPfh all(out->disc);
    out->room = BedPfh(all.getFile(0));
    out->pictures = BedPfh(out->room.getFile(0));
    out->root = (I3rRoot *)out->room.getFile(1);
    if (out->room.getNumFile() < 2 || i3rRelocate(out->root) != I3D_OK || out->root->m_item.getNumChild() < 4)
    {
        out->why = "not a model";
        return false;
    }
    std::vector<I3dMatrixF4x4> local((std::size_t)i3rGetNumNode(out->root));
    out->pose.resize(local.size());
    i3rCopyLocalBasicTransform(out->root, local.data());
    i3rConvertLocalToModel(out->root, out->pose.data(), local.data());
    out->walked = walkedBox(all, out->floor);
    return true;
}

/* ---- the room behind a door ---- */

static std::vector<void *> s_nextLists;         /* memory of the game that its model uses */

int oldHidesNext(DogModel &next, const BedPfh &files, const std::set<int> &hidden)
{
    oldNextGoes();
    if (hidden.empty() || next.m_i3r_root == nullptr || next.m_mat_model == nullptr)
        return 0;
    const Timed timed("hides furniture next door");
    float       box[4];
    const bool  walked = walkedBox(files, box);
    RosePan_I3dMeshUnshare(next.m_i3r_root, [](std::size_t size) {
        s_nextLists.push_back(g_utlMemory.alloc((int)size, 1));
        return s_nextLists.back();
    });
    const float  *nodes = (const float *)next.m_mat_model;
    const Apart   apart = takeApart(next.m_i3r_root, nodes, walked ? box : nullptr);
    std::set<int> gone;
    for (const int number : hidden)
        if (number >= 0 && number < (int)apart.of.size() && apart.of[(std::size_t)number] >= 0)
            gone.insert(apart.of[(std::size_t)number]);
    std::size_t at = 0;
    RosePan_I3dMeshTriangles(next.m_i3r_root, nodes, [&](const RosePan_I3dTriangle &t) {
        const int of = apart.of[at], whose = of == Apart::SHADOW ? apart.under[at] : of;
        at++;
        if (whose >= 0 && gone.count(whose) != 0)
            for (int k = 0; k < t.count; k++)
                *t.marks[k] = (unsigned short)(*t.marks[k] | 0x8000);
    });
    return (int)gone.size();
}

void oldNextGoes()
{
    for (void *list : s_nextLists)
        g_utlMemory.free(list);
    s_nextLists.clear();
}

std::vector<Piece> piecesOf(const std::string &unit)
{
    Loaded all;
    return load(unit, &all) ? all.apart().pieces : std::vector<Piece>();
}

Cut cutOut(const std::string &unit, int number)
{
    constexpr std::size_t  TAIL = 64 << 10;         /* for lists that were shared */
    const Timed            timed("cuts a piece out of a room");
    Cut                    cut;
    std::vector<long long> out;
    Loaded                 all_of;
    const auto             fails = [&](const char *why) {
        std::fprintf(stderr, "ror15oldthings no piece %d of %s: %s\n", number, unit.c_str(), why);
        return cut;
    };
    if (!load(unit, &all_of))
        return fails(all_of.why);
    const BedPfh  &room = all_of.room, &pictures = all_of.pictures;
    I3rRoot *const root = all_of.root;
    const float   *nodes = (const float *)all_of.pose.data();
    const Apart         apart = all_of.apart();
    const int           piece = number >= 0 && number < (int)apart.of.size() ? apart.of[(std::size_t)number] : -1;
    std::set<int>       materials;
    int                 at = 0;
    if (piece < 0)
        return fails("this triangle belongs to no piece");
    RosePan_I3dMeshTriangles(root, nodes, [&](const RosePan_I3dTriangle &t) {
        if (apart.of[(std::size_t)at++] == piece)
            materials.insert(t.material);
    });
    /* only the pictures it needs */
    std::vector<int> files;
    const I3rItem   &all = root->m_item.getChildren()[0];
    for (const int m : materials)
        if (m >= 0 && (u_int)m < all.getNumChild() && all.getChildren()[m].getNumChild() != 0)
        {
            const I3rItem &layers = all.getChildren()[m].getChildren()[0];
            for (u_int l = 0; l < layers.getNumChild(); l++)
                if (const auto *layer = (const I3rLayerData *)layers.getChildren()[l].getData(); layer != nullptr && layer->m_tex_name != 0)
                    if (const int f = pictures.getFileIndex((const char *)i3rPtr(&layer->m_tex_name)); f >= 0 && std::find(files.begin(), files.end(), f) == files.end())
                        files.push_back(f);
        }
    if (files.empty())
        return fails("no pictures");
    i3rUnrelocate(root);                                                                /* it is moved: its places have to count from its start again */
    const auto up = [](std::size_t n) { return (n + 63) / 64 * 64; };
    std::size_t words = 0, inner = 0;
    for (const int f : files)
        words += std::strlen(pictures.getFileName(f)) + 1, inner += up(sizeOf(pictures, f));
    const std::size_t head = up(0x20 + files.size() * 8 + words), first = up(0x20 + 16 + 8), model = sizeOf(room, 1);
    out.assign((first + head + inner + up(model) + TAIL + 64) / 8 + 8, 0);
    u_char *const to = packStart(out);
    const auto    starts = [&](u_char *p, std::size_t total, int flags, int count) {
        auto *h = (BedPfhHead *)p;
        h->m_id = 0x4b505452;
        h->m_total_size = (int)total;
        h->m_flags = (short)flags;
        h->_0c = 64;
        h->m_num_file = (short)count;
        return (int *)(h + 1);
    };
    int *table = starts(to, first + head + inner + up(model), 3, 2);
    table[0] = (int)(head + inner), table[1] = (int)model, table[2] = (int)first, table[3] = (int)(first + head + inner);
    u_char *const pack = to + first;
    table = starts(pack, head + inner, (short)0x8003, (int)files.size());
    std::size_t place = head;
    char       *word = (char *)(table + files.size() * 2);
    for (std::size_t i = 0; i < files.size(); i++)
    {
        const int f = files[i];
        table[i] = (int)sizeOf(pictures, f);
        table[files.size() + i] = (int)place;
        std::memcpy(pack + place, pictures.getFile(f), sizeOf(pictures, f));
        place += up(sizeOf(pictures, f));
        std::strcpy(word, pictures.getFileName(f));
        word += std::strlen(word) + 1;
    }
    /* its own copy of the room's model, in which only its triangles are left */
    auto *const own = (I3rRoot *)(to + first + head + inner);
    std::memcpy(own, root, model);
    i3rRelocate(own);
    u_char *tail = (u_char *)own + up(model), *const end = tail + TAIL;
    RosePan_I3dMeshUnshare(own, [&](std::size_t size) -> void * {
        u_char *const mine = tail;
        if (mine + size > end)
            return nullptr;
        tail += (size + 15) / 16 * 16;
        return mine;
    });
    std::set<const I3rItem *> batches, used;
    at = 0;
    RosePan_I3dMeshTriangles(own, nodes, [&](const RosePan_I3dTriangle &t) {
        batches.insert(t.batch);
        if (apart.of[(std::size_t)at++] == piece)
            used.insert(t.batch);
        else
            for (int k = 0; k < t.count; k++)
                *t.marks[k] |= 0x8000;
    });
    for (const I3rItem *b : batches)
        if (used.count(b) == 0)
            cut.idle.push_back((std::size_t)((const u_char *)b - (const u_char *)own));
    cut.file = std::move(out);
    return cut;
}
} // namespace ror15::furnish
