/* Her blows, and what each grows out of:
 *   out of a sprint: a shove. Out of a step to the side: a blow at his side. After a dodge at the last moment: a strong counterblow.
 *   Out of a dive: at his legs. Out of a quick turn: a swing behind her.
 *   Weapon up: Cross is a narrow blow, Square a wide swing; hold either to charge it.
 *   Charging starts at once, breaks balance, costs breath, is lost when she is hit.
 * No new animations: each weapon has three swings, and measured they are two different things. The first and the second of an axe or a
 * stick come down in front of her, 30 degrees wide, the first of a knife is a stab. The third goes round her, 240 degrees.
 */
#include "ror15/blows.h"
#include "ror15/block.h"

#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"
#include "ror15/brawl.h"
#include "ror15/chain.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/clash.h"
#include "ror15/fists.h"
#include "ror15/balance.h"
#include "ror15/fights.h"
#include "ror15/moves.h"
#include "ror15/panic.h"
#include "ror15/ror15.h"
#include "ror15/swing.h"
#include "sdk/libpad.h"
#include "utl/utlgame.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace ror15::blows
{
namespace
{
constexpr int CROSS = 0x4000, SQUARE = 0x8000, HAND = 0, GUN = 1, KNIFE = 2, STAMP = 4;
constexpr int FULL_AT = (int)chain::CHARGE_FULL, HOLDS = (int)chain::CHARGE_HOLDS;
static_assert((int)SPRINT == (int)chain::SPRINT && (int)STEP == (int)chain::STEP && (int)DIVE == (int)chain::DIVE && (int)TURN == (int)chain::TURN && (int)DODGED == (int)chain::DODGED);

/* steps in which a blow still grows out of this move */
int counts(From from)
{
    if (from == PUSH)
        return 2;
    return chain::counts((chain::Move)from);
}

const bool s_log = std::getenv("ROR15_LOG") != nullptr;

From  s_move = NOTHING, s_from = NOTHING;       /* the last move; what this blow grows out of */
int   s_moveAt = -1000;
bool  s_wide, s_nextWide, s_melee, s_let;       /* s_let: the button has been let go */
int   s_row, s_charge, s_hits;
float s_speed;                                  /* of the motion while it is held back; 0: it isn't */
unsigned s_hit[8];

const char *const NAMES[] = { "", "a shove", "a blow at his side", "a blow at his legs", "a swing behind her", "a counterblow", "a shove" };

bool on()
{
    return feel().new_blows != 0.0f;
}

float charged()
{
    return std::min(1.0f, (float)s_charge / (float)FULL_AT);
}

float lifeOf(unsigned oid)
{
    u_short left = 0, full = 0;
    g_gamMan.getObjParam(oid, 0x1b, &left);
    g_gamMan.getObjParam(oid, 0x1c, &full);
    return (float)left / std::max((float)full, 1.0f);
}
} // namespace

void comes(From from)
{
    /* a dodge at the last moment is worth more than the step it was */
    if (from == STEP && s_move == DODGED && gameStep() - s_moveAt <= counts(DODGED))
        return;
    s_move = from;
    s_moveAt = gameStep();
    if (from == PUSH)                           /* whatever the blow before it was */
        s_nextWide = false;
}

bool asks(MagLifePC *pc, BedPad *pad)
{
    const bool square = on() && pc->m_weapon_type != GUN && (pad->m_trig & SQUARE) != 0;
    if ((pad->m_trig & CROSS) == 0 && !square)
        return false;
    s_nextWide = square && (pad->m_trig & CROSS) == 0;
    return true;
}

bool asksWide()
{
    return s_nextWide;
}

bool heldNow(MagLifePC *pc, BedPad *pad)
{
    const bool square = on() && pc->m_weapon_type != GUN && (pad->m_hold & SQUARE) != 0;
    if ((pad->m_hold & CROSS) == 0 && !square)
        return false;
    s_nextWide = square && (pad->m_hold & CROSS) == 0;
    return true;
}

From growsFrom()
{
    const int since = gameStep() - s_moveAt;
    return since >= 0 && since <= counts(s_move) ? s_move : NOTHING;
}

bool shoveComes()
{
    const int since = gameStep() - s_moveAt;
    return (s_move == PUSH || (s_move == SPRINT && !s_nextWide)) && since >= 0 && since <= counts(s_move);
}

bool pushComes()
{
    return s_move == PUSH && shoveComes();
}

int first(MagLifePC *pc)
{
    if (brawl::on(*pc))
        return 0;                               /* Square is the kick */
    return on() && s_nextWide && pc->m_weapon_type == HAND ? 1 : 0;
}

int swings(MagLifePC *pc, int height, int combo)
{
    clash::begins();
    static constexpr int NARROW[3] = { 0, 1, 0 };
    s_melee = on() && pc->m_weapon_type != GUN && height != STAMP;
    s_row = combo;
    s_wide = s_nextWide;
    s_charge = s_hits = 0;
    s_speed = 0.0f;
    s_let = false;
    const int since = gameStep() - s_moveAt;
    s_from = s_melee && combo == 0 && since >= 0 && since <= counts(s_move) ? s_move : NOTHING;
    s_move = NOTHING;
    if (!s_melee || shoves())
        panic::stops();
    else
        panic::begins(pc, brawl::doing() ? brawl::ends() : combo == 2, s_from == DODGED);
    if (!s_melee)
        return combo;
    if (s_log)
        std::fprintf(stderr, "ror15blow %d %s, %d of the row, %s\n", gameStep(), s_wide ? "wide" : "narrow", s_row + 1, s_from == NOTHING ? "standing" : NAMES[s_from]);
    if (!brawl::doing() || s_from != NOTHING)
        debug::tell(std::string("Jennifer: ") + (s_from == PUSH && fists::kicksNext() ? "a kick" : s_from != NOTHING ? NAMES[s_from] : s_wide ? "a wide swing" : "a narrow blow"));
    if (pc->m_weapon_type == HAND)
        return combo;
    if (s_melee && pc->m_weapon_type != HAND && combo == 0 && !shoves() && balance::near())
        return NARROW[0];                       /* he is down: from above, whatever button it was */
    return s_wide || s_from == TURN ? 2 : NARROW[std::clamp(combo, 0, 2)];
}

int row()
{
    return s_row;
}

bool shoves()
{
    return s_melee && (s_from == SPRINT || s_from == PUSH);
}

bool runsIn()
{
    return s_from == SPRINT;
}

const char *motion(const char *usual)
{
    if (!shoves())
        return brawl::doing() ? fists::stance(&g_magSystem.m_scene.m_pc) : usual;
    fists::begins(&g_magSystem.m_scene.m_pc);
    return fists::stance(&g_magSystem.m_scene.m_pc);         /* and the push itself comes on top of it */
}

float pace()
{
    return !s_melee ? 1.0f : shoves() ? 1.0f : s_from == STEP || s_from == DODGED ? 1.25f : s_from == TURN ? 1.2f : 1.0f;
}

void window(float *from, float *to)
{
    if (brawl::doing())
    {
        *from = brawl::counts() ? -1000.0f : 1000.0f;
        *to = 1001.0f;
        return;
    }
    if (!shoves())
        return;
    *from = fists::touches() ? -1000.0f : 1000.0f;
    *to = 1001.0f;
}

void pad(MagLifePC *, BedPad *pad)
{
    if ((pad->m_hold & (s_wide ? SQUARE : CROSS)) == 0)
        s_let = true;
}

/* It is drawn back as far as it goes and stays there while the button is held. So a tap is as quick as ever, and there is no moment in
 * which she waits to find out what was meant. */
bool charges(MagLifePC *pc)
{
    if (!s_melee || shoves() || feel().charge == 0.0f || (pc->m_weapon_type == HAND && s_row > 0 && !brawl::doing()))
        return false;
    if (brawl::doing())                          /* the same, by its own clock */
    {
        if (s_speed == 0.0f && (s_let || s_charge > 0 || !brawl::drawn()))
            return false;
        s_speed = 1.0f;
        brawl::holds(true);
        s_charge++;
        swing::facing(pc);
        const bool breath_ = moves::effort(pc, chain::breath(chain::CHARGE));
        if (s_charge == FULL_AT)
            g_magSystem.startVibration(3);
        if (!s_let && breath_ && s_charge < HOLDS)
            return true;
        s_speed = 0.0f;
        brawl::holds(false);
        if (s_charge > 3)
            debug::tell(s_charge >= FULL_AT ? "Jennifer: a full charge" : "Jennifer: charged a little");
        return false;
    }
    DogActor &she = *pc->m_actor;
    float     from = 0.0f, to = 0.0f;
    pc->getHitFrameRange(&from, &to);
    const bool stab = pc->m_atk_weapon == KNIFE && pc->m_atk_combo == 0;      /* a stab is out before its first step: held at the very start */
    if (s_speed == 0.0f)
    {
        if (s_let || s_charge > 0 || she.getMotionFrame() < (stab ? -9.0f : 0.0f) || she.getMotionFrame() >= std::max(from, 1.0f))
            return false;
        s_speed = she.m_motion.m_speed;
        she.m_motion.m_speed = s_speed * 0.02f;
    }
    s_charge++;
    swing::facing(pc);
    const bool breath = moves::effort(pc, chain::breath(chain::CHARGE));
    if (s_charge == FULL_AT)
    {
        g_magSystem.startVibration(3);
    }
    if (!s_let && breath && s_charge < HOLDS)
        return true;
    she.m_motion.m_speed = s_speed * (1.0f + 0.35f * charged());
    s_speed = 0.0f;
    if (s_charge > 3)                   /* a tap can last this long */
        debug::tell(s_charge >= FULL_AT ? "Jennifer: a full charge" : "Jennifer: charged a little");
    if (s_log)
        std::fprintf(stderr, "ror15blow %d let go, charged %.2f after %d%s\n", gameStep(), (double)charged(), s_charge, breath ? "" : ", out of breath");
    return false;
}

void carries(MagLifePC *pc, float *move)
{
    brawl::steps(pc);
    fists::carries(pc, move);
}

bool shoveTouches(const UtlEnemyInfo &e)
{
    const DogActor &she = *g_magSystem.m_scene.m_pc.m_actor;
    const float     x = e.m_trans[0] - she.m_trans[0], z = e.m_trans[2] - she.m_trans[2];
    const float     off = std::remainder(std::atan2(x, z) - she.m_rotate[1], 6.2831853f);
    return fists::reaches(e.m_obj_id, e.m_trans) && std::fabs(off) < 1.1f && std::fabs(e.m_trans[1] - she.m_trans[1]) < 60.0f && !wallBetween(she.m_trans, e.m_trans) &&
           !block::pushesBack(e.m_obj_id);
}

bool mayHit(unsigned oid)
{
    if (!s_melee || s_wide || shoves() || s_from == TURN || s_hits == 0 || g_magSystem.m_scene.m_pc.m_atk_height == STAMP)
        return true;
    return s_hit[0] == oid;
}

int does(unsigned oid, int damage)
{
    if (!s_melee)
        return damage;
    float times = s_wide || s_from == TURN ? 0.85f : 1.0f;
    for (int i = 0; i < s_hits; i++)                        /* who stands behind the first one gets what is left */
        times *= 0.7f;
    if (s_hits < 8)
        s_hit[s_hits++] = oid;
    times *= s_from == PUSH ? 0.0f : shoves() ? 0.25f : s_from == STEP ? 1.3f : s_from == DODGED ? 2.0f : 1.0f;
    times *= (1.0f + 0.9f * charged()) * panic::strong();
    panic::hits();
    if (s_log)
        std::fprintf(stderr, "ror15blow %d hits %x, times %.2f, weight %.2f\n", gameStep(), oid, (double)times, (double)weight());
    return (int)std::lround((float)damage * times);
}

bool heldBack()
{
    return s_melee && s_speed != 0.0f;
}

float charge()
{
    return s_melee ? charged() : 0.0f;
}

float weight()
{
    if (!s_melee)
        return 0.0f;
    const float move = shoves() ? 0.6f : s_from == DODGED ? 0.8f : s_from == DIVE ? 0.6f : s_from == STEP ? 0.2f : 0.0f;
    return std::min(1.0f, move + 0.7f * charged());
}

bool goesIn()
{
    return s_melee && (s_from == STEP || s_from == DODGED);
}

bool counters()
{
    return s_melee && s_from == DODGED;
}

int strength(unsigned oid, int usual)
{
    if (!s_melee || weight() < 0.5f || g_emyManager.testEmyHittable(oid) == 0)
        return usual;
    if (s_from == PUSH)                         /* he stumbles back; one who can hardly stand falls */
        return lifeOf(oid) <= 0.4f ? 2 : std::min(usual, 1);
    return lightEnemy(oid) || lifeOf(oid) <= 0.4f ? 2 : usual;
}
} // namespace ror15::blows
