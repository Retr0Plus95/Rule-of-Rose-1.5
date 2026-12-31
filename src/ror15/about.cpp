/* Turning round with the weapon up: a tap on R2, the same key as always. Half a turn on the spot in two
 * quick steps, the weapon stays up. Is somebody behind her, she ends facing him and the lock goes over to him, also when one before her was locked.
 *
 * Before, the key only spun her on her feet: through her own eyes her body was round in one step and the arms jumped, she looked past whoever stood
 * behind her, and with the stick held she didn't turn at all but went backwards the other way.
 *
 * It begins with the press, not when the button is let go: with the weapon up a fight is on. A press during a blow or a step aside is kept until
 * that is over. A button pressed while she turns counts as soon as she has turned. What her feet do stands in acts.cpp (rounds).
 *
 * With her hands down the same (switch turn_here): before, she ran on for more than a metre in the move of 2006 and came back. Now she turns where she
 * is, out of a walk and a run too: her head first, then her shoulders, her hips and her feet, in two quick steps. Only then she goes on, when the
 * stick is still held. It begins when the button is let go: held, it means tight corners.
 *
 * And with the stick alone, thrown back or far to the side (marks 903 to 905, 909, 910): the move of 2006 whirls her round in a fifth of a second and her legs hung behind it,
 * toes to the side, crossed, and wide apart once she was round. The smaller the turn, the shorter it lasts; crouched she takes a little longer. */
#include "ror15/about.h"
#include "ror15/tuned.h"

#include "bed/bedpad.h"
#include "dog/dogactor.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "ror15/acts.h"
#include "ror15/blows.h"
#include "ror15/controls.h"
#include "ror15/crouch.h"
#include "ror15/edges.h"
#include "ror15/feel.h"
#include "ror15/lockon.h"
#include "ror15/moves.h"
#include "ror15/notice.h"
#include "ror15/ror15.h"
#include "ror15/swing.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace ror15::about
{
namespace
{
constexpr float PI = 3.14159265f;
constexpr int   R1 = 0x800, R2 = 0x200, L3 = 0x2, L1 = 0x400;
constexpr int   BUTTONS = 0x1000 | 0x2000 | 0x4000 | 0x8000 | L1;   /* what she can be asked for next */
constexpr int   UP_LASTS = 10, LOW_LASTS = 12;      /* steps, 1/30 s each: the weapon up, and her hands down */
constexpr int   TAP = 8;                    /* a tap on the sprint button */
constexpr int   LATER = 40;                 /* steps such a blow waits for her weapon */
constexpr int   STILL = 12;                 /* the world stands still for a blow that lands, for less than that */
constexpr float UP_SHARE[UP_LASTS + 1] = { 0.0f, 0.05f, 0.16f, 0.30f, 0.46f, 0.61f, 0.75f, 0.86f, 0.94f, 0.985f, 1.0f };
constexpr float LOW_SHARE[LOW_LASTS + 1] = { 0.0f, 0.02f, 0.07f, 0.15f, 0.27f, 0.41f, 0.56f, 0.70f, 0.82f, 0.91f, 0.965f, 0.99f, 1.0f };        /* her hips; her head and her shoulders are ahead of them (acts.cpp) */
constexpr float LOW_EYES[LOW_LASTS + 1] = { 0.0f, 0.08f, 0.21f, 0.36f, 0.51f, 0.64f, 0.75f, 0.84f, 0.91f, 0.96f, 0.985f, 1.0f, 1.0f };          /* and what she sees through her own eyes: they go first */

int      s_step, s_at = -1000, s_sprint = -1, s_pressed;
int      s_later, s_laterAt = -1000;        /* a blow or a block pressed while she turned with her hands down: as soon as her weapon is up */
bool     s_asked, s_low;                    /* s_low: her hands are down */
float    s_place[2];                        /* where she stands */
unsigned s_foe;
float    s_from, s_dir, s_by, s_viewFrom, s_viewBy;

/* the stick alone */
constexpr float FAR_STANDS = 1.75f, FAR_WALKS = 2.5f, FAR_RUNS = 2.5f, FAR_LOW = 0.9f;     /* so far off it points: standing, walking, running, crouched */
constexpr float ELSEWHERE = 60.0f;          /* cm: she was put somewhere else meanwhile, and the turn doesn't fetch her back */
constexpr int   BACK_AGAIN = 4;             /* so long the stick may think better of it */
bool  s_stick;
int   s_lasts = LOW_LASTS;
int   s_thrownAt = -1000, s_heardAt = -1000;
bool  s_fresh = true;                       /* nothing is known of the stick yet: held already, it wasn't thrown just now */
float s_had;                                /* how fast she went */
float s_ways[4] = { NAN, NAN, NAN, NAN };   /* where the stick pointed in the last steps; NAN: nowhere */

int   lasts() { return s_low ? s_lasts : UP_LASTS; }
float at(const float *of, int most)
{
    const float t = std::min((float)s_step * (float)LOW_LASTS / (float)s_lasts, (float)most);
    const int   i = std::min((int)t, most - 1);
    return of[i] + (of[i + 1] - of[i]) * (t - (float)i);
}
float share() { return s_low ? at(LOW_SHARE, LOW_LASTS) : UP_SHARE[s_step]; }

float wrap(float a)
{
    return std::remainder(a, 2.0f * PI);
}

/* So far it is that way round. A little past the end is a little back, not once more round. */
float round(float a, float dir)
{
    a = std::fmod(a * dir, 2.0f * PI);
    a = a < 0.0f ? a + 2.0f * PI : a;
    return dir * (a > 1.6f * PI ? a - 2.0f * PI : a);
}

void ends()
{
    if (s_step == 0)
        return;
    s_step = 0;
    if (!(s_low && s_stick))
        viewAlone();
}

/* From behind he is in the middle of the picture and she beside him (ror15.cpp, the locked view): the view goes straight there. */
float beside(MagLifePC *pc, float to)
{
    float at[3];
    if (feel().view == VIEW_EYES || !lockon::at(at))
        return to;
    const float far = std::hypot(at[0] - pc->m_actor->m_trans[0], at[2] - pc->m_actor->m_trans[2]);
    return to - std::asin(std::clamp(65.0f / std::max(far, 1.0f), 0.0f, 0.4f));
}

/* low: with her hands down, to there (radians from where she faces). */
TUNED float STICK_LEAST = 5.5f, STICK_ROUND = 7.5f;     /* steps a turn with the stick lasts: every one, and right round so many more */

TUNED float EYES_TOO = 1.0f;     /* 0: through her own eyes she always turns to the right, and at some moments of her step her legs cross by 30 cm */

void begins(MagLifePC *pc, bool low, float by = PI, bool stick = false)
{
    float to = 0.0f, yaw = 0.0f;
    s_low = low, s_stick = stick, s_lasts = LOW_LASTS;
    s_from = pc->m_actor->m_rotate[1];
    s_place[0] = pc->m_actor->m_trans[0], s_place[1] = pc->m_actor->m_trans[2];
    s_foe = low ? 0 : lockon::behind(pc, &to);
    if (s_foe != 0)
        lockon::over(s_foe);
    else if (!stick)
        lockon::turnsAway();
    const float off = s_foe != 0 ? wrap(to - s_from) : by;
    s_dir = off < 0.0f && off > -0.94f * PI ? -1.0f : 1.0f;             /* right behind her: to the right, as the disc's own turn */
    if (s_foe == 0 && feel().turn_here != 0.0f && (EYES_TOO != 0.0f || feel().view != VIEW_EYES))        /* on whichever foot she is */
        s_dir = !stick || std::fabs(off) > 0.86f * PI ? acts::turnsTo(pc->m_actor) : off < 0.0f ? -1.0f : 1.0f;
    s_by = round(off, s_dir);
    s_step = 0;
    s_pressed = 0;
    s_asked = false;
    if (stick)
        s_lasts = std::max((int)std::lround((feel().turn_calm != 0.0f ? STICK_LEAST + STICK_ROUND * std::fabs(s_by) / PI : 5.0f + 7.0f * std::fabs(s_by) / PI) * (1.0f + 0.15f * std::min(crouch::deep(), 1.0f))), 7);
    if (!stick && viewNow(&yaw))
    {
        s_viewFrom = yaw;
        s_viewBy = s_foe != 0 ? round(beside(pc, to) - yaw, s_dir) : PI * s_dir;
    }
    if (low)
    {
        pc->m_move_level_prev = 0;          /* she comes to a stand without the step or two that a run takes to end */
        if (pc->m_state != 1)
            pc->changeState(1, 0, 0);
        if (stick)
            return;
        note("turns around");
        controls::did(controls::TURN_DOES);
        blows::comes(blows::TURN);
        std::fprintf(stderr, "ror15about %d low, %.0f degrees\n", gameStep(), s_by * 57.2958f);
        return;
    }
    pc->m_target_no = (int)s_foe;
    if (pc->m_state == 10 || (pc->m_state != 5 && !acts::light(pc)))
        pc->changeState(5, 0, 0);
    pc->m_08 = 1;                           /* she turns to nobody by herself meanwhile */
    note(s_foe != 0 ? "turns around to the one behind her" : "turns around");
    controls::did(controls::TURN_DOES);
    controls::did(controls::ABOUT_DOES);
    blows::comes(blows::TURN);
    std::fprintf(stderr, "ror15about %d %x, %.0f degrees\n", gameStep(), s_foe, s_by * 57.2958f);
}

/* One step of it. False: she is free again, and what was pressed counts now. */
bool goes(MagLifePC *pc, BedPad *pad)
{
    if (s_low && s_stick && ((pad->m_trig & (BUTTONS | R2 | L3)) != 0 || (pad->m_hold & R1) != 0))        /* a button goes before a turn that only the stick asked for */
    {
        ends();
        return false;
    }
    if (s_low && std::hypot(pc->m_actor->m_trans[0] - s_place[0], pc->m_actor->m_trans[2] - s_place[1]) > ELSEWHERE)
    {
        ends();
        return false;
    }
    s_step++;
    s_pressed |= pad->m_trig & BUTTONS;
    if (float to; lockon::toward(s_foe, &to))                           /* he goes on walking */
        s_by = round(to - s_from, s_dir);
    if (s_low && s_stick && pc->m_stick_mag > 0.0f)
    {
        const float way = moves::stickHeading(pc), off = wrap(way - s_from - s_by);
        if (s_step <= BACK_AGAIN && std::fabs(wrap(way - s_from)) < 0.6f)       /* only a flick of the stick */
        {
            ends();
            moves::had(std::sin(way) * s_had, std::cos(way) * s_had);
            return false;
        }
        if (float yaw; std::fabs(off) < 0.8f && s_step < lasts() - 4 && !viewNow(&yaw))       /* in the new views the picture may still be on its way behind her, and the stick's way with it */
            s_by += off;
    }
    if (float yaw; !(s_low && s_stick) && viewNow(&yaw))
    {
        if (float to; s_foe != 0 && lockon::toward(s_foe, &to))
            s_viewBy = round(beside(pc, to) - s_viewFrom, s_dir);
        const float hand = viewAlong(s_viewFrom + s_viewBy * (s_low && feel().view == VIEW_EYES ? at(LOW_EYES, LOW_LASTS) : share()), s_viewFrom + s_viewBy);
        s_viewFrom += hand;
        if (feel().view == VIEW_EYES)
            s_from += hand;
    }
    DogActor   *she = pc->m_actor;
    const float now = wrap(s_from + s_by * share()), step = wrap(now - she->m_rotate[1]);
    she->m_rotate[1] = now >= PI ? -PI : now;
    she->m_dirty = 1;
    she->addBaseRotY(step);
    const float left = s_by * (1.0f - share());
    const bool  here = feel().turn_here != 0.0f;
    acts::rounds(s_step, lasts(), s_by, left);
    if (s_low)
    {
        if (pc->m_state != 1)
            pc->changeState(1, 0, 0);
        acts::stays(pc, s_place, lasts() + 1 - s_step);
    }
    /* her feet: on the spot. Without the switch, into the way of the stick towards the end */
    else if (acts::light(pc) && here)
    {
        if (pc->m_state != 5)
            pc->changeState(5, 0, 0);
        pc->m_08 = 1;
        acts::stays(pc, s_place, lasts() + 1 - s_step);
    }
    else if (acts::light(pc))
    {
        if (pc->m_stick_mag > 0.0f)
        {
            if (pc->m_state != 6)
                pc->changeState(6, 0, 0);
            acts::eager(std::clamp(((float)s_step - 4.0f) / 5.0f, 0.0f, 1.0f));
            pc->moveAttackStance(pad);
            acts::eager(1.0f);
        }
        else
        {
            if (pc->m_state != 5)
                pc->changeState(5, 0, 0);
            pc->m_08 = 1;
            acts::shifts(pc, lasts() + 1 - s_step);
        }
    }
    s_at = gameStep();
    const bool wants = (s_pressed & BUTTONS) != 0;
    if (s_low && s_stick && pc->m_stick_mag > 0.0f && s_step >= lasts() - 1)        /* and off she goes: over the foot that has landed */
    {
        const float way = s_from + s_by;
        ends();
        moves::had(std::sin(way) * 0.8f * s_had, std::cos(way) * 0.8f * s_had);
        pad->m_trig = (unsigned short)(pad->m_trig | s_pressed);
        return false;
    }
    if (s_step < lasts() - (wants ? 1 : 0))     /* a button that was pressed meanwhile counts a step sooner */
        return true;
    if (s_low && (pad->m_hold & R1) != 0)       /* now her weapon comes up, and then the blow */
        s_later = s_pressed & ~L1, s_laterAt = gameStep(), s_pressed &= L1;
    pad->m_trig = (unsigned short)(pad->m_trig | s_pressed);
    ends();
    return !wants;
}
}

bool ours(const MagLifePC *pc)
{
    const Feel &f = feel();
    return f.armed_turn != 0.0f && f.quick_turn != 0.0f && pc->m_stance != 0 && (pc->m_state == 5 || pc->m_state == 6) && pc->m_mode != 1 && pc->m_mode != 3;
}

bool on()
{
    const int state = g_magSystem.m_scene.m_pc.m_state;
    return s_step > 0 && gameStep() - s_at <= STILL && gameStep() >= s_at && (s_low ? state >= 1 && state <= 3 : state == 5 || state == 6);
}

bool low()
{
    return s_low && on();
}

bool mayHere(const MagLifePC *pc)
{
    const Feel &f = feel();
    return f.turn_here != 0.0f && f.turn_animation > 0.0f && f.quick_turn != 0.0f && pc->m_stance == 0 && pc->m_state >= 1 && pc->m_state <= 3 && pc->m_health < 2 && pc->m_mode != 1 && pc->m_mode != 3;
}

void here(MagLifePC *pc, BedPad *pad, float by)
{
    begins(pc, true, by);
    goes(pc, pad);
}

/* The stick points far away from where she faces, with her hands down. True: she turns there on the spot. */
bool byStick() { return s_stick; }

bool thrown(MagLifePC *pc, BedPad *pad)
{
    const float  stick = pc->m_stick_mag > 0.0f ? std::atan2(pc->m_stick_x, pc->m_stick_y) : NAN;
    if (s_fresh)
        std::fill(std::begin(s_ways), std::end(s_ways), stick);
    else if (feel().turn_calm != 0.0f && gameStep() - s_heardAt > 1)       /* she turned meanwhile, and nobody asked for the stick: thrown back since then it counts now. Else the move of 2006 whirled her round, 54 degrees in one step */
        std::fill(std::begin(s_ways), std::end(s_ways), std::end(s_ways)[-1]);
    s_fresh = false, s_heardAt = gameStep();
    if (const float was = s_ways[0]; !std::isnan(stick) && !(std::fabs(wrap(stick - was)) < 1.3f))
        s_thrownAt = gameStep();
    std::rotate(std::begin(s_ways), std::begin(s_ways) + 1, std::end(s_ways));
    std::end(s_ways)[-1] = stick;
    if (feel().turn_pace == 0.0f || feel().own_moves == 0.0f || !mayHere(pc) || s_step > 0 || pc->m_stick_mag <= 0.0f || (pad->m_hold & R1) != 0 || (pad->m_trig & (BUTTONS | R2 | L3)) != 0 || moves::freeEyes() || moves::corners() || acts::unwinds() || edges::rests(pc))
        return false;
    /* thrown, not rolled round: a stick that goes round step by step takes her round a curve */
    if (!crouch::on() && gameStep() - s_thrownAt > 6)
        return false;
    if (feel().turn_even != 0.0f && !crouch::on())         /* the move of 2006 for it, without its dart (moves.cpp, turnsAtPace): feet wide, arms swinging, and she pushes off. Turned on the spot by us she looked like a figurine */
        return false;
    const float  off = wrap(moves::stickHeading(pc) - pc->m_actor->m_rotate[1]);
    const float *pace = moves::pace();
    if (std::fabs(off) < (crouch::on() ? FAR_LOW : pc->m_state == 1 ? FAR_STANDS : pc->m_state == 2 ? FAR_WALKS : FAR_RUNS))
        return false;
    if (notice::danger())                   /* somebody hunts her or is near: then she whirls round as in 2006, for only speed counts */
        return false;
    s_had = pc->m_state == 1 ? 0.0f : std::hypot(pace[0], pace[1]);
    begins(pc, true, off, true);
    return goes(pc, pad);
}

void rested()
{
    s_step = 0, s_stick = false;
    s_thrownAt = -1000;
    s_fresh = true;
}

bool tick(MagLifePC *pc, BedPad *pad, bool stands)
{
    static int  s_last = -1000;
    const Feel &f = feel();
    const int   frame = gameStep(), state = pc->m_state;
    const bool  gone = frame - s_last > STILL || frame < s_last;        /* a scene, a fall, another room */
    s_last = frame;
    if (gone)
        s_asked = false, s_sprint = -1;
    if (s_step > 0 && !on())
        ends();
    if (s_step > 0 && s_low)
        return goes(pc, pad);
    if (s_later != 0 && (frame - s_laterAt > LATER || frame < s_laterAt || (pad->m_hold & R1) == 0))
        s_later = 0;
    if (s_later != 0 && pc->m_stance != 0 && (state == 5 || state == 6))
        pad->m_trig = (unsigned short)(pad->m_trig | s_later), s_later = 0;
    const bool up = f.armed_turn != 0.0f && f.quick_turn != 0.0f && pc->m_stance != 0 && (state == 5 || state == 6 || state == 10 || state == 11) && pc->m_mode != 1 && pc->m_mode != 3;
    if (!up)
    {
        s_asked = false, s_sprint = -1;
        return false;
    }
    /* the turn button; and the sprint button where she stands, let go soon, as with her hands down */
    const bool turning = s_step > 0;
    if (f.turn_button != 0.0f && (pad->m_trig & R2) != 0 && !turning)
        s_asked = true;
    if ((pad->m_trig & L3) != 0)
        s_sprint = pc->m_stick_mag == 0.0f ? 0 : -1;
    else if (s_sprint >= 0)
    {
        if (pc->m_stick_mag != 0.0f || ++s_sprint > TAP)
            s_sprint = -1;
        else if ((pad->m_hold & L3) == 0)
        {
            s_sprint = -1;
            s_asked = s_asked || !turning;
        }
    }
    if (turning)
        return goes(pc, pad);
    if (!s_asked)
        return false;
    if (!stands || (state == 10 ? !swing::spent(pc) : state != 5 && state != 6))
        return false;                       /* she is busy: it waits as long as that lasts */
    begins(pc, false);
    return goes(pc, pad);
}
} // namespace ror15::about
