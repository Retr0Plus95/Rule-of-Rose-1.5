#include "ror15/kept.h"

#include "ror15/ajar.h"
#include "ror15/ask.h"
#include "ror15/ears.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ror15::kept
{
namespace
{
constexpr int   SECOND = 30, DARK = 30, WAITS = 12 * SECOND;    /* steps: until the picture is black; and so long a room may take to come */
constexpr float BOLT[2] = { -800.0f, 385.0f }, NEAR = 105.0f;   /* on the door to the Sick Bay, on this side */
enum State { NOT, DARKENS, MOVES, LIES, RISES, KEPT };

struct All
{
    float at[2] = { -640.0f, 150.0f }, to[2] = { -400.0f, 300.0f };             /* where she wakes, and which way she looks when she stands */
    float eye[3] = {}, look[3] = {}, lens = 0.8f;               /* from where it is seen. none: as the room always is */
    float seconds = 45.0f;                                      /* and then every door is open */
} s_all;

State s_state = NOT;
int   s_steps, s_way, s_last = -1, s_waited;
bool  s_away, s_drawn, s_near, s_quick;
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
        return (bool)(in >> s_all.seconds);
    if (kind != "wakes_seen")
        return false;
    for (float *p : { s_all.eye, s_all.look })
    {
        in >> p[0] >> p[2] >> p[1];
        p[1] = -p[1];
    }
    return (bool)(in >> s_all.lens);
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
    s_away = s_drawn = s_quick = false;
    s_waited = 0;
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
        if (s_steps == DARK + 12)
            sound("wo_wood_door_close|wo_open_door_o", she[0], she[2], 105.0f, 0.92f);
        if (s_steps == DARK + 30 && s_way < 3)
            sound("wo_lock_the_door", she[0], she[2], 100.0f, 0.95f);
        if (s_steps < DARK + 52)
            break;
        turnTo(MOVES);
        if (g_gamMan.getWrdNo() != ROOM)
            g_gamMan.requestStage(2, ROOM, 0, -1, 0xccccccccu);
        break;
    case LIES:
        if (s_steps == 3)
            g_magSystem.m_scene.fadeIn(2 * DARK, 7, 0);
        if (s_steps < (s_quick ? 45 : 75))
            break;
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
    if (door == HALL_DOOR)
        return s_way == 1 ? !s_away : s_way == 2;
    return door == SIDE_DOOR && (s_way == 1 || (s_way == 2 && !s_drawn));
}

int leaf(int *door)
{
    *door = s_way == 2 ? SIDE_DOOR : HALL_DOOR;
    if (s_state != KEPT && !(s_way == 3 && (s_state == LIES || s_state == RISES)))
        return 0;
    return s_way == 3 ? 2 : s_way == 1 && !shuts(HALL_DOOR) ? 1 : 0;
}

bool sees(float *at)
{
    if (s_state != KEPT || s_way != 2 || s_drawn)
        return false;
    at[0] = BOLT[0], at[1] = her()->m_trans[1] - 110.0f, at[2] = BOLT[1];
    return true;
}

bool pad(unsigned char *six)
{
    constexpr unsigned CROSS = 0x40, ANY = 0xf0;                /* a button that is down is a bit that is 0 */
    const unsigned now = ~(unsigned)six[1] & ANY, fresh = now & ~s_down;
    s_down = now;
    if (s_state == NOT)
        return false;
    if (s_state == KEPT)
    {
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
    if ((s_state != LIES && s_state != RISES) || (s_all.eye[0] == 0.0f && s_all.eye[2] == 0.0f))
        return false;
    std::copy_n(s_all.eye, 3, eye);
    std::copy_n(s_all.look, 3, at);
    *lens = s_all.lens;
    return true;
}

void ends()
{
    s_state = NOT, s_way = 0, s_away = s_drawn = s_near = false;
}

void facts(std::map<std::string, std::string> *f)
{
    static const char *const NAMES[] = { "no", "darkens", "moves", "lies", "rises", "yes" };
    int door = 0;
    (*f)["kept"] = NAMES[s_state];
    (*f)["kept.way"] = std::to_string(way());
    (*f)["kept.times"] = std::to_string(times());
    (*f)["kept.hall"] = shuts(HALL_DOOR) ? "shut" : "open";
    (*f)["kept.side"] = shuts(SIDE_DOOR) ? "shut" : "open";
    (*f)["kept.leaf"] = std::to_string(leaf(&door));
}
} // namespace ror15::kept
