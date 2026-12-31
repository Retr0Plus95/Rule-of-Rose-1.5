/* She goes her way on foot, for tests that play the story: to a place, through the door to a room, to whatever a script of the room
 * waits for. Along the floor's own cells, as Brown finds his way; the stick is pushed, nothing carries her. */
#include "ror15/ask.h"
#include "ror15/ways.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"

#include "game/gamman.h"
#include "game/gamstat.h"
#include "game/gamtrg.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"
#include "sct/sctlayer.h"
#include "sequence/sequence.h"
#include "utl/utlfind.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <sstream>
#include <functional>
#include <cstring>
#include <string>
#include <queue>
#include <vector>

namespace ror15
{
namespace
{
constexpr u_int INSIDE = 0x1, CORNERS = 0x40000, NEAR = 0x1000, FACING = 0x8, FACES = 0x4000, CROSS = 0x10, USED = 0x40, HIGH = 0x100;      /* the conditions of a trigger */
constexpr unsigned BUTTON = 1u << 5;                                                          /* Cross, in the order of libpad.cpp */
float s_heading = 0.0f;                     /* into the way out she walks to */

struct Way
{
    std::vector<std::vector<float>> points;
    std::size_t next = 0;
    float       to[2] = {};
    int         room = -1, stuck = 0, tries = 0;
    float       was[2] = {}, then[2] = {};
    int         steps = 0;
    std::vector<std::pair<float, float>> hung;      /* corners she got no further at: the next way goes round them */
};
Way s_way;
int s_pressed, s_room, s_calm, s_seen, s_opened;
int         s_again;                            /* how often a door didn't open */
int         s_near;                             /* how long she tries to stand in the middle of the place */
u_int s_trigger;
int   s_gone, s_behind, s_stepBefore;         /* without her, here and in the next room; the story's step at the beginning of the order */

std::string say(const char *format, ...)
{
    char    out[300];
    va_list args;
    va_start(args, format);
    std::vsnprintf(out, sizeof(out), format, args);
    va_end(args);
    return out;
}

const float *her()
{
    return g_magSystem.m_scene.m_pc.m_actor->m_trans;
}

/* Does a wall she can't step over cross this line? */
bool walled(const float *a, const float *b)
{
    const auto side = [](float ax, float az, float bx, float bz, float x, float z) { return (bx - ax) * (z - az) - (bz - az) * (x - ax); };
    for (const std::array<float, 6> &w : wallsHere())
    {
        if (w[4] > a[1] - 30.0f || w[5] < a[1] - 150.0f)        /* up is minus: under her knee, over her head */
            continue;
        if (std::max(w[0], w[2]) < std::min(a[0], b[0]) || std::min(w[0], w[2]) > std::max(a[0], b[0]) || std::max(w[1], w[3]) < std::min(a[2], b[2]) ||
            std::min(w[1], w[3]) > std::max(a[2], b[2]))
            continue;
        if (side(a[0], a[2], b[0], b[2], w[0], w[1]) * side(a[0], a[2], b[0], b[2], w[2], w[3]) <= 0.0f &&
            side(w[0], w[1], w[2], w[3], a[0], a[2]) * side(w[0], w[1], w[2], w[3], b[0], b[2]) <= 0.0f)
            return true;
    }
    return false;
}

/* Room for her shoulders all along this line? */
bool open(const float *a, const float *b)
{
    const float dx = b[0] - a[0], dz = b[2] - a[2], far = std::hypot(dx, dz);
    if (far < 1.0f)
        return true;
    const float nx = dz / far * 18.0f, nz = -dx / far * 18.0f;
    float       y = a[1];
    if (walled(a, b))
        return false;
    for (float at = 0.0f; at <= far; at += 15.0f)
    {
        for (const float side : { 0.0f, 1.0f, -1.0f })
        {
            const float p[4] = { a[0] + dx * at / far + nx * side, y, a[2] + dz * at / far + nz * side, 1.0f };
            const GamSecta *cell = g_gamMan.pickSectaCell(p, 0);
            if (cell == nullptr || (cell->m_flags & SCT_CELL_BLOCKED) != 0)
                return false;
            if (side == 0.0f)
                y = g_gamMan.getFloorY(p);
        }
    }
    return std::fabs(y - b[1]) < 60.0f;
}

/* The cell under a place, or the nearest one to it. */
const GamSecta *cellAt(float x, float y, float z)
{
    const float p[4] = { x, y, z, 1.0f };
    const SctLayer &floor = g_magSystem.m_scene.m_8542c.m_list[0];
    if (const GamSecta *cell = g_gamMan.pickSectaCell(p, 0); cell != nullptr && (cell->m_flags & SCT_CELL_BLOCKED) == 0)
        return cell;
    const GamSecta *best = nullptr;
    float           least = 1.0e9f;
    for (int n = 0; floor.m_head != nullptr && n < floor.m_head->m_cell_num; n++)
    {
        const GamSecta &c = floor.m_cells[n];
        const float     far = std::hypot(c.m_pos[0] - x, c.m_pos[2] - z, 3.0f * (c.m_pos[1] - y));
        if ((c.m_flags & SCT_CELL_BLOCKED) == 0 && far < least)
        {
            least = far;
            best = &c;
        }
    }
    return best;
}

/* The cells from one to another, the shortest way; empty: none. The game's own search (findSectaPath) goes by sectors and gives up in the
 * big places outside. */
std::string s_why;                          /* there is no way: how far there is one */

std::vector<int> way(int from, int to)
{
    const SctLayer    &floor = g_magSystem.m_scene.m_8542c.m_list[0];
    const int          all = floor.m_head != nullptr ? floor.m_head->m_cell_num : 0;
    std::vector<float> far((std::size_t)all, 1.0e9f);
    std::vector<int>   before((std::size_t)all, -1), out;
    if (from < 0 || to < 0 || from >= all || to >= all)
        return out;
    std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<>> front;
    far[(std::size_t)from] = 0.0f;
    front.push({ 0.0f, from });
    while (!front.empty())
    {
        const auto [cost, here] = front.top();
        front.pop();
        if (here == to)
            break;
        if (cost > far[(std::size_t)here])
            continue;
        const GamSecta &c = floor.m_cells[here];
        for (int d = 0; d < 4; d++)             /* over the edges: the corners would scrape her shoulders */
        {
            const int n = c.m_next[d];
            if (n < 0 || n >= all || (floor.m_cells[n].m_flags & SCT_CELL_BLOCKED) != 0)
                continue;
            float next = cost + std::hypot(floor.m_cells[n].m_pos[0] - c.m_pos[0], floor.m_cells[n].m_pos[2] - c.m_pos[2]);
            if (next >= far[(std::size_t)n])
                continue;
            if (walled(c.m_pos, floor.m_cells[n].m_pos))            /* the cells don't know the walls, nor a closed gate; the steps of stairs look like walls */
                next += 3000.0f;
            for (const auto &[x, z] : s_way.hung)
                if (std::hypot(floor.m_cells[n].m_pos[0] - x, floor.m_cells[n].m_pos[2] - z) < 70.0f)
                    next += 1000.0f;
            if (next >= far[(std::size_t)n])
                continue;
            far[(std::size_t)n] = next;
            before[(std::size_t)n] = here;
            front.push({ next, n });
        }
    }
    if (far[(std::size_t)to] > 1.0e8f)
    {
        int   nearest = from, reached = 0;
        float least = 1.0e9f;
        for (int i = 0; i < all; i++)
            if (far[(std::size_t)i] < 1.0e8f)
            {
                reached++;
                const float left = std::hypot(floor.m_cells[i].m_pos[0] - floor.m_cells[to].m_pos[0], floor.m_cells[i].m_pos[2] - floor.m_cells[to].m_pos[2]);
                if (left < least)
                {
                    least = left;
                    nearest = i;
                }
            }
        s_why = say("%d of %d cells can be reached, the nearest one at %.0f %.0f, the goal's at %.0f %.0f", reached, all, floor.m_cells[nearest].m_pos[0],
                    floor.m_cells[nearest].m_pos[2], floor.m_cells[to].m_pos[0], floor.m_cells[to].m_pos[2]);
        return out;
    }
    for (int i = to; i != -1 && i != from; i = before[(std::size_t)i])
        out.insert(out.begin(), i);
    return out;
}

bool plan(float x, float z, float y)
{
    s_way.points.clear();
    s_way.next = 0;
    s_way.to[0] = x;
    s_way.to[1] = z;
    s_way.room = g_gamMan.m_wrdNo;
    const float     goal[4] = { x, y, z, 1.0f };
    const SctLayer &floor = g_magSystem.m_scene.m_8542c.m_list[0];
    const GamSecta *from = cellAt(her()[0], her()[1], her()[2]), *to = cellAt(x, y, z);
    if (floor.m_head == nullptr || floor.m_head->m_cell_num <= 2)       /* no cells here (1:164), or two that nobody uses (8:129): straight on */
    {
        s_way.points.push_back({ goal[0], y, goal[2] });
        return true;
    }
    if (from == nullptr || to == nullptr)
    {
        s_why = "no floor there";
        return false;
    }
    if (from->m_id != to->m_id)
    {
        const std::vector<int> cells = way((int)(from - floor.m_cells), (int)(to - floor.m_cells));
        if (cells.empty())
            return false;
        for (const int i : cells)
            s_way.points.push_back({ floor.m_cells[i].m_pos[0], floor.m_cells[i].m_pos[1], floor.m_cells[i].m_pos[2] });
    }
    s_way.points.push_back({ goal[0], y, goal[2] });
    return true;
}

/* A step along the way. True: she is there. */
bool follow(GoStep *step, float close, bool run)
{
    const float *at = her();
    const float  left = std::hypot(s_way.to[0] - at[0], s_way.to[1] - at[2]);
    if (left < close && (s_way.points.empty() || std::fabs(s_way.points.back()[1] - at[1]) < 150.0f))      /* not under it or over it */
        return true;
    while (s_way.next + 1 < s_way.points.size() && std::hypot(s_way.points[s_way.next][0] - at[0], s_way.points[s_way.next][2] - at[2]) < 30.0f)
        s_way.next++;
    for (std::size_t n = std::min(s_way.next + 12, s_way.points.size() - 1); n > s_way.next; n--)     /* as far ahead as she could go straight */
        if (open(at, s_way.points[n].data()))
        {
            s_way.next = n;
            break;
        }
    const std::vector<float> &to = s_way.points[std::min(s_way.next, s_way.points.size() - 1)];
    step->way = std::atan2(to[0] - at[0], to[2] - at[2]);
    step->push = run && left > 120.0f ? 1.0f : 0.7f;
    const bool moved = std::hypot(at[0] - s_way.was[0], at[2] - s_way.was[1]) > 1.0f;
    s_way.was[0] = at[0];
    s_way.was[1] = at[2];
    s_way.stuck = moved ? 0 : s_way.stuck + 1;
    if (s_way.stuck > 12)                       /* round the corner she hangs on */
        step->way += (s_way.tries & 1) != 0 ? 1.2f : -1.2f;
    bool hangs = false;                         /* she runs, but on the spot */
    if (++s_way.steps % 45 == 0)
    {
        hangs = s_way.steps > 45 && std::hypot(at[0] - s_way.then[0], at[2] - s_way.then[1]) < 25.0f;
        if (hangs)
            s_way.hung.push_back({ at[0] + 30.0f * std::sin(step->way), at[2] + 30.0f * std::cos(step->way) });
        s_way.then[0] = at[0];
        s_way.then[1] = at[2];
    }
    if (s_way.stuck > 24 || hangs)
    {
        s_way.stuck = 0;
        s_way.tries++;
        const std::vector<std::vector<float>> old = s_way.points;
        const std::size_t                     next = s_way.next;
        if (!plan(s_way.to[0], s_way.to[1], old.back()[1]))     /* pushed off the floor, or shut in for a moment: on along the way she had */
            s_way.points = old, s_way.next = next;
    }
    return false;
}

bool within(const GamAreaTrg &t, const float *p)
{
    return t.m_rect[0] <= p[0] && p[0] <= t.m_rect[2] && t.m_rect[1] <= p[2] && p[2] <= t.m_rect[3];
}

/* The door of a trigger, on whatever floor: a house of more than one has the flags 192, 193, 194 for its floors, from below. */
float doorOf(const GamAreaTrg &t, float x, float z, unsigned *oid)
{
    std::vector<std::pair<float, unsigned>> all;                                       /* height (up is minus) */
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        float at[4] = {};
        if (gamOidType(node->m_data->m_oid) != 9)
            continue;
        node->m_data->getPos(at);
        if (std::hypot(at[0] - x, at[2] - z) < 70.0f)
            all.push_back({ at[1], node->m_data->m_oid });
    }
    if (all.empty())
        return nearestDoor(x, z, oid);
    std::sort(all.begin(), all.end(), std::greater<>());
    const std::size_t floor = (t.m_flags & 0x10000) != 0 && t.m_ftb >= 193 && t.m_ftb <= 194 ? all.size() - 1 : 0;
    *oid = all[floor].second;
    return 0.0f;
}

/* Behind the door of this trigger; -1: none. */
int doorTo(const GamAreaTrg &t)
{
    unsigned oid = 0;
    const bool corners = (t.m_flags & CORNERS) != 0;
    if ((t.m_flags & (INSIDE | CORNERS)) == 0)
        return -1;
    const float x = corners ? (t.m_rect[0] + t.m_rect[2] + t.m_pt2[0] + t.m_pt3[0]) / 4.0f : (t.m_rect[0] + t.m_rect[2]) / 2.0f;
    const float z = corners ? (t.m_rect[1] + t.m_rect[3] + t.m_pt2[1] + t.m_pt3[1]) / 4.0f : (t.m_rect[1] + t.m_rect[3]) / 2.0f;
    if (doorOf(t, x, z, &oid) > (corners ? 700.0f : 70.0f))
        return -1;
    int       param[4], room[2] = { -1, -1 };
    const int here = g_gamMan.getWrdNo();
    g_gamMan.getFchr(oid)->getParam(0x41, param);
    g_gamMan.ctlObjParam((u_int)param[0], 0xc, room, 0);
    return room[0] == here ? room[1] : room[1] == here ? room[0] : room[0] < 0 ? room[1] : room[1] < 0 ? room[0] : -1;
}

SeqList<GamAreaTrg> &triggers()
{
    return g_gamMan.m_area.m_active.m_used;
}

/* Where the object of a trigger is, when it has one. */
bool thingOf(const GamAreaTrg &t, float *at)
{
    if ((t.m_flags & (NEAR | FACES)) == 0 || t.m_oid == 0)
        return false;
    g_gamMan.getObjPos(t.m_oid, at);
    return true;
}

/* The function a trigger starts, as tools/reverse/seqdis.py names it: "touch 9634". */
u_int entryOf(const GamAreaTrg &t)
{
    return (u_int)t.m_entry - (u_int)(uintptr_t)g_sequence.m_base[(t.m_thread >> 30) & 3] + 0x8160;
}

bool listens()
{
    return controlFrame() == gameStep() || controlFrame() + 2 >= gameStep();
}

/* "door to 171 sprint left": from as far away as the room has space she comes straight at it, or on a slant from her left, at this pace, and
 * presses Cross as soon as it counts. False: there is no space for that, or it didn't work; then she goes up to it and stands. */
struct
{
    int   phase = 0, since = 0;
    float door[4] = {}, way = 0.0f;
} s_comes;

bool comes(GoStep *step, const GamAreaTrg &t, const float *at, const std::string &pace, const std::string &side, bool there)
{
    const float *she = her();
    if (s_comes.phase == 0)
    {
        unsigned door = 0;
        float    turned[4] = {};
        s_comes.phase = 3;
        if (doorOf(t, at[0], at[2], &door) > 160.0f)
            return false;
        g_gamMan.getObjPos(door, s_comes.door);
        g_gamMan.getFchr(door)->getRot(turned);
        const float x = (t.m_rect[0] + t.m_rect[2]) / 2.0f - s_comes.door[0], z = (t.m_rect[1] + t.m_rect[3]) / 2.0f - s_comes.door[2];
        s_comes.way = x * std::sin(turned[1]) + z * std::cos(turned[1]) > 0.0f ? turned[1] + 3.14159265f : turned[1];
        const float slant = s_comes.way + (side == "left" ? 0.9f : side == "right" ? -0.9f : 0.0f);
        const float front[3] = { s_comes.door[0] - std::sin(s_comes.way) * 45.0f, she[1], s_comes.door[2] - std::cos(s_comes.way) * 45.0f };
        for (const float far : { 320.0f, 260.0f, 210.0f, 170.0f, 135.0f })
        {
            const float from[4] = { s_comes.door[0] - std::sin(slant) * far, s_comes.door[1], s_comes.door[2] - std::cos(slant) * far, 1.0f };
            if (g_gamMan.pickSectaCell(from, 0) == nullptr || !open(from, front) || !plan(from[0], from[2], from[1]))
                continue;
            s_comes.phase = 1;
            break;
        }
        s_comes.since = 0;
    }
    if (s_comes.phase == 1)
    {
        if (++s_comes.since > 30 * 25)
            s_comes.phase = 3;
        else if (!follow(step, 25.0f, true))
            return true;
        else
            s_comes.phase = 2, s_comes.since = 0;
    }
    if (s_comes.phase != 2 || ++s_comes.since > 30 * 4)
    {
        if (s_comes.phase == 2 && plan(at[0], at[2], at[1]))
            s_comes.phase = 3;
        return false;
    }
    const float front = there ? 0.0f : 45.0f;
    step->way = std::atan2(s_comes.door[0] - std::sin(s_comes.way) * front - she[0], s_comes.door[2] - std::cos(s_comes.way) * front - she[2]);
    if (s_comes.since < 6)              /* she turns to it first */
    {
        step->push = 0.3f;
        return true;
    }
    step->push = pace == "walk" ? 0.7f : 1.0f;
    step->buttons = (pace == "sprint" ? 1u << 14 : 0u) | (there && s_pressed++ % 14 < 3 ? BUTTON : 0u);
    return true;
}
} // namespace

bool ways::open(const float *a, const float *b)
{
    return ror15::open(a, b);
}

const char *const ways::GROUND[GROUNDS] = { "nothing", "wood", "metal", "metal grating", "stone", "earth", "grass", "ladder", "metal steps", "cellar", "carpet", "water" };

ways::Ground ways::ground(const float *at)
{
    const SctLayer &floor = g_magSystem.m_scene.m_8542c.m_list[0];
    const GamSecta *cell = cellAt(at[0], at[1], at[2]);
    const int       own = cell != nullptr && floor.m_sectors != nullptr ? floor.m_sectors[cell->m_sector].m_snd : -1, kind = own >= 0 ? own : g_magSystem.m_scene.m_854a4;
    return kind > 0 && kind < GROUNDS ? (Ground)kind : NOTHING;
}

std::string ways::grounds()
{
    const SctLayer &floor = g_magSystem.m_scene.m_8542c.m_list[0];
    const int       room = g_magSystem.m_scene.m_854a4;
    std::string     all = room > 0 && room < GROUNDS ? GROUND[room] : "nothing";
    if (floor.m_head == nullptr || floor.m_sectors == nullptr)
        return all;
    for (int i = 0; i < floor.m_head->m_sector_num; i++)
        if (const SctSector &s = floor.m_sectors[i]; s.m_snd >= 0 && s.m_snd != room && s.m_snd < GROUNDS)
        {
            char out[96];
            std::snprintf(out, sizeof(out), "; %s x %.0f to %.0f, z %.0f to %.0f", GROUND[s.m_snd], s.m_x0, s.m_x1, s.m_z0, s.m_z1);
            all += out;
        }
    return all;
}

std::vector<std::array<float, 3>> ways::over(const float *from, const float *to)
{
    std::vector<std::array<float, 3>> all, out;
    const SctLayer &floor = g_magSystem.m_scene.m_8542c.m_list[0];
    const GamSecta *a = cellAt(from[0], from[1], from[2]), *b = cellAt(to[0], to[1], to[2]);
    if (a == nullptr || b == nullptr)
        return out;
    if (a->m_id != b->m_id)
    {
        std::vector<std::pair<float, float>> hung;              /* where she got stuck is no matter of anybody else */
        hung.swap(s_way.hung);
        const std::vector<int> cells = way((int)(a - floor.m_cells), (int)(b - floor.m_cells));
        hung.swap(s_way.hung);
        if (cells.empty())
            return out;
        for (const int i : cells)
            all.push_back({ floor.m_cells[i].m_pos[0], floor.m_cells[i].m_pos[1], floor.m_cells[i].m_pos[2] });
    }
    const float goal[4] = { to[0], to[1], to[2], 1.0f };
    if (g_gamMan.pickSectaCell(goal, 0) != nullptr)
        all.push_back({ to[0], g_gamMan.getFloorY(goal), to[2] });
    else if (all.empty())
        return out;
    std::array<float, 3> at = { from[0], from[1], from[2] };
    for (std::size_t i = 0; i < all.size(); i++)                /* as far as it goes straight on, then the next corner */
    {
        std::size_t n = std::min(i + 14, all.size() - 1);
        while (n > i && !ror15::open(at.data(), all[n].data()))
            n--;
        out.push_back(at = all[n]);
        i = n;
    }
    return out;
}

std::string goTriggers()
{
    std::string all;
    for (SeqNode<GamAreaTrg> *it = triggers().begin(); it != triggers().end(); it = it->m_next)
    {
        const GamAreaTrg &t = it->m_data;
        float             at[4] = {};
        const int         door = doorTo(t);
        all += say("  %x%s flags %x", entryOf(t), (t.m_flags & CROSS) != 0 ? " Cross" : "", t.m_flags & 0xffffff);
        if ((t.m_flags & (INSIDE | 0x102)) != 0)
            all += say(" at %.0f %.0f to %.0f %.0f", t.m_rect[0], t.m_rect[1], t.m_rect[2], t.m_rect[3]);
        if ((t.m_flags & CORNERS) != 0)
            all += say(" corners %.0f %.0f, %.0f %.0f, %.0f %.0f, %.0f %.0f", t.m_rect[0], t.m_rect[1], t.m_rect[2], t.m_rect[3], t.m_pt2[0], t.m_pt2[1], t.m_pt3[0], t.m_pt3[1]);
        if ((t.m_flags & USED) != 0)
            all += say(" uses %d", (int)t.m_kind);
        if ((t.m_flags & FACING) != 0)
            all += say(" facing %.2f", t.m_angle);
        if (thingOf(t, at))
            all += g_gamMan.isObj(t.m_oid) ? say(" near %x at %.0f %.0f within %.0f", t.m_oid, at[0], at[2], t.m_radius) : say(" near %x, which isn't here", t.m_oid);
        if ((t.m_flags & 0x8000) != 0)
            all += say(" global %x op %d %d", t.m_cmpGlobal, t.m_cmpOp, t.m_cmpValue);
        if ((t.m_flags & 0x10000) != 0)
            all += say(" flag %d", t.m_ftb);
        if (door >= 0)
            all += say(", the door to %d", door);
        all += "\n";
    }
    return all;
}

/* What lies in this room for her to pick up, the nearest first: its number and its place. */
struct Lies { int item; float at[4], away; };

std::vector<Lies> lying()
{
    SeqPool<FCHRstat *> found;
    SeqNode<FCHRstat *> nodes[0x40];
    std::vector<Lies>   all;
    float               from[4] = { her()[0], her()[1], her()[2], 1.0f };
    found.build(nodes, 0x40);
    g_gamMan.collectFchrsNear(from, 20000.0f, &found, 5, 0x100000, 0x4008001);      /* as MagLifePC::collectNearItems asks */
    for (SeqNode<FCHRstat *> *it = found.m_used.begin(); it != found.m_used.end(); it = it->m_next)
        if (it->m_data->m_kind != 0xffff)
        {
            Lies one{ (int)(u_short)it->m_data->m_kind, {}, 0.0f };
            it->m_data->getPos(one.at);
            one.away = std::hypot(one.at[0] - her()[0], one.at[2] - her()[2]);
            all.push_back(one);
        }
    std::sort(all.begin(), all.end(), [](const Lies &a, const Lies &b) { return a.away < b.away; });
    return all;
}

std::string goThings()
{
    std::string all;
    if (g_magSystem.m_scene.m_pc.m_actor != nullptr)
        for (const Lies &one : lying())
            all += say("  %d (%x) at %.0f %.0f height %.0f, %.1f m away\n", one.item, one.item, one.at[0], one.at[2], -one.at[1], one.away / 100.0f);
    return all.empty() ? "  nothing lies here\n" : all;
}

/* Everything that lies in the rooms of this chapter, also what only Brown finds, and what it heals. */
std::string goAllThings()
{
    std::string all;
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_vfchrList.m_used.begin(); node != g_gamMan.m_vfchrList.m_used.end(); node = node->m_next)
    {
        const int item = (int)(u_short)node->m_data->m_kind;
        if (item < 0xa00 || item >= 0xb00)
            continue;
        float   at[4] = {};
        u_short whom = 0, much = 0;
        char    name[33] = "";
        node->m_data->getPos(at);
        g_gamMan.m_sysData.getField((short)item, 0x24, &whom);
        g_gamMan.m_sysData.getField((short)item, 0x2d, &much);
        if (const void *rec = g_gamMan.m_sysData.getRec((short)item))
            std::memcpy(name, ((const GamSysRec *)rec)->m_name_eng, 32);
        all += say("  lies %d room %d at %.0f %.0f state %x", item, utlFindObjWrdNo(node->m_data), at[0], at[2], node->m_data->m_flags);
        all += (whom == 1 || whom == 3 ? say(" heals %s %d%%", whom == 1 ? "her" : "Brown", (int)much) : std::string()) + ": " + name + "\n";
    }
    return all.empty() ? "  nothing\n" : all;
}

/* Where Brown is led by the scent of what she carries, or of one thing. */
std::string goScents(int only)
{
    std::string all;
    for (int item = 0xa00; item < 0xb00; item++)
    {
        if (only != 0 ? item != only : g_gamMan.hasItem((short)item, 0) == 0)
            continue;
        UtlFind find;
        utlFindSetItem(&find, item, 0);
        all += say("  %d (%x):", item, item);
        for (int i = 0; i < find.m_num; i++)
        {
            float      at[4] = {};
            FCHRstat *obj = find.m_id[i] > 0 ? utlFindVFchrByUid((u_int)find.m_id[i]) : nullptr;
            if (obj != nullptr)
                utlFindObjPos(obj, at);
            all += obj == nullptr ? say(" %x (not there now)", find.m_id[i]) : say(" %d in room %d at %.0f %.0f", (int)(u_short)obj->m_kind, utlFindObjWrdNo(obj), at[0], at[2]);
        }
        all += find.m_num == 0 ? " nothing\n" : "\n";
    }
    return all.empty() ? "  she has nothing with a scent\n" : all;
}

u_int s_scented;

/* The place for Cross that is nearest to where the scent of a thing leads in this room. */
u_int scented(int item)
{
    UtlFind find;
    float   least = 300.0f;
    u_int   entry = 0;
    utlFindSetItem(&find, item, 0);
    for (int i = 0; i < find.m_num; i++)
    {
        FCHRstat *obj = find.m_id[i] > 0 ? utlFindVFchrByUid((u_int)find.m_id[i]) : nullptr;
        if (obj == nullptr || utlFindObjWrdNo(obj) != g_gamMan.m_wrdNo)
            continue;
        float to[4] = {};
        utlFindObjPos(obj, to);
        for (SeqNode<GamAreaTrg> *it = triggers().begin(); it != triggers().end(); it = it->m_next)
        {
            const GamAreaTrg &t = it->m_data;
            float             at[4] = {};
            if ((t.m_flags & CROSS) == 0 || (t.m_flags & 0x8000) == 0)              /* only what the story waits for at some step */
                continue;
            if (!thingOf(t, at))
            {
                at[0] = (t.m_rect[0] + t.m_rect[2]) / 2.0f;
                at[2] = (t.m_rect[1] + t.m_rect[3]) / 2.0f;
            }
            if (const float far = std::hypot(at[0] - to[0], at[2] - to[2]); far < least)
            {
                least = far;
                entry = entryOf(t);
            }
        }
    }
    return entry;
}

GoStep goStep(const std::string &order, long steps)
{
    static bool s_here, s_begun;                /* she was there to take the order; and free to begin with it */
    static long s_late;                         /* it began so many steps later: a scene was still without her, or somebody held her */
    if (steps == 0)
        s_here = s_begun = false, s_trigger = 0;
    GoStep             step;
    std::istringstream in(order);
    std::string        verb, word, how;
    in >> verb;
    const auto over = [&](GoHow end, const std::string &words) {
        step.how = end;
        step.push = 0.0f;
        step.buttons = 0;
        step.words = words;
        return step;
    };
    if (g_magSystem.m_scene.m_pc.m_actor == nullptr || g_gamMan.m_pcPtr == nullptr)      /* between two rooms, or a scene without her */
    {
        if (verb == "door" && s_trigger != 0 && ++s_gone > 45 && g_gamMan.m_wrdNo == s_room)      /* a scene begins at the door */
            return over(GoHow::THERE, say("a scene after %.1f s", (double)steps / 30.0));
        s_behind = g_gamMan.m_wrdNo != s_room ? s_behind + 1 : 0;       /* a door she opens standing needs longer than that before the rooms change */
        if (verb == "door" && s_trigger != 0 && s_behind > 45 && order.substr(order.rfind(' ') + 1) == std::to_string(g_gamMan.m_wrdNo))
            return over(GoHow::THERE, say("a scene behind it, after %.1f s", (double)steps / 30.0));
        if (verb == "touch" && s_trigger != 0 && steps > 5)      /* the scene it starts */
            return over(GoHow::THERE, say("after %.1f s", (double)steps / 30.0));
        if (steps > 30 * 60)
            return over(GoHow::FAILED, "she isn't there");
        s_opened += verb == "go" ? 0 : 1;
        return step;
    }
    if (!s_here)
    {
        s_here = true;
        s_way = Way{};
        s_pressed = s_calm = s_opened = s_near = s_again = 0;
        s_trigger = 0;
        s_heading = 0.0f;
        s_gone = s_behind = 0;
        s_comes = {};
        s_stepBefore = g_sequence.m_global[0x27];
        s_room = g_gamMan.m_wrdNo;
        s_seen = controlFrame();
        if (verb == "door" && steps > 0 && order.substr(order.rfind(' ') + 1) == std::to_string(s_room))       /* she was on her way through it when the order came */
            return over(GoHow::THERE, say("already behind it, after %.1f s", (double)steps / 30.0));
    }
    if (g_magSystem.m_scene.m_pc.m_state == 8)                  /* somebody holds her: five or six tugs a second, as a player does */
    {
        static int s_tug;
        step.buttons = ++s_tug % 5 < 2 ? BUTTON : 0u;
        s_calm = 0;
        return step;
    }
    if (!s_begun)
        s_begun = true, s_late = steps;
    steps -= s_late;
    if (verb == "go")
    {
        float x = 0.0f, z = 0.0f;
        in >> word >> x >> z >> how;
        if (steps == 0 && !plan(x, z, her()[1]))
            return over(GoHow::FAILED, say("there is no way to %.0f %.0f: ", x, z) + s_why);
        if (g_gamMan.m_wrdNo != s_room)
            return over(GoHow::FAILED, say("she came to room %d on the way", g_gamMan.m_wrdNo));
        if (steps > 30 * 60)
            return over(GoHow::FAILED, say("she only gets as far as %.0f %.0f, %.0f cm away", her()[0], her()[2], std::hypot(x - her()[0], z - her()[2])));
        if (steps > 5 && !listens())
            return ++s_calm > 20 ? over(GoHow::THERE, say("something begins at %.0f %.0f", her()[0], her()[2])) : step;
        s_calm = 0;
        return follow(&step, 40.0f, how != "walk") ? over(GoHow::THERE, say("%.1f s", (double)steps / 30.0)) : step;
    }
    if (verb == "take")                                         /* as a player does: up to it, look at it, Cross */
    {
        in >> word;
        const int item = std::atoi(word.c_str());
        if (steps > 5 && !listens())                            /* she bends down, and the text says what it is */
            return ++s_calm > 20 ? over(GoHow::THERE, say("after %.1f s", (double)steps / 30.0)) : step;
        s_calm = 0;
        const std::vector<Lies> all = lying();
        const auto it = std::find_if(all.begin(), all.end(), [&](const Lies &one) { return item == 0 || one.item == item; });
        if (it == all.end())
            return s_pressed > 0 ? over(GoHow::THERE, say("after %.1f s", (double)steps / 30.0)) : over(GoHow::FAILED, "that doesn't lie here");
        if (steps == 0 && !plan(it->at[0], it->at[2], it->at[1]) && !plan(it->at[0], it->at[2], her()[1]))
            return over(GoHow::FAILED, say("there is no way to %.0f %.0f: ", it->at[0], it->at[2]) + s_why);
        if (steps > 30 * 60)
            return over(GoHow::FAILED, say("she only gets as far as %.0f %.0f; it lies at %.0f %.0f", her()[0], her()[2], it->at[0], it->at[2]));
        if (std::hypot(it->at[0] - s_way.to[0], it->at[2] - s_way.to[1]) > 20.0f)       /* Brown had it in his mouth when the order came, and lays it down elsewhere */
            s_pressed = 0, plan(it->at[0], it->at[2], it->at[1]) || plan(it->at[0], it->at[2], her()[1]);
        if (it->away > 75.0f && s_pressed == 0 && !follow(&step, 45.0f, it->away > 200.0f))
            return step;
        s_pressed++;
        step.push = 0.0f;
        step.way = std::atan2(it->at[0] - her()[0], it->at[2] - her()[2]);
        const float off = std::fabs(std::remainder(step.way - g_magSystem.m_scene.m_pc.m_actor->getRotY(), 6.2831853f));
        step.push = off > 0.25f || (it->away > 45.0f && s_pressed % 60 > 30) ? 0.6f : 0.0f;
        step.buttons = off < 0.6f && s_pressed % 14 < 3 ? BUTTON : 0u;
        return step;
    }
    if (verb == "touch" && steps > 5 && g_sequence.m_global[0x27] != s_stepBefore)
        return over(GoHow::THERE, say("after %.1f s, step %d", (double)steps / 30.0, g_sequence.m_global[0x27]));
    /* "door to ROOM" and "touch ADDRESS": up to where the trigger holds, facing as it wants, and Cross when it asks for that */
    int   want = -1;
    u_int entry = 0;
    std::string pace, side;
    if (verb == "door")
        in >> word >> want >> pace >> side;
    else if (order.find("scent") != std::string::npos)          /* which of the doors here: the one Brown's nose points at */
    {
        int item = 0;
        in >> word >> item;
        if (steps == 0)
            s_scented = scented(item);
        if ((entry = s_scented) == 0)
            return over(GoHow::FAILED, "the scent leads to nothing here that waits for her");
    }
    else
        in >> std::hex >> entry;
    if (s_opened > 0)                                           /* it began: behind the door, or until she can move again */
    {
        s_opened++;
        s_calm = listens() && !atDoor() ? s_calm + 1 : 0;
        if (verb == "touch")
            return over(GoHow::THERE, say("after %.1f s", (double)steps / 30.0));
        if (g_gamMan.m_wrdNo == want && s_calm >= 8)
            return over(GoHow::THERE, say("%.1f s", (double)steps / 30.0));
        if (g_gamMan.m_wrdNo != s_room && s_calm >= 8)
            return over(GoHow::FAILED, say("she is in %d", g_gamMan.m_wrdNo));
        if (g_gamMan.m_wrdNo == s_room && g_gamMan.isMsgBusy() != 0 && s_opened > 60)
            return over(GoHow::FAILED, "it doesn't open: a text says why");
        if (g_gamMan.m_wrdNo == s_room && s_calm >= 30)
        {
            if (++s_again > 3)
                return over(GoHow::FAILED, "it doesn't open");
            s_opened = s_calm = s_pressed = 0;                  /* somebody held her: once more, as a player would */
            s_trigger = 0;
            return step;
        }
        if (s_opened > 30 * 30)
            return over(GoHow::FAILED, g_gamMan.m_wrdNo == s_room ? "it never opened" : say("no control in room %d", g_gamMan.m_wrdNo));
        return step;
    }
    const GamAreaTrg *best = nullptr;
    float             least = 1.0e9f, at[4] = {}, out[2] = {};
    for (SeqNode<GamAreaTrg> *it = triggers().begin(); it != triggers().end(); it = it->m_next)
    {
        const GamAreaTrg &t = it->m_data;
        float             p[4] = {};
        if (verb == "door" ? (t.m_flags & (CROSS | CORNERS)) == 0 || doorTo(t) != want : entryOf(t) != entry)
            continue;
        if (s_trigger != 0 && s_trigger != t.m_id)
            continue;
        if (steps == 0 && (t.m_flags & INSIDE) == 0 && (t.m_flags & (NEAR | FACES)) != 0 && t.m_oid != 0 && !g_gamMan.isObj(t.m_oid))
            return over(GoHow::FAILED, "what waits there isn't in the room now");
        if (!thingOf(t, p) || (t.m_flags & INSIDE) != 0)
        {
            p[0] = (t.m_rect[0] + t.m_rect[2]) / 2.0f;
            p[2] = (t.m_rect[1] + t.m_rect[3]) / 2.0f;
            unsigned door = 0;
            p[1] = (t.m_flags & HIGH) != 0 ? t.m_y : her()[1];              /* upstairs, or down there */
            if (verb == "door" && doorOf(t, p[0], p[2], &door) < 70.0f)
            {
                float where[4] = {};
                g_gamMan.getObjPos(door, where);
                p[1] = where[1];
            }
            if ((t.m_flags & CORNERS) != 0)
            {
                p[0] = (t.m_rect[0] + t.m_rect[2] + t.m_pt2[0] + t.m_pt3[0]) / 4.0f;
                p[2] = (t.m_rect[1] + t.m_rect[3] + t.m_pt2[1] + t.m_pt3[1]) / 4.0f;
                out[0] = p[0], out[1] = p[2];
                if (doorOf(t, p[0], p[2], &door) < 700.0f)      /* first to the opening: the middle may lie behind a wall */
                    g_gamMan.getObjPos(door, p);
            }
        }
        if (const float far = std::hypot(p[0] - her()[0], p[2] - her()[2]); far < least)
        {
            least = far;
            best = &t;
            std::copy_n(p, 3, at);
        }
    }
    if (best == nullptr)
        return s_trigger != 0 ? (s_opened = 1, step) : steps > 60 ? over(GoHow::FAILED, verb == "door" ? "no door here leads there" : "nothing here waits for that") : step;
    if (s_trigger == 0)
    {
        s_trigger = best->m_id;
        if (!plan(at[0], at[2], at[1]))
            return over(GoHow::FAILED, say("no way leads to %.0f %.0f at %.0f: ", at[0], at[2], at[1]) + s_why);
    }
    if (steps > 30 * 60)
        return over(GoHow::FAILED, say("she only gets as far as %.0f %.0f; it is at %.0f %.0f", her()[0], her()[2], at[0], at[2]));
    if (const int state = g_magSystem.m_scene.m_pc.m_state; g_gamMan.m_wrdNo == s_room && state >= 12 && state <= 14 && (g_gamMan.m_flags & 0x10000) == 0)
    {                                                                   /* a blow staggers her: nothing has begun, she goes on when she can */
        s_calm = 0;
        return step;
    }
    if ((!listens() || g_gamMan.m_wrdNo != s_room) && steps > 5)        /* something began */
    {
        if (++s_calm > 6)
            s_opened = 1;
        return step;
    }
    s_calm = 0;
    const bool boxed = (best->m_flags & INSIDE) != 0;
    if ((best->m_flags & CORNERS) != 0)                         /* a way out without a door: she just walks into it */
    {
        if (s_heading == 0.0f && follow(&step, 60.0f, true))
            s_heading = std::atan2(out[0] - her()[0], out[1] - her()[2]) + 1.0e-4f;
        if (s_heading != 0.0f)
            step.push = 0.7f, step.way = s_heading;
        return step;
    }
    const bool there = boxed ? within(*best, her()) && std::fabs(at[1] - her()[1]) < 200.0f : std::hypot(at[0] - her()[0], at[2] - her()[2]) < std::max(45.0f, best->m_radius * 0.95f);
    if (verb == "door" && !pace.empty() && (best->m_flags & CROSS) != 0 && comes(&step, *best, at, pace, side, there))
        return step;
    if (!there || (s_pressed == 0 && follow(&step, 30.0f, true) == false && boxed && (best->m_flags & CROSS) != 0 && std::hypot(at[0] - her()[0], at[2] - her()[2]) > 45.0f && ++s_near < 60))
    {
        if (!there)
            follow(&step, 4.0f, true);
        return step;
    }
    s_pressed++;
    step.way = (best->m_flags & FACING) != 0 ? best->m_angle : std::atan2(at[0] - her()[0], at[2] - her()[2]);
    const float off = std::fabs(std::remainder(step.way - g_magSystem.m_scene.m_pc.m_actor->getRotY(), 6.2831853f));
    const bool nearer = std::hypot(at[0] - her()[0], at[2] - her()[2]) > 45.0f && s_pressed % 60 > 30;       /* nothing came of it: a step closer, as anybody would */
    step.push = off > 0.25f || nearer || (best->m_flags & (CROSS | USED)) == 0 ? 0.6f : 0.0f;
    if ((best->m_flags & CROSS) != 0 && off < 0.6f && s_pressed % 14 < 3)
        step.buttons = BUTTON;
    if ((best->m_flags & USED) != 0 && best->m_kind != 0xffff && off < 0.4f && s_pressed % 30 == 20)    /* as when she picks it in the menu */
    {
        g_sequence.m_global[0x11] = (int)best->m_kind;
        g_sequence.m_global[0x15] = 3;
        g_gamMan.checkMenuReq();                                /* what the menu does when it closes */
        g_sequence.m_global[0x15] = 0;
    }
    return step;
}

std::vector<GoPlace> goPlaces()
{
    std::vector<GoPlace> all;
    for (SeqNode<GamAreaTrg> *it = triggers().begin(); it != triggers().end(); it = it->m_next)
    {
        const GamAreaTrg &t = it->m_data;
        float             at[4] = {};
        const int         door = doorTo(t);
        GoPlace           one{ door >= 0 ? "the door to room " + std::to_string(door) : (t.m_flags & CROSS) != 0 ? "something she can look at or use" : "", {}, 0.0f, true };
        if ((t.m_flags & (INSIDE | CORNERS)) != 0)
        {
            const float *r = t.m_rect;
            one.box[0] = std::min(r[0], r[2]), one.box[1] = std::min(r[1], r[3]), one.box[2] = std::max(r[0], r[2]), one.box[3] = std::max(r[1], r[3]);
            if ((t.m_flags & CORNERS) != 0)
                for (const float *p : { t.m_pt2, t.m_pt3 })
                    one.box[0] = std::min(one.box[0], p[0]), one.box[1] = std::min(one.box[1], p[1]), one.box[2] = std::max(one.box[2], p[0]), one.box[3] = std::max(one.box[3], p[1]);
        }
        else if (thingOf(t, at) && g_gamMan.isObj(t.m_oid))
        {
            one.box[0] = at[0] - t.m_radius, one.box[1] = at[2] - t.m_radius, one.box[2] = at[0] + t.m_radius, one.box[3] = at[2] + t.m_radius;
            one.height = at[1];
            one.any = false;
        }
        else
            continue;
        all.push_back(one);
    }
    if (g_magSystem.m_scene.m_pc.m_actor != nullptr)
        for (const Lies &one : lying())
            all.push_back({ "a thing that lies here", { one.at[0] - 60.0f, one.at[2] - 60.0f, one.at[0] + 60.0f, one.at[2] + 60.0f }, one.at[1], false });
    return all;
}
} // namespace ror15
