/* Her bare hands in her own picture, and the push in every view (fists.h). */
#include "ror15/controls.h"
#include "ror15/fists.h"
#include "ror15/tuned.h"
#include "ror15/block.h"
#include "ror15/debug.h"
#include "ror15/blows.h"
#include "ror15/bones.h"
#include "ror15/poses.h"
#include "ror15/brawl.h"
#include "ror15/eyes.h"
#include "ror15/feel.h"
#include "ror15/fingers.h"
#include "ror15/figure.h"
#include "ror15/fights.h"
#include "ror15/hits.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "utl/utlgame.h"
#include "utl/utlrand.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ror15::fists
{
namespace
{
using namespace bones;
using namespace figure;
#define PLACE(name, right, down, ahead, palm, bent) TUNED Place name = { { right, down, ahead }, palm, bent };
#define PART(name, value, words)                    TUNED float name = value;
#include "ror15/fists.def"
#undef PLACE
#undef PART

constexpr int HAND = 0, GUN = 1, KNIFE = 2, BLOW = 10;
const bool    s_log = std::getenv("ROR15_LOG") != nullptr;

/* ---- the push ---- */

int      s_step;                                /* 0: none */
bool     s_kicks, s_tired;                       /* a weapon is up: her foot does it; without breath he only sways back */
int      s_bootAt;                                /* its step, also after it was broken off */
int      s_bootAsked = -100;                     /* the step in which it was asked for */
int      s_fades = 99;                          /* steps since it was broken off: what is left of the pose goes back */
unsigned s_him;
float    s_air, s_uneven[3];                     /* 1: there is nobody, and she goes after her own hands; no two of them are alike, -1 to 1 */
float    s_way[2], s_far, s_gone;               /* where she steps, how far, how far already */
V        s_feet[2], s_landed;                   /* where they stood, and where the front one came down, in the world */
struct Shape
{
    float hips = 0.0f, arms = 0.0f, low = 0.0f; /* 0 to 1; low: he is a small one */
    V     hand[2] = {}, foot[2] = {};           /* as she sees it; the feet: away from where the motion has them */
} s_shape;

/* the hands go to his chest; at a small one they go down to his shoulders and she bends for it */
const Figure *s_f;

bool learn(DogActor *she)
{
    s_f = figure::of(she);
    return s_f != nullptr;
}
} // namespace

float away(unsigned oid, const float *base)
{
    const float *me = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    const float  gap = std::hypot(base[0] - me[0], base[2] - me[2]);
    V            he;
    const float broad = std::max(g_emyManager.getEmyTypeDist(oid) - 30.0f, 0.0f) * 1.2f;                       /* Hoffman: she can't come any nearer to his middle */
    return (chestOf(oid, &he) ? std::min(gap, std::hypot(he.x - me[0], he.z - me[2])) : gap) - broad;
}

bool reaches(unsigned oid, const float *base)
{
    return away(oid, base) < (kicks() ? K_ARMS : P_ARMS);
}

static unsigned nearestBefore(bool alsoBig, float best)
{
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (feel().new_blows == 0.0f || pc.m_actor == nullptr || pc.m_weapon_type == GUN || pc.m_mode == 1 || pc.m_mode == 3)
        return 0;
    const float *me = pc.m_actor->m_trans;
    unsigned     who = 0;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        float at[4] = {};
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || g_emyManager.testEmyHittable(emy->GetOid()) == 0)
            continue;
        emy->getBasePos(at);
        const float x = at[0] - me[0], z = at[2] - me[2], gap = away(emy->GetOid(), at);
        if (gap >= best || std::fabs(at[1] - me[1]) > 60.0f || std::fabs(std::remainder(std::atan2(x, z) - pc.m_actor->m_rotate[1], 2.0f * PI)) > P_WIDE ||
            (!alsoBig && block::tooBig(emy->GetOid())) || wallBetween(me, at))
            continue;
        best = gap;
        who = emy->GetOid();
    }
    return who;
}

unsigned before(bool alsoBig)
{
    return nearestBefore(alsoBig, P_REACH);
}

static bool somebodyNear(const MagLifePC &pc)
{
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        float at[4] = {};
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || g_emyManager.testEmyHittable(emy->GetOid()) == 0)
            continue;
        emy->getBasePos(at);
        if (std::hypot(at[0] - pc.m_actor->m_trans[0], at[2] - pc.m_actor->m_trans[2]) < P_NEARBY)
            return true;
    }
    return false;
}

/* Nobody stands before her. With her fists or a weapon up she pushes all the same: a button that sometimes does nothing feels broken. With her hands
 * down the button is Brown's as well, go and search: there it is a push when somebody is near, or when he isn't with her. */
static bool intoTheAir(const MagLifePC &pc)
{
    if (feel().new_blows == 0.0f || pc.m_weapon_type == GUN || pc.m_mode == 1 || pc.m_mode == 3 || sprints())
        return false;
    const MagLifeBwnCtrl &brown = g_magSystem.m_scene.m_bwn_ctrl;
    if (pc.m_stance != 0 || !utlTestSeqBit34() || brown.m_ctrl_level != 0 || brown.m_bwn == nullptr || g_gamMan.m_inuMode == 0)       /* the game asks the same before it gives him an order */
        return true;
    return somebodyNear(pc);
}

/* Two rooms of chapter 4 and one of chapter 5 listen to Brown's three buttons themselves, for he isn't there: she calls, and a text says that nobody answers. In 2006 nobody
 * needed them in a fight. Now they are the kick, the push, the block, and one of the tugs when somebody holds her, and each of them stopped the fight for that text. */
bool isAnOrder()
{
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    const bool       any = std::any_of(std::begin(g_emyManager.m_emy), std::end(g_emyManager.m_emy),
                                       [](EmyMain *emy) {
                                           u_short life = 0;                    /* also one who lies there: the next one is the stomp */
                                           if (emy != nullptr && g_gamMan.getAchr(emy->GetOid()) != nullptr)
                                               g_gamMan.getObjParam(emy->GetOid(), 0x1b, &life);
                                           return life > 0;
                                       });
    if (feel().new_blows == 0.0f || pc.m_actor == nullptr || !any)
        return true;
    return pc.m_stance == 0 && (pc.m_state <= 4 || (pc.m_state >= 15 && pc.m_state <= 18));     /* she stands or goes, or calls already: her own step comes before the scripts */
}

bool asks(MagLifePC *pc, unsigned short *trig, bool ready)
{
    constexpr unsigned short TRIANGLE = 0x1000;
    if ((*trig & TRIANGLE) == 0 || pc->m_actor == nullptr || !(ready || (pc->m_state >= 1 && pc->m_state <= 3)) || (before(true) == 0 && !intoTheAir(*pc)))
        return false;                           /* it calls Brown, as in 2006 */
    *trig = (unsigned short)(*trig & ~TRIANGLE);
    controls::did(controls::USE_DOES);
    s_bootAsked = feel().armed_kick != 0.0f && feel().hands != 0.0f && pc->m_weapon_type != HAND && pc->m_stance != 0 ? gameStep() : -100;
    blows::comes(blows::PUSH);
    pc->changeState(BLOW, 0, pc->m_state == BLOW);      /* out of a blow it is the same state once more, and without this the game does nothing */
    return true;
}

bool kicksNext() { return gameStep() - s_bootAsked >= 0 && gameStep() - s_bootAsked <= 2; }

void begins(MagLifePC *pc)
{
    DogActor *she = pc->m_actor;
    s_step = 0;
    s_kicks = kicksNext();
    s_bootAsked = -100;
    if (she == nullptr || !learn(she))
        return;
    s_step = 1;
    s_fades = 99;
    s_gone = s_far = 0.0f;
    s_him = nearestBefore(true, P_REACH + P_COMES + (blows::runsIn() ? P_RUN : 0.0f));
    float to = she->m_rotate[1];
    V     he;
    if (chestOf(s_him, &he))
    {
        to = std::atan2(he.x - she->m_trans[0], he.z - she->m_trans[2]);
        s_far = std::hypot(he.x - she->m_trans[0], he.z - she->m_trans[2]) - (s_kicks ? K_NEAR : P_NEAR);
    }
    else
        s_far = s_kicks ? K_STEP * 0.5f : blows::runsIn() ? P_RUN * 0.7f : P_STEP * 0.8f;
    s_far = std::clamp(s_far, 0.0f, s_kicks ? K_STEP : blows::runsIn() ? P_RUN : P_STEP);
    if (s_kicks)
    {
        const int breath = (int)std::lround(K_BREATH * (float)PETAL);
        s_tired = pc->m_stamina < breath;
        pc->m_stamina = std::max(0, pc->m_stamina - (s_tired ? pc->m_stamina / 2 : breath));
    }
    s_way[0] = std::sin(to), s_way[1] = std::cos(to);
    s_air = s_him == 0 ? 1.0f : 0.0f;
    for (float &one : s_uneven)
        one = utlRandRangeF(-1.0f, 1.0f);
    const M *all = reinterpret_cast<const M *>(she->getNodeMatrixPtr(0));
    for (int side = 0; side < 2; side++)
        s_feet[side] = toWorld(she, all[s_f->leg[side].end].at());
}

bool pushing()
{
    return s_step > 0 && g_magSystem.m_scene.m_pc.m_state == BLOW && blows::shoves();
}

bool kicks() { return s_kicks && pushing(); }
bool touches() { return pushing() && s_step >= (int)(s_kicks ? K_TOUCHES : P_TOUCHES) && s_step <= (int)(s_kicks ? K_LEAVES : P_LEAVES); }
bool free() { return !pushing() || s_step >= (int)(s_kicks ? K_FREE : P_FREE); }
bool over() { return !pushing() || s_step >= (int)(s_kicks ? K_OVER : P_OVER); }
float flies() { return kicks() && !s_tired ? K_FLIES : 0.0f; }

void carries(MagLifePC *, float *move)
{
    if (!pushing())
        return;
    s_step++;
    const float now = s_far * share((float)s_step, 1.0f, (s_kicks ? K_TOUCHES : P_TOUCHES) + 1.0f), go = now - s_gone;
    s_gone = now;
    move[0] = s_way[0] * go;
    move[2] = s_way[1] * go;
}

const char *stance(const MagLifePC *pc)
{
    return pc->m_weapon_type == HAND ? "sude_wait" : pc->m_weapon_type == KNIFE ? "knife_wait" : "ax_wait";
}

/* The kick with a weapon in her hands: her right leg does what it does in the kick of her bare hands, on the disc; her left foot stays where it stands. All of her above the hips
 * goes along as one, so both hands stay on the weapon as they are. much: 1, or what is left of it when it is broken off. */
static void boot(DogActor *who, M *all, float much)
{
    static poses::Body s_waits;
    poses::Body        rest = poses::seen(who, all), kick;
    const float        t = (float)s_bootAt, out = share(t, K_DRAWN, K_TOUCHES), home = share(t, K_LEAVES, K_OVER - 4.0f), up = share(t, 0.0f, K_DRAWN), in = up * (1.0f - home) * much;
    const float        picture = t <= K_DRAWN ? K_P_DRAWN * up : K_P_DRAWN + (K_P_OUT - K_P_DRAWN) * std::pow(std::min((t - K_DRAWN) / (K_TOUCHES - K_DRAWN), 1.0f), 1.4f) + 0.7f * share(t, K_TOUCHES, K_LEAVES);
    if (!poses::ready(who) || !poses::of(who, "sude_wait", 0.0f, &s_waits) || !poses::of(who, "sude_atk_lo", picture, &kick))
        return;
    /* on the disc her hips stay at one height and the floor moves: here it is the other way round */
    kick.root = rest.root + (kick.root - s_waits.root) + V{ 0.0f, s_waits.foot[1].y - kick.foot[1].y, 0.0f };
    poses::Body all_ = poses::mixed(rest, kick, in), body = rest;
    body.root = all_.root;
    {                                           /* no further off the foot she stands on than her leg is long */
        const Limb &leg = s_f->leg[1];
        const V     top = all[leg.upper].at() + body.root - rest.root, began = toHer(who, s_feet[1]), stands = mix({ began.x, rest.foot[1].y, began.z }, rest.foot[1], std::max(share(t, K_OVER - 5.0f, K_OVER), 1.0f - much));
        const float is = length(all[leg.lower].at() - all[leg.upper].at()) + length(all[leg.end].at() - all[leg.lower].at()), side = std::hypot(top.x - stands.x, top.z - stands.z), high = std::sqrt(std::max(is * is * 0.98f - side * side, 1.0f));
        body.root.y += std::max(stands.y - top.y - high, 0.0f);
    }
    body.turn[poses::PELVIS] = all_.turn[poses::PELVIS];
    for (const int i : { poses::THIGH_R, poses::CALF_R, poses::FOOT_R })
        body.turn[i] = all_.turn[i];
    std::copy(std::begin(all_.cloth), std::end(all_.cloth), std::begin(body.cloth));
    const V     across = { 1.0f, 0.0f, 0.0f };
    const float leans = (K_LEANS * out - K_BENDS * up * (1.0f - out)) * (1.0f - home) * much * GRAD;
    poses::turns(body, poses::SPINE, around(across, leans));
    poses::turns(body, poses::NECK, around(across, -0.8f * leans));
    poses::wears(who, all, body);
    poses::walksOn(who, all, body);

    V           was[2], now[2], he;
    const V     hips = all[s_f->pelvis].at();
    const bool  there = s_him != 0 && partOf(s_him, "Bip01 Spine", &he);
    if (there)
        he = toHer(who, he);
    const V     ahead = back({ s_way[0], 0.0f, s_way[1] }, heads(who)), way = there && he.z > 10.0f ? whole(V{ he.x, 0.0f, he.z }) : ahead;
    for (int side = 0; side < 2; side++)
    {
        const Limb &leg = s_f->leg[side];
        const V     base = rest.foot[side];
        V           foot;
        float       stands = 1.0f;
        was[side] = all[leg.lower].at() - all[leg.upper].at();
        if (side == 0)
        {
            foot = all[leg.end].at();
            foot = hips + by(foot - hips, around({ 0.0f, 1.0f, 0.0f }, std::atan2(way.x, way.z) * out));
            if (there)                          /* to him, not through him */
                if (const float far = dot(foot - hips, way), most = std::max(std::hypot(he.x - hips.x, he.z - hips.z) - 13.0f, 24.0f); far > most)
                    foot = foot - way * ((far - most) * out);
            const V     from = { hips.x, std::min(foot.y, base.y - 12.0f), hips.z }, to = { foot.x, from.y, foot.z };
            if (const float whole_ = length(to - from); whole_ > 1.0f)         /* and into no wall */
            {
                const V     a = toWorld(who, from), b = toWorld(who, from + (to - from) * ((whole_ + 14.0f) / whole_));
                const float p[3] = { a.x, a.y, a.z }, q[3] = { b.x, b.y, b.z };
                foot = mix({ from.x, foot.y, from.z }, foot, std::clamp((freeShare(p, q) * (whole_ + 14.0f) - 14.0f) / whole_, 0.0f, 1.0f));
            }
            stands = std::max(home, 1.0f - much);
            const V     began = toHer(who, s_feet[0]), start = { began.x, base.y, began.z };
            foot = mix(start, foot, share(t, 0.0f, K_DRAWN));              /* off the floor from where it stood */
            const float down = foot.y + (base.y - foot.y) * (1.0f - std::pow(1.0f - stands, 4.5f));         /* first down, then back, as on the disc */
            foot = mix(foot, base, stands);
            foot.y = std::min(down, base.y - 7.0f * std::sin(PI * stands));
        }
        else                                    /* it stands still in the world, and goes after her when the other one is down again */
        {
            const V     began = toHer(who, s_feet[1]);
            const float goes = std::max(share(t, K_OVER - 5.0f, K_OVER), 1.0f - much);
            foot = mix({ began.x, base.y, began.z }, base, goes);
            foot.y = base.y - (length(began - base) > 3.0f ? 4.0f : 0.0f) * std::sin(PI * goes);
        }
        const V knee = all[leg.lower].at() - mix(all[leg.upper].at(), all[leg.end].at(), 0.5f);
        s_f->tree.bends(all, leg.upper, leg.lower, leg.end, foot, length(knee) > 2.0f ? knee : V{ 0.0f, 0.0f, 1.0f });
        s_f->tree.faces(all, leg.end, mix(upright(all[leg.end].turn()), rest.turn[poses::FOOT_R + side], stands));
        now[side] = all[leg.lower].at() - all[leg.upper].at();
        if (s_log)
        {
            const V is = toWorld(who, all[leg.end].at());
            std::fprintf(stderr, "ror15boot %d step %d %s foot %.1f %.1f %.1f, gone %.0f of %.0f, he %.0f %.0f\n", gameStep(), s_step, side == 0 ? "right" : "left", (double)is.x, (double)is.y, (double)is.z, (double)s_gone, (double)s_far, there ? (double)he.x : 0.0, there ? (double)he.z : 0.0);
        }
    }
    figure::coat(*s_f, all, was, now);
}

void shape(DogActor *who)
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (who != pc.m_actor || who == nullptr)
        return;
    brawl::shape(who);
    static int s_frame;
    const bool now = pushing();
    if (!now && s_step > 0)
    {
        s_step = 0;
        s_fades = s_kicks && s_bootAt >= (int)K_OVER - 1 ? 99 : 0;
    }
    if ((!now && s_fades > 3) || !learn(who))
        return;
    if (!now && gameStep() != s_frame)
        s_fades++;
    s_frame = gameStep();
    M          *all = reinterpret_cast<M *>(who->getNodeMatrixPtr(0));
    const float t = (float)s_step, k = now ? 1.0f : 1.0f - (float)s_fades / 4.0f;
    if (s_kicks)
    {
        if (now)
            s_bootAt = s_step;
        boot(who, all, k);
        return;
    }
    const V     base[2] = { all[s_f->leg[0].end].at(), all[s_f->leg[1].end].at() };
    const V     chest = all[s_f->chest].at();

    if (now)
    {
        const V    ahead = back({ s_way[0], 0.0f, s_way[1] }, heads(who)), beside_ = { ahead.z, 0.0f, -ahead.x };
        const float left = s_far - s_gone;
        s_shape.hips = share(t, 1.0f, P_TOUCHES) * (1.0f - share(t, P_LEAVES, P_OVER));
        s_shape.arms = share(t, 0.0f, P_HANDS) * (1.0f - share(t, P_LEAVES + 1.0f, P_OVER));
        V          he;
        const bool there = chestOf(s_him, &he);
        he = there ? toHer(who, he) : chest + ahead * 64.0f + V{ 0.0f, 2.0f, 0.0f };
        he.y = std::clamp(he.y, chest.y - 12.0f, chest.y + 38.0f);
        s_shape.low = std::clamp((he.y - chest.y - 8.0f) / 30.0f, 0.0f, 1.0f);
        const float out = std::clamp(dot(he - chest, ahead) - 13.0f, 24.0f, 60.0f);
        for (int side = 0; side < 2; side++)
        {
            const float right = side == 0 ? 1.0f : -1.0f;
            const V     near = chest + ahead * 22.0f + beside_ * (right * 13.0f) + V{ 0.0f, 6.0f, 0.0f };
            const V     to = V{ chest.x, he.y, chest.z } + ahead * out + beside_ * (right * (8.0f + 3.0f * s_air) + (there ? dot(he - chest, beside_) : 0.0f)) + V{ 0.0f, right * 3.5f * s_uneven[0], 0.0f } + ahead * (right * 3.0f * s_uneven[1]);
            s_shape.hand[side] = mix(near, to, share(t, P_HANDS - 1.0f, P_TOUCHES));
            /* one foot ahead, the other stays behind; both of them stand still in the world while they stand */
            const bool front = side == 1;       /* in every stance of hers the left one */
            const V    ends = base[side] + ahead * left, lunge = ends + ahead * ((front ? P_LUNGE : P_LUNGE * -0.5f) * (1.0f + P_FALLS * s_air)), began = toHer(who, s_feet[side]);
            const bool drags = !front && s_far + P_LUNGE * 0.5f > 12.0f;
            const float first = front ? share(t, 1.0f, P_TOUCHES) : drags ? share(t, 4.0f, P_LEAVES) : 0.0f, home = front ? share(t, P_FREE, P_OVER - 1.0f) : share(t, P_FREE + 2.0f, P_OVER);
            const V    stood = { began.x, base[side].y, began.z }, rests = front || drags ? lunge : stood;
            if (front && t <= P_TOUCHES)
                s_landed = toWorld(who, lunge);
            const V    down = front ? toHer(who, s_landed) : rests;
            V          foot = mix(mix(stood, { down.x, base[side].y, down.z }, first), ends, home);
            foot.y = base[side].y - 5.0f * std::sin(PI * first) - 2.5f * std::sin(PI * home);
            s_shape.foot[side] = foot - base[side];
        }
        if (s_log)
            std::fprintf(stderr, "ror15push %d step %d gone %.0f of %.0f, hands %.0f %.0f %.0f (chest %.0f %.0f %.0f, his %.0f %.0f %.0f), feet %.1f %.1f, %.1f %.1f\n", gameStep(), s_step, (double)s_gone, (double)s_far,
                         (double)s_shape.hand[1].x, (double)s_shape.hand[1].y, (double)s_shape.hand[1].z, (double)chest.x, (double)chest.y, (double)chest.z, (double)he.x, (double)he.y, (double)he.z, (double)toWorld(who, base[0] + s_shape.foot[0]).x, (double)toWorld(who, base[0] + s_shape.foot[0]).z,
                         (double)toWorld(who, base[1] + s_shape.foot[1]).x, (double)toWorld(who, base[1] + s_shape.foot[1]).z);
    }

    const float hips = s_shape.hips * k * (1.0f + P_FALLS * s_air), arms = s_shape.arms * k;
    const V     across = { 1.0f, 0.0f, 0.0f };
    /* a low one: she bends and goes into her knees for it */
    const float low = s_shape.low, leans = (P_LEANS + 16.0f * low) * hips * GRAD;
    const int middle = std::max(s_f->tree.parent[(std::size_t)s_f->pelvis], 0);         /* what her hips and her back hang on */
    s_f->tree.moves(all, middle, all[middle].at(), NONE, { 0.0f, (P_KNEES + 7.0f * low) * hips, P_HIPS * hips });
    const R trunk = then(around(across, -leans * 0.5f), around({ 0.0f, 1.0f, 0.0f }, (3.0f + 3.0f * s_air) * s_uneven[2] * hips * GRAD));
    s_f->tree.moves(all, s_f->spine, all[s_f->spine].at(), trunk);
    s_f->tree.moves(all, s_f->chest, all[s_f->chest].at(), trunk);
    s_f->tree.moves(all, s_f->neck, all[s_f->neck].at(), around(across, leans * 0.55f));
    for (int side = 0; side < 2; side++)
    {
        const Limb &leg = s_f->leg[side];
        const R     flat = all[leg.end].turn();
        s_f->tree.bends(all, leg.upper, leg.lower, leg.end, base[side] + s_shape.foot[side] * k, { 0.0f, -0.2f, 1.0f });
        s_f->tree.faces(all, leg.end, upright(flat));

        const Limb &arm = s_f->arm[side];
        const float right = side == 0 ? 1.0f : -1.0f;
        if (arms <= 0.0f)
            continue;
        const R hand = upright(all[arm.end].turn());
        s_f->tree.bends(all, arm.upper, arm.lower, arm.end, mix(all[arm.end].at(), s_shape.hand[side], arms), { right * 0.7f, 1.0f, -0.35f });
        const bool holds = side == 0 && pc.m_weapon_type != HAND;
        const V    fingers = whole({ right * 0.12f, -1.0f, 0.35f }), palm = beside({ 0.0f, 0.1f, 1.0f }, fingers);
        const R    open = { fingers, palm, cross(fingers, palm) };
        s_f->tree.faces(all, arm.end, holds ? hand : mix(hand, open, arms));
        if (!holds)
        {
            const R is = upright(all[arm.end].turn());
            s_f->tree.faces(all, s_f->finger[side], mix(upright(all[s_f->finger[side]].turn()), is, arms));
        }
    }
}

/* ---- through her own eyes ---- */

namespace
{
Place s_now[2] = { GUARD, GUARD }, s_from[2];
bool  s_real;                                   /* our own hand is there */
float s_out[2], s_foot, s_at[2][3], s_last, s_heldAt = -100.0f;
int   s_seenAt = -10;

Place between(const Place &a, const Place &b, float t)
{
    Place out;
    for (int i = 0; i < 3; i++)
        out.at[i] = a.at[i] + (b.at[i] - a.at[i]) * t;
    out.palm = a.palm + (b.palm - a.palm) * t;
    out.bent = a.bent + (b.bent - a.bent) * t;
    return out;
}

/* Where both of them are in this step, for a right hand each. Worked out once a step. */
void plans()
{
    const int  frame = gameStep();
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (s_seenAt == frame)
        return;
    const bool  fresh = s_seenAt != frame - 1 && (frame < s_seenAt || frame - s_seenAt > 8);
    static int  s_combo, s_state;
    static bool s_left;                         /* the next straight one is the left one */
    s_seenAt = frame;
    Place rest = GUARD;
    rest.at[1] += BREATHES * std::sin((float)sinceBegin() * 0.11f) + (pc.m_state == 6 ? 0.8f * std::sin((float)sinceBegin() * 0.42f) : 0.0f);
    Place to[2] = { rest, rest };
    s_out[0] = s_out[1] = s_foot = 0.0f;
    if (pushing())
    {
        const float t = (float)s_step, out = share(t, P_HANDS - 1.0f, P_TOUCHES), home = share(t, P_LEAVES + 1.0f, P_OVER);
        Place       there = PUSH_TO;
        there.at[1] += P_DOWN * s_shape.low;
        for (Place &one : to)
            one = between(between(between(GUARD, PUSH_FROM, share(t, 0.0f, P_HANDS - 1.0f)), there, out), rest, home);
        s_out[0] = s_out[1] = out * (1.0f - home);
    }
    else if (brawl::doing())
    {
        static int s_which;
        if (s_which != brawl::which())
        {
            s_which = brawl::which();
            std::copy_n(s_now, 2, s_from);
        }
        brawl::eyes(s_from, rest, to, s_out, &s_foot);
    }
    else if (pc.m_state == BLOW && pc.m_actor != nullptr)
    {
        const float f = pc.m_actor->getMotionFrame();
        if (s_state != BLOW || s_combo != pc.m_atk_combo || f < s_last - 3.0f)
        {
            s_left = s_state == BLOW && pc.m_atk_combo != 0 && !s_left;
            s_heldAt = -100.0f;
            std::copy_n(s_now, 2, s_from);
        }
        s_last = f;
        if (blows::heldBack())
            s_heldAt = f;
        s_combo = pc.m_atk_combo;
        const float back_ = share(f, IS_OUT + STAYS, IS_OUT + STAYS + COMES_BACK), starts = s_heldAt > -99.0f ? s_heldAt + 0.3f : DRAWS,
                    drawn = share(f, DRAWS - 3.0f, DRAWS), out = std::pow(std::clamp((f - starts) / (IS_OUT - DRAWS) * (s_heldAt > -99.0f ? 2.0f : 1.0f), 0.0f, 1.0f), 1.5f);
        if (blows::heldBack())
        {
            Place &fist = to[s_left ? 1 : 0];
            const float more = blows::charge();
            fist = between(s_now[s_left ? 1 : 0], DRAWN, 0.4f);
            fist.at[0] += 0.5f * more + 0.25f * more * std::sin((float)sinceBegin() * 2.3f);           /* further and further back, and it trembles */
            fist.at[2] -= 0.8f * more;
            to[s_left ? 0 : 1] = between(s_now[s_left ? 0 : 1], COVERS, 0.3f);
            std::copy_n(to, 2, s_from);
        }
        else if (kicking())
        {
            s_foot = share(f, -4.0f, KICK_UP) * (1.0f - share(f, KICK_DOWN, KICK_DOWN + 10.0f));
            for (int side = 0; side < 2; side++)
                to[side] = between(between(s_from[side], KICK_ARMS, share(f, -10.0f, KICK_UP)), rest, share(f, KICK_DOWN, KICK_DOWN + 12.0f));
        }
        else
        {
            const int   side = s_left ? 1 : 0;
            const bool  wide = blows::asksWide();
            const Place far = wide ? between(HOOK_TO, HOOK_PAST, share(f, IS_OUT, IS_OUT + STAYS)) : PUNCH;
            to[side] = between(between(between(s_from[side], wide ? HOOK_FROM : DRAWN, drawn), far, out), rest, back_);
            to[1 - side] = between(between(s_from[1 - side], COVERS, drawn), rest, back_);
            s_out[side] = out * (1.0f - back_);
        }
        if (s_log)
            std::fprintf(stderr, "ror15fists %d combo %d%s frame %.0f, %s out %.2f, foot %.2f\n", frame, pc.m_atk_combo, kicking() ? " kick" : blows::asksWide() ? " wide" : "", (double)f, s_left ? "left" : "right",
                         (double)std::max(s_out[0], s_out[1]), (double)s_foot);
    }
    else if (s_state == BLOW && !fresh)         /* on its way back still */
        for (int side = 0; side < 2; side++)
            to[side] = between(s_now[side], rest, 0.4f);
    else if (!fresh)
        for (int side = 0; side < 2; side++)
            to[side] = between(s_now[side], rest, 0.4f);
    s_state = pc.m_state;
    std::copy_n(to, 2, s_now);
}
} // namespace

bool sees(int side, Place *out)
{
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    const bool       bare = pc.m_weapon_type == HAND;
    if (feel().own_fists == 0.0f || (!bare && (side == 0 || !pushing() || s_kicks)) || pc.m_state < 5 || (pc.m_state > 6 && pc.m_state != BLOW))
        return false;
    plans();
    *out = s_now[side];
    static int s_asked = -1;
    if (s_asked != s_seenAt)                    /* once a step: it asks back whether these hands are wanted */
    {
        s_asked = s_seenAt;
        s_real = fingers::own();
    }
    out->bent *= s_real ? SHUT_OWN : SHUT;
    if (side == 1)
        out->at[0] = -out->at[0];
    return true;
}

bool real()
{
    Place none;
    return eyes::on() && g_magSystem.m_scene.m_pc.m_actor != nullptr && g_magSystem.m_scene.m_pc.m_weapon_type == HAND && sees(0, &none);
}

float foot(float *at)
{
    if (feel().own_fists != 0.0f && kicks())
    {
        at[0] = K_X, at[1] = K_Y, at[2] = K_Z;
        return share((float)s_step, 1.0f, K_TOUCHES) * (1.0f - share((float)s_step, K_LEAVES, K_OVER - 4.0f));
    }
    if (feel().own_fists == 0.0f || g_magSystem.m_scene.m_pc.m_weapon_type != HAND || !(kicking() || (brawl::doing() && brawl::leg())) || g_magSystem.m_scene.m_pc.m_state != BLOW)
        return 0.0f;
    plans();
    at[0] = KICK_X, at[1] = KICK_Y, at[2] = KICK_Z;
    return s_foot * (brawl::doing() ? brawl::eyeFoot(at) : 1.0f);
}

void view(float *pitch, float *yaw, float *roll)
{
    *pitch = *yaw = *roll = 0.0f;
    if (feel().own_fists == 0.0f || gameStep() - s_seenAt > 1 || gameStep() < s_seenAt)
        return;
    const float one = TURNS_WITH * GRAD, both = std::min(s_out[0], s_out[1]);
    *yaw = (s_out[1] - s_out[0]) * one;
    *roll = (s_out[0] - s_out[1]) * one * 0.7f;
    *pitch = -(both * 1.6f - s_foot * 1.2f) * one - (brawl::doing() ? 0.0f : both * s_shape.low * P_LOOKS * GRAD) - brawl::nods() * GRAD;       /* down is the smaller number */
}

void shown(int side, const float *wrist)
{
    std::copy_n(wrist, 3, s_at[side]);
}

void picture(int side, float *right, float *down)
{
    ImVec2 at(999.0f, 999.0f);
    debug::onScreen(s_at[side], ImVec2(-100.0f, -100.0f), ImVec2(100.0f, 100.0f), &at);
    *right = std::round(at.x);
    *down = std::round(at.y);
}
} // namespace ror15::fists
