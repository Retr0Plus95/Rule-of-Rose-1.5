/* How her blows answer the buttons.
 *
 * In 2006 a second press counts only in the last 30 percent of a swing, an earlier one is lost, and until the arm is back she can neither
 * dodge nor walk: after the third blow with a pipe or an axe she stands there for 1.2 seconds. Here
 *   - a press during a blow is kept, and the next blow of the row starts soon after the last one has counted
 *   - Circle ends a blow that has counted; pressed a little earlier it is kept until then (since the block has it: only with a gun, L1 does it for the others)
 *   - Cross during a dodge is kept: she strikes as soon as she stands
 *   - with the stick she walks out of the last part
 *   - the first blow turns her to the one she fights, also when she strikes in the instant she raises the weapon
 * What stays: a blow that has begun is dealt. Nothing ends it before it has counted.
 */
#include "ror15/swing.h"
#include "ror15/tuned.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"
#include "ror15/brawl.h"
#include "ror15/block.h"
#include "ror15/blows.h"
#include "ror15/chain.h"
#include "ror15/clash.h"
#include "ror15/feel.h"
#include "ror15/fists.h"
#include "ror15/heavy.h"
#include "ror15/moves.h"
#include "ror15/panic.h"

#include <algorithm>
#include <cmath>

namespace ror15::swing
{
namespace
{
constexpr int   TURNS = 9;              /* steps */
TUNED float TURN = 0.36f;           /* 20 degrees in each */

int   s_circle = -1000, s_late = -1000;
float s_to = NAN;
int   s_turns, s_facing;                /* steps she may still turn: while she draws back, and before it */
bool  s_cross, s_up, s_held;
int   s_dodge = -1000;                  /* the last step of a dodge, and where it began */
float s_began[2];

const Forgets s_forgets([] { s_turns = s_facing = 0; });        /* a swing that was broken off */

bool on()
{
    return feel().quick_blows != 0.0f;
}

bool recent(int step)
{
    return gameStep() >= step && gameStep() - step <= chain::kept(chain::BLOW) + panic::keeps();
}
}

/* In 2006 all of one kind swing alike and only the damage differs, so a stick is just a bad axe. What hurts less is quicker here (block.def). */
float pace(MagLifePC *pc)
{
    return 1.0f + (block::pace(pc->getEquipItem()) - 1.0f) * feel().weapon_pace;
}

static bool counted(MagLifePC *pc)
{
    if (!on() || pc->m_state != 10)
        return false;
    float from, to;
    pc->getHitFrameRange(&from, &to);
    return pc->m_actor->getMotionFrame() > to;
}

bool over(MagLifePC *pc)
{
    if (clash::going())                         /* a wall has stopped it: only after that moment */
        return clash::free();
    if (fists::pushing())
        return fists::free();
    if (brawl::doing())                          /* before it swings forward she may think better of it, and once it has counted */
        return (feel().break_off != 0.0f && brawl::drawing()) || brawl::spent();
    return (on() && heavy::breaksOff(pc)) || counted(pc);
}

bool spent(MagLifePC *pc)
{
    if (clash::going())
        return clash::free();
    return fists::pushing() ? fists::free() : brawl::doing() ? brawl::spent() : counted(pc);
}

void aims()
{
    s_turns = on() ? TURNS : 0;
}

/* How far the one she fights is from where she looks; 0 when nobody is near. */
float offOf(MagLifePC *pc)
{
    float        best = 200.0f, off = 0.0f;
    const float *me = pc->m_actor->m_trans;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || g_emyManager.testEmyHittable(emy->GetOid()) == 0)
            continue;
        float at[4] = {};
        emy->getBasePos(at);
        const float gap = std::hypot(at[0] - me[0], at[2] - me[2]), away = emy->GetOid() == pc->m_target_no ? 0.0f : gap;
        if (away >= best || gap > 300.0f || std::fabs(at[1] - me[1]) > 80.0f)
            continue;
        best = away;
        off = std::remainder(std::atan2(at[0] - me[0], at[2] - me[2]) - pc->m_actor->m_rotate[1], 6.2831853f);
    }
    return off;
}

/* One step of turning. true: she looks at the one she fights. */
bool face(MagLifePC *pc)
{
    const float off = offOf(pc), step = std::clamp(off, -TURN, TURN);
    pc->m_actor->m_rotate[1] = std::remainder(pc->m_actor->m_rotate[1] + step, 6.2831853f);
    pc->m_actor->m_dirty = 1;
    pc->m_actor->addBaseRotY(step);         /* the move under way keeps a direction of its own */
    return std::fabs(off) < TURN + 0.3f;
}

void turn(MagLifePC *pc)
{
    float from = 0.0f, to = 0.0f;
    pc->getHitFrameRange(&from, &to);
    if (s_turns <= 0 || pc->m_state != 10 || pc->m_actor->getMotionFrame() > from)
        return;
    s_turns--;
    face(pc);
}

/* Raising a weapon turned her in 2006, and that took its time; a strike in the same instant went wherever she was looking. So she
 * turns first, and strikes as soon as she looks at him. */
bool turnsFirst(MagLifePC *pc)
{
    if (s_facing <= 0)
        return false;
    s_facing = pc->m_stance != 0 && (pc->m_state == 5 || pc->m_state == 6) ? s_facing - 1 : 0;
    if (pc->m_stance == 0 || (pc->m_state != 5 && pc->m_state != 6) || (!face(pc) && s_facing > 0))
        return false;
    s_facing = 0;
    pc->changeState(10, 0, 0);
    return true;
}

void facing(MagLifePC *pc)
{
    face(pc);
}

bool turnsBefore(MagLifePC *pc)
{
    if (!on() || pc->m_weapon_type == 1 || pc->m_1b0 >= 0 || std::fabs(offOf(pc)) < 0.7f)
        return false;
    s_facing = TURNS;
    return true;
}

void pad(MagLifePC *pc, BedPad *pad, int *wants)
{
    if (!on())
        return;
    block::press(pc, pad);
    turn(pc);
    blows::pad(pc, pad);
    if ((pad->m_hold & 0x800) && blows::asks(pc, pad))
    {
        *wants = 1;
        s_late = gameStep();
    }
    if (brawl::doing())
    {
        brawl::asked(*wants != 0);
        if (*wants == 0 && pc->m_stick_mag > 0.5f && brawl::walks())
            pc->changeState(6, 0, 0);
        return;
    }
    if (*wants == 0 && pc->m_stick_mag > 0.5f && !clash::going() && counted(pc) && pc->m_actor->getMotionTimeRatio() > chain::from(chain::BLOW, chain::STILL))
        pc->changeState(6, 0, 0);
}

bool nextNow(MagLifePC *pc, int combo, int wants)
{
    if (fists::pushing())
        return fists::over() || (wants != 0 && fists::free());
    if (brawl::doing())
        return brawl::over() || (wants != 0 && brawl::next());
    if (!on() || wants == 0 || combo >= 2)
        return false;
    float from, to;
    pc->getHitFrameRange(&from, &to);
    return pc->m_actor->getMotionFrame() >= to + chain::from(chain::BLOW, chain::BLOW) + 60.0f * std::fabs(pc->m_actor->m_motion.m_speed) * panic::later(true);     /* a step is so many of its frames: a heavy thing swings slower */
}

bool again()
{
    const bool now = on() && recent(s_late);
    s_late = -1000;
    return now;
}

/* The game drops every other button in the step in which she raises the weapon, so this looks one step later: pressed since then? */
bool raised(MagLifePC *pc, BedPad *pad)
{
    const bool up = pc->m_stance != 0 && pc->m_state == 5, held = blows::heldNow(pc, pad);
    const bool now = on() && up && !s_up && held && !s_held && pc->m_mode != 1 && pc->m_mode != 3;
    s_up = pc->m_stance != 0;
    s_held = held;
    if (now)
        s_facing = TURNS;
    float back[2];
    const bool ready = pc->m_state == 5 || pc->m_state == 6 || over(pc);
    static bool s_push;                         /* asked for during a blow: it comes as soon as that has counted, however long the world stands still for the hit */
    if (pc->m_state == 10 && !ready)
        s_push = s_push || (!fists::pushing() && (pad->m_trig & 0x1000) != 0);
    else
    {
        if (s_push && ready)
            pad->m_trig |= 0x1000;
        s_push = false;
    }
    if (fists::asks(pc, &pad->m_trig, ready))
        return true;
    if (!steps(back) && block::pad(pc, pad, ready))
        return true;
    return turnsFirst(pc);
}

static int   s_sideAt = -1000;
static float s_side;
bool dodges(MagLifePC *pc, BedPad *pad, float *to)
{
    const bool pressed = (pad->m_trig & 0x2000) != 0 && !block::ours(pc), stands = pc->m_state == 5 || pc->m_state == 6;
    if (pressed && pc->m_state == 10)
    {
        s_circle = gameStep();
        s_to = *to;
    }
    if (pc->m_state != 10)
        s_sideAt = -1000;
    else if (moves::asks(pc) == moves::STEP)    /* asked for while it swings. Kept until it has counted, however long the world stands still for the hit; and to that side, although the stick is let go */
    {
        if (!recent(s_sideAt) || !std::isnan(*to))
            s_side = *to;
        s_sideAt = gameStep();
    }
    if (recent(s_sideAt) && over(pc))
    {
        s_sideAt = -1000;
        if (std::isnan(*to))
            *to = s_side;
        return true;
    }
    s_cross = false;
    if (stands ? !pressed : !over(pc) || !recent(s_circle))
        return false;
    s_circle = -1000;
    if (!stands && std::isnan(*to))         /* the stick is back in the middle: where it pointed when she asked */
        *to = s_to;
    return true;
}

void inDodge(BedPad *pad)
{
    if (const float *me = g_magSystem.m_scene.m_pc.m_actor->m_trans; gameStep() - s_dodge > 1 || gameStep() < s_dodge)
    {
        s_began[0] = me[0];
        s_began[1] = me[2];
    }
    s_dodge = gameStep();
    s_cross = s_cross || (on() && blows::asks(&g_magSystem.m_scene.m_pc, pad));
}

bool steps(float *back)
{
    if (gameStep() - s_dodge > 1 || gameStep() < s_dodge || g_magSystem.m_scene.m_pc.m_actor == nullptr)
        return false;
    const float *me = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    back[0] = s_began[0] - me[0];
    back[1] = s_began[1] - me[2];
    return true;
}

bool strikes(MagLifePC *pc)
{
    const bool now = s_cross && pc->m_stance != 0 && pc->m_mode != 1 && pc->m_mode != 3;
    s_cross = false;
    if (now)
        s_facing = TURNS;
    return now && turnsFirst(pc);
}
}
