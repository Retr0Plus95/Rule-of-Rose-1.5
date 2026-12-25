/* Turning round with the weapon up: a tap on R2, the same key as always. Half a turn on the spot in two
 * quick steps, the weapon stays up. Is somebody behind her, she ends facing him and the lock goes over to him, also when one before her was locked.
 *
 * Before, the key only spun her on her feet: through her own eyes her body was round in one step and the arms jumped, she looked past whoever stood
 * behind her, and with the stick held she didn't turn at all but went backwards the other way.
 *
 * It begins with the press, not when the button is let go: with the weapon up a fight is on. A press during a blow or a step aside is kept until
 * that is over. A button pressed while she turns counts as soon as she has turned. What her feet do stands in acts.cpp (rounds). */
#include "ror15/about.h"

#include "bed/bedpad.h"
#include "dog/dogactor.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "ror15/acts.h"
#include "ror15/blows.h"
#include "ror15/controls.h"
#include "ror15/feel.h"
#include "ror15/lockon.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/swing.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ror15::about
{
namespace
{
constexpr float PI = 3.14159265f;
constexpr int   R2 = 0x200, L3 = 0x2, L1 = 0x400;
constexpr int   BUTTONS = 0x1000 | 0x2000 | 0x4000 | 0x8000 | L1;   /* what she can be asked for next */
constexpr int   LASTS = 10, FREE = 9;       /* steps; and from this one on a button that was pressed meanwhile counts */
constexpr int   TAP = 8;                    /* a tap on the sprint button */
constexpr int   STILL = 12;                 /* the world stands still for a blow that lands, for less than that */
constexpr float SHARE[LASTS + 1] = { 0.0f, 0.05f, 0.16f, 0.30f, 0.46f, 0.61f, 0.75f, 0.86f, 0.94f, 0.985f, 1.0f };

int      s_step, s_at = -1000, s_sprint = -1, s_pressed;
bool     s_asked;
unsigned s_foe;
float    s_from, s_dir, s_by, s_viewFrom, s_viewBy;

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

void begins(MagLifePC *pc)
{
    float to = 0.0f, yaw = 0.0f;
    s_from = pc->m_actor->m_rotate[1];
    s_foe = lockon::behind(pc, &to);
    if (s_foe != 0)
        lockon::over(s_foe);
    else
        lockon::turnsAway();
    const float off = s_foe != 0 ? wrap(to - s_from) : PI;
    s_dir = off < 0.0f && off > -0.94f * PI ? -1.0f : 1.0f;             /* right behind her: to the right, as the disc's own turn */
    s_by = round(off, s_dir);
    s_step = 0;
    s_pressed = 0;
    s_asked = false;
    if (viewNow(&yaw))
    {
        s_viewFrom = yaw;
        s_viewBy = s_foe != 0 ? round(beside(pc, to) - yaw, s_dir) : PI * s_dir;
    }
    pc->m_target_no = (int)s_foe;
    if (pc->m_state == 10 || (pc->m_state != 5 && !acts::light(pc)))
        pc->changeState(5, 0, 0);
    pc->m_08 = 1;                           /* she turns to nobody by herself meanwhile */
    note(s_foe != 0 ? "turns around to the one behind her" : "turns around");
    hintDone(HINT_TURN);
    controls::did(controls::ABOUT_DOES);
    blows::comes(blows::TURN);
    std::fprintf(stderr, "ror15about %d %x, %.0f degrees\n", g_magSystem.m_frame, s_foe, s_by * 57.2958f);
}

/* One step of it. False: she is free again, and what was pressed counts now. */
bool goes(MagLifePC *pc, BedPad *pad)
{
    s_step++;
    s_pressed |= pad->m_trig & BUTTONS;
    if (float to; lockon::toward(s_foe, &to))                           /* he goes on walking */
        s_by = round(to - s_from, s_dir);
    if (float yaw; viewNow(&yaw))
    {
        if (float to; s_foe != 0 && lockon::toward(s_foe, &to))
            s_viewBy = round(beside(pc, to) - s_viewFrom, s_dir);
        const float hand = viewAlong(s_viewFrom + s_viewBy * SHARE[s_step], s_viewFrom + s_viewBy);
        s_viewFrom += hand;
        if (feel().view == VIEW_EYES)
            s_from += hand;
    }
    DogActor   *she = pc->m_actor;
    const float now = wrap(s_from + s_by * SHARE[s_step]), step = wrap(now - she->m_rotate[1]);
    she->m_rotate[1] = now >= PI ? -PI : now;
    she->m_dirty = 1;
    she->addBaseRotY(step);
    const float left = s_by * (1.0f - SHARE[s_step]);
    acts::rounds(s_step, s_by, left);
    /* her feet: on the spot, and into the way of the stick towards the end */
    if (acts::light(pc))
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
            acts::shifts(pc, LASTS + 1 - s_step);
        }
    }
    s_at = g_magSystem.m_frame;
    const bool wants = (s_pressed & BUTTONS) != 0;
    if (s_step < (wants ? FREE : LASTS))
        return true;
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
    return s_step > 0 && g_magSystem.m_frame - s_at <= STILL && g_magSystem.m_frame >= s_at && (state == 5 || state == 6);
}

bool tick(MagLifePC *pc, BedPad *pad, bool stands)
{
    static int  s_last = -1000;
    const Feel &f = feel();
    const int   frame = g_magSystem.m_frame, state = pc->m_state;
    const bool  gone = frame - s_last > STILL || frame < s_last;        /* a scene, a fall, another room */
    s_last = frame;
    if (gone)
        s_asked = false, s_sprint = -1;
    if (s_step > 0 && !on())
        ends();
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
    begins(pc);
    return goes(pc, pad);
}
} // namespace ror15::about
