/* Heavy, but responsive: a blow begins at once and can be thought better of until the weapon swings forward. Then its weight takes over:
 * it pulls her along, and where it lands the world stands still for a blink, as long as that weapon is heavy. */
#include "ror15/heavy.h"
#include "ror15/tuned.h"
#include "ror15/ror15.h"
#include "ror15/blows.h"
#include "ror15/feel.h"

#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "utl/utlgame.h"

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

constexpr int HAND = 0, BLOW = 10, STOMP = 0x44;   /* the sound of her foot on somebody who lies */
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
    if (feel().blow_pull <= 0.0f || pc->m_state != BLOW || blows::shoves())
        return;
    float from, to;
    pc->getHitFrameRange(&from, &to);
    const float frame = pc->m_actor->getMotionFrame();
    if (frame < from)                           /* a new blow */
    {
        s_left = held().pulls * feel().blow_pull * (1.0f + blows::charge());
        s_last = now;
        return;
    }
    if (s_left <= 0.0f || now < s_last || now - s_last > 60)
        return;
    const float go = std::min(s_left, held().pulls * feel().blow_pull * (1.0f + blows::charge()) / PULL_LASTS), turn = pc->m_actor->m_rotate[1];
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
    const float much = feel().hit_sound, jolt = held().jolts;
    MagLifePC  &pc = g_magSystem.m_scene.m_pc;
    if (much <= 0.0f || blows::shoves())
        return;
    const bool big = kills || charged > 0.9f;
    const auto plays = [&](int se, float loud, float deep) {
        const int volume = std::clamp((int)std::lround(loud * much), 0, 127);
        const int id = se > 0 ? g_gamMan.m_sndMan.playSE(utlGetSoundSE((u_int)se), volume, volume, deep, 0, 0, 0) : -1;
        if (s_log)
            std::fprintf(stderr, "ror15sound %d hit %x loud %d deep %.2f as %d\n", gameStep(), (unsigned)se, volume, (double)deep, id);
    };
    plays(pc.getAttackSeNo(0, 0, 1), DEEP_LOUD * (0.4f + 0.6f * jolt) * (big ? DEEP_KILLS : 1.0f), DEEP);
    if (jolt >= 1.0f || big)
        plays(STOMP, THUD_LOUD * std::max(jolt, 0.7f), THUD);
}

int buzzes()
{
    return held().buzzes;
}
} // namespace ror15::heavy
