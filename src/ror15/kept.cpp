#include "ror15/kept.h"

#include "ror15/ajar.h"
#include "ror15/ask.h"
#include "ror15/ears.h"
#include "ror15/notice.h"
#include "ror15/ror15.h"
#include "ror15/sick.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace ror15::kept
{
namespace
{
constexpr int   SECOND = 30, DARK = 30, WAITS = 12 * SECOND;    /* steps: until the picture is black; and so long a room may take to come */
constexpr float BOLT[2] = { -800.0f, 385.0f }, NEAR = 105.0f;   /* on the door to the Sick Bay, on this side */
enum State { NOT, DARKENS, MOVES, LIES, RISES, KEPT };
enum Visit { NOBODY, CALLED, HANDLE, LOOKS_IN, SHUTS };          /* he has heard something */
constexpr float GAP[2] = { -400.0f, 300.0f };                   /* the door to the hallway */

struct All
{
    float at[2] = { -640.0f, 150.0f }, to[2] = { -400.0f, 300.0f };             /* where she wakes, and which way she looks when she stands */
    float eye[3] = {}, look[3] = {}, lens = 0.8f;               /* from where it is seen. none: as the room always is */
    float seconds = 45.0f;                                      /* and then every door is open */
    float puzzled = 150.0f;                                     /* the same with the puzzle: he opens it himself */
    float looks[2] = { 4.5f, 3.2f };                            /* seconds from what he heard until his hand is on the door, at least; and so long he looks in */
    float under[2] = { -290.0f, -200.0f };                      /* what is pushed under the door comes to lie there */
} s_all;

State s_state = NOT;
int   s_steps, s_way, s_last = -1, s_waited;
bool  s_away, s_drawn, s_near, s_quick;
bool  s_puzzle, s_again, s_here, s_there;                       /* with the key; only back into the bed; brought here in the same room; he stands at the door */
Visit s_visit = NOBODY;
int   s_visited, s_total, s_turns;                              /* steps: of this part of his visit; since she woke for the first time; the key has been turning */
int   s_looksIn, s_backs;                                       /* for tests */
unsigned s_down;

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }
bool      comes() { return (g_gamMan.m_flags2 & 3) != 0; }      /* the rooms change now */

void turnTo(State state)
{
    s_state = state;
    s_steps = 0;
}

void sound(const char *names, float x, float z, float loud, float pitch = 1.0f)
{
    const float at[3] = { x, her()->m_trans[1] - 100.0f, z };
    ears::How   how;
    how.loud = loud, how.pitch = pitch;
    ears::plays(names, at, how);
}

void lies()
{
    const float facing = std::atan2(s_all.to[0] - s_all.at[0], s_all.to[1] - s_all.at[1]);
    const float at[4] = { s_all.at[0], her()->m_trans[1], s_all.at[1], 1.0f }, rot[4] = { 0.0f, facing, 0.0f, 0.0f };
    g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, at);
    g_gamMan.setPcRot(rot);
    if (const int no = her()->findMotionByName("pc_sleeping"); no >= 0)
        her()->changeMotion(1.0f / 60.0f, no, 1, -1, 0);
}
} // namespace

void clears() { s_all = {}; }

bool reads(const std::string &kind, std::istringstream &in)
{
    if (kind == "wakes")
        return (bool)(in >> s_all.at[0] >> s_all.at[1] >> s_all.to[0] >> s_all.to[1]);
    if (kind == "kept_for")
        return (bool)(in >> s_all.seconds >> s_all.puzzled);
    if (kind == "looks_in")
        return (bool)(in >> s_all.looks[0] >> s_all.looks[1]);
    if (kind == "under_door")
        return (bool)(in >> s_all.under[0] >> s_all.under[1]);
    if (kind != "wakes_seen")
        return false;
    for (float *p : { s_all.eye, s_all.look })
    {
        in >> p[0] >> p[2] >> p[1];
        p[1] = -p[1];
    }
    return (bool)(in >> s_all.lens);
}

namespace
{
void visits(Visit now)
{
    s_visit = now;
    s_visited = 0;
}

/* He has found her out of bed. It costs nothing: it gets dark, and she lies in it again. */
void again(const char *why)
{
    std::fprintf(stderr, "ror15kept %d back into the bed: %s\n", gameStep(), why);
    s_backs++;
    s_again = true;
    s_turns = 0;
    visits(NOBODY);
    g_magSystem.m_scene.fadeOut(DARK / 2, 7, 0);
    turnTo(DARKENS);
}

void visit()
{
    if (sick::clinked() && s_visit == NOBODY)
    {
        s_there = false;
        visits(CALLED);
    }
    s_visited++;
    switch (s_visit)
    {
    case NOBODY:
        break;
    case CALLED:
        if (s_there && (float)s_visited > s_all.looks[0] * SECOND)
        {
            sound("wo_lock_the_door", GAP[0], GAP[1], 88.0f, 1.05f);
            visits(HANDLE);
        }
        break;
    case HANDLE:
        if (s_visited > 14)
            s_looksIn++, visits(LOOKS_IN);
        break;
    case LOOKS_IN:
        if (s_visited > 22 && !sick::sleeps())
            again("she wasn't asleep");
        else if ((float)s_visited > s_all.looks[1] * SECOND + 22)
            visits(SHUTS);
        break;
    case SHUTS:
        if (s_visited == 30)
            sound("wo_lock_the_door", GAP[0], GAP[1], 80.0f, 0.95f);
        if (s_visited > 34)
            visits(NOBODY);
        break;
    }
}

void keyTurns()
{
    if (s_turns == 0)
        return;
    s_turns++;
    if (s_turns < 30)
        return;
    s_turns = 0;
    if (s_away && s_visit == NOBODY)
    {
        s_drawn = true;
        std::fprintf(stderr, "ror15kept %d the key turns, and nobody hears it\n", gameStep());
    }
    else
        again("he has heard the key");
}
} // namespace

bool puzzle() { return s_state != NOT && s_puzzle; }
bool wakesHere() { return std::exchange(s_here, false); }
bool called() { return s_state == KEPT && s_visit != NOBODY; }
void stands() { s_there = true; }
bool peeks() { return s_state == KEPT && (s_visit == LOOKS_IN || (s_visit == SHUTS && s_visited < 26)); }
bool away() { return s_away; }
const float *landsAt() { return s_all.under; }

bool slips(const float *from, float yaw, float far, float *to)
{
    const float dx = std::sin(yaw), dz = std::cos(yaw);
    if (s_state != KEPT || !s_puzzle || g_gamMan.getWrdNo() != ROOM || dx < 0.35f)
        return false;
    const float way = (GAP[0] - from[0]) / dx, z = from[2] + dz * way;
    if (way < 0.0f || way > far || std::fabs(z - GAP[1]) > 42.0f)
        return false;
    to[0] = GAP[0] - 6.0f, to[1] = from[1], to[2] = std::clamp(z, GAP[1] - 30.0f, GAP[1] + 30.0f), to[3] = 1.0f;
    return true;
}

int  times() { return ajar::flag(CAUGHT) + 2 * ajar::flag(CAUGHT + 1); }
void times(int n)
{
    ajar::flag(CAUGHT, (n & 1) != 0);
    ajar::flag(CAUGHT + 1, (n & 2) != 0);
}

bool busy() { return s_state != NOT && s_state != KEPT; }
int  way() { return s_state != NOT ? s_way : 0; }

void begins()
{
    if (s_state != NOT || her() == nullptr)
        return;
    s_way = std::min(times() + 1, 3);
    times(s_way);
    s_away = s_drawn = s_quick = s_again = s_there = false;
    s_puzzle = sick::on() && s_way < 3;
    s_waited = s_total = s_turns = s_looksIn = s_backs = 0;
    visits(NOBODY);
    g_magSystem.m_scene.fadeOut(DARK, 7, 0);
    turnTo(DARKENS);
    std::fprintf(stderr, "ror15kept %d caught, way out number %d\n", gameStep(), s_way);
}

void step(bool active)
{
    if (s_state == NOT)
        return;
    if (s_state == MOVES)                                       /* the game may stand still meanwhile: this counts pictures */
    {
        if (!comes() && her() != nullptr && g_gamMan.getWrdNo() == ROOM && ++s_steps > 4)
        {
            if (s_puzzle)
                sick::lies(true);
            else
                lies();
            turnTo(LIES);
        }
        else if (++s_waited > WAITS)                            /* the room didn't come: then she just stands where she is */
        {
            std::fprintf(stderr, "ror15kept the room doesn't come\n");
            g_magSystem.m_scene.fadeIn(DARK, 7, 0);
            ends();
        }
        return;
    }
    if (gameStep() == s_last)
        return;
    s_last = gameStep();
    if (her() == nullptr || comes())
        return;
    s_steps++;
    const float *she = her()->m_trans;
    switch (s_state)
    {
    case DARKENS:
        if (s_again)                                            /* she is there already */
        {
            if (s_steps == 6)
                sound("wo_open_door_o", GAP[0], GAP[1], 105.0f, 0.95f);
            if (s_steps < DARK + 24)
                break;
            s_again = false;
            sick::lies(true);
            sound("pc_turn_in_bed", she[0], she[2], 80.0f, 0.9f);
            turnTo(LIES);
            break;
        }
        if (s_steps == DARK + 12)
            sound("wo_wood_door_close|wo_open_door_o", she[0], she[2], 105.0f, 0.92f);
        if (s_steps == DARK + 30 && s_way < 3)
            sound("wo_lock_the_door", she[0], she[2], 100.0f, 0.95f);
        if (s_steps < DARK + 52)
            break;
        turnTo(MOVES);
        s_here = g_gamMan.getWrdNo() == ROOM;
        if (g_gamMan.getWrdNo() != ROOM)
            g_gamMan.requestStage(2, ROOM, 0, -1, 0xccccccccu);
        break;
    case LIES:
        if (s_steps == 3)
            g_magSystem.m_scene.fadeIn(2 * DARK, 7, 0);
        if (s_steps < (s_quick ? 45 : 75))
            break;
        if (s_puzzle)                                           /* she lies there with her eyes open, as long as she likes (sick.cpp) */
        {
            turnTo(KEPT);
            break;
        }
        if (const int no = her()->findMotionByName("pc_wakeup"); no >= 0)
            her()->changeMotion(1.0f / 60.0f, no, 0, -1, 10);
        turnTo(RISES);
        break;
    case RISES:
    {
        const int no = her()->findMotionByName("pc_wakeup");
        if (no >= 0 && her()->getMotionNo() == no && s_steps < 25 * SECOND)
        {
            const float all = her()->getMotionLength(no), now = (float)s_steps / SECOND * (s_quick ? 2.6f : 1.35f);
            her()->setMotionTime(std::min(now, all - 0.02f));
            if (now < all)
                break;
        }
        if (const int wait = her()->findMotionByName("pc_wait"); wait >= 0)
            her()->changeMotion(1.0f / 60.0f, wait, 1, -1, 10);
        turnTo(KEPT);
        break;
    }
    case KEPT:
        if (s_puzzle && !sick::on())                            /* switched off meanwhile: nothing holds her */
            return ends();
        if (s_puzzle && active && g_gamMan.getWrdNo() == ROOM)
        {
            s_total++;
            keyTurns();
            if (s_state == KEPT)
                visit();
            if (s_state != KEPT)
                break;
            s_near = sick::key() && !s_drawn && s_turns == 0 && !sick::busy() && std::hypot(she[0] - BOLT[0], she[2] - BOLT[1]) < NEAR;
            if ((float)s_total > s_all.puzzled * SECOND && s_visit == NOBODY && s_turns == 0)      /* he has had enough of it: the door stands open, and he goes his way */
            {
                std::fprintf(stderr, "ror15kept %d he opens the door himself\n", gameStep());
                sound("wo_open_door_o", GAP[0], GAP[1], 100.0f, 0.9f);
                s_way = 3, s_puzzle = false, s_near = false;
                turnTo(KEPT);
            }
            break;
        }
        if (!active || g_gamMan.getWrdNo() != ROOM || (float)s_steps > s_all.seconds * SECOND)      /* she is out, or everything is open now, and it goes its round again */
            return ends();
        s_near = s_way == 2 && !s_drawn && std::hypot(she[0] - BOLT[0], she[2] - BOLT[1]) < NEAR;
        break;
    case MOVES:
    case NOT:
        break;
    }
}

void away(bool so) { s_away = so; }

bool shuts(int door)
{
    if (s_state == NOT)
        return false;
    if (s_puzzle)
        return door == HALL_DOOR || (door == SIDE_DOOR && !s_drawn);
    if (door == HALL_DOOR)
        return s_way == 1 ? !s_away : s_way == 2;
    return door == SIDE_DOOR && (s_way == 1 || (s_way == 2 && !s_drawn));
}

int leaf(int *door)
{
    *door = s_way == 2 && !s_puzzle ? SIDE_DOOR : HALL_DOOR;
    if (s_puzzle)
        return s_state == KEPT && s_visit == LOOKS_IN ? 1 : 0;
    if (s_state != KEPT && !(s_way == 3 && (s_state == LIES || s_state == RISES)))
        return 0;
    return s_way == 3 ? 2 : s_way == 1 && !shuts(HALL_DOOR) ? 1 : 0;
}

bool sees(float *at)
{
    const bool room = sick::sees(at), bolt = s_state == KEPT && !s_drawn && (s_puzzle ? sick::key() && !sick::busy() : s_way == 2);
    if (!bolt || (room && notice::counts(at[0], at[2]) < notice::counts(BOLT[0], BOLT[1])))
        return room;
    at[0] = BOLT[0], at[1] = her()->m_trans[1] - 110.0f, at[2] = BOLT[1];
    return true;
}

bool pad(unsigned char *six)
{
    constexpr unsigned CROSS = 0x40, ANY = 0xf0;                /* a button that is down is a bit that is 0 */
    const unsigned now = ~(unsigned)six[1] & ANY, fresh = now & ~s_down;
    s_down = now;
    if (s_state == NOT)
        return sick::pad(six);
    if (s_state == KEPT)
    {
        if (s_puzzle && s_near && (fresh & CROSS) != 0)
        {
            s_turns = 1, s_near = false;
            sound("wo_open_key", BOLT[0], BOLT[1], 105.0f, 0.95f);
            if (const int no = her()->findMotionByName("pc_door_locked"); no >= 0)
                her()->changeMotion(1.0f / 60.0f, no, 0, -1, 6);
            std::fprintf(stderr, "ror15kept %d she turns the key\n", gameStep());
        }
        if (s_turns != 0)
        {
            six[0] = six[1] = 0xff;
            for (int i = 2; i < 6; i++)
                six[i] = 0x7f;
            return true;
        }
        if (sick::pad(six))
            return true;
        if (!s_near || (fresh & CROSS) == 0)
            return false;
        s_drawn = true, s_near = false;
        sound("wo_lock_the_door|SE_DIAL_OPEN", BOLT[0], BOLT[1], 105.0f);
        std::fprintf(stderr, "ror15kept %d she draws the bolt\n", gameStep());
        six[1] |= CROSS;
        return true;
    }
    if ((s_state == LIES || s_state == RISES) && fresh != 0 && !s_quick)        /* whoever knows it already gets up faster */
    {
        if (s_state == RISES)
            s_steps = (int)((float)s_steps * 1.35f / 2.6f);     /* from the same moment on */
        s_quick = true;
    }
    six[0] = six[1] = 0xff;
    for (int i = 2; i < 6; i++)
        six[i] = 0x7f;
    return true;
}

bool view(float *eye, float *at, float *lens)
{
    if (sick::view(eye, at, lens))
        return true;
    if ((s_state != LIES && s_state != RISES) || (s_all.eye[0] == 0.0f && s_all.eye[2] == 0.0f))
        return false;
    std::copy_n(s_all.eye, 3, eye);
    std::copy_n(s_all.look, 3, at);
    *lens = s_all.lens;
    return true;
}

void ends()
{
    s_state = NOT, s_way = 0, s_away = s_drawn = s_near = s_puzzle = s_again = s_here = false;
    s_turns = 0;
    visits(NOBODY);
}

void facts(std::map<std::string, std::string> *f)
{
    static const char *const NAMES[] = { "no", "darkens", "moves", "lies", "rises", "yes" };
    static const char *const VISITS[] = { "nobody", "comes", "handle", "looks", "shuts" };
    int door = 0;
    (*f)["kept.visit"] = VISITS[s_visit];
    (*f)["kept.visits"] = std::to_string(s_looksIn);
    (*f)["kept.backs"] = std::to_string(s_backs);
    (*f)["kept.puzzle"] = puzzle() ? "yes" : "no";
    (*f)["kept.away"] = s_away ? "yes" : "no";
    (*f)["kept"] = NAMES[s_state];
    (*f)["kept.way"] = std::to_string(way());
    (*f)["kept.times"] = std::to_string(times());
    (*f)["kept.hall"] = shuts(HALL_DOOR) ? "shut" : "open";
    (*f)["kept.side"] = shuts(SIDE_DOOR) ? "shut" : "open";
    (*f)["kept.leaf"] = std::to_string(leaf(&door));
}
} // namespace ror15::kept
