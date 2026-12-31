/* Fair fights: they take turns.
 *
 * In 2006 every enemy that sees her comes at once, and a blow while she still staggers from the last one hits as hard. Here a
 * few attack and the others stand close round her, an arm's length out of reach; after a blow nothing touches her until she stands again
 * and a moment longer, unless she strikes herself. Only for imps, pigs and goats: a boss keeps its own rules.
 *
 * A waiting one is taken out of its own behaviour the way stealth.cpp does it: its state becomes the stroll, and the sign that
 * would have made it attack is kept and given back when it is its turn. */
#include "ror15/tumble.h"
#include "ror15/grip.h"
#include "ror15/controls.h"
#include "ror15/fights.h"
#include "ror15/tuned.h"
#include "ror15/ror15.h"
#include "ror15/feel.h"
#include "ror15/boss.h"
#include "ror15/roams.h"
#include "ror15/strays.h"

#include "bed/bedpad.h"
#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "sct/sctlayer.h"
#include "task/tsk_enemy.h"
#include "utl/utlrand.h"
#include "utl/utlgame.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace ror15
{
namespace
{
constexpr float PI = 3.14159265f, SECOND = 30.0f;
constexpr int   STROLL = 8;
#define PART(name, number, text) TUNED float name = number;
#include "ror15/crowd.def"
#undef PART
constexpr int   ROW_ENDS = 120;                                         /* frames without a hit end a row */
constexpr int   LONGEST = 150;                                          /* frames she may be safe in all */

enum Step { STAND, WALK, FACE, THREAT };
constexpr int JOY = 21, CHATTERS = 0xd;                                  /* the same move for imp, pig and goat; not the sound of a blow that comes (0xb) */

struct Turn
{
    const EmyMain *who = nullptr;
    u_int          oid = 0;
    bool           waiting = false, attacked = false, called = false;       /* called: its turn, and it hasn't begun yet */
    bool           holds = false;                       /* it was called, from however far: the turn is taken */
    bool           hit = false;                         /* it has hit her: that was its turn */
    int            own = 0, want = -1, frames = 0, wait = 0, turn = 0;
    Step           step = STAND;
    float          side = 1.0f;
    float          to[4] = {};                          /* where it walks */
};
Turn s_turns[EMY_MAX];
int  s_lastEnd = -1000, s_lastThreat = -1000;
int  s_safe, s_safeAll;             /* frames left once she is free to move; frames so far */
bool s_held;
int  s_gripped;
int  s_row, s_rowLeft;              /* hits in a row; frames on her feet until the next one is a first again */

const Forgets s_forgets([] { s_row = s_rowLeft = 0, s_lastEnd = s_lastThreat = -1000; });       /* whose blow was the last, and who threatened her */

const bool s_log = std::getenv("ROR15_LOG") != nullptr;

float flat(const float *a, const float *b)
{
    return std::hypot(a[0] - b[0], a[2] - b[2]);
}

const float *her()
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    return she != nullptr ? she->m_trans : nullptr;
}

/* 3 the close attack with its chase, 10 a throw, 13 and 14 the leap and the pig's charge. */
bool isAttack(EmyMain *emy, int state)
{
    return state == 3 || state == 10 || state == 13 || (state == 14 && emy->GetType() == 1);
}

bool alive(EmyMain *emy)
{
    u_short left = 0;
    g_gamMan.getObjParam(emy->m_oid, 0x1b, &left);
    return left > 0 && emy->m_state != 4;
}

Turn &turnOf(int slot)
{
    EmyMain *emy = g_emyManager.m_emy[slot];
    Turn    &t = s_turns[slot];
    if (t.who != emy || t.oid != emy->m_oid)
    {
        t = Turn();
        t.who = emy;
        t.oid = emy->m_oid;
    }
    return t;
}

float awayFrom(EmyMain *emy)
{
    float me[4] = {};
    emy->getBasePos(me);
    return her() != nullptr ? flat(me, her()) : 1.0e6f;
}

bool inFight(EmyMain *emy)
{
    float me[4] = {};
    emy->getBasePos(me);
    return her() != nullptr && flat(me, her()) < (emy->m_state == 10 ? 900.0f : IN_FIGHT);
}

int attackers(int but)
{
    int count = 0;
    for (int i = 0; i < EMY_MAX; i++)
    {
        EmyMain *emy = g_emyManager.m_emy[i];
        count += i != but && emy != nullptr && emy->GetType() <= 2 && emy->m_emy_out != nullptr && !turnOf(i).waiting && isAttack(emy, emy->m_state) && alive(emy) && ((s_turns[i].holds && awayFrom(emy) < TURN_LOST) || inFight(emy));
    }
    return count;
}

/* Only these three fight by our rules: with a boss in the room nothing changes for her. */
bool onlyCommon()
{
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && emy->GetType() > 2)
            return false;
    return true;
}

/* Who waits longest goes first, but not one from the other end of the hall while others stand beside her. */
float claim(int slot)
{
    return (float)s_turns[slot].frames - awayFrom(g_emyManager.m_emy[slot]) * FAR_COSTS;
}

/* Is there a turn for it, and has nobody a better claim? */
bool free(int slot, bool waiting)
{
    const int most = (int)feel().attack_turns, now = attackers(slot);
    if (most <= 0)
        return true;
    static int s_held, s_heldAt = -9;
    if (const bool held = g_magSystem.m_scene.m_pc.m_state == 8 || g_magSystem.m_scene.m_pc.m_state == 9; s_heldAt != gameStep())
    {
        s_heldAt = gameStep();
        s_held = held ? s_held + 1 : 0;
    }
    if (s_held > 0 ? s_held < (int)HELD || now > most : now >= most)
        return false;
    if (s_safe > 0 || gameStep() - s_lastEnd < (int)BREATHER)
        return false;
    const float mine = waiting ? claim(slot) : -awayFrom(g_emyManager.m_emy[slot]) * FAR_COSTS;
    for (int i = 0; i < EMY_MAX; i++)
        if (i != slot && g_emyManager.m_emy[i] != nullptr && s_turns[i].who == g_emyManager.m_emy[i] && s_turns[i].waiting && claim(i) > mine)
            return false;
    return true;
}

/* The ones that wait longest are the ones that are near her. */
bool awake(int slot)
{
    const int most = (int)feel().awake_most;
    int       before = attackers(slot);
    for (int i = 0; i < EMY_MAX; i++)
        before += i != slot && g_emyManager.m_emy[i] != nullptr && s_turns[i].who == g_emyManager.m_emy[i] && s_turns[i].waiting && s_turns[i].frames > s_turns[slot].frames;
    return most <= 0 || before < most;
}

void end(EmyMain *emy, Turn &t, int want, bool called)
{
    emy->m_move->stop();
    emy->InactiveTurn();
    emy->m_emy_out->Term();
    emy->m_state = t.own;
    emy->selectOut();
    emy->m_req = want;
    t.waiting = false;
    t.called = t.holds = called;
    t.hit = false;
    t.turn = 0;
    if (s_log)
        std::fprintf(stderr, "ror15turn %d %x waited %d, %s\n", gameStep(), t.oid, t.frames, called ? "its turn" : "let go");
}

/* Out of what it does and into the ring. want: the sign that makes it attack from there; -1 when it was at it already. */
void begin(EmyMain *emy, Turn &t, int want)
{
    t.waiting = true;
    t.called = t.hit = t.holds = false;
    t.own = emy->m_state;
    t.want = want;
    t.frames = t.wait = t.turn = 0;
    t.step = STAND;
    t.side = utlRandRange(0, 1) == 0 ? 1.0f : -1.0f;
    emy->m_emy_out->Term();
    emy->m_state = STROLL;
    emy->selectOut();
    emy->m_req = -1;
}

bool othersWait(int slot)
{
    for (int i = 0; i < EMY_MAX; i++)
        if (i != slot && g_emyManager.m_emy[i] != nullptr && s_turns[i].who == g_emyManager.m_emy[i] && s_turns[i].waiting && s_turns[i].frames > (int)BREATHER)
            return true;
    return false;
}

bool motionOver(u_int oid)
{
    const DogActor &actor = g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(oid)];
    return !const_cast<DogActor &>(actor).isModeSet() || const_cast<DogActor &>(actor).getMotionTimeRatio() >= 0.95f;
}

/* Its place in the ring: how far round her, and which way, it has to go until it stands in the middle between its neighbours. 0: alone, or right already. */
float evenly(int slot, float around)
{
    float left = 2.0f * PI, right = 2.0f * PI;
    bool  any = false;
    for (int i = 0; i < EMY_MAX; i++)
    {
        EmyMain *emy = g_emyManager.m_emy[i];
        if (i == slot || emy == nullptr || emy->GetType() > 2 || emy->m_emy_out == nullptr || !alive(emy) || awayFrom(emy) > IN_FIGHT || !(turnOf(i).waiting || isAttack(emy, emy->m_state)))
            continue;
        float at[4] = {};
        if (turnOf(i).waiting && turnOf(i).step == WALK)
            std::copy_n(turnOf(i).to, 4, at);                       /* where it will be */
        else
            emy->getBasePos(at);
        const float *she = her();
        float        off = std::remainder(std::atan2(at[0] - she[0], at[2] - she[2]) - around, 2.0f * PI);
        if (std::fabs(off) < 0.02f)                                 /* one behind the other: each to his side */
            off = i < slot ? -0.02f : 0.02f;
        any = true;
        left = std::min(left, off > 0.0f ? off : off + 2.0f * PI);
        right = std::min(right, off < 0.0f ? -off : 2.0f * PI - off);
    }
    return any ? (left - right) * 0.5f : 0.0f;
}

/* Close round her, each with its own piece of the ring and its face to her: that nobody can be got past is what frightens. It stands and threatens, steps aside, comes
 * a step nearer and draws back; and when she goes, the ring goes with her. */
void circle(int slot, EmyMain *emy, Turn &t, bool near)
{
    EmyOut      *out = emy->m_emy_out;
    const float *she = her();
    float        me[4] = {};
    emy->getBasePos(me);
    const float dist = flat(me, she), ring = near ? RING + (emy->GetType() == 0 ? 0.0f : LONG_ARMS) : FAR_RING, slack = near ? FOLLOWS : 3.0f * FOLLOWS;
    const float around = std::atan2(me[0] - she[0], me[2] - she[2]);
    const int   now = gameStep();
    t.wait--;
    switch (t.step)
    {
    case WALK:
        if (dist > ring + 2.0f * FOLLOWS || flat(me, t.to) > 2.0f * FOLLOWS)
            g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(t.oid)].m_motion.m_speed = (emy->m_agl == 0.0f ? 1.0f : emy->m_agl) / 60.0f * CLOSES_UP;
        if (out->m_move_done == 0 && t.wait > 0 && std::fabs(flat(t.to, she) - ring) < slack + 2.0f * FOLLOWS)      /* else she has gone, and it needs another place */
            return;
        emy->m_move->stop();
        out->setBaseMotion();
        if (std::fabs(dist - ring) > slack + 2.0f * FOLLOWS)
        {
            t.step = STAND;
            t.wait = 0;
            break;
        }
        emyStartTurn(PI / 8.0f, out, 0);
        t.step = FACE;
        t.wait = 40;
        return;
    case FACE:
        if (out->m_turn_done == 0 && t.wait > 0)
            return;
        emy->InactiveTurn();
        out->setBaseMotion();
        t.step = STAND;
        t.wait = utlRandRange(15, 55);
        if (dist < FAR_RING && utlRandRange(0, 99) < (int)THREATENS && (now - s_lastThreat > (int)THREAT_REST || now < s_lastThreat))
        {
            s_lastThreat = now;
            out->setMotion(JOY, 0);
            const int played = emyPlaySE(t.oid, CHATTERS);
            t.step = THREAT;
            t.wait = 50;
            if (s_log)
                std::fprintf(stderr, "ror15threat %d %x from her %.0f, sound %d\n", now, t.oid, dist, played);
        }
        return;
    case THREAT:
        if (t.wait > 0 && !motionOver(t.oid))
            return;
        out->setBaseMotion();
        t.step = STAND;
        t.wait = utlRandRange(5, 25);
        return;
    case STAND:
        break;
    }
    const float shift = near ? evenly(slot, around) : 0.0f, past = std::fabs(std::remainder(around + PI - g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(t.oid)].m_rotate[1], 2.0f * PI));
    const bool  placed = dist > TOO_NEAR && std::fabs(dist - ring) < slack && std::fabs(shift) < 0.35f;
    if (placed && past > 0.4f)                      /* she has gone round it: it turns with her */
    {
        emyStartTurn(PI / 8.0f, out, 0);
        t.step = FACE;
        t.wait = 25;
        return;
    }
    if (placed && t.wait > 0)
        return;
    const bool feint = placed && near && utlRandRange(0, 99) < (int)FEINTS;
    if (placed && !feint && utlRandRange(0, 99) >= (int)SHUFFLES)
    {
        t.step = FACE;                              /* it stays, and maybe threatens her */
        t.wait = 0;
        return;
    }
    if (utlRandRange(0, 99) < 35)
        t.side = -t.side;
    for (int i = 0; i < 10; i++)
    {
        const float aside = near ? std::clamp(shift, -1.4f, 1.4f) + (i % 2 == 0 ? t.side : -t.side) * utlRandRangeF(0.05f, 0.12f + 0.09f * (float)i) : (i % 2 == 0 ? t.side : -t.side) * utlRandRangeF(0.35f, 0.95f);
        const float way = around + (feint ? 0.0f : aside), far = feint && i < 4 ? FEINT_TO : ring + utlRandRangeF(-12.0f, 18.0f) - (float)(i / 4) * (near ? 15.0f : 60.0f);
        float       to[4] = { she[0] + std::sin(way) * far, me[1], she[2] + std::cos(way) * far, 1.0f };
        to[1] = g_gamMan.getFloorY(to);
        if (flat(me, to) < 25.0f || g_gamMan.pickSectaCell(to, 0) == NULL || !emyCanReach(me, to) || !strays::mayGo(me, to))
            continue;
        std::copy_n(to, 4, t.to);
        emyStartMove(15.0f, out, to);
        t.step = WALK;
        t.wait = 75;
        return;
    }
    emyStartTurn(PI / 8.0f, out, 0);                /* no room to go round: it stands and looks at her */
    t.step = FACE;
    t.wait = 40;
}
} // namespace

void enemyGone(const EmyMain *who)
{
    for (Turn &t : s_turns)
        if (t.who == who)
            t = Turn();
    forgetMind(who);
}

bool waits(int slot)
{
    EmyMain *emy = g_emyManager.m_emy[slot];
    Turn    &t = turnOf(slot);
    if (!t.waiting)
    {
        const bool common = emy->GetType() <= 2 && emy->m_emy_out != nullptr, attacks = common && isAttack(emy, emy->m_state) && her() != nullptr && inFight(emy);
        if (common && !t.called && !isAttack(emy, emy->m_state))
            t.holds = false;
        if (t.attacked && !attacks)
            s_lastEnd = gameStep();
        t.attacked = attacks;
        t.turn = attacks ? t.turn + 1 : 0;
        if (t.holds && attacks && emy->m_state == 3 && emy->m_emy_out->m_step == 0 && feel().attack_turns > 0.0f)
            g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(t.oid)].m_motion.m_speed = (emy->m_agl == 0.0f ? 1.0f : emy->m_agl) / 60.0f * HURRIES;
        /* it only steps out of its walk up to her (step 0), never out of a blow */
        if (feel().attack_turns <= 0.0f || !attacks || emy->m_state == 10 || emy->m_notify != 0 || emy->m_decide_sw == 0 || !alive(emy))
            return false;
        float me[4] = {};
        emy->getBasePos(me);
        const bool walks = emy->m_state == 3 && emy->m_emy_out->m_step == 0, apart = flat(me, her()) > 220.0f;      /* a leap or a charge: only while it is still away from her */
        const bool arrives = t.turn == 1 && !t.called && (walks || apart) && !free(slot, false);
        const bool over = (walks || apart) && (t.hit || (t.turn > (int)LONG_TURN && othersWait(slot)));
        if (!arrives && !over)
            return false;
        if (s_log)
            std::fprintf(stderr, "ror15turn %d %x %s\n", gameStep(), t.oid, arrives ? "arrives and has to wait" : t.hit ? "has hit her and steps back" : "gives its turn away");
        s_lastEnd = gameStep();
        t.attacked = false;
        begin(emy, t, -1);
    }
    if (emy->m_state != STROLL || emy->m_notify != 0 || emy->m_decide_sw == 0 || her() == nullptr || feel().attack_turns <= 0.0f)
    {
        end(emy, t, -1, false);
        return false;
    }
    t.frames++;
    const bool near = awake(slot);
    if (near && free(slot, true))
    {
        end(emy, t, t.want, true);
        return false;
    }
    circle(slot, emy, t, near);
    return true;
}

bool mustWait(int slot)
{
    EmyMain *emy = g_emyManager.m_emy[slot];
    if (feel().attack_turns <= 0.0f || emy->GetType() > 2 || emy->m_req == -1 || (emy->m_notify & 3) != 0 || emy->m_emy_out == nullptr || her() == nullptr ||
        emy->m_state <= 2 || emy->m_state == 4 || isAttack(emy, emy->m_state) || !isAttack(emy, emy->m_map->peek(emy->m_req)))
        return false;
    Turn &t = turnOf(slot);
    float me[4] = {};
    emy->getBasePos(me);
    if (t.called || free(slot, false) || flat(me, her()) > IN_FIGHT)        /* from far away it may come nearer */
        return false;
    begin(emy, t, emy->m_req);
    if (s_log)
        std::fprintf(stderr, "ror15turn %d %x has to wait, %d attack\n", gameStep(), t.oid, attackers(slot));
    return true;
}

void letGo(int slot)
{
    EmyMain *emy = g_emyManager.m_emy[slot];
    Turn    &t = turnOf(slot);
    if (t.waiting)
        end(emy, t, -1, false);
}

int huntersAllowed()
{
    return feel().awake_most > 0.0f ? (int)feel().awake_most : 1000;
}

/* Her stagger, small or big, or none: 1 small, 2 she falls, others are holds and scenes. Below 0: she runs on. */
int hurtState(int state, int damage)
{
    if (!onlyCommon() || (state != 1 && state != 2))
        return state;
    u_short full = 0;
    g_gamMan.getPcParam(0x1c, &full);
    const int most = (int)feel().hurt_row;
    s_row = s_rowLeft > 0 ? s_row + 1 : 1;
    s_rowLeft = ROW_ENDS;
    if (state == 2 || (most > 0 && s_row >= most))
    {
        if (s_log)
            std::fprintf(stderr, "ror15row %d she falls after %d\n", gameStep(), s_row);
        s_row = 0;
        return 2;
    }
    if (feel().hurt_run != 0.0f && g_magSystem.m_scene.m_pc.m_state == 3 && damage * 25 < (int)full)
    {
        utlPlaySe(0x1e, 0, 0);
        g_magSystem.startVibration(6);
        return -1;
    }
    return state;
}

/* On the floor: a direction or a button gets her up faster. */
static void getUp(MagLifePC &pc)
{
    static int   s_motion = -1;
    static float s_speed;
    const int    no = pc.m_state == 14 && pc.m_actor != nullptr ? pc.m_actor->getMotionNo() : -1;
    const char  *name = no >= 0 ? pc.m_actor->getMotionName(no) : nullptr;
    if (feel().hurt_row <= 0.0f || name == nullptr || (std::strstr(name, "dmgb_") == nullptr && std::strstr(name, "dmgf_") == nullptr) || std::strstr(name, "_in") != nullptr)
    {
        s_motion = -1;
        return;
    }
    if (no != s_motion)
    {
        s_motion = no;
        s_speed = pc.m_actor->getMotionSpeed();
    }
    const BedPad &pad = g_magSystem.m_pad[0];
    const bool    wants = std::hypot(pad.getLeftX(), pad.getLeftY()) > 0.5f || (pad.m_hold & 0xf0f0) != 0;
    pc.m_actor->setMotionSpeed(s_speed * (wants ? 2.1f : feel().fall_frees != 0.0f ? 1.0f : 1.25f));      /* she can roll away: whoever doesn't gets up as slowly as in 2006 */
}

int safeLeft()
{
    return s_safe;
}

void hurtHer(u_int oid, int damage)
{
    u_short full = 0;
    g_gamMan.getPcParam(0x1c, &full);
    blowHurts(damage, full);
    if (s_log)
        std::fprintf(stderr, "ror15hurt %d by %x, her state %d\n", gameStep(), oid, g_magSystem.m_scene.m_pc.m_state);
    for (int i = 0; i < EMY_MAX; i++)
        if (g_emyManager.m_emy[i] != nullptr && s_turns[i].who == g_emyManager.m_emy[i] && s_turns[i].oid == oid)
            s_turns[i].hit = true;
    if (feel().safe_time <= 0.0f || (!onlyCommon() && !boss::fights()))
        return;
    s_safe = std::max(1, (int)std::lround(feel().safe_time * SECOND));
    s_safeAll = 0;
}

void metHer(u_int oid)
{
    for (int i = 0; i < EMY_MAX; i++)
        if (g_emyManager.m_emy[i] != nullptr && s_turns[i].who == g_emyManager.m_emy[i] && s_turns[i].oid == oid)
            s_turns[i].hit = true;
}

void warns(u_int oid, int sound)
{
    if (s_log)
        std::fprintf(stderr, "ror15warns %d %x sound %d\n", gameStep(), oid, sound);
}

bool safeFrom(u_int oid)
{
    const int state = g_magSystem.m_scene.m_pc.m_state;
    if ((state == 8 || state == 9) && feel().attack_turns > 0.0f && onlyCommon())
        if (const EmyMain *emy = g_emyManager.findEmy(oid); emy != nullptr && emy->m_state2 != 1)
            return false;
    return safeNow("hit");
}

bool safeNow(const char *what)
{
    if (s_safe <= 0)
        return false;
    if (s_log)
        std::fprintf(stderr, "ror15safe %d a %s does nothing, %d left\n", gameStep(), what, s_safe);
    return true;
}

/* From where it is put. awayFrom() asks the model, and that isn't in its place in the first steps of a room. */
static float placedFrom(EmyMain *emy, const float *she)
{
    const ACHRstat *chr = g_gamMan.getAchr(emy->m_oid);
    return chr != nullptr ? std::hypot(chr->m_pos[0] - she[0], chr->m_pos[2] - she[2]) : 1.0e6f;
}

/* Nobody stands right behind a door: straight away from her, or as little to the side as the walls ask for. */
static void setBack(const float *she)
{
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || emy->GetType() > 2 || !alive(emy) || placedFrom(emy, she) >= BEHIND)
            continue;
        const float *was = g_gamMan.getAchr(emy->m_oid)->m_pos;
        const float  way = std::atan2(was[0] - she[0], was[2] - she[2]), near = placedFrom(emy, she);
        const float  from[4] = { she[0], she[1], she[2], 1.0f };
        bool         done = false;
        for (int i = 0; i < 60 && !done; i++)
        {
            const float turn = (float)((i % 15 + 1) / 2) * (i % 2 != 0 ? 0.2f : -0.2f), far = BEHIND + 20.0f + 40.0f * (float)(i / 15);
            float       to[4] = { she[0] + std::sin(way + turn) * far, was[1], she[2] + std::cos(way + turn) * far, 1.0f };
            const GamSecta *cell = g_gamMan.pickSectaCell(to, 0);
            if (cell == nullptr || (cell->m_flags & SCT_CELL_BLOCKED) != 0 || !emyCanReach(from, to) || !strays::on(to) || (strays::on(she) && !strays::way(to, from)))       /* shut for her, or no way back for him: the fight could never end */
                continue;
            to[1] = g_gamMan.getFloorY(to);
            if (std::fabs(to[1] - was[1]) > 60.0f)
                continue;
            g_gamMan.setObjPos(emy->m_oid, to);
            done = true;
        }
        if (s_log)
            std::fprintf(stderr, "ror15behind %d %x stood %.0f cm from the door she came in by%s\n", gameStep(), emy->m_oid, (double)near, done ? ": set back" : ", and there is no room to set it back");
    }
}

/* She comes in through a door, or a scene is over: a moment to look round. In 2006 one could stand behind the door and strike while the picture came up. */
static void arrives(const MagLifePC &pc)
{
    static unsigned s_loads;
    static int      s_room = -1, s_since;
    static bool     s_scene, s_new;
    const int       room = g_gamMan.m_wrdNo;
    const bool      scene = sceneRuns();
    if (s_loads != loads())
    {
        s_loads = loads();
        s_room = -1;
        s_new = s_scene = false;
        s_since = 0;
        return;
    }
    if (pc.m_actor == nullptr)                  /* between two rooms */
        return;
    s_since++;
    static int s_in = 100;                      /* steps in this room: they come one step before they are in their places */
    s_in = s_room >= 0 && room != s_room ? 0 : s_in + 1;
    if (s_in <= 3 && !scene && feel().safe_time > 0.0f && BEHIND > 0.0f && onlyCommon())
        setBack(pc.m_actor->m_trans);
    if (((s_room >= 0 && room != s_room) || (s_scene && !scene)) && s_since > (int)SECOND)
        s_new = true;
    s_room = room;
    s_scene = scene;
    if (!s_new || scene || pc.m_state < 1 || pc.m_state > 6 || gameStep() - controlFrame() > 2)
        return;
    s_new = false;
    float near = 1.0e6f;
    int   count = 0;
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && alive(emy))
        {
            near = std::min(near, placedFrom(emy, pc.m_actor->m_trans));
            count++;
        }
    if (s_log && count > 0)
        std::fprintf(stderr, "ror15arrives %d room %d: %d there, the nearest %.0f cm from her\n", gameStep(), room, count, (double)near);
    if (feel().safe_time <= 0.0f || count == 0 || !onlyCommon())
        return;
    s_safe = std::max(s_safe, (int)std::lround(ARRIVES * SECOND));
    s_safeAll = 0;
}

int grippedFor()
{
    return s_gripped;
}

void fairTick()
{
    static int s_frame = -1;
    if (s_frame == gameStep())
        return;
    s_frame = gameStep();
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    const bool       held = pc.m_state == 8;
    s_gripped = pc.m_mode_hold.m_04 > 0 ? s_gripped + 1 : 0;
    tumble::tick();
    if (const char *does = tumble::does(); does[0] == 'n' || does[0] == 'f')
        getUp(g_magSystem.m_scene.m_pc);
    if (s_rowLeft > 0 && pc.m_state != 14)
        s_rowLeft--;
    if (s_log && s_frame % 30 == 0 && her() != nullptr)
        for (int i = 0; i < EMY_MAX; i++)
            if (EmyMain *emy = g_emyManager.m_emy[i]; emy != nullptr && emy->GetType() <= 2)
            {
                float me[4] = {};
                emy->getBasePos(me);
                std::fprintf(stderr, "ror15fair %d %x state %d %s from her %.0f, she %d safe %d\n", s_frame, emy->m_oid, emy->m_state,
                             turnOf(i).waiting ? "waits" : isAttack(emy, emy->m_state) ? "attacks" : "-", flat(me, her()), pc.m_state, s_safe);
            }
    if (s_held && !held && feel().safe_time > 0.0f && onlyCommon())         /* loose again: the same moment */
    {
        s_safe = std::max(1, (int)std::lround(feel().safe_time * SECOND));
        s_safeAll = 0;
    }
    s_held = held;
    arrives(pc);
    roams::step();
    if (s_safe <= 0)
        return;
    if (pc.m_state == 10 || (pc.m_state != 14 && ++s_safeAll > LONGEST))                          /* she strikes: back in the fight */
        s_safe = 0;
    else if (pc.m_state >= 1 && pc.m_state <= 6)
        s_safe--;
}

/* For tests: those that fight her or wait for their turn. How many, the furthest of them, the widest gap between two of them as she sees it (degrees; 360 for one), and
 * the one of those that stand and wait that looks past her the most (degrees). */
Ring ringNow()
{
    Ring               ring;
    std::vector<float> ways;
    const float       *she = her();
    for (int i = 0; i < EMY_MAX && she != nullptr; i++)
    {
        EmyMain *emy = g_emyManager.m_emy[i];
        if (emy == nullptr || emy->GetType() > 2 || emy->m_emy_out == nullptr || !alive(emy) || !(turnOf(i).waiting || isAttack(emy, emy->m_state)))
            continue;
        float me[4] = {};
        emy->getBasePos(me);
        const float way = std::atan2(me[0] - she[0], me[2] - she[2]);
        ways.push_back(way);
        ring.count++;
        ring.strike += !turnOf(i).waiting && inFight(emy);
        ring.far = std::max(ring.far, flat(me, she));
        const float *turn = g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(emy->m_oid)].m_rotate;
        if (turnOf(i).waiting && (turnOf(i).step == STAND || turnOf(i).step == THREAT))
            ring.past = std::max(ring.past, std::fabs(std::remainder(way + PI - turn[1], 2.0f * PI)) * 180.0f / PI);
    }
    std::sort(ways.begin(), ways.end());
    for (std::size_t i = 0; i < ways.size(); i++)
        ring.gap = std::max(ring.gap, (i + 1 < ways.size() ? ways[i + 1] : ways[0] + 2.0f * PI) - ways[i]);
    ring.gap *= 180.0f / PI;
    return ring;
}

std::vector<Threat> threats()
{
    std::vector<Threat> all;
    const float        *she = her();
    if (feel().edge_signs == 0.0f || she == nullptr)
        return all;
    for (int i = 0; i < EMY_MAX; i++)
    {
        EmyMain *emy = g_emyManager.m_emy[i];
        if (emy == nullptr || emy->GetType() > 2 || emy->m_emy_out == nullptr || turnOf(i).waiting || !isAttack(emy, emy->m_state) || !alive(emy))
            continue;
        float me[4] = {};
        emy->getBasePos(me);
        const float reach = emy->m_state == 10 ? 900.0f : 420.0f, dist = flat(me, she);     /* a throw comes from further away */
        if (dist < reach)
            all.push_back({ { me[0], me[1] - 90.0f, me[2] }, std::clamp(1.2f - dist / reach, 0.0f, 1.0f), emy->m_oid });
    }
    return all;
}

void nextWeapon(MagLifePC *pc, BedPad *pad)
{
    if (feel().weapon_button == 0.0f || !(pad->m_trig & 0x100) || pc->m_state < 1 || pc->m_state > 6)
        return;
    if (leftOther(pc))                      /* she is asked what to leave: something else then */
        return;
    constexpr int  NOTHING = 0xa00, SLOTS = 12;
    GamItemHave   *bag = g_gamMan.getItemHavePtr();
    const int      now = g_gamMan.m_equipItem, from = now == NOTHING ? SLOTS - 1 : g_gamMan.getEquipSlot();
    for (int i = 1; i <= SLOTS; i++)
    {
        const GamItemSlot &slot = bag->m_begin[(std::max(from, 0) + i) % SLOTS];
        int                kind = 0;
        if (slot.m_id == NOTHING || slot.m_id == now)
            continue;
        g_gamMan.m_sysData.getField(slot.m_id, 0x27, &kind);
        if (kind < 3 || kind > 9)
            continue;
        const int item = slot.m_id;
        g_gamMan.equipItem((short)item);
        controls::did(controls::WEAPON_DOES);
        pc->playSe(1);
        std::string name = costName(item);
        name[0] = (char)std::toupper((unsigned char)name[0]);
        costSay(name + (costWear(item) < 0.8f ? ", badly worn" : costWear(item) < 1.0f ? ", worn" : ""));
        return;
    }
}
} // namespace ror15
