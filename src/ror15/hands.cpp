/* Bare hands: a scared girl, no fighter. Punch, swipe, and a kick that puts a weak one on the floor, so she can run or finish it.
 * And the grab: she tears herself loose with any button or the stick, as long as her breath lasts. All with her own moves. */
#include "ror15/grip.h"
#include "ror15/controls.h"
#include "ror15/fights.h"
#include "ror15/tuned.h"
#include "ror15/hits.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/brawl.h"
#include "ror15/block.h"
#include "ror15/chain.h"
#include "ror15/feel.h"
#include "ror15/fists.h"
#include "ror15/swing.h"
#include "ror15/blows.h"

#include "bed/bedpad.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ror15
{
namespace
{
constexpr int   EMPTY = 0xa00, KICK = 4, SWIPE = 3;     /* the item of empty hands; heights in the game's own table of attacks */
const int       KICK_BREATH = (int)std::lround(chain::breath(chain::KICK) * (float)PETAL);       /* of 1000 */
TUNED float NEED = 8.0f, SLIPS = 0.06f;             /* tugs to get free; what the grip wins back every frame */
constexpr int   LIES = 45;                              /* frames one that was thrown off stays down longer */

constexpr int STEPS = 8;            /* frames of a step in */
float    s_way[2];
unsigned  s_falls;                        /* she goes after this one, who falls: he slides back */
constexpr int FOLLOWS = 10;             /* steps, until her foot comes down */
int      s_step;
unsigned s_hit[8];                  /* hit by the blow under way */
int      s_hits;
bool     s_kick;                    /* the blow now under way is her kick */
unsigned s_thrown;                  /* thrown off last, and until when it lies there */
int      s_liesUntil;

bool bare(MagLifePC &pc)
{
    return feel().hands != 0.0f && pc.m_weapon_type == 0 && (pc.getEquipItem() == EMPTY || pc.getEquipItem() < 0);
}

/* 0..1 of its life left. */
float lifeOf(unsigned oid)
{
    u_short left = 0, full = 0;
    g_gamMan.getObjParam(oid, 0x1b, &left);
    g_gamMan.getObjParam(oid, 0x1c, &full);
    return full == 0 ? 1.0f : (float)left / (float)full;
}

/* Small and light: one of the imps. */
bool light(unsigned oid)
{
    u_short full = 0;
    g_gamMan.getObjParam(oid, 0x1c, &full);
    return full < 900;
}
} // namespace

void aimBlow(MagLifePC *pc, int combo)
{
    s_step = 0;
    s_hits = 0;
    const bool hand = bare(*pc);
    if (!hand && combo == 0 && pc->m_weapon_type != 1)
        swing::aims();
    if (pc->m_1b0 >= 0 || (!hand && (feel().blow_turns == 0.0f || combo == 0 || pc->m_weapon_type == 1)))
        return;                     /* the first blow with a weapon: swing.cpp turns her */
    const float *me = pc->m_actor->m_trans;
    const bool   runs = hand && brawl::runsIn();
    float        best = runs ? 300.0f : 170.0f, at[2] = {}, turn = 0.0f;
    unsigned     who = 0;
    for (EmyMain *emy : g_emyManager.m_emy)             /* also one on the floor, as long as it lives */
    {
        if (emy == nullptr || lifeOf(emy->GetOid()) <= 0.0f)
            continue;
        float pos[4] = {};
        emy->getBasePos(pos);
        const float d = std::hypot(pos[0] - me[0], pos[2] - me[2]);
        const float off = std::remainder(std::atan2(pos[0] - me[0], pos[2] - me[2]) - pc->m_actor->m_rotate[1], 6.2831853f);
        if (d >= best || std::fabs(off) > (combo == 0 ? 0.8f : 2.0f))
            continue;
        best = d;
        turn = off;
        at[0] = pos[0];
        at[1] = pos[2];
        who = emy->GetOid();
    }
    if (who == 0 && runs)           /* nobody there: her run carries the kick on */
    {
        s_way[0] = std::sin(pc->m_actor->m_rotate[1]) * 8.0f, s_way[1] = std::cos(pc->m_actor->m_rotate[1]) * 8.0f;
        s_step = FOLLOWS;
    }
    if (who == 0)
        return;
    pc->m_actor->m_rotate[1] = std::remainder(pc->m_actor->m_rotate[1] + std::clamp(turn, -0.9f, 0.9f), 6.2831853f);
    if (!hand)                      /* with a weapon she only turns: it reaches far enough */
        return;
    const bool  lies = brawl::on(*pc) ? brawl::falls(who) : g_emyManager.testEmyHittable(who) == 0;
    const float near = lies ? 40.0f : runs ? 80.0f : 62.0f;                         /* on the floor: right beside it */
    if (best > near)
    {
        const int   steps = runs ? FOLLOWS : STEPS;
        const float go = std::min(best - near, runs ? 190.0f : brawl::on(*pc) && lies ? 105.0f : 60.0f) / (float)steps;
        s_way[0] = (at[0] - me[0]) / best * go;
        s_way[1] = (at[1] - me[2]) / best * go;
        s_step = steps;
    }
    else if (const float room = 60.0f - best; brawl::on(*pc) && !lies && room > 4.0f && best > 5.0f)     /* he hangs on her coat: she gives way half a step, or his head is in her chest */
    {
        s_way[0] = (me[0] - at[0]) / best * std::min(room, 16.0f) / (float)STEPS;
        s_way[1] = (me[2] - at[1]) / best * std::min(room, 16.0f) / (float)STEPS;
        s_step = STEPS;
    }
    s_falls = brawl::on(*pc) && lies ? who : 0;
    if (s_falls != 0)
        s_step = FOLLOWS;
}

/* Why a stamp or a kick misses: how far her foot is from each enemy while it could hit. */
static void logFoot(MagLifePC *pc)
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    float             from = 0.0f, to = 0.0f, foot[4] = {};
    if (!s_log || pc->m_state != 10 || pc->m_atk_height != KICK)
        return;
    pc->getHitFrameRange(&from, &to);
    const float frame = pc->m_actor->getMotionFrame(), radius = pc->getWeaponHitPos(foot, KICK, 0);
    if (frame < from || frame > to)
        return;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        const ACHRstat *who = emy == nullptr ? nullptr : g_gamMan.getAchr(emy->GetOid());
        if (who == nullptr)
            continue;
        float body[4] = {};
        emyGetNodePos(g_gamMan.getActorNo(emy->GetOid()), "Bip01 Spine1", body);
        std::fprintf(stderr, "ror15foot %d %x frame %.0f away %.0f reach %.0f%s%s%s\n", gameStep(), emy->GetOid(), frame,
                     std::hypot(body[0] - foot[0], body[1] - foot[1], body[2] - foot[2]), radius + g_emyManager.getEmyTypeDist(emy->GetOid()),
                     g_emyManager.testEmyHittable(emy->GetOid()) ? "" : " floor", g_emyManager.isEmyDamaging(emy->GetOid()) ? " reacting" : "",
                     (who->m_flags & 0x400) != 0 ? " safe" : "");
    }
}

void stepIn(MagLifePC *pc, float *move)
{
    logFoot(pc);
    if (s_step <= 0 || pc->m_state != 10)
        return;
    if (s_falls != 0 && g_emyManager.findEmy(s_falls) != nullptr)      /* he slides back while he falls: she goes after him */
    {
        float body[4] = {};
        emyGetNodePos(g_gamMan.getActorNo(s_falls), "Bip01 Spine1", body);
        const float x = body[0] - pc->m_actor->m_trans[0], z = body[2] - pc->m_actor->m_trans[2], far = std::hypot(x, z), go = std::clamp((far - 40.0f) / (float)s_step, 0.0f, 15.0f);
        s_way[0] = far > 1.0f ? x / far * go : 0.0f;
        s_way[1] = far > 1.0f ? z / far * go : 0.0f;
        pc->m_actor->m_rotate[1] += std::clamp(std::remainder(std::atan2(x, z) - pc->m_actor->m_rotate[1], 6.2831853f), -0.12f, 0.12f);
    }
    s_step--;
    move[0] += s_way[0];
    move[2] += s_way[1];
}

int handHeight(MagLifePC *pc, int combo, int height)
{
    const bool kicked = s_kick;
    s_kick = false;
    if (blows::pushComes())
        return 0;                               /* the game may still think of one who lay there before */
    if (brawl::on(*pc))
    {
        height = brawl::begins(pc, combo, height);
        s_kick = brawl::kicks_();
        return height;
    }
    if (!bare(*pc) || height == KICK)       /* already the stamp on one that lies there */
        return height;
    if (combo == 1 && height == 0)
        return SWIPE;
    if (combo < 2 || kicked || pc->m_stamina < KICK_BREATH)
        return height;
    s_kick = true;
    pc->m_stamina -= KICK_BREATH;
    return KICK;
}

bool mayHit(unsigned oid, bool reacting)
{
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    const ACHRstat  *who = g_gamMan.getAchr(oid);
    if (!blows::mayHit(oid))
        return false;
    const bool touched = std::find(s_hit, s_hit + s_hits, oid) != s_hit + s_hits;       /* once per blow: a boss doesn't react to each, and was hit four times by one */
    if (!bare(g_magSystem.m_scene.m_pc) && !reacting && !(touched && hits::on()))
        return true;
    if (touched)
        return false;
    if (block::open(oid))                   /* turned aside a moment ago: that is what the counterblow is for */
        return true;
    if (!bare(g_magSystem.m_scene.m_pc))    /* it still reels from the blow before: the next one of the same row counts, a new row doesn't */
        return feel().chain_hits != 0.0f && blows::row() > 0 && who != nullptr && (who->m_flags & 0x400) == 0 && g_emyManager.testEmyHittable(oid) != 0;
    return !reacting || (who != nullptr && (who->m_flags & 0x400) == 0 && g_emyManager.testEmyHittable(oid) == 0 && lifeOf(oid) > 0.0f);
}

bool kicking()
{
    return s_kick;
}

float handSpeed(const char *motion)
{
    if (feel().hands == 0.0f)
        return 1.0f;
    return std::strcmp(motion, "sude_stomp") == 0 ? 1.6f : std::strncmp(motion, "sude_atk", 8) == 0 ? 1.1f : 1.0f;
}

int handStrength(MagLifePC *pc, unsigned oid)
{
    if (!bare(*pc) || !s_kick || (brawl::doing() && brawl::weak()) || g_emyManager.testEmyHittable(oid) == 0)
        return 0;
    const bool falls = light(oid) || lifeOf(oid) <= 0.4f;
    note(falls ? "kicked it down" : "kicked it");
    return falls ? 2 : 0;
}

int handDamage(unsigned oid, int damage)
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (s_hits < 8)
        s_hit[s_hits++] = oid;
    if (!bare(pc))
    {
        if (EmyMain *emy = g_emyManager.findEmy(oid); fists::flies() > 0.0f && emy != nullptr && emy->GetType() <= 2)       /* not a boss: he stands like a wall */
            brawl::flies(oid, fists::flies());
        return damage;
    }
    float times = feel().hand_damage;
    brawl::lands(oid);
    if (brawl::doing() && g_emyManager.testEmyHittable(oid) != 0)
        times *= brawl::times();
    else if (s_kick)
        times *= 1.4f;
    else if (g_emyManager.testEmyHittable(oid) == 0)        /* on the floor: this is how she finishes a weak one */
        times *= lifeOf(oid) <= 0.4f ? 2.5f : 1.6f;
    return (int)std::lround((float)damage * times);
}

static int   s_tugged = -100;               /* the last step in which somebody held her and she could pull */
static float s_force;                       /* tugs that count so far */

float gripPulled()
{
    const int since = gameStep() - s_tugged;
    return since < 0 || since > std::max(5, grippedFor()) ? 0.0f : std::clamp(s_force / NEED, 0.0f, 1.0f);
}

bool struggle(MagLifePC *pc, BedPad *pad)
{
    static int s_flips, s_began;
    if (feel().hands == 0.0f)
        return false;
    const int now = gameStep();
    /* Another one strikes her while she is held: what she has pulled so far still counts. It was lost each time, and with two of them striking in turn nobody got free: up to 18 s. */
    if (now < s_tugged || now - s_tugged > std::max(5, grippedFor()))
    {
        s_force = 0.0f;
        s_flips = 0;
        s_began = now;
    }
    s_tugged = now;
    int tugs = (pad->m_trig & 0xfc00) != 0;           /* any of the face buttons, L1, R1: one tug, however many */
    if (pad->m_quad_flips > s_flips)
        tugs++;
    s_flips = pad->m_quad_flips;
    const float life = (float)pc->getPcParam1b() / std::max((float)pc->getPcParam1c(), 1.0f);
    const float strong = (pc->m_stamina < 150 ? 0.6f : 1.0f) * (life <= 0.3f ? 1.5f : 1.0f);    /* out of breath; in fear for her life */
    s_force = std::max(0.0f, s_force + (float)tugs * strong - SLIPS);
    pc->m_stamina = std::max(0, pc->m_stamina - tugs * 12);
    if (s_force < NEED)
        return false;
    std::fprintf(stderr, "ror15grab free after %d frames, breath %d\n", now - s_began, pc->m_stamina);
    note("tore herself loose");
    controls::did(controls::SHAKE_DOES);
    s_force = 0.0f;
    if (feel().fear != 0.0f)
        pc->m_stamina = std::min(1000, pc->m_stamina + 250);            /* enough for a few steps away */
    return true;
}

void thrownOff(unsigned oid)
{
    if (feel().hands == 0.0f)
        return;
    u_short left = 0, full = 0;
    g_gamMan.getObjParam(oid, 0x1b, &left);
    g_gamMan.getObjParam(oid, 0x1c, &full);
    const int hurt = (int)std::lround(80.0f * feel().hand_damage);
    const u_short now = (u_short)std::max(1, (int)left - hurt);         /* never dead of it: she has to do that herself */
    g_gamMan.setObjParam(oid, 0x1b, &now);
    s_thrown = oid;
    s_liesUntil = gameStep() + 60 + LIES;
    std::fprintf(stderr, "ror15grab threw off %x, %d of %d left\n", oid, now, full);
}

bool liesThere(unsigned oid)
{
    return oid == s_thrown && gameStep() < s_liesUntil;
}

bool lightEnemy(unsigned oid)
{
    return light(oid);
}
} // namespace ror15
