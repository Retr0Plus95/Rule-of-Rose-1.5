/* Sneaking: imps, pigs and goats that have to notice her first.
 *
 * In 2006 an enemy on guard sees all the way round and through walls. Here each one has a mood on top of its own behaviour:
 *
 *   CALM       it strolls around its place, stands a while, strolls on
 *   CURIOUS    it heard or half saw something: it turns, goes to look, looks around, gives up
 *   HUNTING    it has noticed her: its own 2006 behaviour has it again, with all its attacks
 *   SEARCHING  it lost her: to where it last knew her, then a few places near there, then calm
 *
 * alert, 0..1, is how sure it is. Seeing her fills it, faster from near; a noise fills it up to "curious" only, and says where.
 * feel().stealth 0 is the 2006 game: nothing here is asked. */
#include "ror15/balance.h"
#include "ror15/tuned.h"
#include "ror15/fights.h"
#include "ror15/reacts.h"
#include "ror15/ror15.h"
#include "ror15/feel.h"
#include "ror15/blows.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magscenecmd.h"
#include "mag/magsystem.h"
#include "task/tsk_enemy.h"
#include "utl/utlrand.h"

#include <algorithm>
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
TUNED float FRONT = PI / 3.0f, CORNER = PI * 0.56f;     /* to each side: sees well, sees something move near */
TUNED float CURIOUS_AT = 0.35f, GOES_AT = 0.5f, CALM_AT = 0.1f;
constexpr int   STROLL = 8, LOSES_HER = 4 * 30, SEARCHES = 14 * 30, GIVES_UP = 9 * 30;

struct Mind
{
    const EmyMain *who = nullptr;
    u_int          oid = 0;
    Mood           mood = CALM;
    float          alert = 0.0f, spot[4] = {}, heard = 0.0f;
    int            frames = 0, step = 0, wait = 0;  /* in this mood; what it does now, and how long already */
    int            unsensed = 0, own = 0;           /* frames without a sign of her; the state it goes back to */
    bool           ours = false, seen = false;
};
Mind s_minds[EMY_MAX];

struct Noise
{
    float at[4], reach;
    bool  her;
};
Noise s_noises[8];              /* this frame's */
int   s_noiseCount, s_noiseFrame = -1;
Noise s_next[4];                /* made since then by a thing she threw */
int   s_nextCount;

bool  s_hold;                   /* for tests: none of them does anything yet */
bool  s_guards;                 /* for tests: they stand where they are */

const bool s_log = std::getenv("ROR15_LOG") != nullptr;
const char *const NAMES[] = { "calm", "curious", "hunting", "searching" };

float flat(const float *a, const float *b)
{
    return std::hypot(a[0] - b[0], a[2] - b[2]);
}

/* What she, Brown and thrown things can be heard from, in cm without a wall between. */
void listen()
{
    static float s_was[2], s_reach;
    if (s_noiseFrame == gameStep())
        return;
    const bool next = s_noiseFrame == gameStep() - 1;
    s_noiseFrame = gameStep();
    s_noiseCount = 0;
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (pc.m_actor == nullptr)
        return;
    const float *at = pc.m_actor->m_trans;
    const float  speed = next ? std::hypot(at[0] - s_was[0], at[2] - s_was[1]) * SECOND : 0.0f;    /* cm a second */
    s_was[0] = at[0];
    s_was[1] = at[2];
    /* she creeps at 100 to 150, runs at 220 to 270 and sprints at 280 to 420 */
    float reach = speed < 20.0f || speed > 1500.0f ? 0.0f : speed < 160.0f ? speed * 0.35f : 56.0f + (speed - 160.0f) * 2.6f;
    if (g_magSystem.getPCStateClass() == 2)         /* a swing */
        reach = std::max(reach, 350.0f);
    if (pc.m_stamina <= 300)                        /* out of breath: she pants */
        reach = std::max(reach, 260.0f);
    s_reach = std::max(reach, s_reach * 0.8f);      /* a step is a beat, not one frame */
    if (s_reach > 10.0f)
        s_noises[s_noiseCount++] = { { at[0], at[1], at[2], 1.0f }, s_reach, true };
    if (g_gamMan.m_dogPtr != NULL && magBwnIsBarkPhase3())
    {
        Noise &bark = s_noises[s_noiseCount++];
        g_gamMan.getObjPos(g_gamMan.m_dogPtr->m_oid, bark.at);
        bark.reach = 700.0f;
        bark.her = false;
    }
    for (int i = 0; i < s_nextCount; i++)
        s_noises[s_noiseCount++] = s_next[i];
    s_nextCount = 0;
}

void turnTo(Mind &m, Mood mood)
{
    if (s_log)
        std::fprintf(stderr, "ror15mood %d %x %s > %s alert %.2f\n", gameStep(), m.oid, NAMES[m.mood], NAMES[mood], m.alert);
    m.mood = mood;
    m.frames = m.step = m.wait = 0;
}

/* Its own behaviour rests and the stroll has it, or the other way round. */
void take(EmyMain *emy, Mind &m)
{
    if (!m.ours)
    {
        letGo((int)(&m - s_minds));
        m.own = emy->m_state;
    }
    emy->m_emy_out->Term();
    emy->m_state = STROLL;
    emy->selectOut();
    m.ours = true;
}

void giveBack(EmyMain *emy, Mind &m)
{
    if (!m.ours)
        return;
    emy->m_emy_out->Term();
    emy->m_state = m.own;
    emy->selectOut();
    emy->m_req = -1;
    m.ours = false;
}

void sense(EmyMain *emy, Mind &m)
{
    const float *her = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    float        me[4] = {};
    emy->getBasePos(me);
    const float dist = flat(me, her), range = feel().enemy_sight;
    float       angle = std::atan2(her[0] - me[0], her[2] - me[2]) - g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(m.oid)].getRotY();
    angle = std::fabs(std::remainder(angle, 2.0f * PI));

    const float near = std::clamp(1.0f - dist / range, 0.0f, 1.0f);
    float       rate = angle < FRONT ? 0.4f + 2.6f * near * near : angle < CORNER && dist < range * 0.4f ? 0.5f : 0.0f;
    if (m.mood == HUNTING && dist < 250.0f)
        rate = std::max(rate, 1.0f);                /* so near it doesn't lose her behind its back */
    m.seen = dist < range && rate > 0.0f && !wallBetween(me, her);
    m.heard = 0.0f;
    if (m.seen)
    {
        m.alert += rate / SECOND * (m.mood == SEARCHING ? 2.0f : 1.0f);
        std::copy_n(her, 3, m.spot);
    }
    for (int i = 0; i < s_noiseCount; i++)
    {
        const Noise &noise = s_noises[i];
        const float  way = flat(me, noise.at), reach = noise.reach * feel().enemy_hearing;
        if (way >= reach || (way >= reach * 0.5f && wallBetween(me, noise.at)))
            continue;
        const float loud = 1.0f - way / reach;
        if (loud <= m.heard)
            continue;
        m.heard = loud;
        m.alert = std::max(m.alert, std::min(0.9f, CURIOUS_AT + 0.05f + 0.55f * loud));
        if (!m.seen)
            std::copy_n(noise.at, 3, m.spot);
        if (noise.her && way < 90.0f && g_magSystem.getPCStateClass() != 2)     /* running up to it; a swing may still land */
            m.alert = 1.0f;
    }
    if (dist < 55.0f)
        m.alert = 1.0f;                             /* she walked into it */
    m.alert = std::min(m.alert, 1.0f);
    m.unsensed = m.seen || m.heard > 0.0f ? 0 : m.unsensed + 1;
}

/* To m.spot, or as near as the way goes. */
void goTo(EmyMain *emy, const float *spot)
{
    float me[4] = {}, to[4] = { spot[0], spot[1], spot[2], 1.0f };
    emy->getBasePos(me);
    to[1] = g_gamMan.getFloorY(me);
    for (int i = 0; i < 5 && !emyCanReach(me, to); i++)     /* behind something: a bit nearer to where it stands */
    {
        to[0] += (me[0] - to[0]) * 0.25f;
        to[2] += (me[2] - to[2]) * 0.25f;
    }
    emyStartMove(40.0f, emy->m_emy_out, to);
}

enum Step { TURN, TURNING, GO, GOING, LOOK, LOOKING };

/* Around its home: somewhere, a while there, somewhere else. The game's own stroll needs a wide room to get anywhere. */
void stroll(EmyMain *emy, Mind &m)
{
    EmyOut *out = emy->m_emy_out;
    if (++m.wait < 0 || s_guards)
        return;
    if (m.step == GOING)
    {
        if (out->m_move_done == 0 && m.wait < GIVES_UP)
            return;
        emy->m_move->stop();
        out->setBaseMotion();
        m.step = LOOKING;
        m.wait = -utlRandRange(40, 150);
        return;
    }
    float home[4] = {}, me[4] = {}, to[4] = {};
    emy->m_param->getParam(0x59, home);
    emy->getBasePos(me);
    for (int i = 0; i < 12; i++)
    {
        to[0] = home[0] + (float)utlRandRange(-600, 600);
        to[1] = g_gamMan.getFloorY(me);
        to[2] = home[2] + (float)utlRandRange(-600, 600);
        if (flat(me, to) < 200.0f || !emyCanReach(me, to))
            continue;
        emyStartMove(20.0f, out, to);
        m.step = GOING;
        m.wait = 0;
        return;
    }
    m.wait = -60;                                   /* nowhere to go just now */
}

/* One frame of being curious or searching; true when it is done with it. */
bool investigate(EmyMain *emy, Mind &m)
{
    EmyOut *out = emy->m_emy_out;
    m.wait++;
    switch (m.step)
    {
    case TURN:
        emy->m_move->stop();
        if (m.mood == SEARCHING)
        {
            m.step = GO;
            break;
        }
        emyStartTurn(PI / 8.0f, out, 0);
        m.step = TURNING;
        m.wait = 0;
        break;
    case TURNING:
        if (out->m_turn_done == 0 && m.wait < 45)
            break;
        if (out->m_turn_done != 0 && m.wait < 1000)
        {
            emy->InactiveTurn();
            out->setBaseMotion();
            m.wait = 1000;                          /* stands and stares for a moment */
        }
        if (m.wait > 1000 + 24 || m.wait < 1000)
            m.step = m.alert >= GOES_AT ? GO : LOOK;
        break;
    case GO:
        goTo(emy, m.spot);
        m.step = GOING;
        m.wait = 0;
        break;
    case GOING:
        if (out->m_move_done == 0 && m.wait < GIVES_UP)
            break;
        emy->m_move->stop();
        m.step = LOOK;
        break;
    case LOOK:
        emy->InactiveTurn();
        out->setBaseMotion();
        m.step = LOOKING;
        m.wait = 0;
        break;
    case LOOKING:
        if (m.wait < (m.mood == SEARCHING ? 40 : 75))
            break;
        if (m.mood == CURIOUS || m.frames > SEARCHES)
            return true;
        m.spot[0] += (float)utlRandRange(-300, 300);        /* a place near there */
        m.spot[2] += (float)utlRandRange(-300, 300);
        m.step = GO;
        break;
    }
    return false;
}

int hunters()
{
    int count = 0;
    for (int i = 0; i < EMY_MAX; i++)
        count += s_minds[i].who != nullptr && g_emyManager.m_emy[i] == s_minds[i].who && s_minds[i].mood == HUNTING && g_emyManager.testEmyHittable(s_minds[i].oid);
    return count;
}

Mind *mindOf(u_int oid)
{
    for (Mind &m : s_minds)
        if (m.who != nullptr && m.oid == oid && g_emyManager.m_emy[&m - s_minds] == m.who)
            return &m;
    return nullptr;
}
} // namespace

void forgetMind(const EmyMain *who)
{
    for (Mind &m : s_minds)
        if (m.who == who)
            m = Mind();
}

bool enemiesHeld()
{
    return s_hold;
}

void holdEnemies(bool on)
{
    s_hold = on;
}

bool thinks(int slot)
{
    if (s_hold)
        return true;
    EmyMain *emy = g_emyManager.m_emy[slot];
    Mind    &m = s_minds[slot];
    if (m.who != emy || m.oid != emy->m_oid)
    {
        m = Mind();
        m.who = emy;
        m.oid = emy->m_oid;
    }
    const int state = m.ours ? m.own : emy->m_state;
    /* appearing, dying, crawling in parts, winning: its own business */
    const bool can = feel().stealth != 0.0f && emy->GetType() <= 2 && emy->m_emy_out != nullptr && state > 2 && state != 4 && state != 6 &&
                     state != 12 && emy->m_decide_sw != 0 && g_magSystem.m_scene.m_pc.m_actor != nullptr;
    if (!can)
    {
        giveBack(emy, m);
        return false;
    }
    listen();
    m.frames++;
    if (m.mood != CALM || m.ours == false || m.frames > 15)      /* one that has just come isn't in its place yet */
        sense(emy, m);
    if (m.mood == CALM && m.frames <= 15)
        m.alert = 0.0f;
    if ((emy->m_notify & 3) != 0)                   /* hit */
        m.alert = 1.0f;

    if (m.mood != HUNTING && m.alert >= 1.0f && (emy->m_notify & 3) == 0 && hunters() >= huntersAllowed())
        m.alert = 0.95f;                            /* enough of them are after her: it stays curious */
    if (m.mood != HUNTING && m.alert >= 1.0f)
    {
        turnTo(m, HUNTING);
        giveBack(emy, m);
        return false;
    }
    switch (m.mood)
    {
    case HUNTING:
        if (m.unsensed < LOSES_HER || emy->m_notify != 0)
        {
            m.alert = 1.0f;
            return false;
        }
        turnTo(m, SEARCHING);
        m.alert = 0.7f;
        take(emy, m);
        break;
    case CALM:
        if (!m.ours)
            take(emy, m);
        m.alert = std::max(0.0f, m.alert - (m.unsensed > 0 ? 0.12f / SECOND : 0.0f));
        if (m.alert >= CURIOUS_AT)
            turnTo(m, CURIOUS);
        break;
    case CURIOUS:
    case SEARCHING:
        break;
    }
    if (m.mood == CALM)
    {
        stroll(emy, m);
        return true;
    }
    static float s_going[EMY_MAX][2];               /* a new sign from another place: there instead */
    if (m.unsensed == 0 && m.step >= GOING && m.alert >= GOES_AT && std::hypot(m.spot[0] - s_going[slot][0], m.spot[2] - s_going[slot][1]) > 150.0f)
        m.step = GO;
    if (m.step == GO)
    {
        s_going[slot][0] = m.spot[0];
        s_going[slot][1] = m.spot[2];
    }
    if (m.step >= LOOK && m.unsensed > 0)
        m.alert = std::max(m.mood == SEARCHING ? 0.4f : 0.0f, m.alert - 0.12f / SECOND);
    if (investigate(emy, m) && m.unsensed > 0)
    {
        turnTo(m, CALM);
        m.alert = std::min(m.alert, CURIOUS_AT - 0.1f);
        take(emy, m);                               /* the stroll from its beginning */
    }
    return true;
}

bool notices(const EmyMain *emy, bool original)
{
    if (feel().stealth == 0.0f)
        return original;
    const Mind *m = mindOf(emy->m_oid);
    return m != nullptr && m->mood == HUNTING ? true : original;
}

int struck(u_int oid, int damage)
{
    damage = (int)std::lround((float)handDamage(oid, blows::does(oid, damage)) * costWear(g_gamMan.m_equipItem));
    const Mind *m = mindOf(oid);
    const bool  unseen = feel().stealth != 0.0f && m != nullptr && m->mood != HUNTING && m->ours;
    const int   does = balance::struck(oid, unseen ? (int)std::lround((float)damage * feel().back_strike) : damage);
    if (s_log)
    {
        u_short left = 0;
        g_gamMan.getObjParam(oid, 0x1b, &left);
        MagLifePC &pc = g_magSystem.m_scene.m_pc;
        std::fprintf(stderr, "ror15strike %d %x %s damage %d of %d left, item %x weapon %d combo %d height %d%s\n", gameStep(), oid,
                     unseen ? "unseen" : "seen", does, left, (unsigned)pc.getEquipItem(), pc.m_weapon_type, pc.m_atk_combo, pc.m_atk_height, g_emyManager.testEmyHittable(oid) ? "" : " on the floor");
    }
    u_short life = 0, full = 0;
    g_gamMan.getObjParam(oid, 0x1b, &life);
    g_gamMan.getObjParam(oid, 0x1c, &full);
    blowLands(does, life, full);
    reacts::struck(oid);
    return does;
}

void standGuard(bool on)
{
    s_guards = on;
}

void makeNoise(const float *at, float reach)
{
    if (s_nextCount < (int)std::size(s_next))
        s_next[s_nextCount++] = { { at[0], at[1], at[2], 1.0f }, reach, false };
}

float loudest(const float *me, float *at, bool *hers, float hears, float wall)
{
    if (hears < 0.0f)
        hears = feel().enemy_hearing;
    listen();
    float best = 0.0f;
    for (int i = 0; i < s_noiseCount; i++)
    {
        const Noise &noise = s_noises[i];
        const float  way = std::hypot(noise.at[0] - me[0], noise.at[2] - me[2]) * (wallBetween(me, noise.at) ? wall : 1.0f), reach = noise.reach * hears;
        const float  loud = reach > 0.0f ? 1.0f - way / reach : 0.0f;
        if (loud <= best)
            continue;
        best = loud;
        *hers = noise.her;
        std::copy_n(noise.at, 3, at);
    }
    return best;
}

std::vector<EnemySign> enemySigns()
{
    std::vector<EnemySign> signs;
    if (feel().stealth == 0.0f)
        return signs;
    for (int i = 0; i < EMY_MAX; i++)
    {
        const Mind &m = s_minds[i];
        if (m.who == nullptr || g_emyManager.m_emy[i] != m.who || !g_emyManager.testEmyHittable(m.oid) || (m.mood == CALM && m.alert < 0.03f))
            continue;
        EnemySign sign = { {}, m.mood, m.alert, m.oid, m.seen, m.heard };
        emyGetNodePos(g_gamMan.getActorNo(m.oid), "Bip01 Head", sign.head);
        signs.push_back(sign);
    }
    return signs;
}

/* Who the scripts bring in, and by which rules it goes from one state to the next: "state: sign>state ...". */
void logSpawn(int type, int kind, const _tagEnemyParam *prm, const _tagEnemyTransition *moves, const float *at, int group)
{
    if (!s_log || prm == nullptr || moves == nullptr || moves->table() == nullptr)
        return;
    std::string rules;
    for (int s = 0; s < moves->m_states; s++)
    {
        std::string row;
        for (int i = 0; i < moves->m_inputs; i++)
            if (moves->table()[s * moves->m_inputs + i] != 0)
                row += " " + std::to_string(i) + ">" + std::to_string((int)moves->table()[s * moves->m_inputs + i]);
        if (!row.empty())
            rules += " [" + std::to_string(s) + ":" + row + "]";
    }
    std::string on;
    for (int i = 0; i < 23; i++)
        if (prm->m_attr0[i] != 0)
            on += " " + std::to_string(i);
    std::fprintf(stderr, "ror15spawn %d %d type %d kind %x group %d start %d sees %.0f 5b %.2f 5c %d 5a %d 68 %d 69 %d 6a %d item %x flag800 %d attr%s at %.0f %.0f rules %dx%d%s\n",
                 g_gamMan.m_chapter, g_gamMan.m_wrdNo, type, (unsigned)(u_short)kind, group, prm->m_start_state, prm->m_p5f, prm->m_p5b, prm->m_p5c,
                 prm->m_p5a, prm->m_p68, prm->m_p69, prm->m_p6a, prm->m_item_kind, prm->m_flag800, on.c_str(), at != nullptr ? at[0] : 0.0f,
                 at != nullptr ? at[2] : 0.0f, moves->m_states, moves->m_inputs, rules.c_str());
}

void logMinds()
{
    if (!s_log || feel().stealth == 0.0f || gameStep() % 15 != 0)
        return;
    for (int i = 0; i < EMY_MAX; i++)
    {
        const Mind &m = s_minds[i];
        if (m.who == nullptr || g_emyManager.m_emy[i] != m.who)
            continue;
        float me[4] = {};
        g_emyManager.m_emy[i]->getBasePos(me);
        std::fprintf(stderr, "ror15mind %d %x %s alert %.2f step %d seen %d heard %.2f at %.0f %.0f state %d her %.0f\n", gameStep(), m.oid,
                     NAMES[m.mood], m.alert, m.step, m.seen, m.heard, me[0], me[2], g_emyManager.m_emy[i]->m_state,
                     g_magSystem.m_scene.m_pc.m_actor != nullptr ? flat(me, g_magSystem.m_scene.m_pc.m_actor->m_trans) : -1.0f);
    }
}
} // namespace ror15
