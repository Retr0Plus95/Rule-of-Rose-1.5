/* Hoffman, the first boss: chapter 3, room 36. The plan is in design/hits-and-bosses.md, the reasons in design/making-of/hoffman.md.
 *
 * In 2006 he picked one of four attacks by chance, some of them faster than anybody can answer. Here he fights in four parts:
 *   1  the duel     rows of one and of two blows, as the sums on the blackboard; each warns for more than half a second
 *   2  he changes   one, two, a pause and a big one; he comes at once when she heals
 *   3  the hunt     dark. He limps and looks for her; one blow throws her down
 *   4  the rage     he screams, runs after her until he is worn out, and only then she can end it
 * All moves are his own of 2006, played at another pace. The leap and the grab are the game's own code (HfmOutRide), chosen here.
 * His life stops at the end of each part, so no weapon skips one.
 */
#include "ror15/boss.h"
#include "ror15/balance.h"

#include "dog/dogactor.h"
#include "emy/emy_hfm.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/maglifebwn.h"
#include "mag/maglifebwnctrl.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/fights.h"
#include "ror15/hits.h"
#include "ror15/ror15.h"
#include "ror15/scan.h"
#include "ror15/blows.h"
#include "task/tsk_enemy.h"
#include "snd/sndman.h"
#include "task/tsk_scene.h"
#include "utl/utlrand.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

namespace ror15::boss
{
namespace
{
int  s_shownType = -1;                          /* of this kind of enemy; -1: the first one */
int  s_shown = -1;                              /* the move that is looked at */
bool s_begins;

const bool s_log = std::getenv("ROR15_LOG") != nullptr;

/* His moves of 2006 */
enum Move { STANDS = 1, STEPS = 3, RUNS_ = 7, LOOKS_ = 12, BITTEN = 13, REELS = 18, SLAP = 20, QUICK = 21, LONG = 22, BREAK = 48, GASPS = 49, SWEEP = 52 };

struct Blow
{
    int         motion;
    float       from, to, whole;                /* where in the move the hand comes through: measured, not the numbers of 2006 (they leave out the blending in) */
    float       draws, strikes;                 /* its pace until then, and from there on */
    float       reach, near;                    /* he steps in as far as this and no nearer, or the pointer passes behind her */
    int         word;                           /* the game's own number for it: how she falls */
    float       costs;                          /* of her whole life */
    const char *name;
    int         voice;                          /* how he sounds while he draws back */
};
/* His sounds, by the game's own numbers (EmyMain::getSE). He has 37 voices and the fights of 2006 use a third of them. The growl is deep, lasts
 * 0.8 seconds, is loud from its first moment, and means one thing: the big blow comes. She learns it in the light, and needs it in the dark. */
enum Sound { VOICE = 0x13, GROWL = 0x2d, SHOUT = 0x2e, HIT = 0x10, HURT = 0x12, REELING = 0x37, SWISH = 0x38, CLOTH = 0x14 };
enum When : unsigned { DARK = 1, SEARCHES = 2, FINDS = 4, LOSES = 8, MISSED = 16, STRUCK = 32, RAGES_ = 64, RUNS_AFTER = 128 };
struct Line
{
    int         sound;
    float       lasts;                          /* seconds */
    const char *words;
    unsigned    when;
};
struct Pause
{
    unsigned when;
    int      steps, chance;
};
#define RAGES RAGES_
#define RUNS RUNS_AFTER
#define LINE(sound, lasts, words, when) { sound, lasts, words, when },
#define PAUSE(when, steps, chance)
constexpr Line LINES[] = {
#include "ror15/hofsays.def"
};
#define LINE(sound, lasts, words, when)
#define PAUSE(when, steps, chance) { when, steps, chance },
constexpr Pause PAUSES[] = {
#include "ror15/hofsays.def"
};
#undef RAGES
#undef RUNS
constexpr int  SCREAM = 0x25;
constexpr int  PANTS = 0x20;                    /* six seconds of it: he is worn out */
constexpr Blow SLAPS = { SLAP, 11.0f, 14.5f, 28.0f, 0.62f, 1.0f, 90.0f, 82.0f, 0x12, 0.16f, "slap", VOICE };           /* 20 steps of warning */
constexpr Blow QUICKS = { QUICK, 5.0f, 8.0f, 21.0f, 0.32f, 1.0f, 85.0f, 74.0f, 0x12, 0.14f, "quick slap", VOICE };     /* 18 */
constexpr Blow LONGS = { LONG, 72.0f, 77.0f, 119.0f, 1.7f, 1.0f, 105.0f, 80.0f, 0x28, 0.28f, "long slap", GROWL };     /* 45: he taps the pointer in his hand */
/* The game's "counter": down to one side (7 to 10), and back up to the other (19 to 21). One dodge can't answer both, so only the first counts;
 * the way back is his opening. */
constexpr Blow SWEEPS = { SWEEP, 7.0f, 11.0f, 60.0f, 0.34f, 1.0f, 120.0f, 85.0f, 0x28, 0.24f, "sweep", GROWL };        /* 21 */
constexpr Blow HEAVY = { SWEEP, 7.0f, 11.0f, 60.0f, 0.29f, 1.0f, 120.0f, 85.0f, 0x28, 0.45f, "heavy blow", GROWL };    /* 26 */
constexpr Blow RAGES = { SLAP, 11.0f, 14.5f, 28.0f, 0.78f, 1.1f, 95.0f, 82.0f, 0x28, 0.26f, "blow in rage", SHOUT };   /* 16 */

constexpr float FLOORS[5] = { 0.0f, 0.65f, 0.35f, 0.12f, 0.0f };        /* where his life stops in each part */
constexpr float COMMITS = 0.6f;                 /* of the draw-back: from here his direction is fixed */
constexpr float TURNS = 0.07f;                  /* a step, while he draws back */
constexpr float WIDE = 4.0f;                    /* cm around his hand and the pointer: closer than that looks like a hit */
constexpr float NEAR = 118.0f;                  /* cm: he begins a row */
constexpr int   SECOND = 30;

float flat(const float *a, const float *b)
{
    return std::hypot(a[0] - b[0], a[2] - b[2]);
}

const float *her()
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    return she != nullptr ? she->m_trans : nullptr;
}

class Fight final : public EmyOut
{
public:
    enum Do { COMES, STRIKES, RESTS, WAITS, GRABS, FALLS, CHANGES, SEEKS, LOOKS, HUNTS, RUNS, CRASHES, WORN };

    explicit Fight(EmyMain *emy) : EmyOut(emy->GetOid(), g_gamMan.getAchr(emy->GetOid()), emy) {}

    void Init() override {}
    int  Exec() override { return -1; }
    void Term() override { termCommon(); }

    void step();
    bool takes(int damage);
    void parried();
    bool isDown() const
    {
        return m_doing == FALLS && !m_finished;
    }
    void loses();                               /* his balance: he goes down */
    int  hurts(int damage) const { return m_costs > 0.0f ? (int)std::lround(m_costs * herFull()) : damage; }
    Sign sign() const;
    float light() const { return m_light; }
    void from(int part);

private:
    DogActor &actor() { return g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(m_oid)]; }
    static float herFull()
    {
        u_short full = 0;
        g_gamMan.getPcParam(0x1c, &full);
        return (float)full;
    }
    static int herLife()
    {
        u_short life = 0;
        g_gamMan.getPcParam(0x1b, &life);
        return life;
    }
    int life() const
    {
        u_short v = 0;
        g_gamMan.getObjParam(m_oid, 0x1b, &v);
        return v;
    }
    int full() const
    {
        u_short v = 0;
        g_gamMan.getObjParam(m_oid, 0x1c, &v);
        return std::max<int>(v, 1);
    }
    float offHer()
    {
        const float *at = actor().m_trans, *she = her();
        return std::remainder(std::atan2(she[0] - at[0], she[2] - at[2]) - actor().getRotY(), 6.2831853f);
    }
    float away() { return flat(actor().m_trans, her()); }

    void begin(Do what, const char *why = "");
    void halt() { m_emy->m_move->stop(); m_emy->m_turn->m_active = 0; }
    void pace(float times) { actor().setMotionSpeed(m_agl * times / 60.0f); }
    void play(int motion, float times, bool again = false)
    {
        m_played = motion;
        setMotionSpeed(m_agl * times / 60.0f, motion, again ? 0x100 : 0);
    }
    void walk(float times, bool runs, float range, const float *to = nullptr);
    void goes(float times, bool runs, float range, const float *to, int every);
    void ownFeet(float times, const float *to);
    void warns(int sound, const char *what);
    void says(unsigned when);
    void hushes();
    bool opening() const;
    void turnToHer(float most)
    {
        g_gamMan.setObjDir(m_oid, std::remainder(actor().getRotY() + std::clamp(offHer(), -most, most), 6.2831853f));
    }
    void strike(const Blow &blow);
    bool striking();
    void hit(const Blow &blow, bool touches);
    void row();
    void nextOfRow();
    void grab(int phase);
    void change();
    bool notices();
    void goesAway();
    bool charges();
    void brown(bool bites);
    void limp();

    int    m_part = 1, m_doing = COMES, m_cnt = 0, m_wait = 0, m_played = -1;
    float  m_agl = 1.0f, m_light = 1.0f, m_lightTo = 1.0f;
    const Blow *m_blow = nullptr;
    const Blow *m_row[4] = {};
    int    m_pause[4] = {};                     /* steps before each of the row */
    int    m_count = 0, m_which = 0, m_rows = 0, m_sinceGrab = 0;
    int    m_says = -1, m_speaks = 0, m_quiet = 0;          /* the sound of the line he is saying, the steps it still lasts, and until the next one */
    const Line *m_line = nullptr;
    float  m_at = 0.0f;                         /* how far the blow is, in steps of the move */
    float  m_gap = 0.0f;
    bool   m_heard = false, m_tested = false, m_rideBegan = false, m_begun = false, m_worn = false;
    bool   m_finished = false;                  /* down, and the finishing blow has come */
    float  m_costs = 0.0f, m_balance = 0.0f, m_breath = 1.0f;
    int    m_struckAt = -99, m_struckCombo = -1, m_inARow = 0, m_calm = 0, m_life = -1;
    float  m_spot[4] = {};
    int    m_looks = 0;                         /* so often in a row he has looked in vain */
    int    m_lost = 0, m_rush = 0, m_since = 0;
    int    m_blind = 0, m_ran = 0, m_around = 0;         /* steps: he can't find her; straight on; round what is in the way */
    int    m_stuck = 0, m_own = 0, m_rages = 0;         /* steps on the spot; steps on his own feet; blows in rage since he last stumbled */
    float  m_was[3] = {}, m_side = 1.0f;
};

const char *const DOES[] = { "comes", "strikes", "rests", "waits", "grabs", "falls", "changes", "seeks", "looks", "hunts", "runs", "runs into something", "is worn out" };

std::unique_ptr<Fight> s_fight;
EmyMain               *s_who;

void Fight::begin(Do what, const char *why)
{
    if (s_log)
        std::fprintf(stderr, "ror15boss %d part %d %s > %s %s from her %.0f balance %.2f breath %.2f life %d\n", g_magSystem.m_frame, m_part, DOES[m_doing], DOES[what], why,
                     (double)away(), (double)m_balance, (double)m_breath, life());
    m_doing = what;
    m_cnt = 0;
}

void Fight::walk(float times, bool runs, float range, const float *to)
{
    const float was = m_emy->m_agl;
    m_emy->m_agl = m_agl * times;
    selectTarget(100);
    if (to != nullptr)
        emyStartMove(range, this, to);
    else
        emyStartChase(range, this, m_target);
    m_emy->m_move->m_nearRange = runs ? 99999.0f : 0.0f;
    m_emy->m_agl = was;
}

/* He is on his way. The game's way-finding ends at the edge of a field he may walk on, and there he turned on the spot for as long as she
 * stood where she was. And half a turn takes 36 steps, limping 50: begun anew every second it never ended. That was the hunt that stood still.
 * So a turn is never cut off, and when he gets nowhere he goes on his own feet for a while. */
void Fight::goes(float times, bool runs, float range, const float *to, int every)
{
    const float *me = actor().m_trans;
    if (m_cnt == 1)
        m_stuck = m_own = 0;
    m_stuck = flat(me, m_was) < 0.5f ? m_stuck + 1 : 0;
    std::copy_n(me, 3, m_was);
    if (m_own > 0)
    {
        ownFeet(times, to != nullptr ? to : her());
        if (--m_own == 0)
            walk(times, runs, range, to);
        return;
    }
    if (m_stuck > (m_part == 3 ? 70 : 50))
    {
        if (s_log)
            std::fprintf(stderr, "ror15boss %d gets nowhere at %.0f %.0f, she at %.0f %.0f: on his own feet\n", g_magSystem.m_frame, (double)me[0], (double)me[2], (double)her()[0],
                         (double)her()[2]);
        halt();
        play(runs ? RUNS_ : STEPS, times, true);
        m_own = 45;
        m_stuck = 0;
        return;
    }
    const bool turns = m_emy->m_move->m_step == 2;
    if (m_cnt == 1 || m_move_done == 2 || (m_cnt % every == 0 && !turns))
        walk(times, runs, range, to);
}

/* Straight there, or along what is in the way. */
void Fight::ownFeet(float times, const float *to)
{
    static constexpr float ASIDE[] = { 0.0f, 0.5f, -0.5f, 1.0f, -1.0f, 1.6f, -1.6f };
    const float           *me = actor().m_trans;
    if (flat(me, to) < 40.0f)
        return;
    const float way = std::atan2(to[0] - me[0], to[2] - me[2]);
    for (const float aside : ASIDE)
    {
        const float a = way + aside * m_side, ahead[4] = { me[0] + std::sin(a) * 30.0f, me[1], me[2] + std::cos(a) * 30.0f, 1.0f };
        if (emyCanReach(me, ahead) == 0 || wallBetween(me, ahead))
            continue;
        const float off = std::remainder(a - actor().getRotY(), 6.2831853f), go = 3.7f * times;
        if (aside < 0.0f)
            m_side = -m_side;                   /* and on along this side */
        g_gamMan.setObjDir(m_oid, std::remainder(actor().getRotY() + std::clamp(off, -0.14f, 0.14f), 6.2831853f));
        if (std::fabs(off) < 0.7f)
        {
            const float next[4] = { me[0] + std::sin(a) * go, me[1], me[2] + std::cos(a) * go, 1.0f };
            g_gamMan.setObjPos(m_oid, next);
        }
        return;
    }
}

/* ---- blows ---- */

/* A big blow is heard before it is seen. */
void Fight::warns(int sound, const char *what)
{
    const int heard = playSE(sound);
    if (s_log)
        std::fprintf(stderr, "ror15warn %d %s, sound %x plays as %d\n", g_magSystem.m_frame, what, (unsigned)sound, heard);
    debug::tell(std::string("Hoffman warns: ") + what);
}

/* One line for this moment, not the one from before, and never two at once. */
void Fight::says(unsigned when)
{
    if (feel().boss_talks == 0.0f || (m_quiet > 0 && when != FINDS && when != RAGES_))
        return;
    const Pause *pause = std::find_if(std::begin(PAUSES), std::end(PAUSES), [&](const Pause &p) { return p.when == when; });
    if (pause == std::end(PAUSES) || utlRandRange(1, 100) > pause->chance)
        return;
    const Line *fit[std::size(LINES)];
    int         n = 0;
    for (const Line &line : LINES)
        if ((line.when & when) != 0 && (&line != m_line || when == FINDS || when == RAGES_))
            fit[n++] = &line;
    if (n == 0)
        return;
    hushes();
    m_line = fit[utlRandRange(0, n - 1)];
    m_says = playSE(m_line->sound);
    m_speaks = (int)(m_line->lasts * 30.0f);
    m_quiet = m_speaks + pause->steps + utlRandRange(0, pause->steps / 2);
    if (s_log)
        std::fprintf(stderr, "ror15says %d \"%s\", sound %x plays as %d, from her %.0f\n", g_magSystem.m_frame, m_line->words, (unsigned)m_line->sound, m_says, (double)away());
    debug::tell(std::string("Hoffman: \"") + m_line->words + "\"");
}

void Fight::hushes()
{
    if (m_says >= 0 && m_speaks > 0)            /* over already: another sound may have its number by now */
        g_sndMan.stopSe(m_says);
    m_says = -1;
    m_speaks = 0;
}

/* When a blow of hers is worth all of it: after his, until he has himself in hand again. */
bool Fight::opening() const
{
    return m_doing == RESTS || (m_doing == STRIKES && m_at > m_blow->to && (m_which >= m_count || blows::counters()));
}

void Fight::strike(const Blow &blow)
{
    halt();
    m_blow = &blow;
    m_at = 0.0f;
    m_since = 0;
    m_tested = false;
    m_gap = 1e9f;
    m_costs = blow.costs;
    if (m_which <= 1 && &blow != &SWEEPS)
        m_inARow = 0;
    play(blow.motion, blow.draws);
    hushes();
    if (blow.voice == VOICE)
        playSE(VOICE);
    else
        warns(blow.voice, blow.name);
    if (m_doing != STRIKES)
        begin(STRIKES, blow.name);
}

/* One step of the blow. false: it is over. */
bool Fight::striking()
{
    const Blow &b = *m_blow;
    const float was = m_at;
    m_at = std::max(m_at, actor().getMotionFrame());
    if (m_at < b.from * COMMITS)
        turnToHer(TURNS);
    if (m_at < b.from && std::fabs(offHer()) < 0.5f)            /* a step into the blow: who stands still is hit */
        hits::nearer(m_oid, 3.5f, b.near);
    if (was < b.from && m_at >= b.from)
    {
        pace(b.strikes);
        playSE(SWISH);
    }
    const bool touches = hits::on() ? hits::bossBlow(m_oid, WIDE) != 0                /* once a step: asked twice, his hand stands still */
                                    : m_at >= b.from && emyChkHitReach(b.reach, m_oid, 1, m_target) != 0;
    if (m_at >= b.from - 1.0f && m_at <= b.to + b.strikes && !m_tested)
        hit(b, touches);
    if (s_log && was <= b.to + b.strikes && m_at > b.to + b.strikes)
        std::fprintf(stderr, "ror15boss %d the %s %s, %.0f cm between them, from her %.0f, off %.2f, she %d\n", g_magSystem.m_frame, b.name, m_tested ? "touched her" : "missed",
                     (double)m_gap, (double)away(), (double)offHer(), g_magSystem.getPCStateClass());
    return m_at < b.whole - 1.0f && ++m_since < 200 && !(m_at > b.from && g_gamMan.isAchrMotionEnd(m_oid) != 0);
}

void Fight::hit(const Blow &b, bool touches)
{
    m_gap = std::min(m_gap, hits::clawGap());
    if (s_log)
        std::fprintf(stderr, "ror15boss %d %s at %.1f: %.0f cm, from her %.0f, off %.2f%s\n", g_magSystem.m_frame, b.name, (double)m_at, (double)hits::clawGap(), (double)away(),
                     (double)offHer(), touches ? " TOUCH" : "");
    if (!touches && hits::on())
        hits::goesPast(m_oid, false);
    if (!touches || g_magSystem.getPCStateClass() == 9)
        return;
    m_tested = true;
    playSE(HIT);
    scnChrRequest(0xb, m_oid, 0, 0, b.word, m_target, 0);
}

/* Which blows come next. The sums on the blackboard in this room come to 12, 5, 22 and 21: in part 1 he strikes once, twice, the long one for
 * the five, then twice, twice, twice and once. Who reads the board knows what comes. */
void Fight::row()
{
    m_which = 0;
    m_sinceGrab++;
    std::fill(std::begin(m_pause), std::end(m_pause), 0);
    if (m_inARow >= 3 && m_part == 2)           /* she struck and struck: this sends her back */
    {
        m_row[0] = &SWEEPS;
        m_count = 1;
        m_inARow = 0;
    }
    else if (m_part == 1)
    {
        static constexpr int BOARD[] = { 1, 2, 5, 2, 2, 2, 1 };
        const int            many = BOARD[m_rows % 7];
        m_count = many == 5 ? 1 : many;
        m_row[0] = many == 5 ? &LONGS : utlRandRange(0, 1) != 0 ? &SLAPS : &QUICKS;
        m_row[1] = m_row[0] == &SLAPS ? &QUICKS : &SLAPS;
        m_rows++;
    }
    else if (m_part == 2)
    {
        switch (m_rows++ % 4)
        {
        case 0:
            m_row[0] = &SLAPS;
            m_count = 1;
            break;
        case 1:
            m_row[0] = &QUICKS;
            m_row[1] = &SLAPS;
            m_count = 2;
            break;
        case 2:                                 /* the new one: two, a breath, and the big one */
            m_row[0] = &QUICKS;
            m_row[1] = &SLAPS;
            m_row[2] = &SWEEPS;
            m_pause[2] = 34;                    /* she can dodge twice and then has to wait 45 steps: a third blow sooner than that could not be avoided */
            m_count = 3;
            break;
        default:                                /* he holds it back, so she can't count */
            m_row[0] = &SLAPS;
            m_pause[0] = utlRandRange(8, 26);
            m_count = 1;
            break;
        }
    }
    else
    {
        m_row[0] = m_part == 3 ? &HEAVY : &RAGES;
        m_count = 1;
    }
    nextOfRow();
}

void Fight::nextOfRow()
{
    if (m_pause[m_which] > 0)
    {
        halt();
        m_wait = m_pause[m_which];
        m_pause[m_which] = 0;
        play(STANDS, 1.0f, true);
        begin(WAITS, "holds it back");
        return;
    }
    strike(*m_row[m_which++]);
}

/* The leap onto her back (2) and the grab (3): the game's own. */
void Fight::grab(int phase)
{
    halt();
    HfmOutRide *ride = static_cast<HfmOutRide *>(m_emy->m_out[6]);
    ride->selectTarget(100);
    ride->m_chase_cnt = ride->m_cnt = ride->m_step = 0;
    ride->m_phase = phase;
    emyStartChase(115.0f, ride, ride->m_target);
    m_emy->m_emy_out = ride;
    m_rideBegan = false;
    m_sinceGrab = 0;
    m_costs = 0.0f;
    begin(GRABS, phase == 2 ? "leap" : "grab");
    warns(CLOTH, phase == 2 ? "leap" : "grab");
}

/* ---- from one part to the next ---- */

void Fight::change()
{
    halt();
    m_part++;
    m_balance = 0.0f;
    m_inARow = m_rows = 0;
    m_sinceGrab = 0;
    m_costs = 0.0f;
    if (m_part == 2)
        play(REELS, 0.8f);
    else if (m_part == 3)
    {
        play(BITTEN, 1.0f, true);
        playSE(HURT);
        brown(true);
    }
    else
    {
        play(BREAK, 1.6f);
        if (feel().boss_talks == 0.0f)
            playSE(SCREAM);
        says(RAGES_);
        m_breath = 1.0f;
    }
    note(m_part == 2 ? "he changes" : m_part == 3 ? "the light goes, he hunts" : "he screams");
    begin(CHANGES, m_part == 2 ? "he changes" : m_part == 3 ? "the hunt" : "the rage");
}

void Fight::from(int part)
{
    const u_short life = (u_short)std::lround((part == 1 ? 1.0f : FLOORS[part - 1]) * (float)full());
    g_gamMan.setObjParam(m_oid, 0x1b, &life);
    m_emy->m_emy_out = this;
    m_worn = false;
    m_light = m_lightTo = 1.0f;
    m_part = part - 1;
    if (part > 1)
        change();
    else
    {
        m_part = 1;
        m_balance = 0.0f;
        begin(COMES, "from the start");
    }
}

/* ---- the hunt ---- */

/* Does he see or hear her? Looking at him gives her away. */
bool Fight::notices()
{
    const float *me = actor().m_trans, *she = her();
    const float  gap = away(), turned = std::fabs(std::remainder(std::atan2(me[0] - she[0], me[2] - she[2]) - g_magSystem.m_scene.m_pc.m_actor->getRotY(), 6.2831853f));
    const float  sees = turned < 0.7f ? 420.0f : 230.0f;
    float        at[3];
    bool         hers = false;
    const float  loud = loudest(me, at, &hers);
    if (loud > 0.0f && (!hers || m_blind == 0) && flat(at, m_spot) > 60.0f)
    {
        std::copy_n(at, 3, m_spot);             /* he goes and looks there: so a thing she throws leads him away */
        m_heard = true;
        if (!hers)
            m_blind = std::max(m_blind, 3 * SECOND);
    }
    if (m_blind > 0)
        return false;
    return (!wallBetween(me, she) && gap < sees && std::fabs(offHer()) < 0.9f) || (hers && loud > 0.0f && gap < 90.0f);
}

/* He has struck and lost her: away from her, so she can get up and hide. */
void Fight::goesAway()
{
    const float *me = actor().m_trans, *she = her();
    const float  from = std::atan2(me[0] - she[0], me[2] - she[2]);
    std::copy_n(me, 3, m_spot);
    for (int i = 0; i < 40; i++)
    {
        const float a = from + utlRandRangeF(-1.4f, 1.4f), d = utlRandRangeF(180.0f, 420.0f);
        float       to[4] = { me[0] + std::sin(a) * d, me[1], me[2] + std::cos(a) * d, 1.0f };
        if (g_gamMan.pickSectaCell(to, 0) == nullptr || emyCanReach(me, to) == 0)
            continue;
        std::copy_n(to, 3, m_spot);
        break;
    }
    m_blind = 5 * SECOND;
    m_looks = 0;
}

/* In his rage he runs straight on and turns badly. false: something is in the way. */
bool Fight::charges()
{
    const float turn = 0.035f + 0.03f * (1.0f - m_breath), go = (8.0f + 3.0f * m_breath) * std::min(1.0f, 0.4f + 0.05f * (float)m_ran);
    turnToHer(turn);
    const float *me = actor().m_trans, rot = actor().getRotY();
    const float  to[4] = { me[0] + std::sin(rot) * go, me[1], me[2] + std::cos(rot) * go, 1.0f };
    const float  ahead[4] = { me[0] + std::sin(rot) * 35.0f, me[1], me[2] + std::cos(rot) * 35.0f, 1.0f };
    if (emyCanReach(me, ahead) == 0 || wallBetween(me, ahead))
        return false;
    g_gamMan.setObjPos(m_oid, to);
    m_ran++;
    return true;
}

/* Brown goes for his leg, by himself: it is why he limps from then on. */
void Fight::brown(bool bites)
{
    MagLifeBwnCtrl &brown = g_magSystem.m_scene.m_bwn_ctrl;
    if (g_gamMan.m_dogPtr == NULL || brown.m_bwn == NULL || brown.m_bwn->getHealthStatus() >= 3)
        return;
    brown.requestState(bites ? 11 : 0, 0, 0);
}

/* One leg drags: every second step is slow. */
void Fight::limp()
{
    const float phase = std::fmod(actor().getMotionTimeRatio(), 1.0f);
    pace((phase < 0.5f ? 0.95f : 0.45f) * (m_doing == HUNTS ? 1.25f : 1.0f));
}

/* ---- one step ---- */

void Fight::step()
{
    if (!m_begun)
    {
        m_begun = true;
        m_agl = m_emy->m_agl == 0.0f ? 1.0f : m_emy->m_agl;
        m_emy->m_emy_out->Term();
        m_emy->m_emy_out = this;
        selectTarget(100);
        play(STANDS, 1.0f, true);               /* the scene has just ended: a moment to look at him */
        m_wait = 50;
        begin(RESTS, "the fight begins");
    }
    m_emy->m_notify = 0;
    m_emy->m_req = -1;
    m_cnt++;
    m_quiet--;
    m_speaks--;
    m_light += std::clamp(m_lightTo - m_light, -0.04f, 0.02f);
    if (m_doing != FALLS)
    {
        m_calm++;
        m_balance = std::max(0.0f, m_balance - (feel().balance != 0.0f ? balance::bossBack(m_calm) : m_calm > SECOND * 3 / 2 ? 0.004f : 0.0f));
    }
    if (feel().balance != 0.0f)
        balance::shows(m_oid, m_part <= 2 && m_doing != FALLS ? m_balance : 0.0f, m_calm);
    const int hers = herLife();
    if (m_life >= 0 && hers > m_life && m_part == 2 && m_doing != STRIKES && m_doing != GRABS && m_doing != FALLS)
    {
        note("he comes because she heals");
        m_rush = SECOND * 3;
        begin(COMES, "she heals");
    }
    if (m_part == 4 && m_doing != CHANGES && m_doing != WORN)
        m_breath = std::max(0.0f, m_breath - (m_worn ? 1.0f / (6.0f * SECOND) : 1.0f / (10.0f * SECOND)));
    m_life = hers;
    m_rush = std::max(0, m_rush - 1);
    m_blind = std::max(0, m_blind - 1);
    const bool ended = g_gamMan.isAchrMotionEnd(m_oid) != 0;

    switch (m_doing)
    {
    case COMES:
        goes(m_rush > 0 ? 1.35f : m_part == 2 ? 1.1f : 0.95f, m_rush > 0, 10.0f, nullptr, 2 * SECOND);
        if (away() < NEAR && std::fabs(offHer()) < 0.9f)
        {
            if (m_sinceGrab >= (m_part == 1 ? 3 : 2) && utlRandRange(0, 99) < 45)
                grab(3);
            else
                row();
        }
        else if (m_cnt > SECOND && m_sinceGrab >= 2 && away() > 170.0f && away() < 300.0f && utlRandRange(0, 99) < 2)
            grab(2);
        break;
    case WAITS:
        turnToHer(0.05f);
        if (m_cnt >= m_wait)
            nextOfRow();
        break;
    case STRIKES:
        if (m_which < m_count && m_at > m_blow->to + 5.0f && m_pause[m_which] == 0)
        {
            nextOfRow();
            break;
        }
        if (striking())
            break;
        if (m_which < m_count)
        {
            nextOfRow();
            break;
        }
        play(STANDS, 1.0f, true);
        /* a dodge takes her 115 cm away, and the way back and a blow take her about 30 steps: a shorter opening is none */
        if (m_part == 4 && ++m_rages % 2 == 0)       /* two dodges in a row she can do, at the third she trips: so he stumbles over his own swing */
        {
            play(GASPS, 1.4f, true);
            m_wait = 42;
            begin(RESTS, "out of step");
            break;
        }
        m_wait = m_part == 3 ? 40 : m_part == 4 ? 4 : (m_blow == &LONGS || m_blow == &SWEEPS ? 50 : 34 + 6 * m_count) - (m_part == 2 ? 6 : 0);
        begin(RESTS);
        if (m_part <= 2)
            says(m_tested ? STRUCK : MISSED);
        break;
    case RESTS:                                 /* the opening; in part 1 he stands there like somebody who lectures */
        if (m_cnt < m_wait)
            break;
        if (m_part == 3)
        {
            goesAway();
            begin(SEEKS, "he lost her");
            says(LOSES);
        }
        else
            begin(m_part == 4 ? RUNS : COMES);
        break;
    case GRABS:
    {
        HfmOutRide *ride = static_cast<HfmOutRide *>(m_emy->m_out[6]);
        const int   result = ride->Exec();
        m_rideBegan = m_rideBegan || ride->m_step > 0;
        if (m_emy->m_state2 == 0)
            g_gamMan.resetObj(m_oid, 0x400);
        if (result == 8 || (m_rideBegan && ride->m_step == 0) || (!m_rideBegan && m_cnt > 4 * SECOND))
        {
            ride->Term();
            m_emy->m_emy_out = this;
            begin(COMES, "after the grab");
        }
        break;
    }
    case FALLS:
        if (m_played == REELS && ended)
            play(GASPS, 0.8f, true);
        if (m_cnt < 3 * SECOND)
            break;
        m_balance = 0.0f;
        begin(COMES, "he stands again");
        break;
    case CHANGES:
        if (m_part == 3)                        /* flickers, then it is dark */
            m_lightTo = m_cnt < 45 ? ((m_cnt / 4) % 3 == 0 ? 0.35f : 1.0f) : 0.3f;
        else if (m_part == 4)
            m_lightTo = 0.75f;
        if (m_part == 3 && m_cnt == 95)
            says(DARK);
        if (m_part == 3 && m_cnt == 60)         /* he shakes Brown off */
        {
            play(BITTEN + 1, 1.0f);
            playSE(HURT);
            brown(false);
        }
        if (m_part == 3 ? m_cnt < 100 : !ended && m_cnt < 6 * SECOND)
            break;
        std::copy_n(her(), 3, m_spot);
        if (m_part == 3)
            goesAway();
        begin(m_part == 2 ? COMES : m_part == 3 ? SEEKS : RUNS);
        break;

    /* the hunt */
    case SEEKS:
        if (m_heard)
        {
            note("he heard something");
            m_cnt = 1;
        }
        m_heard = false;
        says(SEARCHES);
        goes(0.8f, false, 30.0f, m_spot, 5 * SECOND);
        limp();
        if (notices())
        {
            if (feel().boss_talks == 0.0f)
                playSE(VOICE);
            note("he has seen her");
            begin(HUNTS);
            says(FINDS);
        }
        else if (m_move_done == 1 || flat(m_spot, actor().m_trans) < 45.0f || m_cnt > 8 * SECOND)
        {
            halt();
            play(LOOKS_, 1.0f);
            begin(LOOKS);
        }
        break;
    case LOOKS:
        says(SEARCHES);
        if (notices())
        {
            if (feel().boss_talks == 0.0f)
                playSE(VOICE);
            note("he has seen her");
            begin(HUNTS);
            says(FINDS);
        }
        else if (m_cnt > 12 && m_heard && flat(m_spot, actor().m_trans) > 80.0f)
        {
            m_heard = false;
            begin(SEEKS, "he heard something");
        }
        else if (ended && m_looks >= 2)         /* who only keeps away from him can't do so for ever */
        {
            m_looks = m_blind = 0;
            playSE(VOICE);
            std::copy_n(her(), 3, m_spot);
            begin(HUNTS, "he hears her breathing");
            says(FINDS);
        }
        else if (ended)                         /* somewhere else, closer to her than chance would have it, and closer each time */
        {
            const float *she = her(), far = 420.0f - 110.0f * (float)m_looks++;
            for (int i = 0; i < 24; i++)
            {
                const float a = utlRandRangeF(0.0f, 6.28f), d = utlRandRangeF(100.0f, far);
                float       to[4] = { she[0] + std::sin(a) * d, she[1], she[2] + std::cos(a) * d, 1.0f };
                if (g_gamMan.pickSectaCell(to, 0) != nullptr && emyCanReach(actor().m_trans, to) != 0)
                {
                    std::copy_n(to, 3, m_spot);
                    break;
                }
            }
            begin(SEEKS, "he goes on looking");
        }
        break;
    case HUNTS:
        goes(1.0f, false, 10.0f, nullptr, SECOND);
        limp();
        m_lost = !wallBetween(actor().m_trans, her()) && away() < 500.0f ? 0 : m_lost + 1;
        if (away() < NEAR && std::fabs(offHer()) < 0.8f)
            row();
        else if (m_lost > 2 * SECOND)
        {
            std::copy_n(her(), 3, m_spot);
            begin(SEEKS, "he lost her");
            says(LOSES);
        }
        break;

    /* the rage */
    case RUNS:
        if (m_cnt == 1)
            m_ran = 0;
        if (m_cnt > 5)
            says(RUNS_AFTER);
        if (m_cnt % 25 == 5 && feel().boss_talks == 0.0f)
            playSE(SCREAM);
        if (m_breath <= 0.0f)
        {
            halt();
            m_worn = true;
            play(GASPS, 0.7f, true);
            note("he is worn out");
            hushes();
            m_says = playSE(PANTS);
            m_speaks = 6 * SECOND;
            begin(WORN);
        }
        else if (away() < 125.0f && std::fabs(offHer()) < 0.6f && !wallBetween(actor().m_trans, her()))
            row();
        else if (m_around > 0)                  /* he finds his way round it */
        {
            goes(1.3f, true, 10.0f, nullptr, 15);
            if (--m_around == 0)
                begin(RUNS);
        }
        else
        {
            if (m_cnt == 1)
            {
                halt();
                play(RUNS_, 1.3f, true);
            }
            if (charges())
                break;
            m_around = 2 * SECOND;
            if (m_ran < 14)
            {
                begin(RUNS, "round it");
                break;
            }
            play(REELS, 1.0f, true);
            playSE(REELING);
            makeNoise(actor().m_trans, 900.0f);
            m_breath = std::max(0.0f, m_breath - 0.2f);
            note("he runs into something");
            begin(CRASHES);
        }
        break;
    case CRASHES:
        if (m_cnt > 45)
            begin(RUNS);
        break;
    case WORN:                                  /* he turns away, as if he ran from something */
        if (m_cnt < 25)
            g_gamMan.setObjDir(m_oid, std::remainder(actor().getRotY() + (offHer() > 0.0f ? -0.09f : 0.09f), 6.2831853f));
        if (m_cnt > 5 * SECOND)
        {
            m_breath = 1.0f;
            hushes();
            playSE(VOICE);
            begin(RUNS, "he has his breath back");
        }
        break;
    default:
        break;
    }
}

/* Her blow has landed. false: the game does what it does in 2006, and that is how he dies. */
bool Fight::takes(int damage)
{
    const int  frame = g_magSystem.m_frame, combo = g_magSystem.m_scene.m_pc.m_atk_combo;
    const bool same = frame - m_struckAt < 12 && combo == m_struckCombo;
    m_struckAt = frame;
    m_struckCombo = combo;
    if (same || m_doing == CHANGES || (m_doing == GRABS && m_emy->m_state2 != 0))
        return true;
    m_calm = 0;
    if (m_part == 4)
    {
        if (m_doing != WORN)                    /* he feels nothing now */
            return true;
        hushes();
        play(STANDS, 1.0f);                     /* the game waits for the end of the move he dies with, and that is the one he gasps in, over and over */
        u_short last = 1;
        g_gamMan.setObjParam(m_oid, 0x1b, &last);
        if (s_log)
            std::fprintf(stderr, "ror15boss %d the last blow\n", frame);
        note("he dies");
        return false;
    }
    const bool early = m_doing == STRIKES && m_at < m_blow->from, behind = std::fabs(offHer()) > 1.9f, unseen = m_part == 3 && (m_doing == SEEKS || m_doing == LOOKS);
    /* patience pays: all of it only in his openings. Blows at any other moment glance off his ropes */
    float      times = m_doing == FALLS ? (feel().balance == 0.0f ? 1.5f : 1.0f) : opening() && m_part != 3 ? 1.0f : 0.5f;
    if (unseen)
        times = behind ? 2.7f : 1.5f;
    const int floor = (int)std::lround(FLOORS[m_part] * (float)full()), left = std::max(floor, life() - (int)std::lround((float)damage * times));
    const u_short now = (u_short)std::max(left, 1);
    if (s_log)
        std::fprintf(stderr, "ror15boss %d takes %.0f of %d%s%s%s\n", frame, (double)((float)damage * times), life(), early ? " while he draws back" : "", behind ? " from behind" : "",
                     m_doing == FALLS ? " while he is down" : "");
    g_gamMan.setObjParam(m_oid, 0x1b, &now);
    if (m_doing != FALLS && ++m_inARow >= 3 && m_doing == RESTS)            /* greed: he comes back sooner */
        m_wait = std::min(m_wait, m_cnt + 6);
    if (left <= floor)
    {
        if (m_doing == GRABS)
        {
            m_emy->m_out[6]->Term();
            m_emy->m_emy_out = this;
        }
        change();
        return true;
    }
    if (m_doing == FALLS)
        m_finished = true;
    else if (m_part <= 2)
    {
        m_calm = 0;
        m_balance += std::max({ blows::weight() * 0.6f, early ? 0.34f : opening() ? 0.12f : 0.05f, balance::bossLoses() });
    }
    if (m_balance >= 1.0f)
        loses();
    else if (unseen)
    {
        playSE(VOICE);
        begin(HUNTS, "she struck him");
    }
    return true;
}

void Fight::loses()
{
    halt();
    m_balance = 1.0f;
    hushes();
    play(REELS, 1.0f);
    playSE(REELING);
    m_finished = false;
    note("he loses his balance");
    begin(FALLS);
}

/* Turned aside: the rest of his row is off, he staggers, and that is an opening like any other. Four in a row bring him down. */
void Fight::parried()
{
    if (m_doing != STRIKES)
        return;
    m_balance += m_part <= 2 ? 0.27f : 0.0f;
    if (m_balance >= 1.0f)
    {
        loses();
        return;
    }
    halt();
    m_which = m_count;
    m_wait = 46;
    play(GASPS, 1.4f, true);
    playSE(REELING);
    begin(RESTS, "turned aside");
}

Sign Fight::sign() const
{
    Sign s = { m_part, DOES[m_doing], m_balance, m_breath, m_cnt };
    if (m_doing == STRIKES && m_blow != nullptr)
    {
        s.comes = m_at < m_blow->to ? std::max(1, (int)std::ceil((m_blow->from - m_at) / (m_blow->draws * m_agl))) : 0;
        s.lasts = m_which >= m_count;
        s.since = m_since;
    }
    else if (m_doing == RESTS)
        s.left = m_wait - m_cnt;
    else if (m_doing == FALLS)
        s.left = 3 * SECOND - m_cnt;
    else if (m_doing == WORN)
        s.left = 5 * SECOND - m_cnt;
    else if (m_doing == GRABS)
        s.comes = 1;
    return s;
}

bool his(EmyMain *emy)
{
    return emy != nullptr && emy->GetType() == 6 && g_gamMan.m_chapter == 3 && g_gamMan.m_wrdNo == 36;
}
} // namespace

bool runs(EmyMain *emy)
{
    if (feel().hoffman == 0.0f || !his(emy) || her() == nullptr || emy->m_emy_out == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr ||
        g_gamMan.getActorNo(emy->GetOid()) < 0)
        return false;
    if (s_who != emy)
    {
        s_fight = std::make_unique<Fight>(emy);
        s_who = emy;
    }
    if ((emy->m_notify & 2) != 0 || emy->m_state == 7)          /* he is dead: the rest belongs to the story */
        return false;
    if (g_magSystem.getPCStateClass() == 9 && g_magSystem.m_scene.m_pc.getPcParam1b() == 0)
        return false;
    s_fight->step();
    return true;
}

void gone(EmyMain *emy)
{
    if (emy != s_who)
        return;
    s_who = nullptr;
    s_fight.reset();
}

static Fight *of(unsigned oid)
{
    return s_who != nullptr && s_fight != nullptr && s_who->GetOid() == oid ? s_fight.get() : nullptr;
}

bool takes(unsigned oid, int damage)
{
    Fight *fight = of(oid);
    return fight != nullptr && fight->takes(damage);
}

bool ours(unsigned oid)
{
    return of(oid) != nullptr;
}

bool isDown(unsigned oid)
{
    const Fight *fight = of(oid);
    return fight != nullptr && fight->isDown();
}

bool parried(unsigned oid)
{
    Fight *fight = of(oid);
    if (fight != nullptr)
        fight->parried();
    return fight != nullptr;
}

int hurts(unsigned oid, int damage)
{
    const Fight *fight = of(oid);
    return fight != nullptr ? fight->hurts(damage) : damage;
}

bool avoids()
{
    return s_who != nullptr && (dodged("grab") || safeNow("grab"));
}

bool fights()
{
    return s_who != nullptr && s_who->m_state != 7;
}

float light()
{
    return s_fight != nullptr ? s_fight->light() : 1.0f;
}

Sign sign()
{
    return fights() ? s_fight->sign() : Sign{};
}

bool from(int part)
{
    if (!fights() || part < 1 || part > 4)
        return false;
    s_fight->from(part);
    return true;
}

bool show(int motion, int type)
{
    s_shown = motion;
    s_shownType = type;
    s_begins = motion >= 0;
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && emy->m_emy_out != nullptr && (type < 0 || emy->GetType() == type))
            return true;
    return false;
}

bool shows(EmyMain *emy)
{
    if (s_shown < 0 || emy->m_emy_out == nullptr)
        return false;
    if (s_begins && (s_shownType < 0 || emy->GetType() == s_shownType))
    {
        s_begins = false;
        emy->m_emy_out->termCommon();
        emy->m_emy_out->setMotion(s_shown, 0);
        scan::begins(emy, s_shown);
    }
    else
        scan::step(emy);
    return true;
}
} // namespace ror15::boss
