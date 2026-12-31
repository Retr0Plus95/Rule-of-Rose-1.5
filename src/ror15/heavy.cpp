/* Heavy, but responsive: a blow begins at once and can be thought better of until the weapon swings forward. Then its weight takes over:
 * it pulls her along, and where it lands the world stands still for a blink, as long as that weapon is heavy. */
#include "ror15/heavy.h"
#include "ror15/tuned.h"
#include "ror15/ror15.h"
#include "ror15/blows.h"
#include "ror15/clash.h"
#include "ror15/deep.h"
#include "ror15/feel.h"
#include "ror15/panic.h"

#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ror15::heavy
{
namespace
{
struct Weight
{
    int   item;
    const char *name;
    int   stands;
    float pulls, jolts;
    int   buzzes;
};
constexpr Weight WEIGHTS[] = {
#define WEIGHT(item, name, stands, pulls, jolts, buzzes) { item, name, stands, pulls, jolts, buzzes },
#define PART(name, number, text)
#include "ror15/heavy.def"
#undef PART
};
#undef WEIGHT
#define WEIGHT(item, name, stands, pulls, jolts, buzzes)
#define PART(name, number, text) TUNED float name = number;
#include "ror15/heavy.def"
#undef PART
#undef WEIGHT

constexpr int HAND = 0, BLOW = 10;
const bool    s_log = std::getenv("ROR15_LOG") != nullptr;
float         s_left;                           /* cm the weapon still pulls her */
int           s_last = -100, s_said = -1;

const Weight &held()
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    const int  item = pc.m_weapon_type == HAND ? 1 : pc.getEquipItem();
    for (const Weight &w : WEIGHTS)
        if (w.item == item || w.item == 0)
            return w;
    return WEIGHTS[0];
}
} // namespace

float weighs() { return held().pulls; }

bool breaksOff(MagLifePC *pc)
{
    if (feel().break_off == 0.0f || pc->m_state != BLOW)
        return false;
    float from, to;
    pc->getHitFrameRange(&from, &to);
    const float frame = pc->m_actor->getMotionFrame();
    const bool  still = blows::heldBack() || frame < from - SWINGS;
    if (s_log && s_said != gameStep())
        std::fprintf(stderr, "ror15swing %d frame %.1f counts %.0f to %.0f, %s\n", s_said = gameStep(), (double)frame, (double)from, (double)to, still ? "can turn back" : frame > to ? "has counted" : "swings");
    return still;
}

void pulls(MagLifePC *pc, float *move)
{
    const int now = gameStep();
    if (clash::going() || feel().blow_pull <= 0.0f || pc->m_state != BLOW || blows::shoves())
        return;
    float from, to;
    pc->getHitFrameRange(&from, &to);
    const float frame = pc->m_actor->getMotionFrame();
    if (frame < from)                           /* a new blow */
    {
        s_left = held().pulls * panic::pulls() * feel().blow_pull * (1.0f + blows::charge());
        s_last = now;
        return;
    }
    if (s_left <= 0.0f || now < s_last || now - s_last > 60)
        return;
    const float go = std::min(s_left, held().pulls * panic::pulls() * feel().blow_pull * (1.0f + blows::charge()) / PULL_LASTS), turn = pc->m_actor->m_rotate[1];
    s_left -= go;
    move[0] += std::sin(turn) * go;
    move[2] += std::cos(turn) * go;
}

int stands(bool kills, float charged)
{
    return held().stands + (kills ? 1 : 0) + (int)std::lround(charged * 2.0f);
}

float jolts()
{
    return held().jolts;
}

void sounds(bool kills, float charged)
{
    if (!blows::shoves())
        deep::hits(kills || charged > 0.9f);
}

int buzzes()
{
    return held().buzzes;
}
} // namespace ror15::heavy
