/* Crouching (switch crouch): a tap and she goes down, a tap and she is up again. Down there she only walks, slowly and quietly, and low furniture hides her.
 *
 * She gets up by herself for whatever she can't do down there: a sprint, a step aside, a blow, a kick, a block, stairs; and when something else has her: a hit, a door,
 * a scene. So nobody can be stuck down there. With her weapon up before somebody who hunts her she stands as well.
 *
 * The button is heard in the step it is pressed in, and so is the stick; only her body takes its time. */
#include "ror15/crouch.h"

#include "ror15/acts.h"
#include "ror15/block.h"
#include "ror15/feel.h"
#include "ror15/furnish.h"
#include "ror15/markkey.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/tuned.h"

#include "dog/dogactor.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

namespace ror15::crouch
{
namespace
{
TUNED float SINKS = 0.060f, SINK_BRAKES = 0.39f;        /* going down she lets herself fall a little and catches it in her knees */
TUNED float RISES = 0.045f, RISE_BRAKES = 0.40f;        /* getting up is work */
TUNED float HURRIES = 0.30f, HURRY_BRAKES = 0.95f;      /* up for a sprint or a blow */
TUNED float SLOWEST = 0.50f, QUICKEST = 0.98f;          /* times the walk of 2006: the stick a little, and all the way */
TUNED float LOW_SEEN = 0.62f, LOW_HEARD = 0.5f;         /* times the ways of stealth.cpp */
TUNED float STANDS_AT = 125.0f, CROUCHES_AT = 45.0f;    /* cm: the height at which something has to be between him and her */
TUNED float EYES_DOWN = 50.0f;                          /* cm */
TUNED float STEEP = 11.0f;                              /* cm on 40: on stairs she stands */
constexpr float HEAD = 158.0f, FROM = 70.0f;            /* cm: so much room she needs to stand; from here on it is looked for */

bool  s_on, s_hurry;
bool  s_tap;
Uint64 s_tapAt;
int   s_movedAt = -100;                                 /* the last step in which she could be moved */
float s_deep, s_goes;

bool roof(const DogActor *she)                          /* something hangs so low over her that she can't stand up */
{
    const float at[3] = { she->m_trans[0], she->m_trans[1] - FROM, she->m_trans[2] }, up[3] = { 0.0f, -1.0f, 0.0f };
    const furnish::Hit hit = furnish::look(at, up);
    return hit.kind != furnish::Hit::NOTHING && hit.far < HEAD - FROM;
}
/* The floor rises or falls before her and behind her as well: stairs, not a doorstep */
bool stairs(const DogActor *she)
{
    static bool s_are;
    if (gameStep() % 4 != 0)
        return s_are;
    const float x = she->m_trans[0], y = she->m_trans[1], z = she->m_trans[2], dx = 40.0f * std::sin(she->m_rotate[1]), dz = 40.0f * std::cos(she->m_rotate[1]);
    const float before = acts::ground(x + dx, z + dz, y) - y, behind = y - acts::ground(x - dx, z - dz, y);
    return s_are = before * behind > 0.0f && std::min(std::fabs(before), std::fabs(behind)) > STEEP;
}
} // namespace

void tap() { s_tap = true, s_tapAt = SDL_GetTicks(); }

void step(MagLifePC *pc, bool r3, bool key)
{
    s_movedAt = gameStep();
    const bool sees = markkey::nextView();
    if (sees || (r3 && (feel().crouch == 0.0f || key)))
        nextView();
    else if (r3)
        tap();
    s_tap = s_tap && SDL_GetTicks() - s_tapAt < 300;        /* not one from before a menu */
    const int  state = pc->m_state;
    const bool can = feel().crouch != 0.0f && feel().own_moves != 0.0f && pc->m_actor != nullptr && state >= 1 && state <= 6 && !acts::on() && !moves::busy() && !block::blocks() &&
                    !(moves::sprintDown() && pc->m_stick_mag > 0.0f) && !(pc->m_stance != 0 && hunted()) && !((s_on || s_tap) && stairs(pc->m_actor));
    if (!can)
    {
        s_hurry = s_hurry || s_on;
        s_on = false;
    }
    else if (s_tap && !s_on)
        s_on = true, s_hurry = false;
    else if (s_tap && !roof(pc->m_actor))
        s_on = false, s_hurry = false;
    s_tap = false;
}

void sinks()
{
    if (gameStep() - s_movedAt > 3)                     /* a door or a scene has her */
        s_hurry = s_hurry || s_on, s_on = s_tap = false;
    if (!s_on && s_deep < 0.004f && s_goes <= 0.0f)
    {
        s_deep = s_goes = 0.0f, s_hurry = false;
        return;
    }
    const float stiff = s_on ? SINKS : s_hurry ? HURRIES : RISES, brakes = s_on ? SINK_BRAKES : s_hurry ? HURRY_BRAKES : RISE_BRAKES;
    s_goes += ((s_on ? 1.0f : 0.0f) - s_deep) * stiff - s_goes * brakes;
    s_deep = std::clamp(s_deep + s_goes, 0.0f, 1.12f);
}

bool  on() { return s_on; }
float deep() { return s_deep; }
float slow(float stick) { return SLOWEST + (QUICKEST - SLOWEST) * std::clamp(stick, 0.0f, 1.0f); }
float seen() { return 1.0f + (LOW_SEEN - 1.0f) * std::min(s_deep, 1.0f); }
float quiet() { return 1.0f + (LOW_HEARD - 1.0f) * std::min(s_deep, 1.0f); }
float chest() { return STANDS_AT + (CROUCHES_AT - STANDS_AT) * std::min(s_deep, 1.0f); }
float eyes() { return EYES_DOWN * s_deep; }

void rested()
{
    s_on = s_tap = s_hurry = false;
    s_deep = s_goes = 0.0f;
}
} // namespace ror15::crouch
