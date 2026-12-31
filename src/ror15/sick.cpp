/* The Sickroom's puzzle (sick.h). Everything that is seen of it are things in the room and cameras of its own: nothing is drawn over the picture. Where it all is stands in
 * mods/ror15/hide.txt. What she has done is kept in the flags of the game; that she is locked in isn't. */
#include "ror15/sick.h"

#include "ror15/ajar.h"
#include "ror15/ask.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/notice.h"
#include "ror15/ror15.h"
#include "ror15/ui/slate.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <numeric>
#include <utility>

namespace ror15::sick
{
namespace
{
constexpr float BED[2] = { 80.0f, 130.0f };                     /* half as wide and as long as it is, from where she lies */
constexpr float REACH = 105.0f, PI = 3.14159265f, DEEP = 26.0f;       /* cm; the drawer's length: tools/yard.py has the same */
constexpr int   BOTTLES = 5, BLINK = 9, OPENS = 26, CARRIES = 11;               /* steps: until it is dark when she lies down; the drawer comes out; a bottle on its way */
constexpr unsigned UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000, CIRCLE = 0x20, CROSS = 0x40, TRIANGLE = 0x10;

struct Camera
{
    float eye[3] = {}, at[3] = {}, lens = 0.7f;
};
struct All
{
    std::vector<std::string> now, right;                        /* the bottles from left to right: as they stand at first, and as they belong */
    float  first[3] = { -712.0f, -112.0f, 361.0f }, last[3] = { -604.0f, -112.0f, 361.0f };             /* where the outermost two stand */
    float  cabinet[4] = { -655.0f, 318.0f, -655.0f, 380.0f };   /* she stands there, and looks there */
    float  drawer[3] = { -625.0f, -14.0f, 352.0f };
    float  drawing[4] = { -778.0f, -62.0f, -225.0f, 0.0f }, before[2] = { -775.0f, -150.0f };
    float  bed[4] = { -640.0f, -58.0f, -90.0f, 0.0f }, beside[4] = { -528.0f, -60.0f, -400.0f, 200.0f };              /* she lies there, and turned so; she stands there, and looks there */
    Camera bottles, opened, drawn, lies;
} s_all;

enum Pictures { NONE, ROW, DRAWER, DRAWING };
enum Bed { UPRIGHT, GOES, LIES, GETS_UP };

Pictures s_picture = NONE;
Bed      s_bed = UPRIGHT;
int      s_steps, s_bedSteps, s_near, s_last = -1;              /* in this picture; in this state of the bed; what a press would do: a Picture, or BEDSIDE */
constexpr int BEDSIDE = 10;
bool     s_active, s_kept, s_clinked, s_swallow;
unsigned s_down, s_pressed, s_state;
int      s_at, s_taken = -1, s_leaves;                          /* the place she looks at; the place whose bottle she has in her hand; the picture ends in so many steps */
int      s_carried, s_from = -1, s_to = -1;                     /* two bottles change their places: so many steps still */
float    s_x[BOTTLES], s_up[BOTTLES], s_ahead[BOTTLES];         /* of each bottle: where along the row, how high over it, how far before it */
int      s_out;                                                 /* steps the drawer has been coming out */
float    s_floor;                                               /* of the room */
int      s_clinks, s_quiet;                                     /* for tests */

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }

bool free_()                                                    /* she stands there and has her hands free */
{
    const MagScene &scene = g_magSystem.m_scene;
    return her() != nullptr && (g_gamMan.m_flags2 & 3) == 0 && (int)scene.m_menu_id == -1 && (g_gamMan.m_flags & 0x10000) == 0 && !sceneRuns() && scene.m_pc.m_state >= 1 && scene.m_pc.m_state <= 3;
}

void sound(const char *names, const float *at, float loud, float pitch = 1.0f)
{
    ears::How how;
    how.loud = loud, how.pitch = pitch, how.sides = 6.0f;
    ears::plays(names, at, how);
}

/* One of the game's own, which are always there and have no place. */
void plain(const char *name)
{
    g_gamMan.m_sndMan.playSE((u_int)ears::called(name), true, nullptr, 0);
}

/* ---- the row of bottles: which one stands at each place, as numbers of the row they had at first ---- */
using Row = std::array<int, BOTTLES>;

Row row()                                                       /* the save has the number of this order among all 120 */
{
    int number = 0;
    for (int i = 0; i < 7; i++)
        number |= (int)ajar::flag(ORDER + i) << i;
    Row              r;
    std::vector<int> left(BOTTLES);
    std::iota(left.begin(), left.end(), 0);
    for (int i = 0, all = 24; i < BOTTLES; i++)
    {
        const int which = std::min(number / all, (int)left.size() - 1);
        number %= all;
        r[(std::size_t)i] = left[(std::size_t)which];
        left.erase(left.begin() + which);
        all /= std::max(BOTTLES - 1 - i, 1);
    }
    return r;
}

void row(const Row &r)
{
    int number = 0;
    for (int i = 0, all = 24; i < BOTTLES; i++)
    {
        number += all * (int)std::count_if(r.begin() + i + 1, r.end(), [&](int other) { return other < r[(std::size_t)i]; });
        all /= std::max(BOTTLES - 1 - i, 1);
    }
    for (int i = 0; i < 7; i++)
        ajar::flag(ORDER + i, (number >> i & 1) != 0);
}

bool belongs(const Row &r, int place)
{
    return s_all.now.size() == BOTTLES && s_all.right.size() == BOTTLES && s_all.now[(std::size_t)r[(std::size_t)place]] == s_all.right[(std::size_t)place];
}

bool solved()
{
    const Row r = row();
    for (int i = 0; i < BOTTLES; i++)
        if (!belongs(r, i))
            return false;
    return true;
}

/* Where each bottle stands, without a way there. */
void stands()
{
    const Row r = row();
    for (int i = 0; i < BOTTLES; i++)
        s_x[r[(std::size_t)i]] = (float)i, s_up[r[(std::size_t)i]] = s_ahead[r[(std::size_t)i]] = 0.0f;
}

void turnTo(Bed bed)
{
    s_bed = bed;
    s_bedSteps = 0;
}

void opens(Pictures picture)
{
    s_picture = picture;
    s_steps = s_leaves = s_carried = 0;
    s_taken = -1;
    std::fprintf(stderr, "ror15sick %d she looks at the %s\n", gameStep(), picture == ROW ? "bottles" : picture == DRAWER ? "drawer" : "drawing");
    if (picture == ROW)
        stands();
    if (picture == DRAWER)
        return;
    const float *p = picture == ROW ? s_all.cabinet : s_all.before;            /* she stands behind the picture, not in it */
    const float  toX = picture == ROW ? s_all.cabinet[2] : s_all.drawing[0], toZ = picture == ROW ? s_all.cabinet[3] : s_all.drawing[2];
    const float  at[4] = { p[0], her()->m_trans[1], p[1], 1.0f };
    her()->setTransRotY(at, her()->m_trans_ofs[1], std::atan2(toX - p[0], toZ - p[1]));
}

/* Two bottles have changed their places. The one she put down is what counts: where it belongs it stands quietly. */
void putDown()
{
    const Row   r = row();
    const float x = s_all.first[0] + (s_all.last[0] - s_all.first[0]) * (float)s_to / (BOTTLES - 1), at[3] = { x, s_all.first[1], s_all.first[2] };
    if (belongs(r, s_to))
    {
        s_quiet++;
        sound("wo_glass_shelf_open", at, 42.0f, 1.7f);
        if (solved())
        {
            ajar::flag(OPENED, true);
            s_state++;
            s_out = 0;
            sound("wo_open_key", s_all.drawer, 80.0f, 1.1f);
            std::fprintf(stderr, "ror15sick %d in the right order: the drawer opens\n", gameStep());
            s_leaves = 26;                                      /* the picture goes on to the drawer */
        }
        return;
    }
    s_clinks++;
    s_clinked = true;
    sound("wo_broke_dish|wo_glass_shelf_close", at, 118.0f, 1.45f);
    sound("wo_glass_shelf_close", at, 96.0f, 1.8f);
    makeNoise(at, 1000.0f);
    std::fprintf(stderr, "ror15sick %d it clinks\n", gameStep());
    s_leaves = 16;                                              /* she lets go of them and listens */
}

void presses(unsigned fresh)
{
    if (s_picture == ROW && s_carried == 0 && s_leaves == 0)
    {
        const int to = std::clamp(s_at + ((fresh & RIGHT) != 0) - ((fresh & LEFT) != 0), 0, BOTTLES - 1);
        if (to != s_at)
            s_at = to, slate::sound(slate::MOVES);
        if ((fresh & CROSS) != 0)
        {
            if (s_taken < 0)
                s_taken = s_at, sound("wo_glass_shelf_open", s_all.first, 26.0f, 2.0f);
            else if (s_taken == s_at)
                s_taken = -1;
            else
            {
                Row r = row();
                std::swap(r[(std::size_t)s_taken], r[(std::size_t)s_at]);
                row(r);
                s_from = s_taken, s_to = s_at, s_taken = -1;
                s_carried = CARRIES;
            }
            return;
        }
    }
    if (s_picture == DRAWER && (fresh & CROSS) != 0 && s_out >= OPENS && !key() && s_leaves == 0)
    {
        ajar::flag(KEY, true);
        s_state++;
        plain("SE_GET_ITEM");
        std::fprintf(stderr, "ror15sick %d she has the key\n", gameStep());
        s_leaves = 20;
        return;
    }
    if ((fresh & (CIRCLE | TRIANGLE)) != 0 || (s_picture == DRAWING && (fresh & CROSS) != 0))
    {
        if (s_picture == ROW && s_taken >= 0)
            s_taken = -1;                                       /* back to where it stood */
        else if (s_leaves == 0 && s_carried == 0)
            s_leaves = 1;
    }
}

void bottlesMove()
{
    const Row   r = row();
    const auto  goes = [](float *v, float to, float by) { *v += (to - *v) * by; };
    if (s_carried > 0 && --s_carried == 0)
        putDown();
    for (int i = 0; i < BOTTLES; i++)
    {
        const std::size_t b = (std::size_t)r[(std::size_t)i];
        const bool        hers = s_picture == ROW && s_leaves == 0 && s_carried == 0, taken = hers && s_taken == i, chosen = hers && s_taken < 0 && s_at == i, carried = s_carried > 0 && (i == s_to || i == s_from);
        goes(&s_x[b], taken ? (float)s_at : (float)i, 0.34f);
        goes(&s_up[b], taken ? 7.5f : chosen ? 1.6f + 0.35f * std::sin((float)gameStep() * 0.16f) : carried && i == s_to ? 4.0f * (float)s_carried / CARRIES : 0.0f, 0.36f);
        goes(&s_ahead[b], taken ? 9.0f : chosen ? 2.4f : carried ? (i == s_to ? 9.0f : 3.0f) * (float)s_carried / CARRIES : 0.0f, 0.36f);
    }
}

void toBed()
{
    const float at[4] = { s_all.bed[0], s_floor + s_all.bed[1], s_all.bed[2], 1.0f };
    her()->setTransRotY(at, her()->m_trans_ofs[1], s_all.bed[3] / 180.0f * PI);
    if (const int no = her()->findMotionByName("pc_sleeping"); no >= 0 && her()->getMotionNo() != no)
        her()->changeMotion(1.0f / 60.0f, no, 1, -1, 0);
}

void besideBed()
{
    const float at[4] = { s_all.beside[0], s_floor, s_all.beside[1], 1.0f };
    her()->setTransRotY(at, her()->m_trans_ofs[1], std::atan2(s_all.beside[2] - s_all.beside[0], s_all.beside[3] - s_all.beside[1]));
    if (const int no = her()->findMotionByName("pc_wait"); no >= 0)
        her()->changeMotion(1.0f / 60.0f, no, 1, -1, 0);
}

void bedMoves()
{
    s_bedSteps++;
    switch (s_bed)
    {
    case GOES:
        if (s_bedSteps == BLINK)
        {
            toBed();
            sound("pc_turn_in_bed", s_all.bed, 74.0f);
            g_magSystem.m_scene.fadeIn(BLINK, 7, 0);
            turnTo(LIES);
        }
        break;
    case LIES:
        toBed();
        break;
    case GETS_UP:
        if (s_bedSteps < BLINK)
            toBed();
        if (s_bedSteps == BLINK)
        {
            besideBed();
            g_magSystem.m_scene.fadeIn(BLINK, 7, 0);
            turnTo(UPRIGHT);
        }
        break;
    case UPRIGHT:
        break;
    }
}
} // namespace

bool on() { return feel().sickroom != 0.0f && feel().hide_and_seek != 0.0f && feel().own_rooms != 0.0f; }

void clears()
{
    s_all = {};
    s_state++;
}

bool reads(const std::string &kind, std::istringstream &in)
{
    const auto numbers = [&](std::initializer_list<float *> all) {
        for (float *one : all)
            in >> *one;
        return (bool)in;
    };
    const auto place = [&](float *p) {                          /* X Z HIGH */
        const bool good = numbers({ &p[0], &p[2], &p[1] });
        p[1] = -p[1];
        return good;
    };
    const auto camera = [&](Camera &c) { return place(c.eye) && place(c.at) && in >> c.lens; };
    if (kind == "bottles" || kind == "bottles_right")
    {
        std::vector<std::string> &all = kind == "bottles" ? s_all.now : s_all.right;
        for (std::string name; in >> name;)
            all.push_back(name);
        return all.size() == BOTTLES;
    }
    if (kind == "bottles_stand")
        return place(s_all.first) && place(s_all.last);
    if (kind == "bottles_seen")
        return camera(s_all.bottles);
    if (kind == "cabinet")
        return numbers({ &s_all.cabinet[0], &s_all.cabinet[1], &s_all.cabinet[2], &s_all.cabinet[3] });
    if (kind == "cabinet_drawer")
        return place(s_all.drawer);
    if (kind == "cabinet_drawer_seen")
        return camera(s_all.opened);
    if (kind == "drawing")
        return place(s_all.drawing) && numbers({ &s_all.drawing[3], &s_all.before[0], &s_all.before[1] });
    if (kind == "drawing_seen")
        return camera(s_all.drawn);
    if (kind == "bed")
        return place(s_all.bed) && numbers({ &s_all.bed[3], &s_all.beside[0], &s_all.beside[1], &s_all.beside[2], &s_all.beside[3] });
    return kind == "bed_seen" && camera(s_all.lies);
}

bool clinked() { return std::exchange(s_clinked, false); }
bool key() { return ajar::flag(KEY); }
bool sleeps() { return s_bed == LIES && s_bedSteps > 4; }
bool inBed() { return s_bed != UPRIGHT; }
bool unseen() { return s_active && s_picture != NONE; }
bool busy() { return s_picture != NONE || s_bed != UPRIGHT; }

void leaves()
{
    s_picture = NONE;
    s_taken = -1, s_carried = s_leaves = 0;
    stands();
}

void lies(bool now)
{
    leaves();
    if (her() == nullptr)
        return;
    if (now)
    {
        if (s_bed == UPRIGHT)
            s_floor = her()->m_trans[1];
        toBed();
        turnTo(LIES);
    }
    else if (s_bed != UPRIGHT)
    {
        besideBed();
        turnTo(UPRIGHT);
    }
}

void step(bool active, bool kept)
{
    if (gameStep() == s_last)
        return;
    s_last = gameStep();
    const unsigned fresh = std::exchange(s_pressed, 0u);
    s_active = active && on(), s_kept = kept;
    s_near = 0;
    if (!s_active || her() == nullptr || (g_gamMan.m_flags2 & 3) != 0 || sceneRuns())
    {
        if (s_bed != UPRIGHT && her() != nullptr && (g_gamMan.m_flags2 & 3) == 0 && g_gamMan.getWrdNo() == ROOM)
            lies(false);
        s_bed = UPRIGHT;
        if (s_picture != NONE)
            leaves();
        return;
    }
    if (ajar::flag(OPENED) && s_out < OPENS && (s_picture == DRAWER || s_picture == NONE))
    {
        if (s_picture == NONE)
            s_out = OPENS;                                      /* it has been open for long */
        else if (++s_out == 3)
            sound("ev3_drawer", s_all.drawer, 84.0f);
    }
    if (s_bed != UPRIGHT)
    {
        if (s_bed == LIES && s_bedSteps > 12 && fresh != 0)
        {
            sound("pc_turn_in_bed", s_all.bed, 60.0f, 1.1f);
            g_magSystem.m_scene.fadeOut(BLINK, 7, 0);
            turnTo(GETS_UP);
        }
        return bedMoves();
    }
    if (s_picture != NONE)
    {
        s_steps++;
        if (fresh != 0 && s_steps > 6)
            presses(fresh);
        if (s_picture == ROW)
            bottlesMove();
        if (s_leaves > 0 && --s_leaves == 0)
        {
            if (s_picture == ROW && ajar::flag(OPENED))
                return opens(DRAWER);
            leaves();
        }
        return;
    }
    if (!free_())
        return;
    s_floor = her()->m_trans[1];
    const float *she = her()->m_trans;
    float        least = REACH;
    const auto   takes = [&](float x, float z, int what) {
        const float dx = x - she[0], dz = z - she[2], far = std::hypot(dx, dz), off = std::fabs(std::remainder(std::atan2(dx, dz) - her()->getRotY(), 2.0f * PI));
        if (far < least && (off < 1.15f || far < 25.0f))
            least = far, s_near = what;
    };
    if (!key())
        takes(s_all.cabinet[2], s_all.cabinet[3] - 20.0f, ajar::flag(OPENED) ? DRAWER : ROW);
    takes(s_all.drawing[0], s_all.drawing[2] + 25.0f, DRAWING);
    if (const float dx = std::max(std::fabs(she[0] - s_all.bed[0]) - BED[0], 0.0f), dz = std::max(std::fabs(she[2] - s_all.bed[2]) - BED[1], 0.0f); kept && s_near == 0 && std::hypot(dx, dz) < 62.0f)
        s_near = BEDSIDE;                                       /* from every side of it, however she stands there */
    if (s_near != 0 && (fresh & CROSS) != 0)
    {
        if (s_near != BEDSIDE)
            return opens((Pictures)s_near);
        g_magSystem.m_scene.fadeOut(BLINK, 7, 0);
        turnTo(GOES);
        std::fprintf(stderr, "ror15sick %d she lies down\n", gameStep());
    }
}

bool sees(float *at)
{
    if (!s_active || busy() || !free_())
        return false;
    float      least = 1e9f;
    const auto takes = [&](float x, float high, float z) {
        if (const float far = notice::counts(x, z); far < least)
            least = far, at[0] = x, at[1] = s_floor - high, at[2] = z;
    };
    if (!key() && !ajar::flag(OPENED))
        takes(s_all.cabinet[2], -s_all.first[1] + 8.0f, s_all.first[2]);
    else if (!key())
        takes(s_all.drawer[0], -s_all.drawer[1], s_all.drawer[2] - 10.0f);
    takes(s_all.drawing[0], -s_all.drawing[1] + 20.0f, s_all.drawing[2]);
    if (s_kept)
        takes(s_all.bed[0], -s_all.bed[1], s_all.bed[2]);
    return least < 1e9f;
}

bool pad(unsigned char *six)
{
    unsigned now = (~(unsigned)six[1] & (CROSS | CIRCLE | TRIANGLE)) | ((~(unsigned)six[0] & 0xf0u) << 8);       /* a button that is down is a bit that is 0 */
    if ((six[1] & 0x08) == 0)                                   /* with the weapon up it strikes */
        now &= ~CROSS;
    now |= (six[4] < 0x30 ? LEFT : 0) | (six[4] > 0xd0 ? RIGHT : 0) | (six[5] < 0x30 ? UP : 0) | (six[5] > 0xd0 ? DOWN : 0);
    const unsigned fresh = now & ~std::exchange(s_down, now);
    if (!s_active)
        return s_swallow = false;
    if (busy())
    {
        s_pressed |= fresh;
        s_swallow = true;                                       /* what is still down when it is over isn't for the game either */
        six[0] = six[1] = 0xff;
        for (int i = 2; i < 6; i++)
            six[i] = 0x7f;
        return true;
    }
    if (s_near != 0 && (fresh & CROSS) != 0)
        s_pressed |= CROSS, s_swallow = true;
    if (!s_swallow)
        return false;
    if ((now & (CROSS | CIRCLE | TRIANGLE)) == 0)
        return s_swallow = false;
    six[1] |= 0xf0;
    return true;
}

bool view(float *eye, float *at, float *lens)
{
    if (!s_active || her() == nullptr)
        return false;
    const bool lies = s_bed == LIES || (s_bed == GETS_UP && s_bedSteps < BLINK);
    if (s_picture == NONE && !lies)
        return false;
    const Camera &c = lies ? s_all.lies : s_picture == ROW ? s_all.bottles : s_picture == DRAWER ? s_all.opened : s_all.drawn;
    std::copy_n(c.eye, 3, eye);
    std::copy_n(c.at, 3, at);
    eye[1] += s_floor, at[1] += s_floor;
    *lens = c.lens * (lies ? 1.0f : 1.0f + 0.10f * std::max(0.0f, 1.0f - (float)s_steps / 12.0f));              /* a breath of coming nearer, no flight through her head */
    if (lies && feel().view == VIEW_EYES)                       /* from her pillow */
    {
        float head[4] = {};
        emyGetNodePos(g_magSystem.m_scene.m_pc_no, "Bip01 Head", head);
        const float dx = -400.0f - head[0], dz = 300.0f - head[2], far = std::max(std::hypot(dx, dz), 1.0f);                /* the door, over the foot of the bed */
        eye[0] = head[0] + dx / far * 26.0f, eye[1] = head[1] - 22.0f, eye[2] = head[2] + dz / far * 26.0f;
        at[0] = -400.0f, at[1] = s_floor - 95.0f, at[2] = 300.0f;
        *lens = 0.9f;
    }
    return true;
}

/* ---- its things ---- */
std::vector<furnish::Thing> things(int room)
{
    std::vector<furnish::Thing> all;
    if (!on() || room != ROOM)
        return all;
    const auto put = [&](int id, const std::string &what, const float *at, float turn, float light) {
        furnish::Thing t;
        t.id = FIRST_THING + id, t.what = "own/yard-" + what;
        std::copy_n(at, 3, t.at);
        t.turn[0] = turn, t.light = light, t.free = true, t.blocks = furnish::PASSES;
        all.push_back(t);
    };
    for (int i = 0; i < BOTTLES && s_all.now.size() == BOTTLES; i++)
        put(i, "bottle-" + s_all.now[(std::size_t)i], s_all.first, 180.0f, 1.25f);
    put(BOTTLES, "bottles", s_all.drawing, s_all.drawing[3], 1.2f);
    if (ajar::flag(OPENED))
    {
        put(BOTTLES + 1, "sickdrawer", s_all.drawer, 180.0f, 1.1f);
        const float in[3] = { s_all.drawer[0] + 3.0f, s_all.drawer[1] - 2.0f, s_all.drawer[2] - 4.0f };
        if (!key())
            put(BOTTLES + 2, "sickkey", in, 24.0f, 1.6f);
    }
    return all;
}

void moves(int id, float *m)
{
    const int which = id - FIRST_THING;
    if (which < 0)
        return;
    if (which < BOTTLES)
    {
        const float part = s_x[which] / (BOTTLES - 1);
        m[12] += (s_all.last[0] - s_all.first[0]) * part;
        m[13] += (s_all.last[1] - s_all.first[1]) * part - s_up[which];
        m[14] += (s_all.last[2] - s_all.first[2]) * part - s_ahead[which];
    }
    else if (which > BOTTLES && s_out < OPENS)                  /* the drawer slides, and the key in it */
        m[14] += DEEP * (1.0f - std::sin((float)s_out / OPENS * PI * 0.5f));
}

unsigned state() { return on() ? s_state * 2 + 1 : 0; }

void forgets()
{
    for (int i = ORDER; i <= OPENED; i++)
        ajar::flag(i, false);
    s_clinked = false, s_near = 0, s_at = 0, s_out = 0, s_clinks = s_quiet = 0;
    s_bed = UPRIGHT;
    s_state++;
    leaves();
}

void ends()
{
    s_bed = UPRIGHT, s_out = 0, s_near = 0, s_clinked = s_active = false;
    s_state++;
    leaves();
}

/* ---- tests ---- */
void facts(std::map<std::string, std::string> *f)
{
    static const char *const PICTURES[] = { "nothing", "bottles", "drawer", "drawing" }, *const BEDS[] = { "no", "goes", "yes", "gets up" };
    (*f)["sick.shows"] = PICTURES[s_picture];
    (*f)["sick.near"] = s_near == BEDSIDE ? "bed" : PICTURES[s_near];
    (*f)["sick.bed"] = BEDS[s_bed];
    (*f)["sick.key"] = key() ? "hers" : ajar::flag(OPENED) ? "drawer" : "locked";
    (*f)["sick.at"] = std::to_string(s_at + 1);
    (*f)["sick.taken"] = std::to_string(s_taken + 1);
    (*f)["sick.clinks"] = std::to_string(s_clinks);
    (*f)["sick.quiet"] = std::to_string(s_quiet);
    std::string names;
    const Row   r = row();
    int         right = 0;
    for (int i = 0; i < BOTTLES && s_all.now.size() == BOTTLES; i++)
        names += (i > 0 ? " " : "") + s_all.now[(std::size_t)r[(std::size_t)i]], right += belongs(r, i);
    (*f)["sick.row"] = names;
    (*f)["sick.right"] = std::to_string(right);
}

bool order(std::istringstream &in, std::string *more)           /* hide sick new | key | right | bed | up */
{
    std::string word;
    in >> word;
    if (word == "new")
        forgets();
    else if (word == "key")
        ajar::flag(KEY, true), ajar::flag(OPENED, true), s_state++;
    else if (word == "right" && s_all.now.size() == BOTTLES && s_all.right.size() == BOTTLES)      /* all but two: one change is missing */
    {
        Row r;
        for (int i = 0; i < BOTTLES; i++)
            r[(std::size_t)i] = (int)(std::find(s_all.now.begin(), s_all.now.end(), s_all.right[(std::size_t)i]) - s_all.now.begin());
        std::swap(r[0], r[1]);
        row(r), stands();
    }
    else if (word == "bed" || word == "up")
        lies(word == "bed");
    else
        return *more = "hide sick new | key | right | bed | up", false;
    return true;
}
} // namespace ror15::sick
