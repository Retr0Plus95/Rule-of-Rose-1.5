/* The gallery's door: ajar, shut, a knocking, and hers (ajar.h). */
#include "ror15/ajar.h"

#include "ror15/child.h"
#include "ror15/cuts.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "game/gamsnd.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"
#include "sequence/sequence.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ror15::ajar
{
namespace
{
constexpr int   HALL = 171, SECOND = 30, KNOCKS = 3;
constexpr float DOOR[3] = { -150.0f, -400.0f, -600.0f };        /* in the hall, up in the gallery under the clock */
constexpr int   AJAR_IN = 6, AJAR_WAIT = 7, AJAR_OUT = 8;       /* the leaf's own moves: half open, so it stays, shut again. A hand's breadth (3 to 5) hides whoever is behind it */

enum States { WAITS, AJAR, SHUTS, SHUT, KNOCKING, ANSWERS, OPENED };
const char *const NAMES[] = { "waits", "ajar", "shuts", "shut", "knocks", "answers", "open" };

struct Now
{
    States state = WAITS;
    int    steps = 0, looks = 0;                                /* in this state; she has been looking for so long */
    int    knocks = 0, sets = 0;                                /* of this time, and how often it has knocked by now */
    float  pause = 0.0f;                                        /* seconds until it knocks again */
} s_now;
child::Body s_body;
bool        s_near, s_pressed, s_swallow;
float       s_clears;                                          /* of the file */
int         s_heard, s_sounds, s_last = -1;                     /* for tests: knocks so far, and how many of the sounds out of other packs could be played */
const bool  s_log = std::getenv("ROR15_LOG") != nullptr;

void turnTo(States state)
{
    if (s_log)
        std::fprintf(stderr, "ror15ajar %d %s > %s\n", gameStep(), NAMES[s_now.state], NAMES[state]);
    s_now.state = state;
    s_now.steps = s_now.looks = s_now.knocks = 0;
}

DogActor *leaf()
{
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (gamOidType(node->m_data->m_oid) != 9 || node->m_data->m_actor < 0)
            continue;
        node->m_data->getPos(at);
        if (std::hypot(at[0] - DOOR[0], at[1] - DOOR[1], at[2] - DOOR[2]) < 40.0f)       /* under it is another door */
            return &g_magSystem.m_scene.m_actors[node->m_data->m_actor];
    }
    return nullptr;
}

void leafMoves(int move, int then, float seconds)
{
    if (DogActor *a = leaf(); a != nullptr && a->getMotionName(move) != nullptr)
        a->changeMotion(a->getMotionLength(move) / std::max(seconds * SECOND, 1.0f), move, 2, then, 0);
}

/* From the door, as loud as that is where one listens. The hall is large and the knocking has to be heard below. */
void sound(const char *name, bool cut, float loud, float pitch, float far)
{
    GamSndMan   &all = g_gamMan.m_sndMan;
    GamSndEntry  how = {};
    how.m_near = 250, how.m_far = (u_short)far, how.m_nearVol = (u_short)std::clamp(loud, 0.0f, 127.0f), how.m_farVol = 0;
    const float at[4] = { DOOR[0], DOOR[1] - 120.0f, DOOR[2], 1.0f };
    int         left = 0, right = 0;
    gamSnd3dVolume(all.m_mode, at, &how, &left, &right, 100.0f);
    if (cut)
        s_sounds += cuts::plays(name, left, right, pitch) >= 0;
    else if (const int id = all.getSeID(name); id != 0)
        all.playSE((u_int)id, left, right, pitch, 0, 0, 0);
}

const float *her() { return g_magSystem.m_scene.m_pc.m_actor->m_trans; }

/* How far beside the door she looks: in the two new views by how much of the picture's height it is away from the middle, in the one of 2006 the way she
 * faces, in quarter turns. */
float past()
{
    const float dx = DOOR[0] - her()[0], dz = DOOR[2] - her()[2], at[4] = { DOOR[0], DOOR[1] - 110.0f, DOOR[2], 1.0f };
    if (feel().view == VIEW_ORIGINAL)
        return std::fabs(std::remainder(std::atan2(dx, dz) - g_magSystem.m_scene.m_pc.m_actor->m_rotate[1], 6.2831853f)) / 1.5707963f;
    ImVec2 out;
    return debug::onScreen(at, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), &out) ? std::hypot((out.x - 0.5f) * 1.78f, out.y - 0.5f) : 9.0f;
}

bool looks(const Numbers &all)
{
    const float at[3] = { DOOR[0], DOOR[1] - 110.0f, DOOR[2] };
    return !behindHer(at) && std::hypot(DOOR[0] - her()[0], DOOR[2] - her()[2]) < all.notices_from && past() < all.notices_in;
}

void away()
{
    s_body.goes();
}
} // namespace

bool flag(int n) { return (g_sequence.m_bits[FLAGS >> 5] >> n & 1u) != 0; }
void flag(int n, bool so)
{
    unsigned &word = g_sequence.m_bits[FLAGS >> 5];
    word = so ? word | 1u << n : word & ~(1u << n);
}

bool peeks(float *at, float *clears)
{
    if (s_now.state != AJAR || !s_body.head(at))
        return false;
    *clears = s_clears;
    return s_clears > 0.0f;
}

void ends()
{
    away();
    cuts::forgets();
    s_now = {};
    s_near = s_pressed = s_swallow = false;
}

void step(const Numbers &all, const std::string &child, bool active, bool still)
{
    if (gameStep() == s_last)
        return;
    s_last = gameStep();
    s_clears = all.clears;
    if (!flag(SEEN))                                            /* from the beginning: tests count */
        s_heard = s_sounds = 0;
    const bool pressed = s_pressed;
    s_near = s_pressed = false;
    if (!active || g_gamMan.getWrdNo() != HALL || (flag(OPEN) && s_now.state != ANSWERS) || (g_gamMan.m_flags2 & 3) != 0 || g_magSystem.m_scene.m_pc.m_actor == nullptr)
    {
        if (s_now.state != WAITS || s_body.there())
            ends();
        return;
    }
    const bool hers = (int)g_magSystem.m_scene.m_menu_id == -1 && !sceneRuns() && gameStep() - controlFrame() < 6;
    if (!hers && s_now.state != ANSWERS)                        /* a scene, her bag, a text: nobody is there, and it is quiet */
    {
        if (s_now.state == AJAR || s_now.state == SHUTS)
        {
            away();
            leafMoves(AJAR_OUT, 0, 0.3f);
            turnTo(WAITS);
        }
        else if (s_now.state == KNOCKING)
            turnTo(SHUT);
        return;
    }
    if (s_now.state == WAITS && flag(SEEN))
    {
        turnTo(SHUT);
        s_now.pause = all.knocks_after;
    }
    s_now.steps++;
    const float up = std::fabs(her()[1] - DOOR[1]), far = up < 100.0f ? std::hypot(her()[0] - DOOR[0], her()[2] - DOOR[2]) : 1.0e4f;
    switch (s_now.state)
    {
    case WAITS:
    {
        if ((float)s_now.steps < all.peeks_after * SECOND || far < all.comes_near)           /* never while she stands before it */
            break;
        const float at[3] = { all.peek_x, DOOR[1], all.peek_z };
        if (!s_body.comes(child, at, all.peek_turn / 57.29578f))
            break;
        s_body.plays(child::PEEKS);
        leafMoves(AJAR_IN, AJAR_WAIT, 1.2f);
        turnTo(AJAR);
        break;
    }
    case AJAR:
    {
        const float eyes[3] = { her()[0], her()[1] - 145.0f, her()[2] };
        s_body.looksAt(eyes);
        s_body.step();
        s_now.looks = looks(all) ? s_now.looks + 1 : 0;
        const bool met = s_body.met() || (float)s_now.steps > (all.stays + 3.0f) * SECOND;            /* their eyes have met */
        if (!still && (float)s_now.steps > all.stays * SECOND && (((float)s_now.looks > all.notices_after * SECOND && met) || far < all.comes_near))
        {
            s_body.plays(child::CLOSES);
            leafMoves(AJAR_OUT, 0, 0.7f);
            turnTo(SHUTS);
        }
        break;
    }
    case SHUTS:
        s_body.step();
        if (s_now.steps == 18)
            sound("wo_wood_door_close", false, 26.0f, 1.0f, all.knock_far);
        if (s_now.steps < 30)
            break;
        away();
        flag(SEEN, true);
        turnTo(SHUT);
        s_now.pause = all.knocks_after;
        break;
    case SHUT:
        s_now.pause -= 1.0f / SECOND;
        if (far < 2.0f * all.at_door && !flag(HEARD))           /* she came at once: it doesn't let her wait */
            s_now.pause = std::min(s_now.pause, all.knocks_near);
        if (s_now.pause <= 0.0f)
            turnTo(KNOCKING), s_now.steps = (int)(all.knock_apart * SECOND);
        break;
    case KNOCKING:
        if ((float)s_now.steps < all.knock_apart * SECOND)
            break;
        s_now.steps = 0;
        if (s_now.knocks++ < KNOCKS)
        {
            sound("ev11_knock_wall", true, all.knock_loud, 1.0f, all.knock_far);
            s_heard++;
            break;
        }
        flag(HEARD, true);
        s_now.pause = all.knock_again * std::pow(all.knock_rarer, (float)std::min(s_now.sets, 6));
        s_now.sets++;
        turnTo(SHUT);
        break;
    case ANSWERS:
        if (s_now.steps == 12)
            sound("ev3_jn_knock_door", true, all.knock_loud, 1.0f, all.knock_far);
        if (s_now.steps == 12 + (int)(all.answers * SECOND))
        {
            sound("wo_open_key", false, 55.0f, 1.0f, all.knock_far);
            flag(OPEN, true);
        }
        if (s_now.steps > 30 + (int)(all.answers * SECOND))
        {
            s_swallow = false;
            turnTo(OPENED);
        }
        return;
    case OPENED:
        return;
    }
    if (flag(HEARD) && (s_now.state == SHUT || s_now.state == KNOCKING) && far < all.at_door)
    {
        const float dx = DOOR[0] - her()[0], dz = DOOR[2] - her()[2];
        s_near = std::fabs(std::remainder(std::atan2(dx, dz) - g_magSystem.m_scene.m_pc.m_actor->m_rotate[1], 6.2831853f)) < 1.0f;
        if (s_near && pressed)
        {
            DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
            if (const int no = she->findMotionByName("pc_door_locked"); no >= 0)
                she->changeMotion(1.0f / 60.0f, no, 0, -1, 6);
            s_near = false;
            turnTo(ANSWERS);
        }
    }
}

/* Her press is a knock now, and not a hand at the handle. While she waits for the answer she stands still. */
void pad(unsigned char *six)
{
    constexpr unsigned char R1 = 0x08, CROSS = 0x40, PRESSES = 0xf0;            /* a button that is down is a bit that is 0 */
    const bool              down = (six[1] & CROSS) == 0 && (six[1] & R1) != 0;
    if (s_now.state == ANSWERS)
    {
        six[0] = six[1] = 0xff;
        for (int i = 4; i < 6; i++)
            six[i] = 0x7f;
        s_swallow = true;
        return;
    }
    if (down && s_near && !s_swallow)
        s_pressed = s_swallow = true;
    if (s_swallow)
    {
        if ((six[1] & PRESSES) == PRESSES)
            s_swallow = false;
        else
            six[1] |= PRESSES;
    }
}

bool sees(float *at)
{
    if (!flag(HEARD) || (s_now.state != SHUT && s_now.state != KNOCKING) || g_gamMan.getWrdNo() != HALL)
        return false;
    at[0] = DOOR[0], at[1] = DOOR[1] - 115.0f, at[2] = DOOR[2];
    return true;
}

void facts(std::map<std::string, std::string> *f)
{
    (*f)["ajar.is"] = flag(OPEN) && s_now.state != ANSWERS ? "open" : NAMES[s_now.state];
    (*f)["ajar.knocks"] = std::to_string(s_heard);
    (*f)["ajar.sounds"] = std::to_string(s_sounds);
    (*f)["ajar.pause"] = std::to_string((int)s_now.pause);
    (*f)["ajar.past"] = std::to_string(g_gamMan.getWrdNo() == HALL && g_magSystem.m_scene.m_pc.m_actor != nullptr ? (int)(past() * 100.0f) : -1);
    (*f)["ajar.sign"] = s_near ? "hand" : "none";
    (*f)["ajar.seen"] = flag(SEEN) ? "yes" : "no";
    (*f)["ajar.there"] = s_body.there() ? "yes" : "no";
    float eyes[4];
    if (const DogActor *she = g_magSystem.m_scene.m_pc.m_actor; she != nullptr && s_body.head(eyes))           /* how far its face points past her, in degrees */
        (*f)["ajar.gaze"] = std::to_string((int)(std::fabs(std::remainder(s_body.faces() - std::atan2(she->m_trans[0] - eyes[0], she->m_trans[2] - eyes[2]), 6.2831853f)) * 57.29578f));
    const float at[3] = { DOOR[0], DOOR[1] - 110.0f, DOOR[2] };
    (*f)["ajar.hidden"] = g_gamMan.getWrdNo() == HALL && behindHer(at) ? "yes" : "no";              /* behind her own back */
    (*f)["ajar.met"] = s_body.met() ? "yes" : "no";
}
} // namespace ror15::ajar
