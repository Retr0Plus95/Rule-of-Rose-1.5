/* Her bare hands (brawl.h). A place in the row has one timing, one reach and one strength, and several looks. The motion under it all is her
 * stance. A blow of her hands has the body of one of the blows of 2006 (poses.h), played in our own beat, and
 * begins wherever the last one has left her. */
#include "ror15/brawl.h"
#include "ror15/blows.h"
#include "ror15/debug.h"
#include "ror15/eyes.h"
#include "ror15/feel.h"
#include "ror15/fights.h"
#include "ror15/figure.h"
#include "ror15/fists.h"
#include "ror15/hits.h"
#include "ror15/moves.h"
#include "ror15/panic.h"
#include "ror15/poses.h"
#include "ror15/ror15.h"
#include "ror15/strays.h"
#include "ror15/tuned.h"

#include "dog/dogactor.h"
#include "dog/dogcamera.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "utl/utlgame.h"
#include "utl/utlrand.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace ror15::brawl
{
namespace
{
using namespace bones;
using namespace figure;

enum Row { OPENS, GOES_ON, ENDS, KICK, STOMP, PLACES };
enum With { FIST, OPEN, ELBOW, FISTS, KNEE, FOOT };
enum Moment { DRAW, OUT, PAST, MOMENTS };
enum How { PLAIN, GUARDS, FOLDS, TREADS, LEG, LEFT };
constexpr int HAND = 0, BLOW = 10, LIES = 4;            /* LIES: the height of the game's own stamp */
const bool    s_log = std::getenv("ROR15_LOG") != nullptr;

struct Beat
{
    int   drawn, out, until, next, over;
    float breath;
};
struct Blow                                     /* one of 2006, and which pictures of it */
{
    const char *motion = "";
    float       drawn = 0, out = 0, past = 0, home = 0, back = 0;
    How         how = PLAIN;
    float       away = 0, ahead = 0;
};
struct Eye
{
    float right, down, ahead, palm, bent, right2, down2, ahead2;
};
struct Look
{
    const char *id = "", *name = "";
    Row   place = OPENS;
    With  with = FIST;
    float small = 1, close = 1, side = 1, wild = 1, often = 1;
    const Blow *body = nullptr;                 /* its lines in the two lists below */
    const Eye  *eye[MOMENTS] = {};
};

#define BEAT(place, drawn, out, until, next, over, breath)
#define LOOK(id, place, name, with, small, close, side, wild, often)
#define BODY(...)
#define EYES(...)
#define PART(name, number, words) TUNED float name = number;
#include "ror15/brawl.def"
#undef PART
#undef BEAT
#undef LOOK
#undef BODY
#undef EYES

constexpr Beat BEATS[PLACES] = {
#define PART(name, number, words)
#define LOOK(id, place, name, with, small, close, side, wild, often)
#define BODY(...)
#define EYES(...)
#define BEAT(place, drawn, out, until, next, over, breath) { drawn, out, until, next, over, breath },
#include "ror15/brawl.def"
#undef BEAT
#undef LOOK
#undef BODY
#undef EYES
};

/* All BODY lines and all EYES lines, one after the other: tools/poses.py changes them in a running game (tuned.h) */
#define BEAT(place, drawn, out, until, next, over, breath)
#define LOOK(id, place, name, with, small, close, side, wild, often)
#define PART(name, number, words)
#define EYES(...)
#define BODY(...) { __VA_ARGS__ },
TUNED Blow BODIES[] = {
#include "ror15/brawl.def"
};
#undef BODY
#undef EYES
#define BODY(...)
#define EYES(moment, ...) { __VA_ARGS__ },
TUNED Eye SIGHTS[] = {
#include "ror15/brawl.def"
};
#undef PART
#undef BEAT
#undef LOOK
#undef BODY
#undef EYES

const std::vector<Look> &looks()
{
    static const std::vector<Look> s_all = [] {
        std::vector<Look> all;
        const Blow       *body = BODIES;
        const Eye        *eye = SIGHTS;
#define PART(name, number, words)
#define BEAT(place, drawn, out, until, next, over, breath)
#define LOOK(id, place, name, with, small, close, side, wild, often) all.push_back({ #id, name, place, with, small, close, side, wild, often });
#define BODY(...)          all.back().body = body++;
#define EYES(moment, ...) all.back().eye[moment] = eye++;
#include "ror15/brawl.def"
#undef PART
#undef BEAT
#undef LOOK
#undef BODY
#undef EYES
        return all;
    }();
    return s_all;
}

/* ---- which blow, and its beats ---- */

const Look *s_look;                             /* the one under way, or the last one */
int         s_clock, s_side, s_which;           /* step of the blow from 1, 0: none; 0: her right hand */
int         s_same;                         /* for the tests: how often one look came twice running */
bool        s_holds, s_tired, s_small;
bool        s_more, s_runs, s_sureHit, s_third;     /* the next one is asked for; a kick out of a sprint; an answer to a blow that missed her; a kick after two punches */
float       s_waits;                                /* steps her hand has waited out there, because the next blow is asked for */
struct
{
    unsigned oid = 0;
    float    left = 0.0f, x = 0.0f, z = 0.0f;
} s_flies;                                          /* a bigger one goes back from her kick, further than his feet carry him */
unsigned    s_him;
float       s_wild, s_sure;                     /* 0 to 1: how frightened she fights; how used to it she has become */
float       s_chance[8];                        /* what makes this blow unlike the last one with the same look, -1 to 1 */
std::string s_only;
int         s_onlySide = -1;

const MagLifePC &she() { return g_magSystem.m_scene.m_pc; }
const Beat      &beat() { return BEATS[s_look->place]; }
bool             rows() { return feel().fist_rows != 0.0f; }
int              homeAt() { return std::max(beat().out + 3, beat().until - 1); }        /* the step at which her hand goes home */
float            shown() { return (float)s_clock - s_waits; }                           /* the step she is seen in */

float lifeOf(unsigned oid)
{
    u_short left = 0, full = 0;
    g_gamMan.getObjParam(oid, 0x1b, &left);
    g_gamMan.getObjParam(oid, 0x1c, &full);
    return (float)left / std::max((float)full, 1.0f);
}

} // namespace

/* He falls, or lies there already. The game says so only when his whole fall has played out, a second after his back is on the floor. */
bool falls(unsigned oid)
{
    DogActor         &he = g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(oid)];
    const char *const does = he.getMotionNo() >= 0 && he.m_motion_data != nullptr ? he.m_motion_data[he.getMotionNo()].m_name : nullptr;
    return g_emyManager.testEmyHittable(oid) == 0 || (does != nullptr && std::strstr(does, "dmg") != nullptr && std::strstr(does, "lie") != nullptr);
}

/* His back is on the floor. */
bool lying(unsigned oid, float floor)
{
    V chest, hips;
    return g_emyManager.testEmyHittable(oid) == 0 ||
           (falls(oid) && chestOf(oid, &chest) && partOf(oid, "Bip01 Pelvis", &hips) && floor - chest.y < 38.0f && floor - hips.y < 38.0f);
}

namespace
{
struct Before                                   /* who is there */
{
    unsigned stands = 0, lies = 0;
    float    standsAt = 1.0e6f, liesAt = 1.0e6f, off = 0.0f, tall = 170.0f;
    int      around = 0;
};

Before looksRound(const MagLifePC &pc)
{
    Before       out;
    const float *me = pc.m_actor->m_trans;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || lifeOf(emy->GetOid()) <= 0.0f)
            continue;
        float at[4] = {};
        emy->getBasePos(at);
        const unsigned oid = emy->GetOid();
        const float    x = at[0] - me[0], z = at[2] - me[2], gap = std::hypot(x, z), off = std::remainder(std::atan2(x, z) - pc.m_actor->m_rotate[1], 2.0f * PI);
        if (std::fabs(at[1] - me[1]) > 80.0f)
            continue;
        const bool stands = !falls(oid);            /* one who falls lies there by the time her foot comes down */
        out.around += stands && gap < 260.0f;
        if (std::fabs(off) > 1.0f)
            continue;
        if (stands && gap < std::min(out.standsAt, 170.0f))
        {
            out.stands = oid, out.standsAt = gap, out.off = off;
            V head;
            if (partOf(oid, "Bip01 Head", &head))
                out.tall = me[1] - head.y + 12.0f;
        }
        else if (!stands && gap < std::min(out.liesAt, 165.0f))
            out.lies = oid, out.liesAt = gap;
    }
    return out;
}

const Look *called(const char *id)
{
    for (const Look &l : looks())
        if (!std::strcmp(l.id, id))
            return &l;
    return &looks().front();
}

const Look *s_last[PLACES], *s_before[PLACES];
float       s_lower;                            /* so far the view looks down at somebody small: it fades, and never quite goes */

const Forgets s_forgets([] {                    /* no blow was struck before it */
    s_lower = 0.0f;
    if (s_clock > 0)
        return;
    s_look = nullptr;
    s_side = 0;
    std::fill(std::begin(s_last), std::end(s_last), nullptr);
    std::fill(std::begin(s_before), std::end(s_before), nullptr);
});

/* Out of a step or a run it isn't left to chance, only never the same one twice running. */
const Look *oneOf(const char *usual, const char *otherwise) { return called(s_look == nullptr || std::strcmp(s_look->id, usual) != 0 ? usual : otherwise); }

const Look *choose(Row place, const Before &who)
{
    std::vector<std::pair<const Look *, float>> could;
    float                                       all = 0.0f;
    const bool close = who.stands != 0 && fists::away(who.stands, g_gamMan.getAchr(who.stands)->m_pos) < CLOSE, aside = std::fabs(who.off) > ASIDE;
    for (const Look &l : looks())
    {
        if (l.place != place)
            continue;
        if (l.id == s_only)
            return s_last[place] = &l;
        if (who.stands == 0 && (l.with == ELBOW || l.with == FISTS || l.with == KNEE))
            continue;                           /* those need somebody */
        float often = l.often * (who.stands != 0 && who.tall < SMALL ? l.small : 1.0f) * (close ? l.close : 1.0f) * (aside ? l.side : 1.0f) * (1.0f + (l.wild - 1.0f) * s_wild);
        if (&l == s_last[place] || (rows() && &l == s_look && place != STOMP))
            often = 0.0f;
        could.push_back({ &l, often });
        all += often;
    }
    float at = utlRandRangeF(0.0f, 1.0f) * all;
    const Look *is = could.empty() ? &looks().front() : could.front().first;
    for (const auto &[l, often] : could)
        if (often > 0.0f)
        {
            is = l;
            if ((at -= often) <= 0.0f)
                break;
        }
    return s_last[place] = is;
}
} // namespace

bool on(const MagLifePC &pc)
{
    const int item = const_cast<MagLifePC &>(pc).getEquipItem();
    return feel().own_blows != 0.0f && feel().hands != 0.0f && feel().new_blows != 0.0f && feel().quick_blows != 0.0f && pc.m_weapon_type == HAND && (item == 0xa00 || item < 0) &&
           pc.m_actor != nullptr;
}

bool doing()
{
    return s_clock > 0 && she().m_state == BLOW && she().m_weapon_type == HAND && !blows::shoves();
}

int begins(MagLifePC *pc, int, int height)
{
    const bool after = doing();
    const Row  was = s_look != nullptr ? s_look->place : ENDS;
    s_clock = 0;
    s_waits = 0.0f;
    s_holds = s_more = s_runs = s_sureHit = s_third = false;
    if (!on(*pc) || blows::shoveComes())
        return height;
    const blows::From from = after ? blows::NOTHING : blows::growsFrom();
    const Before who = looksRound(*pc);
    Row          place = OPENS;
    if (blows::asksWide())
    {
        /* a stomp: he lies there and nobody stands in between; or she looks down to where he lies, or to where nobody is */
        const bool down = viewDown() > LOOKS_DOWN, lies = who.lies != 0 && (who.stands == 0 || who.liesAt < who.standsAt || down);
        place = lies || (down && who.stands == 0) ? STOMP : KICK;
    }
    else if (height == LIES || (who.stands == 0 && who.lies != 0))
        place = STOMP;
    else if (after)
        place = was == OPENS ? GOES_ON : was == GOES_ON ? ENDS : OPENS;
    const float life = (float)pc->getPcParam1b() / std::max((float)pc->getPcParam1c(), 1.0f), breath = (float)pc->m_stamina / 1000.0f;
    s_wild = std::clamp(std::clamp((0.5f - life) / 0.35f, 0.0f, 1.0f) + (who.around >= 2 ? 0.5f : 0.0f) + (breath < 0.25f ? 0.3f : 0.0f), 0.0f, 1.0f);
    s_sure = std::clamp(((float)g_gamMan.m_chapter - 1.0f) / (SURE_AT - 1.0f), 0.0f, 1.0f);
    s_small = who.stands != 0 && who.tall < SMALL;
    s_him = place == STOMP ? who.lies : who.stands;
    s_runs = rows() && place == KICK && from == blows::SPRINT;
    s_sureHit = rows() && from == blows::DODGED && place != STOMP;
    s_third = rows() && place == KICK && after && was == GOES_ON;
    /* out of a step to the side: her elbow, which is over a small one's head, so he gets the back of her hand, and so does the air */
    if (rows() && place == OPENS && (from == blows::STEP || from == blows::DODGED) && s_only.empty())
        s_look = s_small || who.stands == 0 ? oneOf("BACKHAND", "SLAP") : oneOf("ELBOWS", "BACKHAND");
    else
        s_look = s_runs && s_only.empty() ? oneOf("BELLY", "SHIN") : choose(place, who);
    s_last[place] = s_look;                     /* also when a step or a run has chosen it: the next one is another one */
    s_same += place != STOMP && s_look == s_before[place] && s_only.empty();
    s_before[place] = s_look;
    for (float &one : s_chance)
        one = utlRandRangeF(-1.0f, 1.0f);
    /* he stands to one side: that arm begins. After that the other one, and a kick is always her right leg */
    s_side = place >= KICK || s_look->with == KNEE || s_look->with == FISTS ? 0 : after && was < KICK ? 1 - s_side : who.off > ASIDE ? 0 : who.off < -ASIDE ? 1 : utlRandRange(0, 1);
    if (s_onlySide >= 0 && place < KICK)
        s_side = s_onlySide;
    const int breathOf = (int)std::lround(beat().breath * (float)PETAL);
    s_tired = place == KICK && pc->m_stamina < breathOf;
    pc->m_stamina = std::max(0, pc->m_stamina - (s_tired ? pc->m_stamina / 2 : breathOf));
    s_clock = 1;
    s_which++;
    debug::tell(std::string("Jennifer: ") + s_look->name + (s_runs ? ", running" : ""));
    if (s_log)
        std::fprintf(stderr, "ror15brawl %d %s, %s hand, place %d, stands %x at %.0f, %.0f tall, lies %x at %.0f, wild %.2f sure %.2f%s\n", gameStep(), s_look->id, s_side == 0 ? "right" : "left", (int)place, who.stands,
                     (double)who.standsAt, (double)who.tall, who.lies, (double)who.liesAt, (double)s_wild, (double)s_sure, s_tired ? ", tired" : s_runs ? ", running" : s_sureHit ? ", he missed her" : s_third ? ", after two" : "");
    return place >= KICK ? LIES : 0;
}

bool  kicks() { return s_look != nullptr && s_look->place == KICK && doing(); }
bool  kicks_() { return s_look != nullptr && s_clock == 1 && s_look->place == KICK; }
bool  leg() { return s_look != nullptr && s_look->with >= KNEE; }
bool  weak() { return s_tired; }
float times() { return !doing() ? 1.0f : s_look->place == ENDS ? TIMES_END : s_look->place == KICK ? TIMES_KICK * (s_tired ? NO_BREATH : 1.0f) : 1.0f; }

bool runsIn() { return rows() && on(she()) && blows::asksWide() && blows::growsFrom() == blows::SPRINT && looksRound(she()).lies == 0; }
float heavy() { return !rows() || !doing() ? 0.0f : s_look->place == KICK ? (s_tired ? HEAVY_HAND : HEAVY_KICK) : s_look->place == ENDS ? HEAVY_END : s_look->place == STOMP ? HEAVY_KICK : HEAVY_HAND; }
void asked(bool more) { s_more = more; }

void lands(unsigned oid)
{
    const EmyMain *emy = g_emyManager.findEmy(oid);
    if (!kicks() || s_tired || !(s_third || s_runs) || emy == nullptr || const_cast<EmyMain *>(emy)->GetType() > 2)
        return;                                 /* not a boss: he stands like a wall */
    flies(oid, FLIES);
}

void flies(unsigned oid, float cm)
{
    float at[4] = {};
    g_gamMan.getObjPos(oid, at);
    const float x = at[0] - she().m_actor->m_trans[0], z = at[2] - she().m_actor->m_trans[2], far = std::max(std::hypot(x, z), 1.0f);
    s_flies.oid = oid, s_flies.left = cm, s_flies.x = x / far, s_flies.z = z / far;
}

void steps(MagLifePC *pc)
{
    if (doing() && !s_holds)
    {
        s_clock++;
        if (rows() && s_more && s_look->place <= GOES_ON && shown() > (float)homeAt())
            s_waits += WAITS;                               /* it hangs in the air and hardly moves, until the next one takes it from there */
    }
    if (s_flies.left > 1.0f && g_emyManager.findEmy(s_flies.oid) != nullptr && g_gamMan.getAchr(s_flies.oid) != nullptr)
    {
        const float go = std::max(s_flies.left * 0.22f, 1.0f);
        float       at[4] = {};
        g_gamMan.getObjPos(s_flies.oid, at);
        const float to[4] = { at[0] + s_flies.x * go, at[1], at[2] + s_flies.z * go, 1.0f }, wide[4] = { at[0] + s_flies.x * (go + 30.0f), at[1], at[2] + s_flies.z * (go + 30.0f), 1.0f };
        s_flies.left -= go;
        if (emyCanReach(at, to) != 0 && strays::mayGo(at, to) && !wallBetween(at, wide))
            g_gamMan.setObjPos(s_flies.oid, to);
        else
            s_flies.left = 0.0f;
    }
    else
        s_flies.left = 0.0f;
    if (counts() && s_look->place == STOMP && s_him != 0 && g_emyManager.findEmy(s_him) != nullptr && g_emyManager.testEmyHittable(s_him) != 0 && lying(s_him, pc->m_actor->m_trans[1]))
    {
        g_emyManager.setEmyDownFlg(s_him, 1);               /* on the floor, only not yet by the book: 2006 would not let him be hit */
        g_gamMan.getAchr(s_him)->m_flags &= ~0x400u;
    }
}

bool counts() { return doing() && s_clock >= beat().out && s_clock <= beat().until; }
bool drawn() { return doing() && s_look->place == OPENS && s_clock == beat().drawn; }
void holds(bool still) { s_holds = still; }
bool ends() { return doing() && s_look->place == ENDS; }
static int nextAt() { return beat().next + (int)std::lround(panic::later(true)); }
bool next() { return !doing() || s_clock >= nextAt(); }
bool drawing() { return doing() && s_clock <= beat().drawn; }
bool spent() { return !doing() || s_clock > beat().until; }
bool walks() { return doing() && (float)s_clock >= (float)beat().until + 2.0f + (ends() ? panic::later(true) : 0.0f); }
bool over() { return !doing() || s_clock >= std::max(beat().over, nextAt()); }

bool touches(const UtlEnemyInfo &e)
{
    if (!counts())
        return false;
    const DogActor &me = *she().m_actor;
    const float     x = e.m_trans[0] - me.m_trans[0], z = e.m_trans[2] - me.m_trans[2], off = std::remainder(std::atan2(x, z) - me.m_rotate[1], 2.0f * PI);
    if (std::fabs(e.m_trans[1] - me.m_trans[1]) > 80.0f || wallBetween(me.m_trans, e.m_trans))
        return false;
    if (s_look->place == STOMP)
    {
        float near = 1.0e6f;
        for (const char *const part : { "Bip01 Pelvis", "Bip01 Spine1", "Bip01 Head" })
            if (V p; partOf(e.m_obj_id, part, &p))
                near = std::min(near, std::hypot(p.x - me.m_trans[0], p.z - me.m_trans[2]));
        return near < REACH_DOWN && lying(e.m_obj_id, e.m_trans[1]);
    }
    return std::fabs(off) < (s_sureHit ? 2.0f * ANGLE : ANGLE) && fists::away(e.m_obj_id, e.m_trans) < (s_look->with == FOOT ? REACH_FOOT : REACH) + (s_sureHit ? REACH_SURE : 0.0f);
}

static V s_goes;                                /* how far her fist, her knee or her foot has gone in the last step, in the world */
static bool shin() { return s_look != nullptr && !std::strcmp(s_look->id, "SHIN"); }

const char *meets(float *way)
{
    const Look &l = *s_look;
    const V     d = length(s_goes) > 2.0f ? s_goes : by({ 0.0f, 0.0f, 9.0f }, figure::heads(she().m_actor));
    way[0] = d.x, way[1] = d.y, way[2] = d.z;
    return l.with < KNEE ? "Bip01 Head" : shin() ? "Bip01 R Calf" : "Bip01 Spine";
}

/* ---- how it looks ---- */
namespace
{
float s_room = 1000.0f;                         /* cm from her middle to the wall before her, or a table: no fist goes in there */
/* how far a fixed camera stands away: what is small in the picture is made bigger */
float bigger()
{
    if (feel().view != VIEW_ORIGINAL)
        return 1.0f;
    const DogCamera &cam = g_magSystem.m_scene.m_camera_entity;
    const float     *me = she().m_actor->m_trans;
    const float      far = std::hypot(cam.m_matrix[3][0] - me[0], cam.m_matrix[3][1] - me[1], cam.m_matrix[3][2] - me[2]);
    return 1.0f + FAR_BIG * std::clamp((far - FAR_FROM) / FAR_FROM, 0.0f, 1.0f);
}

/* Where in the blow: from one moment to the next, slow at first and fastest where it lands. */
template <class T, class Between, class At>
T along(const T &from, const T &rest, const Between &between_, const At &at_, float early = 0.0f)
{
    const Beat &b = beat();
    const float t = std::min(shown() + early, (float)b.over), drawn = (float)b.drawn, out = (float)b.out, past = out + (s_look->with == FOOT ? 5.0f : 3.0f), home = std::max(past + 1.0f, (float)b.until - 2.0f);
    if (t <= drawn)
        return between_(from, at_(DRAW), ease(t / drawn));
    if (t <= out)
        return between_(at_(DRAW), at_(OUT), std::pow((t - drawn) / (out - drawn), 1.4f));
    if (t <= past)                              /* a fist goes on through; a foot stays on him for a moment and comes back */
        return between_(at_(OUT), at_(PAST), s_look->with == FOOT ? ease((t - out - 1.0f) / (past - out - 1.0f)) : 1.0f - (1.0f - (t - out) / 3.0f) * (1.0f - (t - out) / 3.0f));
    return between_(at_(PAST), rest, ease((t - home) / ((float)b.over - home)));
}

/* So much of the way from here to there is free, with so many cm left to spare. Both in her model. */
float freeOf(const DogActor *who, V from, V to, float spare)
{
    const float whole_ = length(to - from);
    if (whole_ < 1.0f)
        return 1.0f;
    const V     a = toWorld(who, from), b = toWorld(who, from + (to - from) * ((whole_ + spare) / whole_));
    const float p[3] = { a.x, a.y, a.z }, q[3] = { b.x, b.y, b.z };
    return std::clamp((freeShare(p, q) * (whole_ + spare) - spare) / whole_, 0.0f, 1.0f);
}

/* Her feet: each of them stands where it stands in the world. One that is too far from where it belongs takes a step, never both at once. */
struct Foot
{
    V    at = {}, from = {};
    int  step = 0;
    bool there = false;
} s_foot[2];

V feet(int side, V home, bool free_)            /* home: in the world */
{
    Foot       &f = s_foot[side];
    const Foot &other = s_foot[1 - side];
    static int  s_frame[2] = { -100, -100 };
    const bool  new_ = s_frame[side] != gameStep();
    if (!f.there || std::abs(gameStep() - s_frame[side]) > 6)
        f = { home, home, 0, true };
    s_frame[side] = gameStep();
    if (free_)                                  /* it kicks: it stands wherever it comes down */
    {
        f = { home, home, 0, true };
        return home;
    }
    const float off = std::hypot(home.x - f.at.x, home.z - f.at.z), may = doing() && s_clock < beat().until ? HOME : rows() ? 1.5f : 4.0f;       /* on her way back every foot takes one step to where it will stand */
    if (new_ && f.step == 0 && other.step == 0 && off > may)
    {
        f.from = f.at;
        f.step = 1;
    }
    else if (new_ && f.step > 0)
        f.step++;
    if (f.step == 0)
        return { f.at.x, home.y, f.at.z };
    const float t = std::min((float)f.step / STEPS, 1.0f);
    V           is = mix(f.from, home, ease(t));
    is.y = home.y - LIFTS * std::sin(PI * t);
    if (t >= 1.0f)
    {
        f.at = is;
        f.step = 0;
    }
    return is;
}
} // namespace

namespace
{
/* ---- a blow, with the body of 2006 ---- */

/* How high he is for her fist, counted as the disc does: -1 a tall one's face, 0 straight ahead, 1 down at a small one, 2 at the floor. */
float level(float chest, const V *he)
{
    const float up = he != nullptr ? he->y - chest : -17.0f;            /* nobody there: at the face of somebody as tall as she is */
    return std::clamp(up < -7.0f ? (up + 7.0f) / 43.0f : (up + 7.0f) / 18.0f, -1.0f, 2.0f);
}

/* She at this picture of the blow, for the hand that strikes, standing where she stands now. rest: her stance. */
poses::Body pictured(DogActor *who, const Blow &blow, float picture, float high, const poses::Body &rest)
{
    static const char *const HEIGHTS[4] = { "_hi", "", "_ml", "_lo" };
    poses::Body              waits, body, other;
    const bool               own = std::strncmp(blow.motion, "sude", 4) == 0;
    if (blow.how >= LEG)
        high = 0.0f;
    high = std::min(high, own ? 1.0f : 2.0f);                           /* her own low blow is a kick */
    const int   below = std::clamp((int)std::floor(high), -1, own ? 0 : 1);
    const auto  take = [&](float at_, poses::Body *to) {
        if (blow.how >= LEG)
            return poses::of(who, blow.motion, at_, to);
        if (!poses::of(who, (std::string(blow.motion) + HEIGHTS[below + 1]).c_str(), at_, to) || !poses::of(who, (std::string(blow.motion) + HEIGHTS[below + 2]).c_str(), at_, &other))
            return false;
        *to = poses::mixed(*to, other, high - (float)below);
        return true;
    };
    if (!poses::of(who, "sude_wait", 0.0f, &waits) || !take(picture, &body))
        return rest;
    if (blow.how == FOLDS)                      /* the forearm stays as it was when she drew back */
    {
        poses::Body drawn;
        take(blow.drawn, &drawn);
        poses::folds(body, 0, drawn);
    }
    if (blow.how == GUARDS || blow.how == TREADS)
        poses::arm(body, 1, waits);
    /* on the disc her hips stay at one height and the floor moves: here it is the other way round */
    const float sinks = waits.foot[1].y - body.foot[1].y;
    body.root = rest.root + (body.root - waits.root) + V{ 0.0f, sinks, 0.0f };
    for (int side = 0; side < 2; side++)
        body.foot[side] = body.foot[side] - waits.foot[side];           /* only how far from where it stands */
    poses::fists(body, rest);
    if (s_side == 1 && s_look->with != FISTS && blow.how < LEG)
        body = poses::mirrored(body, rest);
    return body;
}

poses::Body s_wore, s_wasIn;                    /* as she was last seen; as she was when this blow began, or was over */
int         s_woreAt = -100, s_blendFrom, s_blendOver = 1, s_blow;
bool        s_was;                              /* a blow was under way in the last step */
V           s_fist;

/* Every picture passes here, blow or not: what begins, begins out of the pose she is in. How much of the new one is there already. */
float comes(DogActor *who, const M *all)
{
    const int frame = gameStep();
    if (s_woreAt == frame)
        return ease((float)(frame - s_blendFrom + 1) / (float)s_blendOver);
    const bool goesOn = frame - s_woreAt >= 0 && frame - s_woreAt < 4;
    if (doing() ? s_blow != s_which : s_was)
    {
        s_wasIn = goesOn ? s_wore : poses::seen(who, all);
        s_blendFrom = frame;
        s_blendOver = doing() ? beat().drawn : 7;
    }
    if (!goesOn && !doing())
        s_blendOver = 1;
    s_blow = s_which;
    s_was = doing();
    return ease((float)(frame - s_blendFrom + 1) / (float)s_blendOver);
}

void strikes(DogActor *who, const Figure &f, M *all)
{
    const poses::Body rest = poses::seen(who, all);
    const float       is = comes(who, all);
    if (!doing() && is >= 1.0f)
        return;
    const Blow &blow = *s_look->body;
    const Beat &b = beat();
    const float t = shown(), side_ = s_side == 0 ? 1.0f : -1.0f, drawn = (float)b.drawn, out = (float)b.out, past = (float)homeAt(), home_ = std::clamp((t - past) / ((float)b.over - past), 0.0f, 1.0f);       /* home_: how far on her way back, 0 to 1 */
    const int   kicks = !doing() ? -1 : blow.how == LEG ? 0 : blow.how == LEFT ? 1 : -1;          /* the leg she strikes with, -1: none */
    const V     across = { 1, 0, 0 }, down = { 0, 1, 0 }, ahead_ = { 0, 0, 1 };
    const float much = doing() ? share(t, drawn - 1.0f, out) * (1.0f - ease(home_)) : 0.0f;
    V           was[2], now[2], he;
    bool        there = false;
    if (doing() && s_him != 0 && partOf(s_him, s_look->with >= KNEE ? "Bip01 Spine" : "Bip01 Head", &he))
    {
        he = toHer(who, he);
        there = s_look->place == STOMP || (he.z > 10.0f && std::fabs(he.x) < he.z);
    }

    poses::Body body = rest;
    if (doing())
    {
        static float s_high;                    /* he goes down when he is hit; she doesn't go down after him */
        if (s_clock <= b.out)
            s_high = level(all[f.chest].at().y, there ? &he : nullptr);
        const float high = s_high;
        const auto  at_ = [&](float picture) { return pictured(who, blow, picture, high, rest); };
        const float more = s_holds ? blows::charge() : 0.0f;            /* held back: further and further, and it trembles */
        const auto  drawsBack = [&] { return blow.back > 0.0f ? poses::mixed(rest, at_(blow.drawn), -blow.back * (1.0f + more)) : poses::mixed(rest, at_(blow.drawn), 1.0f + 0.2f * more); };
        if (t <= drawn)
            body = drawsBack();
        else if (t <= out)                      /* slow at first, and fastest where it lands */
        {
            const float gone = std::pow((t - drawn) / (out - drawn), 1.4f);
            body = poses::mixed(drawsBack(), at_(blow.drawn + (blow.out - blow.drawn) * gone), std::min(gone * 1.5f, 1.0f));
        }
        else if (t <= past)
        {
            const float gone = 1.0f - (t - out) / (past - out);
            body = at_(blow.out + (blow.past - blow.out) * (1.0f - gone * gone));
        }
        else
            body = poses::mixed(at_(blow.past + (blow.home - blow.past) * home_), rest, ease(home_));
        if (const float big = bigger(); big > 1.0f)
            body = poses::mixed(rest, body, 1.0f + 0.5f * (big - 1.0f));
        /* no two are alike; and hurt or surrounded she throws more of herself into it */
        const float yaw = -side_ * (TURNS * s_chance[6] + 8.0f * s_wild) * much + (s_holds ? 0.8f * more * std::sin((float)sinceBegin() * 2.3f) : 0.0f),
                    lean = (0.7f * TURNS * s_chance[1] + 6.0f * s_wild) * much, bend = side_ * 0.7f * TURNS * s_chance[7] * much;
        poses::turns(body, poses::SPINE, then(then(around(ahead_, bend * GRAD), around(across, -lean * GRAD)), around(down, yaw * GRAD)));
        const float away = blow.away * (1.0f - s_sure) * (1.0f + 0.4f * s_chance[2]) * much;             /* her face behind her own shoulder, and down */
        poses::turns(body, poses::NECK, then(around(across, -0.5f * away * GRAD), around(down, -side_ * away * GRAD)));
        body.root = body.root + ahead_ * (blow.ahead * much);
        if (rows() && s_look->place == ENDS)    /* and stumbles after it */
            body.root = body.root + V{ 0.0f, 4.0f, 9.0f } * (s_wild * share(t, out, past) * (1.0f - ease(home_)));
    }
    const poses::Body wears = is < 1.0f ? poses::mixed(s_wasIn, body, is) : body;
    poses::wears(who, all, wears);

    /* her legs with the cloth over them, as on the disc: they carry her hips, and her feet stay where they stand */
    poses::walksOn(who, all, wears);
    for (int side = 0; side < 2; side++)
        was[side] = all[f.leg[side].lower].at() - all[f.leg[side].upper].at();
    const V     hips = all[f.pelvis].at(), way = there && s_look->place != STOMP ? whole(V{ he.x, 0.0f, he.z }) : ahead_;
    const float aims = share(t, drawn, out) * (1.0f - ease(home_)), turned = std::atan2(way.x, way.z);
    for (int side = 0; side < 2; side++)
    {
        const Limb &leg = f.leg[side];
        const bool  steps_ = doing() && blow.how == TREADS && s_side == 0 && home_ <= 0.0f;
        const V     home = rest.foot[side] + (steps_ ? V{ body.foot[side].x, 0.0f, body.foot[side].z } : V{ 0.0f, 0.0f, 0.0f });
        V           foot = home;
        float       stands = 1.0f;              /* how much of it is on the floor again */
        if (side == kicks)                      /* down again where it stood, and it doesn't drag over the floor */
        {
            foot = all[leg.end].at();
            if (s_look->with == KNEE)           /* it is the knee that strikes: the foot is under her */
                foot = foot + V{ 0.0f, -18.0f, -14.0f } * share(t, drawn - 2.0f, out);
            else if (there && s_look->place == STOMP)
                foot = mix(foot, { he.x, he.y - 6.0f, he.z }, aims);
            else if (there)                     /* to him, not through him */
            {
                foot = hips + by(foot - hips, around(down, turned * aims));
                if (const float far = dot(foot - hips, way), most = std::max(std::hypot(he.x - hips.x, he.z - hips.z) - 13.0f, 24.0f); far > most)
                {                               /* he stands close: lower, at his shin. A knee drawn up high would lift her dress */
                    foot = foot - way * ((far - most) * aims);
                    foot.y = std::max(foot.y, std::min(foot.y + (far - most) * 0.8f * aims, home.y - 9.0f));
                }
            }
            if (const V from = { hips.x, std::min(foot.y, home.y - 12.0f), hips.z }; s_look->with == FOOT && s_look->place != STOMP)
                foot = mix({ from.x, foot.y, from.z }, foot, freeOf(who, from, { foot.x, from.y, foot.z }, 14.0f));
            stands = ease(1.4f * home_);
            const float down_ = foot.y + (home.y - foot.y) * (1.0f - std::pow(1.0f - stands, 4.5f));    /* first down, then back, as on the disc: straight back her knee would come up once more, and out of her skirt */
            foot = mix(foot, home, stands);
            foot.y = std::min(down_, home.y - 7.0f * std::sin(PI * stands));
            feet(side, toWorld(who, foot), true);
        }
        else if (doing())
            foot = toHer(who, feet(side, toWorld(who, home), false));
        const V knee = all[leg.lower].at() - mix(all[leg.upper].at(), all[leg.end].at(), 0.5f);
        f.tree.bends(all, leg.upper, leg.lower, leg.end, foot, length(knee) > 2.0f ? knee : ahead_);
        f.tree.faces(all, leg.end, mix(upright(all[leg.end].turn()), rest.turn[poses::FOOT_R + side], stands));
        now[side] = all[leg.lower].at() - all[leg.upper].at();
    }
    figure::coat(f, all, was, now);             /* what our own part of it has moved */

    /* the hand that strikes goes to his face, not through him, and not into a wall */
    if (doing() && kicks < 0)
    {
        const V     middle = all[f.chest].at();
        const float aim = aims, surface = there ? std::hypot(he.x - middle.x, he.z - middle.z) - 9.0f : 200.0f;
        for (int side = 0; side < 2; side++)
        {
            const Limb &arm = f.arm[side];
            const V     had = all[arm.end].at();
            V           to = had;
            if (there && (side == s_side || s_look->with == FISTS))
            {
                static float s_turned, s_higher[2];         /* and her fist goes on where it was going */
                if (s_clock <= b.out)
                    s_turned = turned, s_higher[side] = std::clamp(he.y - to.y, -14.0f, 14.0f) * (s_look->with == ELBOW ? 0.4f : 0.8f);
                to = middle + by(to - middle, around(down, s_turned * aim));
                to.y += s_higher[side] * aim;
                const float far = dot(to - middle, way), most = std::max(surface, 18.0f);
                if (far > most)
                    to = to - way * ((far - most) * aim);
            }
            to = mix(middle, to, freeOf(who, middle, to, 11.0f));
            if (length(to - had) > 0.2f)
                f.tree.bends(all, arm.upper, arm.lower, arm.end, to, all[arm.lower].at() - mix(all[arm.upper].at(), all[arm.end].at(), 0.5f));
            if (s_look->with == OPEN && side == s_side)
                f.tree.faces(all, f.finger[side], mix(upright(all[f.finger[side]].turn()), upright(all[arm.end].turn()), std::max(much, t < out ? share(t, 0.0f, drawn) : 0.0f)));
        }
    }

    if (s_woreAt != gameStep())
    {
        const V fist = toWorld(who, all[s_look->with == KNEE ? f.leg[0].lower : kicks >= 0 ? f.leg[kicks].end : s_look->with == ELBOW ? f.arm[s_side].lower : f.arm[s_side].end].at());
        s_goes = s_clock > 1 ? fist - s_fist : V{ 0.0f, 0.0f, 0.0f };
        s_fist = fist;
        if (s_log && doing())
            std::fprintf(stderr, "ror15pose %d %s step %d%s, hand %.0f %.0f %.0f, goes %.0f %.0f %.0f\n", gameStep(), s_look->id, s_clock, s_holds ? " held" : "", (double)fist.x, (double)fist.y, (double)fist.z,
                         (double)s_goes.x, (double)s_goes.y, (double)s_goes.z);
    }
}

} // namespace

void shape(DogActor *who)
{
    const MagLifePC &pc = she();
    if (who == nullptr || who != pc.m_actor || !on(pc))
        return;
    const Figure *f = figure::of(who);
    if (f == nullptr || !poses::ready(who) || s_look == nullptr)       /* the disc is read before the first blow, not in it */
        return;
    M *all = reinterpret_cast<M *>(who->getNodeMatrixPtr(0));
    if (!doing())
        s_clock = 0;
    else
    {
        const float *me = pc.m_actor->m_trans, way = pc.m_actor->m_rotate[1], from[3] = { me[0], me[1] - 115.0f, me[2] },
                    to[3] = { me[0] + std::sin(way) * 100.0f, me[1] - 115.0f, me[2] + std::cos(way) * 100.0f };
        s_room = 100.0f * freeShare(from, to);
    }
    strikes(who, *f, all);
    if (s_woreAt != gameStep())
    {
        s_wore = poses::seen(who, all);
        s_woreAt = gameStep();
    }
}

bool kickLands(float *foot, float *way)
{
    if (!kicks() || s_clock != beat().out)
        return false;
    DogActor &me = *she().m_actor;
    const int no = me.getNodeIndexByName("Bip01 R Toe0");
    float     at_[4] = { me.m_trans[0], me.m_trans[1], me.m_trans[2], 1.0f };
    if (no >= 0)
        me.getNodeWorldPos(at_, no);
    std::copy_n(at_, 3, foot);
    way[0] = std::sin(me.m_rotate[1]), way[1] = 0.0f, way[2] = std::cos(me.m_rotate[1]);
    return true;
}

int which() { return s_which; }

void eyes(const fists::Place *from, const fists::Place &rest, fists::Place *to, float *out, float *foot)
{
    const auto mixed = [](const fists::Place &a, const fists::Place &b, float t) {
        fists::Place p;
        for (int i = 0; i < 3; i++)
            p.at[i] = a.at[i] + (b.at[i] - a.at[i]) * t;
        p.palm = a.palm + (b.palm - a.palm) * t;
        p.bent = a.bent + (b.bent - a.bent) * t;
        return p;
    };
    const auto placed = [&](Moment m, bool mine) {
        const Eye   &e = *s_look->eye[m];
        const float  j = SPREADS * 0.4f;
        const bool   both = s_look->with == FISTS;
        if (mine || both)
            return fists::Place{ { e.right + j * s_chance[0], e.down + j * s_chance[1] + (m == OUT && s_small && s_look->with <= OPEN ? 3.0f : 0.0f), e.ahead + j * s_chance[2] }, e.palm, e.bent };
        return fists::Place{ { e.right2 + j * s_chance[3], e.down2 + j * s_chance[4] + 3.0f * s_wild, e.ahead2 + j * s_chance[5] }, 0.6f, s_look->with == KNEE ? e.bent : 1.0f };
    };
    const Beat &b = beat();
    const float t = shown();
    if (s_holds)
    {
        const float more = blows::charge();
        for (int side = 0; side < 2; side++)
            to[side] = mixed(from[side], placed(DRAW, side == s_side), 0.4f);
        to[s_side].at[0] += 0.5f * more + 0.25f * more * std::sin((float)sinceBegin() * 2.3f);
        to[s_side].at[2] -= 0.8f * more;
    }
    else
        for (int side = 0; side < 2; side++)
        {
            to[side] = along(from[side], rest, mixed, [&](Moment m) { return placed(m, side == s_side); });
            to[side].at[2] = std::min(to[side].at[2], std::max(s_room - 10.0f, 16.0f));
        }
    const float far = share(t, (float)b.drawn, (float)b.out) * (1.0f - share(t, (float)b.until - 2.0f, (float)b.over));
    if (s_look->with < KNEE)
        out[s_side] = far;
    if (s_look->with == FISTS)
        out[1 - s_side] = far;
    *foot = s_look->with >= KNEE ? share(t, 1.0f, (float)(s_look->place != STOMP ? b.out : b.drawn)) * (1.0f - share(t, (float)b.until, (float)b.over - 1.0f)) : 0.0f;
}

bool face(float *at)
{
    V he;
    if (!doing() || s_him == 0 || s_look->with >= KNEE || !partOf(s_him, "Bip01 Head", &he))
        return false;
    at[0] = he.x, at[1] = he.y - 4.0f, at[2] = he.z;
    return true;
}

void aims(int side, const float *face, float *hand)
{
    static float s_off[2];
    if (side != s_side && s_look->with != FISTS)
        return;
    const Beat &b = beat();
    const float t = shown();
    if (s_clock <= b.out && face[2] > 20.0f)    /* from then on he goes his way, and her hand its own */
    {
        const Eye  &e = *s_look->eye[OUT];
        const float far = e.ahead / face[2], right = s_look->with == FISTS ? 0.0f : s_side == 0 ? e.right : -e.right;
        s_off[0] = std::clamp(face[0] * far - right, -16.0f, 16.0f), s_off[1] = std::clamp(face[1] * far - e.down, -12.0f, 20.0f);
    }
    const float much = share(t, (float)b.drawn - 1.0f, (float)b.out) * (1.0f - share(t, (float)b.until - 3.0f, (float)b.over));
    for (int i = 0; i < 2; i++)
        hand[i] += s_off[i] * much;
}

float bleeds() { return !doing() ? 1.0f : s_look->with == OPEN ? 0.0f : s_look->with <= FISTS ? BLOOD : BLOOD_FOOT; }

bool left() { return doing() && s_look->place == STOMP; }

float eyeFoot(float *at_)
{
    const bool shin = brawl::shin();
    if (s_look != nullptr && s_look->place == STOMP)        /* up before her eyes, and down on him */
    {
        const float down = std::pow(std::clamp((float)(s_clock - beat().drawn) / (float)(beat().out - beat().drawn), 0.0f, 1.0f), 1.6f);
        at_[0] = -3.0f, at_[1] = 24.0f, at_[2] = 48.0f;
        return 1.0f - down;
    }
    if (s_look != nullptr && s_look->with == KNEE)          /* her foot is under her, and the knee comes up into the picture */
    {
        at_[0] = 7.0f, at_[1] = 58.0f, at_[2] = 34.0f;
        return 1.0f;
    }
    at_[0] = 3.0f, at_[1] = shin ? 34.0f : 23.0f, at_[2] = std::min(shin ? 56.0f : 64.0f, std::max(s_room - 12.0f, 26.0f));
    return 1.0f;
}

float nods()
{
    if (!doing() || s_holds)
        return 0.0f;
    const float far = share((float)s_clock, 0.0f, (float)beat().out) * (1.0f - share((float)s_clock, (float)beat().until, (float)beat().over));
    return far * (s_look->place == STOMP ? 18.0f : s_look->with == KNEE ? 14.0f : s_look->with == FISTS || !std::strcmp(s_look->id, "HAMMER") ? 6.0f : s_look->with == FOOT ? 5.0f : s_small ? 3.0f : 0.0f);
}

float lower()
{
    static int   s_frame;
    if (s_frame == gameStep())
        return s_lower;
    s_frame = gameStep();
    const MagLifePC &pc = she();
    float            to = 0.0f;
    if (on(pc) && pc.m_actor != nullptr && (pc.m_state == 5 || pc.m_state == 6 || pc.m_state == BLOW))
    {
        const Before b = looksRound(pc);
        if (b.lies != 0 || (b.stands != 0 && b.tall < SMALL))
            to = LOWER * GRAD * (1.0f - share(std::min(b.lies != 0 ? b.liesAt : 1.0e6f, b.standsAt), 110.0f, 170.0f));
    }
    s_lower += (to - s_lower) * 0.1f;
    return s_lower;
}

float       fist() { return doing() && s_look->place < KICK ? she().m_actor->m_trans[1] - s_fist.y : 0.0f; }
int         same() { return s_same; }
void        only(const char *look, int side) { s_only = look, s_onlySide = side, s_same = 0; }
const char *look() { return s_look != nullptr ? s_look->id : "none"; }
int         side() { return s_side; }
int         step() { return doing() ? s_clock : 0; }
} // namespace ror15::brawl
