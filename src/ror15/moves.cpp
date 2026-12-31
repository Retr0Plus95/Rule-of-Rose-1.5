/* How she moves. See moves.h; the dodge itself and the turn-around are in ror15.cpp. */
#include "ror15/crouch.h"
#include "ror15/moves.h"
#include "ror15/notice.h"
#include "ror15/tuned.h"
#include "ror15/about.h"
#include "ror15/acts.h"
#include "ror15/feel.h"
#include "ror15/tumble.h"
#include "ror15/ror15.h"
#include "ror15/blows.h"
#include "ror15/camera.h"
#include "ror15/eyes.h"
#include "ror15/leans.h"
#include "ror15/limbs.h"
#include "ror15/skirt.h"
#include "ror15/sprawl.h"
#include "ror15/mirror.h"
#include "ror15/chain.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "bed/bedpad.h"
#include "dog/dogactor.h"
#include "game/gamman.h"
#include "i3d/i3rmodel.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "utl/utlmath.h"

namespace ror15::moves
{
namespace
{
constexpr float PI = 3.14159265f;
constexpr int   L1 = 0x400, R2 = 0x200;

static_assert((int)chain::SPRINT == blows::SPRINT && (int)chain::STEP == blows::STEP && (int)chain::DIVE == blows::DIVE && (int)chain::TURN == blows::TURN
              && (int)chain::DODGED == blows::DODGED, "chain.def and blows.h name the moves in the same order");
static_assert(chain::kept(chain::STEP) == chain::kept(chain::LEAP) && chain::kept(chain::STEP) == chain::kept(chain::JUMP) && chain::kept(chain::STEP) == chain::kept(chain::HOP),
              "one button for all of them: L1 can't be kept for two times");

float wrap(float a)
{
    return std::remainder(a, 2.0f * PI);
}

/* ---- breath ---- */
bool  s_winded;
int   s_rested;                     /* steps without an effort */

/* ---- buttons ---- */
int   s_asked;                      /* steps in which L1 still counts */
int   s_turnHeld = -1;              /* steps the turn button is down */
constexpr int TAPPED = 6, HELD = 10;     /* steps the turn button is down: a tap; held */
bool  s_tapped;

bool  s_small;                      /* the jump she wants is the one of the dive's button */
constexpr float SMALL_LEAP = 2.5f;  /* dive_roll */
int   s_diveAsked, s_blow;          /* steps in which it still counts */
int   s_flick;                      /* steps since the stick was thrown to another side */

/* ---- the dive ---- */
constexpr int   FLY = 14, SLIDE = 5;
int   s_dive = -1, s_lies;          /* the step of it; how long she lies there */
int   s_phase;                      /* 0 flies, 1 lies, 2 gets up */
bool  s_weakDive, s_diveRolls;       /* over her shoulder and up again: the one before 838, for comparing (dive_roll = 2) */
bool  s_throws;                      /* to the ground, arms first, and up on hands and knees */
constexpr float OLD_ROLL = 1.5f;     /* from here on */

/* ---- the leap ---- */
constexpr int   AIR = (int)chain::LEAP_LASTS;
TUNED float HIGH = chain::LEAP_HIGH;
int   s_leap = -1;
bool  s_sprints, s_stumbles;        /* the sprint button is down now */
Wish  s_wish;
bool  s_askedStick, s_askedSprint;      /* as the stick and the sprint button were when L1 was pressed */
float s_askedWay;
float s_go[2], s_ofs;
bool  s_held;                       /* her stride is held open */

/* ---- pace ---- */
float s_run = 1.0f, s_walk = 1.0f;
float s_way[2];                     /* cm in the last step */
float       s_even_was;
TUNED float FIRST_STEP = 2.6f, GATHERS = 0.42f, GATHERS_SPRINT = 0.6f, RUNS_OUT = 0.72f;       /* switch run_gathers: cm in the first step, so many more in each one after it; and what is left of her pace in each step of a stop */
TUNED float RUN_PACE = 6.84f, WALK_PACE = 3.74f;       /* cm in one step of the motions at their own speed, on the whole */
constexpr float QUICK_TURN = 1.6f;                          /* as slow as the move for turning round gets for the sake of her pace: 1 is the 2006 game */
float s_even;                       /* the length of her steps, without the ups and downs within one stride */

/* ---- through her eyes ---- */
float s_dip, s_dipSpeed;            /* a landing: a spring */

/* How far apart her feet are, along the floor. */
float stride(DogActor *she)
{
    float     a[4], b[4];
    const int l = she->getNodeIndexByName("Bip01 L Foot"), r = she->getNodeIndexByName("Bip01 R Foot");
    if (l < 0 || r < 0)
        return 0.0f;
    she->getNodeWorldPos(a, l);
    she->getNodeWorldPos(b, r);
    return std::hypot(a[0] - b[0], a[2] - b[2]);
}

float height(int step)
{
    const float t = std::clamp((float)step / (float)AIR, 0.0f, 1.0f);
    return HIGH * 4.0f * t * (1.0f - t);
}
} // namespace

/* ---- breath: only effort costs ---- */

bool effort(MagLifePC *pc, float petals)
{
    if (feel().effort_only == 0.0f || feel().endless_breath != 0.0f)
        return true;
    const int  cost = (int)std::lround(petals * (float)PETAL);
    const bool enough = pc->m_stamina - cost >= TIRED;
    pc->m_stamina = std::max(pc->m_stamina - cost, TIRED);
    if (pc->m_stamina <= TIRED + 10)
        s_winded = true;
    s_rested = 0;
    return enough;
}

Tired tired()
{
    return { s_winded, s_rested };
}

void tired(const Tired &as)
{
    s_winded = as.winded;
    s_rested = as.rested;
}

bool winded()
{
    return s_winded && feel().effort_only != 0.0f;
}

/* A short moment, then slowly, then quicker and quicker: a real rest pays more than ten short ones. */
float rests(MagLifePC *pc, bool effortNow)
{
    if (pc->m_stamina <= TIRED)
        s_winded = true;
    else if (pc->m_stamina >= TIRED + PETAL)
        s_winded = false;
    if (effortNow)
    {
        s_rested = 0;
        return 0.0f;
    }
    const int wait = s_winded ? 34 : 15;
    if (++s_rested <= wait)
        return 0.0f;
    const float grows = 0.55f + std::min((float)(s_rested - wait) / 60.0f, 1.0f) * 1.05f;     /* over two seconds */
    const int   state = pc->m_state;
    return grows * (state == 1 ? 6.0f : state == 2 ? 4.7f : state == 3 ? 2.4f : state == 5 || state == 6 ? 2.6f : 0.0f);
}

/* ---- buttons ---- */

void chosen(BedPad *pad)
{
    static constexpr int OTHER[4] = { 0, R2, L1, 0x100 };
    const int            other = OTHER[std::clamp((int)std::lround(feel().sprint_button), 0, 3)];
    if (other == 0)
        return;
    for (unsigned short *bits : { &pad->m_trig, &pad->m_hold })
    {
        const bool l3 = (*bits & 2) != 0, o = (*bits & other) != 0;
        *bits = (unsigned short)((*bits & ~(2 | other)) | (l3 ? other : 0) | (o ? 2 : 0));
    }
}

bool sprintPressed()
{
    BedPad pad = g_magSystem.m_pad[0];
    chosen(&pad);
    return (pad.m_hold & 2) != 0;
}

/* Where the stick points now. MagLifePC::getStickRotY keeps an old answer unless it is asked every frame. */
float stickHeading(MagLifePC *pc)
{
    float dir[4] = { pc->m_stick_x, 0.0f, -pc->m_stick_y, 1.0f };
    float cam = pc->m_scene->m_camera_entity.getRotY();
    viewRotY(&cam);
    return wrap(utlVecToRotY(dir) + cam);
}

void buttons(MagLifePC *pc, BedPad *pad, bool sprint)
{
    s_diveAsked = std::max(s_diveAsked - 1, 0);
    s_sprints = (pad->m_hold & 2) != 0;
    s_blow = std::max(s_blow - 1, 0);
    if (busy() && (pad->m_hold & 0x800) && blows::asks(pc, pad))
        s_blow = (int)chain::BLOW_IN_AIR;
    else if (feel().dive != 0.0f && (pad->m_trig & 0x1000) && (busy() || (sprint && pc->m_state >= 2 && pc->m_state <= 3)))
    {
        s_diveAsked = chain::kept(chain::DIVE);
        pad->m_trig = (unsigned short)(pad->m_trig & ~0x1000);      /* in 2006 it calls Brown: not while she sprints */
    }
    /* a flick of the stick: she is turning into it already, but it was meant as a step that way */
    static float s_stick;
    const float  stick = std::atan2(pc->m_stick_x, pc->m_stick_y);
    s_flick = std::max(s_flick - 1, 0);
    static bool s_out;          /* it was out already: coming out of the middle is no flick */
    if (pc->m_stick_mag > 0.5f)
    {
        if (!s_out)
            s_stick = stick;
        if (std::fabs(wrap(stick - s_stick)) > 0.75f)
            s_flick = 7;
        s_stick = wrap(s_stick + wrap(stick - s_stick) * 0.3f);
    }
    s_out = pc->m_stick_mag > 0.5f || (s_out && s_flick > 0);
    /* during a blow, or in the second half of a step, it waits for the end of it. The way the stick points is kept with it: a short tap is let go before she can answer */
    const bool waits = pc->m_state == 10 || busy() || about::on() || (acts::on() && acts::step() >= 4);
    s_asked = pad->m_trig & L1 ? chain::kept(chain::STEP) : std::max(s_asked - (waits ? 0 : 1), 0);
    if (pad->m_trig & L1)
        s_askedStick = false, s_askedSprint = s_sprints;
    if (s_asked > 0 && pc->m_stick_mag > 0.0f)
        s_askedStick = true, s_askedWay = stickHeading(pc);
    s_tapped = false;
    if (feel().turn_button == 0.0f)
    {
        s_turnHeld = -1;
        return;
    }
    if (pad->m_trig & R2)
        s_turnHeld = 0;
    else if (s_turnHeld >= 0 && (pad->m_hold & R2))
        s_turnHeld++;
    else if (s_turnHeld >= 0)
    {
        s_tapped = s_turnHeld <= TAPPED;
        s_turnHeld = -1;
    }
}

/* With a gun that isn't full, standing or aiming, L1 is there to reload, as in 2006. */
Wish asks(MagLifePC *pc)
{
    s_small = s_diveAsked > 0 && feel().dive_roll > SMALL_LEAP && feel().own_moves != 0.0f;
    if (s_small)                                    /* a small leap over what is low, and on in the run (931) */
        return s_wish = JUMP;
    if (s_diveAsked > 0)
        return DIVE;
    if (s_asked == 0 || (pc->canReload() && (pc->m_stance != 0 || pc->m_stick_mag == 0.0f)))
        return NOTHING;
    s_stumbles = false;
    if (feel().own_moves != 0.0f)
    {
        if (pc->m_stick_mag == 0.0f && !s_askedStick)
            return s_wish = pc->m_stance == 0 && feel().jump_spot != 0.0f && pc->m_health < 2 ? HOP : STEP;
        const float way = pc->m_stick_mag > 0.0f ? stickHeading(pc) : s_askedWay;
        const bool  aside = pc->m_state == 3 && (s_flick > 0 || std::fabs(wrap(way - pc->m_actor->m_rotate[1])) >= 0.6f);     /* running, the stick to the side is a step to the side */
        if ((s_sprints || s_askedSprint) && !aside && feel().leap != 0.0f && pc->m_health < 2)
        {
            s_stumbles = feel().effort_only != 0.0f && feel().endless_breath == 0.0f && (float)(pc->m_stamina - TIRED) < 0.6f * chain::breath(chain::LEAP) * (float)PETAL;
            return s_wish = s_stumbles ? STEP : LEAP;
        }
    }
    if (pc->m_state != 3 || pc->m_stick_mag == 0.0f || s_flick > 0 || feel().leap == 0.0f)
        return s_wish = STEP;
    return s_wish = std::fabs(wrap(pc->getStickRotY() - pc->m_actor->m_rotate[1])) >= 0.6f ? STEP : feel().own_moves != 0.0f ? JUMP : LEAP;
}

bool askedWay(MagLifePC *pc, float *way)
{
    if (pc->m_stick_mag == 0.0f && !(s_asked > 0 && s_askedStick))
        return false;
    *way = pc->m_stick_mag > 0.0f ? stickHeading(pc) : s_askedWay;
    return true;
}

bool busy()
{
    return s_leap >= 0 || s_dive >= 0 || (acts::on() && acts::kind() != acts::ASIDE);
}

bool strikes(MagLifePC *pc)
{
    if (s_blow == 0 || busy() || pc->m_state != 5 || pc->m_stance == 0)
        return false;
    s_blow = 0;
    pc->changeState(10, 0, 0);
    return true;
}

/* Out of a move into the run without a new start. */
void keeps(MagLifePC *pc, float part)
{
    const float at = pc->m_actor->m_rotate[1], pace = RUN_PACE * feel().run_speed * s_run * part;
    s_way[0] = std::sin(at) * pace;
    s_way[1] = std::cos(at) * pace;
    s_even = 0.0f;
}

/* She has stood here all the time: a test begins. */
void rested()
{
    s_way[0] = s_way[1] = s_even = s_even_was = 0.0f;
    s_dive = s_leap = -1;
    sprawl::rested();
    s_asked = s_diveAsked = s_blow = s_flick = 0;       /* a step asked for at the end of one test was made at the beginning of the next */
    s_askedStick = s_askedSprint = s_tapped = false;
    s_turnHeld = -1;
}

/* Before a run begins that isn't out of a stand: the motion starts at this pace. */
void runsAt(float least, float most)
{
    s_run = std::clamp(s_run, least, std::max(most, least));
}

void answered()
{
    s_asked = s_diveAsked = 0;
}

bool taps()
{
    return s_tapped;
}

/* R2 in 2006: the other camera. Now a tap turns her round, so in the classic view that comes when it is held, once. */
bool otherCamera(bool pressed)
{
    const Feel &f = feel();
    if (f.turn_button == 0.0f)
        return pressed;
    const bool standing = g_magSystem.m_scene.m_pc.m_stick_mag == 0.0f;
    if (f.quick_turn == 0.0f)
        return pressed && standing;
    return standing && f.view == VIEW_ORIGINAL && s_turnHeld == HELD;
}

bool corners()
{
    return s_turnHeld > TAPPED;
}

/* ---- the leap: her own run, its stride held open while she is in the air ---- */

bool leaping()
{
    return s_leap >= 0 || (acts::on() && acts::kind() != acts::ASIDE);
}

bool stumbles()
{
    return s_stumbles;
}

const float *pace()
{
    return s_way;
}

float lift()
{
    return s_leap >= 0 ? height(s_leap) : acts::lift();
}

float over()
{
    return lift() * 0.5f;
}

namespace
{
/* The way the motion on her takes her pelvis, in this step. */
float rootHeight(DogActor *she)
{
    float move[4] = { 0.0f, 0.0f, 0.0f, 1.0f }, turn[4] = {}, at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    const float frame = she->getMotionFrame();
    if (she->getModeArg() >= 0 || frame < 0.0f)
        return she->m_trans_ofs[1];
    const float then = frame + she->getMotionStep();
    she->getMotionMove(frame + frame, then + then, move, turn, at);
    return at[1];
}

/* How much of the leap has room to land, up to a third further when something low is in the way. */
float room(MagLifePC *pc, const float *way)
{
    float at[4] = { pc->m_actor->m_trans[0], pc->m_actor->m_trans[1], pc->m_actor->m_trans[2], 1.0f };
    const float step[4] = { way[0], 0.0f, way[1], 1.0f };
    float       good = 0.0f;
    const int   most = AIR + AIR / 3;
    for (int i = 1; i <= most; i++)
    {
        const float up[4] = { at[0], at[1] - height(std::min(i, AIR)) * 0.5f, at[2], 1.0f };
        if (pc->sweepMove(pc->m_sweep_range, pc->m_sweep_radius, up, step, NULL) >= 0.0f)
            break;
        at[0] += way[0];
        at[2] += way[1];
        if (freeSteps(at) >= 4 && g_gamMan.pickSectaCell(at, 0) != NULL)
        {
            good = (float)i / (float)AIR;
            if (i >= AIR)
                break;
        }
    }
    return good;
}
} // namespace

bool leap(MagLifePC *pc, bool asked, float to)
{
    DogActor *she = pc->m_actor;
    if (acts::on() || (s_leap < 0 && asked && feel().own_moves != 0.0f && s_wish >= LEAP && s_wish <= HOP))
    {
        const bool begins = !acts::on();
        if (begins)
        {
            const chain::Move move = s_wish == LEAP ? chain::LEAP : s_wish == JUMP ? chain::JUMP : chain::HOP;
            if (s_small)                            /* she leaps where she runs, not off to the side */
                to = wrap(she->m_rotate[1] + std::clamp(wrap(to - she->m_rotate[1]), -0.6f, 0.6f));
            if (!acts::start(pc, s_wish == LEAP ? acts::LEAP : s_wish == JUMP ? acts::RUNS : acts::SPOT, s_wish == HOP ? she->m_rotate[1] : to, s_wish == LEAP && std::hypot(s_way[0], s_way[1]) < 5.0f ? chain::LEAP_STAND : 1.0f, pc->m_stance != 0, s_small))
                return false;
            effort(pc, chain::breath(s_small ? chain::DIVE : move));
        }
        const acts::Kind kind = acts::kind();
        const bool       flew = acts::airy();
        if (!acts::go(pc))
            return begins;
        if (flew && !acts::airy())
        {
            s_dipSpeed -= kind == acts::LEAP ? 4.4f : 2.6f;
            blows::comes(blows::SPRINT);
        }
        return true;
    }
    if (s_leap < 0)
    {
        if (!asked || feel().leap == 0.0f)
            return false;
        const float pace = std::clamp(std::hypot(s_way[0], s_way[1]) * 1.15f, 9.0f, 14.0f);
        s_go[0] = std::sin(to) * pace;
        s_go[1] = std::cos(to) * pace;
        const float free = room(pc, s_go);
        if (free < 0.45f)                           /* no place to land: she keeps her feet on the ground */
            return false;
        const bool enough = effort(pc, chain::breath(chain::JUMP));
        const float share = std::min(free, 1.34f) * (enough ? 1.0f : 0.7f);
        s_go[0] *= share;
        s_go[1] *= share;
        s_leap = 0;
        s_held = false;
        s_ofs = she->m_trans_ofs[1];
        std::fprintf(stderr, "ror15: leap, %.0f cm%s\n", std::hypot(s_go[0], s_go[1]) * (float)AIR, enough ? "" : ", short of breath");
    }
    else if (pc->m_state != 3)                      /* something else took her */
    {
        s_leap = -1;
        return false;
    }
    s_leap++;
    /* off the ground with her feet wide apart; they close again just before she lands */
    if (!s_held && (stride(she) > 58.0f || s_leap >= 5))
    {
        s_held = true;
        she->m_motion.m_speed *= 0.18f;
    }
    else if (s_held && s_leap == AIR - 3)
        she->m_motion.m_speed /= 0.18f;
    const float move[4] = { s_go[0], 0.0f, s_go[1], 1.0f };
    pc->moveBy(move, s_ofs, 0.0f);
    she->m_trans_ofs[1] = s_ofs - height(s_leap);
    she->m_dirty = 1;
    s_way[0] = s_go[0];
    s_way[1] = s_go[1];
    if (s_leap >= AIR)
    {
        s_leap = -1;
        she->m_trans_ofs[1] = s_ofs;
        s_dipSpeed -= 2.6f;
        blows::comes(blows::SPRINT);
        s_run = std::min(s_run, 0.85f);             /* she lands, and is back at full pace right after */
        pc->changeState(pc->m_stick_mag > 0.0f ? 3 : 1, 0, 0);
    }
    return true;
}

/* ---- the dive: her own fall onto her hands, thrown forward ---- */

bool safe()
{
    return acts::untouched() || (s_dive >= 0 && s_diveRolls && tumble::overSafe()) || sprawl::safe() || (s_dive >= 0 && !s_diveRolls && !s_throws && s_phase == 0 && s_dive <= (s_weakDive ? 5 : FLY - 1));
}

void falls(MagLifePC *pc)
{
    s_dive = 6;                                     /* no flight: she goes down where she is */
    s_phase = 0;
    s_weakDive = true;
    s_diveRolls = s_throws = false;                 /* the roll before it is over (791) */
    s_lies = 9;
    s_go[0] = std::sin(pc->m_actor->m_rotate[1]) * 7.0f;
    s_go[1] = std::cos(pc->m_actor->m_rotate[1]) * 7.0f;
    if (pc->m_state != 3)
        pc->changeState(3, 0, 0);
    pc->changeMotion(1.5f / 60.0f, "dmgb_in", 0, nullptr, 3);
    std::fprintf(stderr, "ror15: she trips\n");
    note("she trips: three steps in a row");
}

bool dives() { return s_dive >= 0; }
bool rolls() { return s_dive >= 0 && s_diveRolls; }
bool throws() { return s_dive >= 0 && s_throws && g_magSystem.m_scene.m_pc.m_state == 3; }

/* The ground is level as far as a roll goes. */
static bool level(const DogActor *she, float to)
{
    constexpr float STEEP = 0.2f, ROUGH = 6.0f;
    float was = she->m_trans[1];
    for (float far = 30.0f; far <= 210.0f; far += 30.0f)
    {
        const float now = acts::ground(she->m_trans[0] + std::sin(to) * far, she->m_trans[2] + std::cos(to) * far, was);
        if (std::fabs(now - was) > STEEP * 30.0f + ROUGH)
            return false;
        was = now;
    }
    return true;
}

bool dive(MagLifePC *pc, bool asked, float to)
{
    DogActor *she = pc->m_actor;
    if (s_dive < 0)
    {
        if (!asked)
            return false;
        if (feel().dive_roll >= 0.5f && !level(she, to))        /* up or down steps she would roll through them: she runs on */
            return false;
        s_weakDive = !effort(pc, chain::breath(chain::DIVE));
        const float pace = s_weakDive ? 12.0f : 18.5f;
        s_diveRolls = feel().dive_roll > OLD_ROLL;
        s_throws = feel().dive_roll >= 0.5f && !s_diveRolls && sprawl::begins(pc, to, s_weakDive);
        s_go[0] = std::sin(to) * (s_diveRolls ? 1.0f : pace);
        s_go[1] = std::cos(to) * (s_diveRolls ? 1.0f : pace);
        s_dive = s_phase = 0;
        s_lies = s_weakDive ? 14 : 7;
        const float turn = wrap(to - she->m_rotate[1]);
        she->m_rotate[1] = to >= PI ? -PI : to;
        she->addBaseRotY(turn);
        if (s_diveRolls)
            tumble::over(pc, s_weakDive);
        else if (!s_throws)
            pc->changeMotion(1.15f / 60.0f, "dmgb_in", 0, nullptr, 3);
        std::fprintf(stderr, "ror15: dive%s\n", s_weakDive ? ", without breath" : "");
    }
    else if (pc->m_state != 3)                      /* a hit, an event */
    {
        s_dive = -1;
        return false;
    }
    s_dive++;
    s_way[0] = s_way[1] = 0.0f;
    if (s_throws)
    {
        const bool on = sprawl::goes(pc);
        if (sprawl::lands())
            s_dipSpeed -= 4.5f;
        if (on)
            return true;
        s_dive = -1;                                /* she stands. Whoever holds the stick sets off from there */
        s_run = 0.55f, s_even = 0.0f;
        blows::comes(blows::DIVE);
        pc->changeState(1, 0, 0);
        if (pc->m_stick_mag > 0.0f)
            pc->changeState(3, 0, 0);               /* off she goes in the same step, out of her bent knees */
        return true;
    }
    if (s_diveRolls)
    {
        const bool  on = tumble::overSteps();
        const float runs = RUN_PACE * feel().run_speed * s_run, goes = tumble::overPace(runs, runs), move[4] = { s_go[0] * goes, 0.0f, s_go[1] * goes, 1.0f };
        pc->moveBy(move, rootHeight(she), 0.0f);
        if (on)
            return true;
        s_dive = -1;
        keeps(pc, 1.0f);
        blows::comes(blows::DIVE);
        const float at = she->getMotionTime(), speed = she->m_motion.m_speed;
        pc->changeState(pc->m_stick_mag > 0.0f ? 3 : 1, 0, 0);
        if (const char *name = she->getMotionName(she->m_motion.getNo()); pc->m_state == 3 && name != nullptr)      /* on in the same step of her run */
        {
            if (std::strstr(name, "run__") == nullptr)
                pc->changeMotion(speed, "run__x", 0x45, nullptr, 0);
            she->setMotionTime(at);
        }
        return true;
    }
    if (s_phase == 0)
    {
        /* through the air, then a little way over the floor on her hands */
        const float slows = s_dive <= FLY ? 1.0f - 0.3f * (float)s_dive / (float)FLY : 0.6f * std::max(1.0f - (float)(s_dive - FLY) / (float)SLIDE, 0.0f);
        const float move[4] = { s_go[0] * slows, 0.0f, s_go[1] * slows, 1.0f };
        const float t = std::clamp((float)s_dive / (float)FLY, 0.0f, 1.0f), high = (s_weakDive ? 10.0f : 30.0f) * 4.0f * t * (1.0f - t);
        pc->moveBy(move, rootHeight(she) - high, 0.0f);
        if (s_dive == FLY)
            s_dipSpeed -= 4.5f;
        if (s_dive < FLY + SLIDE)
            return true;
        s_phase = 1;
        s_dive = 0;
        pc->changeMotion(1.0f / 60.0f, "dmgb_wait", 0, nullptr, 4);
        return true;
    }
    const float none[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    pc->moveBy(none, rootHeight(she), 0.0f);
    if (s_phase == 1)
    {
        if (s_dive < s_lies)
            return true;
        s_phase = 2;
        s_dive = 0;
        pc->changeMotion((pc->m_stick_mag > 0.0f ? 2.5f : 1.9f) / 60.0f, "dmgb_out", 0, nullptr, 4);
        return true;
    }
    /* with the stick she is off before she stands quite straight */
    const float up = she->getMotionTime(), whole = std::max(she->getMotionLength(she->m_motion.getNo()), 0.1f);
    if (s_dive < 8 || (she->isModeSet() && up < whole * (pc->m_stick_mag > 0.0f ? 0.78f : 0.96f)))
        if (s_dive < 45)
            return true;
    s_dive = -1;
    s_run = 0.7f;
    keeps(pc, chain::KEEPS_DIVE);
    blows::comes(blows::DIVE);
    pc->changeState(pc->m_stick_mag > 0.0f ? 3 : 1, 0, 0);
    return true;
}

/* ---- pace ---- */

float run()
{
    return s_run;
}

bool sprintDown()
{
    return s_sprints;
}

float walk()
{
    return s_walk;
}

void eases(MagLifePC *pc, bool sprint)
{
    const Feel &f = feel();
    if (f.pace_eases == 0.0f)
    {
        s_run = sprint ? f.sprint_speed : 1.0f;
        s_walk = 1.0f;
        return;
    }
    const float was_run = s_run, was_walk = s_walk;
    if (busy())
        return;
    if (pc->m_state == 3)
        s_run += std::clamp((sprint ? f.sprint_speed : 1.0f) - s_run, -0.06f, 0.09f);
    else
        s_run = pc->m_state == 2 ? 0.75f : 0.55f;
    if (pc->m_state == 2 && pc->m_health < 2)
    {
        const float part = std::clamp((pc->m_stick_mag - pc->m_dead_zone) / std::max(runsFrom(false) - pc->m_dead_zone, 0.1f), 0.0f, 1.0f);
        const float low = std::clamp((pc->m_stick_mag - pc->m_dead_zone) / (0.95f - pc->m_dead_zone), 0.0f, 1.0f);
        s_walk += std::clamp((crouch::on() ? crouch::slow(low) : 0.72f + 0.45f * part) - s_walk, -0.06f, 0.06f);
    }
    else
        s_walk = pc->m_state == 3 ? 1.17f : crouch::on() ? 0.6f : 0.85f;
    /* the motion that is playing changes with it, so her feet don't slide */
    const char *name = pc->m_actor->getMotionName(pc->m_actor->m_motion.getNo());
    if (name == nullptr || std::strstr(name, "turn") != nullptr)
        return;
    if (pc->m_state == 3 && std::strstr(name, "run") != nullptr)
        pc->m_actor->m_motion.m_speed *= s_run / was_run;
    else if (pc->m_state == 2 && std::strstr(name, "walk") != nullptr)
        pc->m_actor->m_motion.m_speed *= s_walk / was_walk;
}

/* Where the stick points, seen from her. */
static float stickFromHer(MagLifePC *pc)
{
    float dir[4] = { pc->m_stick_x, 0.0f, -pc->m_stick_y, 1.0f };
    return wrap(utlVecToRotY(dir));
}

/* The move for turning right round at a run covers about as much ground as her run does. Played at more than twice its speed for a quick answer it threw
 * her 40 cm ahead in two steps, even when she had only just set off, and then shot her back. Now she is never faster in it than she came, or than she
 * runs: the move itself goes a little slower where it covers most ground, the rest is taken off her way. */
static bool s_turnsRound;                       /* since the last step already. Not by the number of the step: the world may stand still in between */

static bool turnsAtPace(MagLifePC *pc, float *move)
{
    static int   s_no;
    static float s_most, s_full;
    const int    no = pc->m_actor->m_motion.getNo();
    const char  *name = pc->m_actor->getMotionName(no);
    if (feel().turn_pace == 0.0f || name == nullptr || (std::strstr(name, "run_turn") == nullptr && (feel().turn_even == 0.0f || notice::danger() || std::strstr(name, "turn") == nullptr)))
        return false;
    const bool  walks = std::strstr(name, "run_turn") == nullptr;                    /* and the one of her walk: it darted 12 cm in its last step */
    const float runs = walks ? WALK_PACE * feel().walk_speed * 1.3f : RUN_PACE * feel().run_speed, len = std::hypot(move[0], move[2]);
    float      &speed = pc->m_actor->m_motion.m_speed;
    const bool  goesOn = s_turnsRound && no == s_no;
    if (!s_turnsRound)
        s_most = std::max(std::hypot(s_way[0], s_way[1]), 2.0f);
    if (!goesOn)
        s_full = speed;
    s_turnsRound = true, s_no = no;
    s_most += (std::max(runs, s_most) - s_most) * 0.3f;
    if (len > 0.2f)
        speed = std::clamp(speed * s_most / len, s_full * std::min(QUICK_TURN / std::max(feel().turn_animation, 0.1f), 1.0f), s_full);
    if (goesOn && std::strstr(name, "r180b") != nullptr && move[0] * s_way[0] + move[2] * s_way[1] < 0.7f * (s_way[0] * s_way[0] + s_way[1] * s_way[1]))
    {   /* on her way back already: the last step, in which the move ends, isn't a whole one */
        move[0] = s_way[0];
        move[2] = s_way[1];
        return true;
    }
    const float part = len > s_most ? s_most / len : 1.0f;
    s_way[0] = move[0] *= part;
    s_way[1] = move[2] *= part;
    return true;                                /* s_way: with that she runs on, or comes to a stop */
}

void had(float x, float z)
{
    s_way[0] = x, s_way[1] = z;
    s_even = std::hypot(x, z);
}

void step(MagLifePC *pc, float *move)
{
    const int state = pc->m_state;
    if (state != 4)
        s_turnsRound = false;
    if (state == 2 || state == 3)
    {
        /* In 2006 she takes a step, stands while her legs blend into the run, and is at full pace the next moment. Here her body goes
         * at the pace of the motion on the whole, and keeps half of the push of each stride. */
        float len = std::hypot(move[0], move[2]);
        if (feel().pace_eases != 0.0f && pc->m_health < 2)
        {
            const float whole = (state == 3 ? RUN_PACE : WALK_PACE) * pc->getHealthMotionStep(), at = pc->m_actor->m_rotate[1];
            if (s_even < 0.5f)
                s_even = std::hypot(s_way[0], s_way[1]);
            float rise = ((len > whole * 0.5f ? (whole + len) * 0.5f : whole) - s_even) * 0.42f;
            if (state == 3 && feel().run_gathers != 0.0f && !notice::danger() && !crouch::on())         /* the first step at once, then a stride or two of walking that grow into the run (940). With somebody after her only speed counts */
            {
                if (s_even < FIRST_STEP)
                    s_even = std::min(FIRST_STEP, whole), rise = std::min(rise, GATHERS);
                rise = std::min(rise, s_sprints ? GATHERS_SPRINT : GATHERS);
            }
            s_even += rise;
            move[0] = len > 0.2f ? move[0] * s_even / len : std::sin(at) * s_even;
            move[2] = len > 0.2f ? move[2] * s_even / len : std::cos(at) * s_even;
            len = s_even;
        }
        else
            s_even = s_even < 0.5f ? len : s_even + (len - s_even) * 0.12f;
        if (acts::unwinds())                                 /* the weapon let go: where she went, whichever way she faces; quicker only when she sees where */
        {
            const float to = pc->m_stick_roty, along = std::max(std::cos(to - pc->m_actor->m_rotate[1]), 0.0f), most = std::max(std::hypot(s_way[0], s_way[1]), 5.0f + 5.5f * along);
            s_even = std::min(s_even, most);
            for (int i = 0; i < 2; i++)
                move[i * 2] = s_way[i] += ((i == 0 ? std::sin(to) : std::cos(to)) * s_even - s_way[i]) * 0.5f;
            return;
        }
        if (freeEyes() && pc->m_stick_mag > 0.0f)
        {
            float yaw = 0.0f;
            viewRotY(&yaw);
            const float from_her = stickFromHer(pc), to = yaw + from_her;
            const float slower = 0.84f + 0.16f * std::cos(from_her);         /* sideways a little, backwards a third */
            const float want[2] = { std::sin(to) * s_even * slower, std::cos(to) * s_even * slower };
            for (int i = 0; i < 2; i++)
                s_way[i] += (want[i] - s_way[i]) * (feel().pace_eases != 0.0f ? 0.34f : 1.0f);
            move[0] = s_way[0];
            move[2] = s_way[1];
            return;
        }
        s_way[0] = move[0];
        s_way[1] = move[2];
        return;
    }
    s_even_was = s_even > 0.0f ? s_even : s_even_was;            /* out of a run she takes a step or two to stop, out of a walk hardly one */
    s_even = 0.0f;
    if (state == 4 && turnsAtPace(pc, move))
        return;
    if (state == 1 && feel().pace_eases != 0.0f && std::hypot(s_way[0], s_way[1]) > 1.0f)
    {
        for (int i = 0; i < 2; i++)
        {
            s_way[i] *= feel().run_gathers != 0.0f && s_even_was > 5.5f ? RUNS_OUT : 0.52f;
            move[i * 2] += s_way[i];
        }
        return;
    }
    s_way[0] = s_way[1] = 0.0f;
}

/* ---- the classic cameras ---- */

static float s_kept, s_cameraWas, s_keptStick;
static int   s_watched = -10, s_loose;                  /* s_loose: steps since the stick was let go */
TUNED float  STEERS = 1.0f, SWINGS = 0.6f;              /* radians the stick may turn before it counts by the new picture: a second key makes 0.79 of it */
constexpr int BLINK = 5;                                /* steps: from one key to the next, both are up that long */

void watchCuts(MagLifePC *pc)
{
    float view = 0.0f;
    if (viewRotY(&view))                            /* one of the new views: there are no cuts */
    {
        s_kept = 0.0f;
        s_watched = -10;
        return;
    }
    float       now = pc->m_scene->m_camera_entity.getRotY();
    camera::held(&now);
    const float stick = stickFromHer(pc);
    const bool  holds = pc->m_stick_mag > 0.0f;
    const bool  steers = feel().cut_steers != 0.0f;
    s_loose = holds ? 0 : s_loose + 1;
    if (s_loose > (steers ? BLINK : 0) || (holds && s_kept != 0.0f && std::fabs(wrap(stick - s_keptStick)) > (steers ? STEERS : SWINGS)))
        s_kept = 0.0f;
    if (const float cut = wrap(s_cameraWas - now); s_loose <= (steers ? BLINK : 0) && s_watched >= gameStep() - 2 && std::fabs(cut) > 0.3f)
    {
        s_kept = wrap(s_kept + cut);
        if (holds)
            s_keptStick = stick;
    }
    s_cameraWas = now;
    s_watched = gameStep();
}

float keptTurn()
{
    return s_kept;
}

/* ---- the stick is always heard ---- */

static bool s_unheard[3];

void listens(const MagLifePC *pc)
{
    if (pc->m_stick_change > pc->m_stick_threshold)
        s_unheard[0] = s_unheard[1] = s_unheard[2] = true;
}

bool heard(int whose)
{
    const bool now = s_unheard[whose] && feel().light_feet != 0.0f;
    s_unheard[whose] = false;
    return now;
}

/* ---- through her eyes ---- */

bool viewTurns()
{
    float yaw = 0.0f;
    return viewRotY(&yaw);
}

bool freeEyes()
{
    float yaw;
    return feel().eyes_free != 0.0f && feel().view == VIEW_EYES && viewRotY(&yaw);
}

void faces(MagLifePC *pc)
{
    float yaw = 0.0f;
    if (!freeEyes() || about::on() || pc->m_state < 1 || pc->m_state > 6 || !(feel().turn_calm != 0.0f ? viewNow(&yaw) : viewRotY(&yaw)))      /* where it looks, not what the stick means: pulled back with the sprint button the view turned round, and she ran on backwards */
        return;
    DogActor   *she = pc->m_actor;
    const float d = wrap(yaw - she->m_rotate[1]);
    she->m_rotate[1] = yaw >= PI ? -PI : yaw;
    she->m_dirty = 1;
    she->addBaseRotY(d);
}

Sway sway(MagLifePC *pc, float went, float sideways)
{
    static float         s_steps, s_much, s_lean, s_air, s_out;
    static const Forgets s_forgets([] { s_steps = s_much = s_lean = s_air = s_out = s_dip = s_dipSpeed = 0.0f; });
    const float  strong = feel().eyes_sway;
    const float  pace = went / 8.7f;                /* 1: her run */
    s_much += (std::clamp(pace, 0.0f, 1.35f) - s_much) * 0.16f;
    s_steps = std::fmod(s_steps + went / (62.0f + 34.0f * std::min(pace, 1.3f)) * PI, 2.0f * PI);
    s_lean += (std::clamp(sideways / 8.7f, -1.0f, 1.0f) * 0.016f - s_lean) * 0.12f;
    const float tired = std::clamp(1.0f - breathLeft(), 0.0f, 1.0f);
    s_out += ((breathLeft() < 0.0f ? 0.0f : tired) - s_out) * 0.05f;
    s_air = std::fmod(s_air + (0.23f + 0.75f * s_out) / 30.0f * 2.0f * PI, 2.0f * PI);
    s_dipSpeed += -0.13f * s_dip - 0.42f * s_dipSpeed;
    s_dip += s_dipSpeed;
    const float breath = std::sin(s_air) * (0.35f + 0.9f * s_out);
    const float in_air = leaping() ? 0.0f : 1.0f;
    Sway        out;
    out.up = (std::cos(2.0f * s_steps) * 1.9f * s_much * in_air + breath) * strong + s_dip * 1.6f * std::min(strong, 1.0f);
    out.side = std::sin(s_steps) * 1.3f * s_much * in_air * strong;
    out.roll = (std::sin(s_steps) * 0.0035f * s_much * in_air + s_lean) * strong;
    out.tilt = breath * 0.0022f * strong;
    (void)pc;
    return out;
}

/* Her bones, known as hers: her head is left out then (eyes.cpp). */
sceVu0FMATRIX *headless(DogActor *who, sceVu0FMATRIX *nodes)
{
    static std::vector<float> s_copy;
    if (mirror::on())
        return nodes;
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    const bool hers = nodes != nullptr && who == (she != nullptr ? she : doorOpener()) && !meltHeld();      /* at a door the scene has her; between two rooms nobody sees her */
    if (hers)
        leans::look(who, &nodes[0][0][0]);          /* whole, also when her head isn't drawn */
    if (nodes == nullptr || feel().eyes_body == 0.0f || !throughHerEyes(who))
    {
        if (hers)
            limbs::look(who, &nodes[0][0][0]);
        return nodes;
    }
    const int count = (int)who->m_i3r_root->m_item.getChildren()[3].getNumChild();
    s_copy.assign(&nodes[0][0][0], &nodes[0][0][0] + (std::size_t)count * 16);
    eyes::hasBones(who, s_copy.data());
    skirt::inHerEyes(who, s_copy.data());
    if (hers)
        limbs::look(who, s_copy.data());
    return reinterpret_cast<sceVu0FMATRIX *>(s_copy.data());
}
} // namespace ror15::moves
