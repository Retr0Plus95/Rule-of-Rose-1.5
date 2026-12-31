/* Nobody sees a bar. Who loses his balance shows it: he sways, he breathes hard, then he goes down, and one blow ends it. So waiting,
 * blocking and hitting at the right moment all lead to the same end, and hurrying doesn't. */
#include "ror15/balance.h"
#include "ror15/tuned.h"
#include "ror15/controls.h"
#include "ror15/blows.h"
#include "ror15/boss.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/fights.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "lib/unassigned.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "task/tsk_enemy.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <map>

namespace ror15::balance
{
namespace
{
struct Holds
{
    int         type;
    const char *name;
    float       holds;
};
struct Breaks
{
    int         item;
    const char *name;
    float       much;
};
#define BREAKS(item, name, much)
#define PART(name, number, text)
#define BALANCE(type, name, holds) { type, name, holds },
constexpr Holds HOLDS[] = {
#include "ror15/balance.def"
};
#undef BALANCE
#undef BREAKS
#define BALANCE(type, name, holds)
#define BREAKS(item, name, much) { item, name, much },
constexpr Breaks WEAPONS[] = {
#include "ror15/balance.def"
};
#undef BREAKS
#undef PART
#define BREAKS(item, name, much)
#define PART(name, number, text) TUNED float name = number;
#include "ror15/balance.def"
#undef BALANCE
#undef BREAKS
#undef PART

enum Does { FIRM, SINKS, KNEELS, RISES };
constexpr int SIT_IN = 22, SIT_WAIT = 23, SIT_OUT = 24;         /* the same three moves for imp, pig and goat: down on the floor, there, up again */
constexpr int HAND = 0, STROLL = 8, BREATHES = 0xc, CRIES = 8, GROANS = 0x1f;        /* never the sound that comes before a blow */
struct Stand
{
    const EmyMain *who = nullptr;
    float          lost = 0.0f;                 /* 0: he stands firm, 1: he goes down */
    int            calm = 0, does = FIRM, steps = 0;
    bool           finished = false;
};
std::map<unsigned, Stand> s_all;
int                       s_finishAt = -100;
const bool                s_log = std::getenv("ROR15_LOG") != nullptr;

DogActor *actorOf(unsigned oid)
{
    const int no = g_gamMan.getAchr(oid) != nullptr ? g_gamMan.getActorNo(oid) : -1;
    return no < 0 ? nullptr : &g_magSystem.m_scene.m_actors[no];
}

float holds(EmyMain *emy)
{
    for (const Holds &h : HOLDS)
        if (emy != nullptr && emy->GetType() == h.type)
            return h.holds;
    return 0.0f;
}

void loses(unsigned oid, float much, const char *why)
{
    EmyMain    *emy = g_emyManager.findEmy(oid);
    const float most = holds(emy);
    if (feel().balance == 0.0f || most <= 0.0f)
        return;
    Stand &m = s_all[oid];
    if (m.who != emy)
    {
        m = Stand();
        m.who = emy;
    }
    if (m.does != FIRM)
        return;
    m.lost = std::min(1.0f, m.lost + much / most);
    m.calm = 0;
    if (s_log)
        std::fprintf(stderr, "ror15balance %d %x %s: %.2f\n", gameStep(), oid, why, (double)m.lost);
}

bool ended(DogActor *actor)
{
    return actor == nullptr || !actor->isModeSet() || actor->getMotionTimeRatio() >= 0.97f;
}

void leans(DogActor *actor, float how)
{
    if (actor == nullptr || actor->m_rotate[2] == how)
        return;
    actor->m_rotate[2] = how;
    actor->m_dirty = 1;
}
} // namespace

void comes(unsigned oid)
{
    s_all.erase(oid);
}

/* Struck dead while he sat there he got up first, stood, and only then lay down dead: the story heard of it four seconds after the blow. And one who swayed swayed on, and breathed, dead on the floor. */
void dies(unsigned oid)
{
    if (s_all.erase(oid) != 0)
        leans(actorOf(oid), 0.0f);
}

bool reels(int slot)
{
    EmyMain   *emy = g_emyManager.m_emy[slot];
    const auto it = emy != nullptr && emy->m_emy_out != nullptr ? s_all.find(emy->GetOid()) : s_all.end();
    if (it == s_all.end())
        return false;
    Stand &m = it->second;
    if (m.who != emy || feel().balance == 0.0f)
    {
        s_all.erase(it);
        return false;
    }
    const unsigned oid = emy->GetOid();
    DogActor      *actor = actorOf(oid);
    switch (m.does)
    {
    case FIRM:
        if (++m.calm > (int)CALM)
            m.lost = std::max(0.0f, m.lost - COMES_BACK);
        if (m.lost < 1.0f)
        {
            shows(oid, m.lost, m.calm);
            return false;
        }
        m.does = SINKS;
        m.steps = 0;
        m.finished = false;
        leans(actor, 0.0f);
        emy->m_move->stop();
        emy->m_emy_out->termCommon();
        emy->m_emy_out->setMotion(SIT_IN, 0);
        emyPlaySE(oid, CRIES);
        debug::tell("He has lost his balance and is down");
        return true;
    case SINKS:
    case KNEELS:
        m.steps++;
        if (m.finished || m.steps >= (int)DOWN)
        {
            m.does = RISES;
            m.lost = AFTER;
            m.calm = 0;
            emy->m_emy_out->setMotion(SIT_OUT, 0);
        }
        else if (ended(actor))
        {
            m.does = KNEELS;
            emy->m_emy_out->setMotion(SIT_WAIT, 0);
        }
        return true;
    default:
        if (!ended(actor))
            return true;
        m.does = FIRM;                          /* and he goes on as somebody who has just been let go */
        emy->InactiveTurn();
        emy->m_emy_out->Term();
        emy->m_state = STROLL;
        emy->selectOut();
        emy->m_req = -1;
        return false;
    }
}

bool broken(unsigned oid)
{
    if (feel().balance == 0.0f)
        return false;
    if (boss::isDown(oid))
        return true;
    const auto it = s_all.find(oid);
    if (it == s_all.end() || it->second.who != g_emyManager.findEmy(oid))
        return false;
    const Stand &m = it->second;
    return m.does == FIRM ? m.lost >= 1.0f : m.does != RISES && !m.finished;        /* a heavy blow can throw him down the moment his balance goes: he is open there too */
}

bool near()
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (feel().balance == 0.0f || she == nullptr)
        return false;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        const DogActor *actor = emy != nullptr && broken(emy->GetOid()) ? actorOf(emy->GetOid()) : nullptr;
        if (actor == nullptr)
            continue;
        const float x = actor->m_trans[0] - she->m_trans[0], z = actor->m_trans[2] - she->m_trans[2];
        if (std::hypot(x, z) < 190.0f && std::fabs(std::remainder(std::atan2(x, z) - she->m_rotate[1], 6.2831853f)) < 1.6f)
            return true;
    }
    return false;
}

float weighs()
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    const int  item = pc.m_weapon_type == HAND ? 1 : pc.getEquipItem();
    const auto w = std::find_if(std::begin(WEAPONS), std::end(WEAPONS), [&](const Breaks &b) { return b.item == item || b.item == 0; });
    if (blows::shoves())
        return SHOVED;
    return w->much * (1.0f + CHARGED * blows::charge()) * (blows::counters() ? COUNTER : 1.0f);
}

void shows(unsigned oid, float lost, int calm)
{
    const bool sways = lost >= SWAYS && lost < 1.0f;
    leans(actorOf(oid), sways ? std::sin((float)sinceBegin() * 0.19f) * SWAY * lost : 0.0f);
    const bool boss = boss::ours(oid);
    if (!sways || calm % ((int)BREATH_EVERY * (boss ? 2 : 1)) != 10)
        return;
    const int se = boss ? GROANS : BREATHES, played = emyPlaySE(oid, se);
    if (s_log)
        std::fprintf(stderr, "ror15balance %d %x sways at %.2f, breath %x plays as %d\n", gameStep(), oid, (double)lost, se, played);
}

float bossLoses()
{
    return feel().balance != 0.0f ? weighs() / BOSS_HOLDS : 0.0f;
}

float bossBack(int calm)
{
    return calm > (int)BOSS_CALM ? BOSS_BACK : 0.0f;
}

int struck(unsigned oid, int damage)
{
    if (feel().balance == 0.0f || damage <= 0)
        return damage;
    if (!broken(oid) || blows::shoves())
    {
        loses(oid, weighs(), "her blow");
        return damage;
    }
    s_finishAt = gameStep();
    debug::tell("Jennifer: the finishing blow");
    controls::did(controls::FINISH_DOES);
    if (boss::ours(oid))
        return (int)std::lround((float)damage * BOSS_FINISHES);
    Stand &m = s_all[oid];
    if (m.does == FIRM)                         /* thrown down: he gets up from that in his own way */
        m.lost = AFTER;
    else
        m.finished = true;
    u_short full = 0;
    g_gamMan.getObjParam(oid, 0x1c, &full);
    const int does = std::max((int)std::lround((float)damage * FINISHES), (int)std::lround((float)full * FINISHES_MIN));
    if (s_log)
        std::fprintf(stderr, "ror15balance %d %x finished: %d\n", gameStep(), oid, does);
    return does;
}

void thrown(unsigned oid, float much)
{
    loses(oid, much, "against something");
}

void aside(unsigned oid)
{
    loses(oid, ASIDE, "turned aside");
}

void blocked(unsigned oid)
{
    loses(oid, BLOCKED, "held off");
}

float now(unsigned oid)
{
    const auto it = s_all.find(oid);
    return it == s_all.end() || it->second.who != g_emyManager.findEmy(oid) ? 0.0f : it->second.does == FIRM ? it->second.lost : 1.0f;
}

int finishStands()
{
    const int since = gameStep() - s_finishAt;
    return since >= 0 && since <= 1 ? (int)FINISH_STANDS : 0;
}
} // namespace ror15::balance
