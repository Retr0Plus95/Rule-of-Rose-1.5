/* The second half of hide and seek (tricks.h). */
#include "ror15/tricks.h"

#include "ror15/ajar.h"
#include "ror15/controls.h"
#include "ror15/dens.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/hide.h"
#include "ror15/kept.h"
#include "ror15/luck.h"
#include "ror15/ror15.h"
#include "ror15/sick.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ror15::tricks
{
namespace
{
constexpr float BOLT[2] = { -780.0f, 385.0f }, NEAR = 105.0f;   /* on the door to the Sick Bay, on this side: the one of kept.cpp */
unsigned s_state = 1, s_down;
bool     s_drew;                                                /* the button that drew it is still down */

/* The prints. A room has all of them as things, and those that lie somewhere else are out of sight: so nothing has to be set up anew with every step he takes. */
constexpr int   MOST = 28, LOOKS = 3, ROOM = 194, ROOMS = 4, BALCONY = 197;
constexpr float SECOND = 30.0f, DRIES[LOOKS] = { 16.0f, 36.0f, 60.0f };         /* seconds */
const char *const LOOK[LOOKS] = { "own/yard-shoe", "own/yard-shoe-dries", "own/yard-shoe-dry" };
constexpr float PUDDLE[3] = { 232.0f, -36.0f, 0.0f };
struct Print
{
    int   room = 0, born = 0;
    float x = 0, z = 0, heading = 0;
    bool  left = false;
} s_prints[MOST];
int s_next, s_wet;                                              /* the one that comes next; so many he will still leave */

struct Place { float x = 0, z = 0, turn = 0; };
struct Board                                                    /* a loose one; which of its places it has is this game's luck */
{
    int                room = 0;
    std::vector<Place> places;
    int                which = 0;
    bool               trod = false;
    const Place       &at() const { return places[(std::size_t)luck::of((int)places.size(), which)]; }
};
std::vector<Board> s_boards;
float              s_creak[2] = { 92.0f, 330.0f };
int                s_on = -1, s_creaks;                         /* the one she stands on; for tests: how often one has creaked under her */

int looks(const Print &p)                                       /* how dry it is; LOOKS: it is gone */
{
    const float age = (float)(gameStep() - p.born) / SECOND;
    int         look = 0;
    while (look < LOOKS && age > DRIES[look])
        look++;
    return p.room == 0 || age < 0.0f ? LOOKS : look;
}

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }

/* She stands in the Sickroom, isn't kept there and has her hands free, and the bolt is shut. */
bool can()
{
    const MagScene &scene = g_magSystem.m_scene;
    return bolted() && her() != nullptr && g_gamMan.getWrdNo() == kept::ROOM && kept::way() == 0 && !kept::busy() && !sick::busy() && !dens::busy() && (g_gamMan.m_flags2 & 3) == 0 &&
           (int)scene.m_menu_id == -1 && (g_gamMan.m_flags & 0x10000) == 0 && !sceneRuns() && scene.m_pc.m_state >= 1 && scene.m_pc.m_state <= 3;
}
} // namespace

bool on() { return feel().more_children != 0.0f && hide::on(); }

bool rehearsed()
{
    if (!on() || ajar::flag(REHEARSED) || kept::times() > 0 || lost() > 0)
        return true;
    for (int i = 0; i < dens::MOST; i++)
        if (dens::used(i))
            return true;
    return false;
}

void rehearsed(bool so) { ajar::flag(REHEARSED, so); }
bool half() { return on() && (kept::times() > 0 || lost() > 0); }
int  lost() { return ajar::flag(LOST) + 2 * ajar::flag(LOST + 1); }

void lost(int n)
{
    n = std::clamp(n, 0, 3);
    ajar::flag(LOST, (n & 1) != 0);
    ajar::flag(LOST + 1, (n & 2) != 0);
}

void loses()
{
    lost(lost() + 1);
    std::fprintf(stderr, "ror15hide %d he gives up, number %d\n", gameStep(), lost());
}

/* While she is kept in there the lock belongs to kept.cpp, and the bolt is open. */
bool bolted() { return on() && ajar::flag(BOLTED) && kept::way() == 0 && !kept::busy(); }

void bolts(bool so)
{
    if (ajar::flag(BOLTED) == so)
        return;
    ajar::flag(BOLTED, so);
    s_state++;
    std::fprintf(stderr, "ror15hide %d the door between the sickrooms is %s\n", gameStep(), so ? "bolted" : "open again");
}

bool pad(unsigned char *six)
{
    constexpr unsigned CROSS = 0x40;                            /* a button that is down is a bit that is 0 */
    const unsigned now = ~(unsigned)six[1] & CROSS, fresh = now & ~s_down;
    s_down = now;
    if (now == 0)
        s_drew = false;
    if (s_drew)                                                 /* the same press doesn't open the door as well */
        six[1] |= CROSS;
    if (fresh == 0 || !can() || std::hypot(her()->m_trans[0] - BOLT[0], her()->m_trans[2] - BOLT[1]) > NEAR)
        return false;
    const float at[3] = { BOLT[0], her()->m_trans[1] - 110.0f, BOLT[1] };
    ears::How   how;
    how.loud = 100.0f;
    ears::plays("wo_lock_the_door|SE_DIAL_OPEN", at, how);
    bolts(false);
    s_drew = true;
    six[1] |= CROSS;
    return true;
}

bool sees(float *at)
{
    if (!can())
        return false;
    at[0] = BOLT[0], at[1] = her()->m_trans[1] - 110.0f, at[2] = BOLT[1];
    return true;
}

bool traces() { return feel().hide_traces != 0.0f && hide::on(); }

void wets()
{
    if (traces())
        s_wet = MOST;
}

bool wet() { return s_wet > 0; }

void dries()
{
    s_wet = 0;
    std::fill(std::begin(s_prints), std::end(s_prints), Print{});
}

/* The more he walks the less water is left: those further on begin as if they had been there for a while. */
void treads(int room, float x, float z, float heading, bool left)
{
    if (s_wet <= 0)
        return;
    const int done = MOST - s_wet;
    if (room != BALCONY)                                        /* out there everything is wet */
        s_wet--;
    s_prints[s_next++ % MOST] = { room, gameStep() - (done < 13 ? 0 : (int)((done < 21 ? DRIES[0] : DRIES[1]) * SECOND) + 1), x, z, heading, left };
}

void trail(int room, const std::vector<std::array<float, 3>> &way, int dry)
{
    if (!traces())
        return;
    for (Print &p : s_prints)
        if (p.room == room)
            p = {};
    constexpr float STRIDE = 52.0f;
    float           on = STRIDE * 0.5f;
    bool            left = false;
    int             many = 0;
    for (std::size_t i = 1; i < way.size(); i++)
    {
        const float dx = way[i][0] - way[i - 1][0], dz = way[i][2] - way[i - 1][2], far = std::hypot(dx, dz), heading = std::atan2(dx, dz);
        for (; on < far && many < MOST / 2 + 4; on += STRIDE, many++)
        {
            const float side = (left = !left) ? 8.0f : -8.0f;
            s_prints[s_next++ % MOST] = { room, gameStep() - (dry <= 0 ? 0 : (int)(DRIES[dry - 1] * SECOND) + 1), way[i - 1][0] + dx * on / far + std::cos(heading) * side, way[i - 1][2] + dz * on / far - std::sin(heading) * side, heading, left };
        }
        on -= far;
    }
}

void moves(int id, float *m)
{
    if (id < FIRST_PRINT)
        return;
    const int    n = id - FIRST_PRINT, room = ROOM + n / 100;
    const Print &p = s_prints[std::clamp(n % 100 / LOOKS, 0, MOST - 1)];
    if (p.room != room || looks(p) != n % LOOKS)
    {
        m[13] += 4000.0f;
        return;
    }
    const float side = p.left ? -1.0f : 1.0f, way = p.heading + 3.14159265f - side * 0.12f, s = std::sin(way), c = std::cos(way);      /* its tip is away from +z, and a little outwards */
    m[0] = c * side, m[2] = -s * side, m[8] = s, m[10] = c;
    m[12] += p.x, m[14] += p.z;
}

void clears() { s_boards.clear(); }

bool reads(const std::string &kind, std::istringstream &in)
{
    if (kind != "creak")
        return (bool)(in >> s_creak[kind == "creak_heard"]);
    Board b;
    Place p;
    if (!(in >> b.room >> p.x >> p.z >> p.turn))
        return false;
    b.places.push_back(p);
    for (std::string word; in >> word;)
    {
        if (word != "or" || !(in >> p.x >> p.z >> p.turn))
            return false;
        b.places.push_back(p);
    }
    b.which = (int)s_boards.size();
    s_boards.push_back(b), s_state++;
    return true;
}

int board(int room, float x, float z)
{
    if (traces())
        for (std::size_t i = 0; i < s_boards.size(); i++)
            if (const Place &b = s_boards[i].at(); s_boards[i].room == room)
            {
                const float a = b.turn * 3.14159265f / 180.0f, dx = x - b.x, dz = z - b.z;
                if (std::fabs(dx * std::cos(a) - dz * std::sin(a)) < 16.0f && std::fabs(dx * std::sin(a) + dz * std::cos(a)) < 60.0f)
                    return (int)i;
            }
    return -1;
}

const float *creaks() { return s_creak; }
void trod(int board) { s_boards[(std::size_t)board].trod = true; }

/* Under her own feet. Everybody who listens hears it, and creeping helps only a little: better to step over it. */
void step()
{
    static float s_was[2];
    const float *at = her()->m_trans, speed = std::hypot(at[0] - s_was[0], at[2] - s_was[1]) * SECOND;
    s_was[0] = at[0], s_was[1] = at[2];
    const int on = board(g_gamMan.getWrdNo(), at[0], at[2]);
    if (on >= 0 && on != s_on && speed > 20.0f && speed < 1500.0f)
    {
        const float how = speed < 160.0f ? 0.0f : speed < 280.0f ? 1.0f : 1.5f, where[4] = { at[0], at[1] - 5.0f, at[2], 1.0f };
        ears::How   sound;
        sound.loud = std::min(s_creak[0] * (0.5f + 0.5f * how), 127.0f), sound.pitch = 0.92f + 0.05f * (float)(on % 3);
        ears::plays("ev5_creak_floor", where, sound);
        makeNoise(where, s_creak[1] * (how == 0.0f ? 0.5f : how));
        s_creaks++;
        std::fprintf(stderr, "ror15hide %d a board creaks under her, she goes %.0f cm a second\n", gameStep(), (double)speed);
    }
    s_on = on;
}

std::vector<furnish::Thing> things(int room)
{
    std::vector<furnish::Thing> all;
    if (traces() && room >= ROOM && room < ROOM + ROOMS)
    {
        furnish::Thing t;
        t.free = true, t.blocks = furnish::PASSES;
        t.at[1] = -1.5f;
        for (int i = 0; i < MOST * LOOKS; i++)
        {
            t.id = FIRST_PRINT + (room - ROOM) * 100 + i;
            t.what = LOOK[i % LOOKS];
            all.push_back(t);
        }
        for (std::size_t i = 0; i < s_boards.size(); i++)
            if (const Place &b = s_boards[i].at(); s_boards[i].room == room)
            {
                furnish::Thing board = t;
                board.id = FIRST_BOARD + (int)i;
                board.what = "own/yard-loose";
                board.at[0] = b.x, board.at[1] = -0.6f, board.at[2] = b.z;
                board.turn[0] = b.turn;
                all.push_back(board);
            }
        if (room == BALCONY)
        {
            t.id = FIRST_THING + 1;
            t.what = "own/yard-puddle";
            t.at[0] = PUDDLE[0], t.at[1] = -0.5f, t.at[2] = PUDDLE[1];
            all.push_back(t);
        }
    }
    if (!on() || room != kept::ROOM)
        return all;
    furnish::Thing t;
    t.id = FIRST_THING;
    t.what = bolted() ? "own/yard-bolt-shut" : "own/yard-bolt-drawn";
    t.at[0] = -764.0f, t.at[1] = -124.0f, t.at[2] = 391.0f;     /* over the knob, its end on the frame: so it hangs with its handle up */
    t.turn[0] = 180.0f, t.turn[2] = 180.0f;
    t.light = 0.5f;
    t.free = true, t.blocks = furnish::PASSES;
    all.push_back(t);
    return all;
}

/* Being locked in changes what the bolt looks like as well. */
unsigned state()
{
    return s_state * 128 + (unsigned)luck::number() * 8 + (traces() ? 4u : 0u) + (bolted() ? 2u : 0u) + (on() ? 1u : 0u);
}

void forgets()
{
    lost(0);
    bolts(false);
    s_creaks = 0;
    for (Board &b : s_boards)
        b.trod = false;
    dries();
}

void facts(std::map<std::string, std::string> *f)
{
    (*f)["hide.rehearsed"] = rehearsed() ? "yes" : "no";
    (*f)["hide.half"] = half() ? "second" : "first";
    (*f)["hide.lost"] = std::to_string(lost());
    (*f)["hide.bolt"] = bolted() ? "shut" : "open";
    int seen = 0, fresh = 0;
    for (const Print &p : s_prints)
        if (p.room == g_gamMan.getWrdNo())
            seen += looks(p) < LOOKS, fresh += looks(p) == 0;
    (*f)["hide.prints"] = std::to_string(seen);
    (*f)["hide.prints.fresh"] = std::to_string(fresh);
    (*f)["hide.creaks"] = std::to_string(s_creaks);
    std::string trod;
    for (const Board &b : s_boards)
        trod += b.trod ? '1' : '0';
    (*f)["hide.trod"] = trod;                                   /* in the order of the file: the boys have walked over this one */
    (*f)["hide.wet"] = std::to_string(s_wet);
    float at[3];
    (*f)["hide.bolt.near"] = sees(at) && std::hypot(her()->m_trans[0] - BOLT[0], her()->m_trans[2] - BOLT[1]) <= NEAR ? "yes" : "no";
}
} // namespace ror15::tricks
