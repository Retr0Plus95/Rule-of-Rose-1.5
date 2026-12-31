/* The block. It must never be strong enough to stand in for a whole fight, and whoever pushes somebody big pays for it.
 *
 * There are three things on one button, Circle with the weapon up:
 *   held           arms and weapon before her face. Always there, and never enough: part of every blow gets through, each costs breath that
 *                  doesn't come back meanwhile, wears the weapon and pushes her back. With no breath left her guard is broken
 *   pressed late   the blow is turned aside: nothing gets through, he staggers, Cross is the counterblow. Pressing over and over doesn't do it
 *   and Cross      she pushes him away. A small one falls, a middle one stumbles, a big one pushes her. After a blow turned aside anyone can
 *                  be pushed, once
 * Grabs are never blocked, nor anything from behind. Bare hands can only push.
 *
 * No new animation: the second swing of each weapon begins with both arms before her face, and there it is held still. */
#include "ror15/block.h"
#include "ror15/tuned.h"
#include "ror15/controls.h"
#include "ror15/balance.h"

#include "bed/bedpad.h"
#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "lib/unassigned.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "ror15/blows.h"
#include "ror15/boss.h"
#include "ror15/chain.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/fights.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/swing.h"
#include "task/tsk_man.h"
#include "task/tsk_scene.h"
#include "utl/utlgame.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

namespace ror15::block
{
namespace
{
enum Size { SMALL, MIDDLE, BIG };
struct Weapon
{
    int         item;
    const char *name;
    float       pace, stops, breath;
    int         holds;
};
struct Enemy
{
    int         type;
    const char *name;
    Size        stands, charges;
};
constexpr Weapon WEAPONS[] = {
#define WEAPON(item, name, pace, stops, breath, holds) { item, name, pace, stops, breath, holds },
#define ENEMY(type, name, stands, charges)
#define PART(name, number, words)
#include "ror15/block.def"
};
constexpr Enemy ENEMIES[] = {
#define WEAPON(item, name, pace, stops, breath, holds)
#define ENEMY(type, name, stands, charges) { type, name, stands, charges },
#define PART(name, number, words)
#include "ror15/block.def"
};
#define WEAPON(item, name, pace, stops, breath, holds)
#define ENEMY(type, name, stands, charges)
#define PART(name, number, words) TUNED float name = number;
#include "ror15/block.def"

TUNED float QUICK = 2.4f;                   /* times the pace of that move */
constexpr int CIRCLE = 0x2000, HAND = 0, GUN = 1, KNIFE = 2, STEPS = 6;
constexpr int STAGGERS = 1, FALLS = 2, RUNS_ON = 7;     /* how a blow is taken (tsk_scene.cpp): anything else has hold of her */
const bool    s_log = std::getenv("ROR15_LOG") != nullptr;

bool     s_on, s_was;                           /* she blocks; Circle was down a step ago */
bool     s_true;                                /* this press can still turn a blow aside */
int      s_last = -1000, s_since, s_pressed = -1000, s_aside = -1000, s_lowered = -1000;
int      s_breath;                              /* it doesn't grow meanwhile */
float    s_push, s_way[2];                      /* cm still to slide, and where to */
float    s_speed;                               /* of the move that raises her arms */
unsigned s_staggers, s_open, s_tooBig;          /* he turned her blow aside just now; he is open; she pushes against him */
int      s_openUntil = -1000, s_pushedAt = -1000;
unsigned s_from;                                /* whose blow the last one was */
int      s_fromAt = -1000;

const Forgets s_forgets([] {                    /* nobody pushes her, nobody is open */
    s_push = 0.0f;
    s_staggers = s_open = s_tooBig = s_from = 0;
    s_pressed = s_aside = s_lowered = s_openUntil = s_pushedAt = s_fromAt = -1000;
});

const Weapon &weapon(int item)
{
    for (const Weapon &w : WEAPONS)
        if (w.item == item)
            return w;
    return WEAPONS[std::size(WEAPONS) - 1];
}

int now()
{
    return gameStep();
}

float offOf(unsigned oid)                       /* how far beside her nose he stands */
{
    const DogActor &she = *g_magSystem.m_scene.m_pc.m_actor;
    float           at[4] = {};
    g_gamMan.getObjPos(oid, at);
    return std::remainder(std::atan2(at[0] - she.m_trans[0], at[2] - she.m_trans[2]) - she.m_rotate[1], 6.2831853f);
}

void slideFrom(unsigned oid, float cm)
{
    const DogActor &she = *g_magSystem.m_scene.m_pc.m_actor;
    float           at[4] = {};
    g_gamMan.getObjPos(oid, at);
    const float x = she.m_trans[0] - at[0], z = she.m_trans[2] - at[2], away = std::max(std::hypot(x, z), 1.0f);
    s_way[0] = x / away;
    s_way[1] = z / away;
    s_push = cm;
}

std::string nameOf(unsigned oid)
{
    const EmyMain *emy = g_emyManager.findEmy(oid);
    for (const Enemy &e : ENEMIES)
        if (emy != nullptr && const_cast<EmyMain *>(emy)->GetType() == e.type)
            return std::string("the ") + e.name;
    return "he";
}

Size sizeOf(unsigned oid)
{
    EmyMain *emy = g_emyManager.findEmy(oid);
    if (emy == nullptr)
        return SMALL;
    for (const Enemy &e : ENEMIES)
        if (emy->GetType() == e.type)
        {
            const int   no = g_gamMan.getActorNo(oid);
            DogActor   *he = no >= 0 ? &g_magSystem.m_scene.m_actors[no] : nullptr;
            const char *does = he != nullptr && he->getMotionNo() >= 0 && he->m_motion_data != nullptr ? he->m_motion_data[he->getMotionNo()].m_name : nullptr;
            const bool  comes = emy->m_state == 13 || emy->m_state == 14 || (does != nullptr && (std::strstr(does, "run") != nullptr || std::strstr(does, "atk_bite") != nullptr));
            return comes ? e.charges : e.stands;
        }
    return BIG;
}

void sound(MagLifePC *pc, bool aside)
{
    /* Things of iron and of wood that fall, in the imps' own sounds. Those are there three times, a set for some chapters each, and only one is loaded.
     * In Hoffman's room none is: his steps on iron and on wood. */
    static constexpr u_int METAL[] = { 0x0c000376, 0x0c010445, 0x0c0204a7, 0x1f000549 }, WOOD[] = { 0x0c000373, 0x0c010442, 0x0c0204a4, 0x1f000547 };
    const int   item = pc->getEquipItem();
    const bool  wood = item == 0xa3d || item == 0xa26 || item == 0xa27;
    const int   blow = (int)g_gamMan.m_sndMan.playSE(utlGetSoundSE((u_int)pc->getAttackSeNo(0, 0, 1)), true, nullptr, 0);
    int         rings = -1;
    for (int i = 0; aside && i < 4 && rings < 0; i++)
        rings = (int)g_gamMan.m_sndMan.playSE(wood ? WOOD[i] : METAL[i], true, nullptr, 0);
    if (aside && rings < 0)                     /* a room without any of them: another weapon's hit rings along, those are always loaded */
        rings = (int)g_gamMan.m_sndMan.playSE(utlGetSoundSE(pc->getAttackSeNo(0, 0, 1) == 0x6b ? 0x47u : 0x6bu), true, nullptr, 0);
    if (s_log)
        std::fprintf(stderr, "ror15block %d sounds %x as %d%s %d\n", now(), pc->getAttackSeNo(0, 0, 1), blow, aside ? (wood ? ", wood as" : ", metal as") : ", held", rings);
}

/* He has been turned aside: his blow is over, and he needs a moment. Done a step later, so not in the middle of his own. */
void stagger(MagLifePC *pc, unsigned oid)
{
    if (boss::parried(oid))
        return;
    ACHRstat *achr = g_gamMan.getAchr(oid);
    EmyMain  *emy = g_emyManager.findEmy(oid);
    if (achr == nullptr || emy == nullptr || emy->GetType() > 2 || (achr->m_flags & 0x400) != 0)
        return;
    int *slot = &achr->m_task[3];
    g_emyManager.pauseEmy(oid, 1);
    if (g_taskMan.getTask(*slot) != 0)
    {
        g_taskMan.killTask(*slot);
        *slot = -1;
    }
    ScnDamageParam param = { 0, pc->getAttackType(pc->getEquipItem()), 0 };
    g_taskMan.addTask(1, -1, 1, 0, new TskDamage(oid, g_gamMan.m_pcPtr->m_oid, &param, 1), 0, slot, 0x11);
    achr->m_flags &= ~0x400u;                   /* one that staggers can't be hit, in 2006. This one must be: the counterblow comes now */
}

void raises(MagLifePC *pc)
{
    s_on = true;
    s_since = 0;
    s_breath = pc->m_stamina;
    if (pc->m_state != STEPS)
        pc->changeState(STEPS, 0, 0);
    pc->changeMotion(QUICK / 60.0f, pc->m_weapon_type == KNIFE ? "knife_atk2" : "ax_atk2", 0, nullptr, 3);
    pc->clearSubMotion();
    if (s_log)
        std::fprintf(stderr, "ror15block %d up%s\n", now(), s_true ? "" : ", pressed too often");
}

void lowers(MagLifePC *pc, int state)
{
    s_on = false;
    if (state == 10)
        s_lowered = now();
    pc->changeState(state, 0, 0);
}

/* The arms go up in three steps or so, and there they stay. The last step is as long as it has to be: the swing goes on right behind it. */
void holds(MagLifePC *pc)
{
    constexpr float AX = -3.0f, BLADE = 4.0f;   /* frames of the swing, below zero: before it has quite begun. Seen in pictures from all three views */
    DogActor   &she = *pc->m_actor;
    const float frame = she.getMotionFrame(), left = (pc->m_weapon_type == KNIFE ? BLADE : AX) - frame, step = QUICK * 2.0f;
    if (s_since == 0)
        s_speed = she.m_motion.m_speed;
    she.m_motion.m_speed = s_speed * std::clamp(left / step, 0.0001f, 1.0f);
}

void pushed(MagLifePC *pc)
{
    static bool s_told;
    u_short     life = 0, full = 0;
    const unsigned oid = s_tooBig;
    s_tooBig = 0;
    s_on = false;
    g_gamMan.getPcParam(0x1b, &life);
    g_gamMan.getPcParam(0x1c, &full);
    const int hurts = (int)std::lround(PUSHED_HURTS * (float)full);
    if (g_gamMan.m_pcPtr != nullptr && (g_gamMan.m_pcPtr->m_flags & 0x400) == 0)
    {
        life = (u_short)std::max(1, (int)life - hurts);
        g_gamMan.setPcParam(0x1b, &life);
    }
    moves::effort(pc, PUSHED_BREATH);
    blowHurts(hurts, full);
    slideFrom(oid, PUSHED_BACK);
    emyPlaySE(oid, boss::fights() ? 0x13 : 0xb);                        /* his voice: that is all he does about it */
    g_magSystem.m_scene.setPCState14(STAGGERS, 1);
    debug::tell("Jennifer: too big to push, " + nameOf(oid) + " pushes her back");
    if (!s_told)
        costSay("Too big to push. Turn a blow aside first", 150);
    s_told = true;
}
} // namespace

bool ours(MagLifePC *pc)
{
    return feel().block != 0.0f && pc->m_weapon_type != GUN;
}

float pace(int item)
{
    return weapon(item).pace;
}

int holds(int item)
{
    return weapon(item).holds;
}

/* When the button went down: also during a blow, when nothing of the rest is asked. */
void press(MagLifePC *pc, BedPad *pad)
{
    static int s_seen = -99;
    const bool held = (pad->m_hold & CIRCLE) != 0 && ours(pc) && pc->m_stance != 0;
    if (now() - s_seen > 12 || now() < s_seen)
        s_was = false;
    s_seen = now();
    if (held && !s_was)
    {
        s_true = now() - s_pressed > (int)ANEW || now() < s_pressed;
        s_pressed = now();
    }
    s_was = held;
}

bool pad(MagLifePC *pc, BedPad *pad, bool ready)
{
    const bool gone = now() - s_last > 12 || now() < s_last, held = (pad->m_hold & CIRCLE) != 0 && ours(pc) && pc->m_stance != 0;
    s_last = now();
    if (gone)                                   /* a scene, a fall, another room; a blow makes the world stand still for less than that */
        s_on = false;
    if (s_staggers != 0)
        stagger(pc, std::exchange(s_staggers, 0u));
    if (s_tooBig != 0)
    {
        if (!gone && pc->m_state == 10)
        {
            pushed(pc);
            return true;
        }
        s_tooBig = 0;
    }
    press(pc, pad);
    if (!s_on)
    {
        if (!held || !ready || pc->m_mode == 1 || pc->m_mode == 3)
            return false;
        if (pc->m_state == 10 && s_pressed <= s_lowered && now() >= s_lowered)    /* held on since before this blow: it isn't cut short, the block comes back when it is over */
            return false;
        if (now() - s_pressed > (int)WITHIN)
            s_true = false;
        if (pc->m_weapon_type == HAND)          /* nothing to hold against a blow: she pushes at once */
        {
            if (s_pressed != now())
                return false;
            blows::comes(blows::PUSH);
            pc->changeState(10, 0, 0);
            return true;
        }
        raises(pc);
    }
    if (pc->m_state != STEPS || moves::asks(pc) == moves::STEP)                 /* hit all the same, or she steps aside instead */
    {
        s_on = false;
        return false;
    }
    pc->m_stamina = s_breath = std::min(s_breath, pc->m_stamina);
    holds(pc);
    if (blows::asks(pc, pad))
    {
        const int since = now() - s_aside;
        if (since >= 0 && since <= chain::counts(chain::DODGED))
            blows::comes(blows::DODGED);
        else if (!blows::asksWide())
            blows::comes(blows::PUSH);
        lowers(pc, 10);
        return true;
    }
    if (++s_since > (int)AT_LEAST && !held)
    {
        lowers(pc, 5);
        return true;
    }
    if (s_since <= STEPS)
        swing::facing(pc);
    else if (const float off = swing::offOf(pc); std::fabs(off) > 0.05f)
    {
        const float step = std::clamp(off, -FOLLOWS, FOLLOWS);
        pc->m_actor->m_rotate[1] = std::remainder(pc->m_actor->m_rotate[1] + step, 6.2831853f);
        pc->m_actor->m_dirty = 1;
        pc->m_actor->addBaseRotY(step);
    }
    float       own[4] = { 0.0f, 0.0f, 0.0f, 1.0f }, turn[4] = {}, hips[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    const float at = pc->m_actor->getMotionFrame() * 2.0f;                      /* the root is kept at 120 a second */
    if (at >= 0.0f)
        pc->m_actor->getMotionMove(at, at + 0.1f, own, turn, hips);
    own[0] = own[1] = own[2] = 0.0f;            /* only how high her hips are: she stands */
    pc->m_actor->addTrans(own, at >= 0.0f ? hips[1] : 0.0f, 0.0f);
    slides(pc);
    return true;
}

bool meets(unsigned oid, int falls, int *damage)
{
    if (!s_on || now() - s_last > 12 || g_magSystem.m_scene.m_pc.m_actor == nullptr || g_magSystem.m_scene.m_pc.m_state != STEPS || (falls != STAGGERS && falls != FALLS && falls != RUNS_ON))
        return false;
    MagLifePC   &pc = g_magSystem.m_scene.m_pc;
    const bool   heavy = falls != STAGGERS;
    const int    item = pc.getEquipItem(), step = costStep(item);
    const Weapon &w = weapon(item);
    if (s_from == oid && now() - s_fromAt < 12 && now() >= s_fromAt)            /* the same blow, a step later */
        return true;
    if (std::fabs(offOf(oid)) > FRONT)
    {
        debug::tell("Jennifer: hit from behind, the block doesn't help");
        s_on = false;
        return false;
    }
    const int late = now() - s_pressed;
    if (s_true && late <= (int)WITHIN)
    {
        s_from = oid;
        s_fromAt = s_aside = now();
        s_staggers = s_open = oid;
        s_openUntil = now() + (int)OPEN;
        s_true = false;
        s_pressed = -1000;                      /* earned: the next one can be turned aside as well */
        costWears(item, ASIDE_WEARS);
        sound(&pc, true);
        g_magSystem.startVibration(3);
        metHer(oid);
        balance::aside(oid);
        debug::tell("Jennifer: turns it aside");
        controls::did(controls::ASIDE_DOES);
        if (s_log)
            std::fprintf(stderr, "ror15block %d turned aside %x, %d steps after the button\n", now(), oid, late);
        return true;
    }
    const float times = heavy ? HEAVY_COSTS : 1.0f;
    if (!moves::effort(&pc, w.breath * times))
    {
        debug::tell("Jennifer: her guard is broken");
        s_on = false;
        slideFrom(oid, HEAVY_PUSH);
        return false;
    }
    s_breath = pc.m_stamina;
    const float stops = w.stops * (heavy ? HEAVY_STOPS : 1.0f) * (step == 0 ? 1.0f : step == 1 ? WORN_STOPS : BAD_STOPS);
    const int   whole = *damage;
    *damage = std::max(1, (int)std::lround((float)whole * (1.0f - stops)));
    u_short life = 0, full = 0;
    g_gamMan.getPcParam(0x1b, &life);
    g_gamMan.getPcParam(0x1c, &full);
    if (*damage >= (int)life)                   /* that was the end all the same */
        return false;
    if (g_gamMan.m_pcPtr != nullptr && (g_gamMan.m_pcPtr->m_flags & 0x400) == 0)
    {
        life = (u_short)(life - *damage);
        g_gamMan.setPcParam(0x1b, &life);
    }
    s_from = oid;
    s_fromAt = now();
    slideFrom(oid, heavy ? HEAVY_PUSH : PUSH);
    sound(&pc, false);
    blowHurts(*damage, full);
    metHer(oid);
    balance::blocked(oid);
    costWears(item, times);
    debug::tell("Jennifer: blocks, " + std::to_string(*damage) + " of " + std::to_string(whole) + " get through");
    if (s_log)
        std::fprintf(stderr, "ror15block %d %x%s, %d of %d get through, %d steps after the button, breath %d\n", now(), oid, heavy ? " a big blow" : "", *damage, whole, late, pc.m_stamina);
    return true;
}

bool blocks()
{
    return s_on;
}

bool open(unsigned oid)
{
    return s_open == oid && oid != 0 && now() <= s_openUntil && now() >= s_openUntil - (int)OPEN;
}

bool tooBig(unsigned oid)
{
    return feel().block != 0.0f && sizeOf(oid) == BIG && !open(oid);
}

bool pushesBack(unsigned oid)
{
    if (feel().block == 0.0f || sizeOf(oid) != BIG)
        return false;
    if (open(oid))                              /* he was turned aside: this once */
    {
        s_open = 0;
        return false;
    }
    if (now() - s_pushedAt > 20 || now() < s_pushedAt)
        s_tooBig = oid;
    s_pushedAt = now();
    return true;
}

/* Not the way her own steps go: those end where somebody stands, and he stands right before her. Walls stop her all the same. */
void slides(MagLifePC *pc)
{
    constexpr float BODY = 30.0f;
    if (s_push <= 0.0f)
        return;
    const float go = std::min(s_push, std::max(s_push * 0.3f, 2.0f)), *me = pc->m_actor->m_trans;
    const float move[4] = { s_way[0] * go, 0.0f, s_way[1] * go, 1.0f }, to[4] = { me[0] + s_way[0] * (go + BODY), me[1], me[2] + s_way[1] * (go + BODY), 1.0f };
    s_push = wallBetween(me, to) ? 0.0f : s_push - go;
    if (s_push <= 0.0f && go > 2.5f)            /* a wall */
        return;
    pc->m_actor->addTrans(move, pc->m_actor->m_trans_ofs[1], pc->m_actor->m_rot_y_aar);
    pc->updateSectaCells();
}
} // namespace ror15::block
