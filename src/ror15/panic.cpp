/* Panicked blows (840). In a row they came like out of a machine: as quick as the button, each like the last. Now no pause is quite like another, the third has all of her
 * in it and she has to find her feet after it, and who strikes on and on gets weaker and is out of breath until she stops for a moment. */
#include "ror15/panic.h"
#include "ror15/chain.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/figure.h"
#include "ror15/poses.h"
#include "ror15/ror15.h"
#include "ror15/tuned.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ror15::panic
{
using namespace bones;

namespace
{
#define PART(name, number, text) TUNED float name = number;
#include "ror15/panic.def"
#undef PART

const bool s_log = std::getenv("ROR15_LOG") != nullptr;

struct Blow
{
    bool  on = false, third = false, counters = false, hit = false, counted = false, hands = false;
    float chance = 0.0f, wild = 0.0f;           /* -1 to 1; 0 to 1 */
    float left = 0.0f;                          /* cm she still stumbles */
} s;
float    s_count;                               /* blows without a pause */
int      s_at = -1000, s_gap;
bool     s_even, s_side;
V        s_lean = { 0, 0, 0 }, s_goes = { 0, 0, 0 };        /* degrees ahead, round, to the side, and how fast */
unsigned s_dice = 1;                            /* her own, or everything else by chance would come out differently with this */

const Forgets s_forgets([] { rested(); });

bool on() { return feel().panic_blows != 0.0f; }

float chance()                                  /* -1 to 1 */
{
    s_dice = s_dice * 1103515245u + 12345u;
    return (float)((s_dice >> 16) & 0x7fff) / 16383.5f - 1.0f;
}

float wild(MagLifePC *pc)
{
    const float life = (float)pc->getPcParam1b() / std::max((float)pc->getPcParam1c(), 1.0f);
    int         around = 0;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || g_emyManager.testEmyHittable(emy->GetOid()) == 0)
            continue;
        float at[4] = {};
        emy->getBasePos(at);
        around += std::hypot(at[0] - pc->m_actor->m_trans[0], at[2] - pc->m_actor->m_trans[2]) < CROWDS && std::fabs(at[1] - pc->m_actor->m_trans[1]) < 80.0f;
    }
    return std::clamp(std::clamp((0.5f - life) / 0.35f, 0.0f, 1.0f) + (around >= 2 ? 0.6f : 0.0f), 0.0f, 1.0f);
}
} // namespace

void  even(bool on) { s_even = on; }
float tired() { return on() ? std::clamp((s_count - ROW) / TIRES, 0.0f, 1.0f) : 0.0f; }
float sways() { return length(s_lean); }
int   gap() { return s_gap; }
bool  missed() { return s.on && s.counted && !s.hit; }
int   keeps() { return on() ? (int)std::ceil(LATER + SPREAD + LATER_END) : 0; }
void  hits() { s.hit = true; }

void rested()
{
    s = {};
    s_count = 0.0f, s_at = -1000, s_gap = 0;
    s_lean = s_goes = { 0, 0, 0 };
    s_dice = 1, s_side = false;                 /* the same fight once more goes the same way */
}

void stops() { s = {}; }

void begins(MagLifePC *pc, bool third, bool counters)
{
    const int since = gameStep() - s_at;
    s_gap = since < 0 || since > 90 ? 0 : since;
    s_count = since < 0 ? 1.0f : std::min(ROW + TIRES, std::max(0.0f, s_count - std::max(0.0f, (float)since - CALM_AFTER) / CALMS) + 1.0f);
    s_at = gameStep();
    s = {};
    s.on = on(), s.third = third, s.counters = counters, s.hands = pc->m_weapon_type == 0;
    if (!s.on)
        return;
    s.wild = wild(pc);
    s.chance = s_even ? 0.0f : chance();
    s_side = !s_side;
    if (tired() > BREATHES && (int)std::lround(s_count) % 2 == 0)
        ears::plays("SE_PC_BREATH_EMPTY", pc->m_actor->m_trans, { 60.0f + 40.0f * tired(), 300.0f, 1500.0f, 0.0f, 0.0f, 1.0f, 19 });
    if (s_log)
        std::fprintf(stderr, "ror15panic %d blow, gap %d, third %d, wild %.2f, tired %.2f, %.1f later\n", gameStep(), s_gap, third, (double)s.wild, (double)tired(), (double)later(false));
}

float later(bool over)
{
    if (!s.on || !on() || s.counters)
        return 0.0f;
    return std::max(0.0f, LATER + s.chance * (SPREAD + WILD_SPREAD * s.wild) + (s.third ? LATER_END : 0.0f) + (over && !s.hit ? LATER_MISS : 0.0f));
}

float strong()
{
    return !s.on || !on() || s.counters ? 1.0f : (1.0f - (1.0f - WEAKEST) * tired()) * (!s.third ? 1.0f : s.hands ? END_HANDS : END_STRONG);
}

float pulls()
{
    return s.on && on() && s.third && !s.counters ? END_PULLS : 1.0f;
}

void goes(MagLifePC *pc, bool counted, float *move)
{
    if (!s.on || !on())
        return;
    if (counted && !s.counted)
    {
        s.counted = true;
        const float much = (CLEAN + (s.third ? END_BODY : 0.0f) + (s.hit ? 0.0f : MISS_BODY) + WILD_BODY * s.wild + TIRED_BODY * tired()) * (1.0f + 0.2f * s.chance), to = s_side ? 1.0f : -1.0f;
        s_goes = s_goes + V{ LEANS, TWISTS * to, SWAYS * (s.chance >= 0.0f ? 1.0f : -1.0f) } * much;
        s.left = s.hit || s.counters ? 0.0f : MISS_FAR;
    }
    if (s.left <= 0.0f)
        return;
    const float go = std::min(s.left, MISS_FAR / MISS_LASTS), way = pc->m_actor->m_rotate[1];
    s.left -= go;
    move[0] += std::sin(way) * go;
    move[2] += std::cos(way) * go;
}

void shape(DogActor *who)
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (who == nullptr || who != pc.m_actor || (length(s_lean) < 0.05f && length(s_goes) < 0.05f))
        return;
    static int s_step;
    if (s_step != gameStep())
    {
        s_step = gameStep();
        const bool fights = pc.m_state == 5 || pc.m_state == 6 || pc.m_state == 10;
        s_goes = (s_goes - s_lean * SPRING) * SLOWS;
        s_lean = fights && on() ? s_lean + s_goes : s_lean * 0.6f;
    }
    if (who->getNodeMatrixPtr(0) == nullptr || !poses::ready(who))
        return;
    using namespace poses;
    M          *all = reinterpret_cast<M *>(who->getNodeMatrixPtr(0));
    const float much = GRAD * (feel().view == VIEW_EYES ? EYES : 1.0f);
    /* half of it from the small of her back, half from her chest: she bends, she doesn't tip over like a board */
    const R     half = then(then(around({ 0, 1, 0 }, s_lean.y * much * 0.5f), around({ 1, 0, 0 }, -s_lean.x * much * 0.5f)), around({ 0, 0, 1 }, s_lean.z * much * 0.5f));
    Body        b = seen(who, all);
    turns(b, SPINE, half);
    turns(b, CHEST, half);
    turns(b, NECK, then(then(around({ 0, 0, 1 }, -s_lean.z * much * NODS), around({ 1, 0, 0 }, s_lean.x * much * NODS)), around({ 0, 1, 0 }, -s_lean.y * much * NODS)));
    wears(who, all, b);
}
} // namespace ror15::panic
