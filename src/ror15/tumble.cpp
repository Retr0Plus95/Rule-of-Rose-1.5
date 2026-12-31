/* The fall tears her out of his hands, and she rolls away (tumble.h). In 2006 the hold outlived everything: another one knocked her down, he lay under her,
 * went through the floor with her and hung on her back again when she stood, five seconds later. */
#include "ror15/tumble.h"
#include "ror15/carry.h"
#include "ror15/figure.h"
#include "ror15/moves.h"
#include "ror15/balance.h"
#include "ror15/controls.h"
#include "ror15/feel.h"
#include "ror15/grip.h"
#include "ror15/poses.h"
#include "ror15/reacts.h"
#include "ror15/ror15.h"
#include "ror15/sprawl.h"
#include "ror15/tuned.h"

#include "bed/bedpad.h"
#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "utl/utlgame.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

namespace ror15::tumble
{
using namespace bones;
using poses::Body;

namespace
{
#define PART(name, number, text) TUNED float name = number;
#include "ror15/tumble.def"
#undef PART
enum Does { NOTHING, FALLS, ROLLS, RISES };
enum { STUMBLE_BACK = 6, STAGGER = 0x27, STUMBLE_LEFT = 0x4a, STUMBLE_RIGHT = 0x4b };       /* the moves an imp goes with after a heavy blow (tsk_attack.cpp) */
constexpr V UP = { 0.0f, -1.0f, 0.0f }, SIDE = { 1.0f, 0.0f, 0.0f };        /* y is the smaller the higher */
constexpr const char *RISE = "dmgb_out", *RISE_WHOLE = "pc_dmgb_out__x";    /* from her face onto her hands, one knee, her feet */

Does  s_does = NOTHING;
int   s_since, s_t, s_last;                     /* steps since the blow; of the roll, and so many it has */
bool  s_onBack;
float s_pulled;                                 /* how nearly she had pulled herself loose, 0 to 1 */

struct Roll                                     /* from how she lies to how she comes up; everything in the world, seen from where she is */
{
    V     way = { 0, 0, 0 };                    /* there she goes */
    float far = 0.0f, turns = 0.0f, pivot = 0.0f, from = 0.0f, by = 0.0f;       /* cm; over her side or her head; the way she lies until it fits; where she faces, and how far that turns, radians */
    float low = 0.0f;                           /* what of her was the lowest, over the floor */
    bool  tucks = false;                        /* over her head: small as a ball. Else her arms at her chest */
    Body  lay, tuck;
    V     root = { 0, 0, 0 };
    float gone = 0.0f;
} s_roll;

struct Hold
{
    bool tears = false, goesOn = false;         /* he has to let go; he stumbles, and hasn't found his feet yet */
    int  until = -1000;                         /* he can't grab her again before */
};
std::map<unsigned, Hold> s_holds;
unsigned                 s_by;
bool                     s_fell;                /* the last hold ended with a fall */
int                      s_free = 1000;         /* steps she has stood on her own feet since somebody held her */

/* for tests */
int   s_was, s_blowAt = -1000, s_falls, s_acts, s_next, s_again;
bool  s_waits, s_watches;
float s_far;

const bool s_log = std::getenv("ROR15_LOG") != nullptr;

MagLifePC &she() { return g_magSystem.m_scene.m_pc; }
bool       on() { return feel().fall_frees != 0.0f; }
float      wrap(float a) { return std::remainder(a, 2.0f * PI); }
V          ahead(float a) { return { std::sin(a), 0.0f, std::cos(a) }; }
R          heading(float a) { return { { std::cos(a), 0.0f, -std::sin(a) }, { 0.0f, 1.0f, 0.0f }, ahead(a) }; }
int        lasts() { return (int)std::lround(LIES - PULLED_HELPS * s_pulled); }

/* Where the stick points now. On the floor the game doesn't read it. */
bool asked(MagLifePC &pc, float *way)
{
    float x = 0.0f, y = 0.0f;
    if (g_magSystem.m_pad[0].getDir(&x, &y) < std::max(pc.m_dead_zone, 0.4f))
        return false;
    float dir[4] = { x, 0.0f, -y, 1.0f }, cam = pc.m_scene->m_camera_entity.getRotY();
    viewRotY(&cam);
    *way = wrap(utlVecToRotY(dir) + cam);
    return true;
}

/* How high the motion has the middle of her. */
float height(DogActor &who)
{
    float       move[4] = { 0.0f, 0.0f, 0.0f, 1.0f }, turn[4] = {}, at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    const float frame = who.getMotionFrame();
    if (who.getModeArg() >= 0 || frame < 0.0f)
        return who.m_trans_ofs[1];
    who.getMotionMove(2.0f * frame, 2.0f * frame + 0.1f, move, turn, at);
    return at[1];
}

void faces(DogActor &who, float to)
{
    const float turn = wrap(to - who.m_rotate[1]);
    to = wrap(to);
    who.m_rotate[1] = to >= PI ? -PI : to;
    who.addBaseRotY(turn);
}

/* Small as a ball, out of how she stands: knees up, chin on her chest. Or long, with her arms before her chest. Degrees each part goes ahead, less than 0: back. */
struct Curl
{
    float spine, chest, neck, head, shoulder, upper, fore, thigh, calf, foot;
};
TUNED Curl BALL = { -18, -40, -65, -88, -40, 22, 88, 112, -30, -12 };
TUNED Curl LONG = { -4, -8, -14, -20, -8, 28, 90, 14, -8, 14 };
/* parts of the roll: her knees are up when she goes over her head from her face; she is curled up then, over her side, over her head from her face; over her side she lies level; from there on she comes up */
TUNED float KNEES_FIRST = 0.18f, CURLED = 0.45f, CURLED_LATE = 0.3f, LEVEL = 0.3f, COMES_UP = 0.6f;
TUNED float PIVOTS = 1.6f;                       /* so much quicker than the roll she turns until the way she lies fits */

Body small(const Body &stands, bool ball)
{
    using namespace poses;
    Body        b = stands;
    const Curl &c = ball ? BALL : LONG;
    const auto  bend = [&](R &r, float degrees) { r = then(r, around(SIDE, degrees * GRAD)); };        /* what hangs down goes ahead, what stands up goes back */
    const auto  limb = [&](int right, float degrees) { bend(b.turn[right], degrees), bend(b.turn[right + 1], degrees); };
    bend(b.turn[SPINE], c.spine), bend(b.turn[CHEST], c.chest), bend(b.turn[NECK], c.neck), bend(b.turn[HEAD], c.head);
    limb(SHOULDER_R, c.shoulder), limb(UPPER_R, c.upper);
    for (const int i : { FORE_R, HAND_R, FINGERS_R })
        limb(i, c.fore);
    limb(THIGH_R, c.thigh), limb(CALF_R, c.calf), limb(FOOT_R, c.foot);
    for (int i = 0; i < CLOTH; i++)             /* her skirt lies on her legs: six pieces before, four at her sides, four behind */
        bend(b.cloth[i], (i < 6 ? 0.95f : i < 10 ? 0.55f : 0.2f) * c.thigh);
    return b;
}

/* As far as there is a place for her: she rolls between their legs, but doesn't come to lie in one of them. */
float room(MagLifePC &pc, V way, float most)
{
    const float *at = pc.m_actor->m_trans;
    for (const float part : { 1.0f, 1.2f, 0.8f, 1.4f, 0.6f, 0.4f })
    {
        const float to[4] = { at[0] + way.x * most * part, at[1], at[2] + way.z * most * part, 1.0f };
        unsigned    who = 0;
        if (pc.testObjHit(to, &who) == 0)
            return most * part;
    }
    return most;
}

bool begins(MagLifePC &pc, float way)
{
    DogActor   &who = *pc.m_actor;
    const char *move = who.getMotionName(who.getMotionNo());
    if (pc.m_mode == 1 || pc.m_mode == 3 || pc.m_health >= 3 || move == nullptr || who.getNodeMatrixPtr(0) == nullptr || (std::strstr(move, "_out") != nullptr && who.getMotionFrame() > 20.0f))
        return false;
    Body stands;
    if (!poses::of(&who, "wait", 0.0f, &stands) || who.findMotionByName(RISE_WHOLE) < 0)
        return false;
    const M    *all = reinterpret_cast<const M *>(who.getNodeMatrixPtr(0));
    const float is = who.m_rotate[1];
    Roll        r;
    r.lay = poses::seen(&who, all);
    const V     head = by(all[who.getNodeIndexByName("Bip01 Head")].at() - r.lay.root, heading(is));
    const float lies_ = std::atan2(head.x, head.z), off = wrap(way - lies_), side = off > 0.0f ? 0.5f * PI : -0.5f * PI;
    const bool  over = std::fabs(off) < 50.0f * GRAD, under = std::fabs(off) > 130.0f * GRAD, pushes = under && !s_onBack;
    r.way = ahead(way);
    r.pivot = over ? off : under ? wrap(off - PI) : off - side;
    r.turns = pushes ? 0.0f : s_onBack ? PI : 2.0f * PI;
    r.tucks = over || under;
    r.from = is;
    r.by = wrap(lies_ + r.pivot + ((over || under) && s_onBack ? PI : 0.0f) - is);
    r.far = room(pc, r.way, pushes ? BACK_FAR : ROLLS_FAR);
    r.low = poses::lowest(&who, all) + who.m_trans_ofs[1];
    r.root = by(r.lay.root, heading(is));
    for (R &t : r.lay.turn)
        t = then(t, heading(is));
    for (R &t : r.lay.cloth)
        t = then(t, heading(is));
    r.tuck = small(stands, r.tucks);
    s_roll = r;
    s_does = ROLLS;
    controls::did(controls::ROLL_DOES);
    s_t = 0;
    s_last = (int)std::lround(r.turns > 4.0f ? ROUND_LASTS : ROLLS_LAST);
    s_far = 0.0f;
    pc.changeMotion(0.01f / 60.0f, RISE, 0, nullptr, 1);        /* there she will be at the end of it */
    who.setMotionTime(UP_FROM / 60.0f);
    if (s_log)
        std::fprintf(stderr, "ror15tumble %d rolls %.0f cm, %.0f degrees from where her head lies, on her %s, %d steps after the blow, pulled %.2f\n", gameStep(), (double)r.far, (double)(off / GRAD), s_onBack ? "back" : "face", s_since,
                     (double)s_pulled);
    return true;
}

/* How much of the roll is done: off at once, down softly. */
float done(float u)
{
    return 0.6f * ease(u) + 0.4f * (1.0f - (1.0f - u) * (1.0f - u));
}

void rises(MagLifePC &pc)
{
    s_does = NOTHING;
    pc.changeState(pc.m_stance != 0 ? 5 : 1, 0, 0);     /* she stands, as at the end of the move of 2006; with the stick held she runs from the next step on */
}
} // namespace

void knocked(unsigned by, bool onBack)
{
    MagLifePC &pc = she();
    const int  hold = pc.m_mode_hold.m_04;
    s_by = by;
    s_pulled = gripPulled();
    s_far = 0.0f;
    if (hold > 0)
    {
        s_falls++;
        s_fell = true;
        s_blowAt = gameStep();
        s_waits = s_watches = true;
        s_acts = s_next = 0;
        if (s_log)
            std::fprintf(stderr, "ror15tumble %d knocked down by %x while %d hold her, pulled %.2f\n", gameStep(), by, hold, (double)s_pulled);
    }
    s_does = FALLS;
    s_since = 0;
    s_onBack = onBack;
    if (hold > 0 && on())
        for (EmyMain *emy : g_emyManager.m_emy)
            if (emy != nullptr && emy->GetType() == 0 && emy->m_state2 == 1)
                s_holds[emy->GetOid()].tears = true;
}

void hurt(int how)
{
    if (how != 4 && how != 5)
        s_does = NOTHING;
}

bool tears(unsigned oid)
{
    const auto it = s_holds.find(oid);
    if (it == s_holds.end() || !it->second.tears)
        return false;
    it->second.tears = false;
    return on();
}

/* He stumbles that way, turned as little as it takes. 0: something is there. */
static int goesThere(unsigned oid, float to)
{
    ACHRstat *achr = g_gamMan.getAchr(oid);
    float     his[4] = {}, turn[4] = {};
    achr->getPos(his);
    achr->getRot(turn);
    his[3] = 1.0f;
    if (!reacts::roomFor(oid, his, to, 60.0f))
        return 0;
    const float off = wrap(to - turn[1]);
    const int   goes = std::fabs(off) > 0.7f * PI ? STUMBLE_BACK : off > 0.0f ? STUMBLE_LEFT : STUMBLE_RIGHT;
    float       rot[4] = { 0.0f, wrap(to - (goes == STUMBLE_BACK ? PI : goes == STUMBLE_LEFT ? 0.5f * PI : -0.5f * PI)), 0.0f, 0.0f };
    achr->setRot(rot);
    if (s_log)
        std::fprintf(stderr, "ror15tumble %d %x stumbles, move %d\n", gameStep(), oid, goes);
    return goes;
}

int stumbles(unsigned oid, bool behind)
{
    MagLifePC &pc = she();
    ACHRstat  *achr = g_gamMan.getAchr(oid);
    pc.m_mode_hold.m_04 = std::max(pc.m_mode_hold.m_04 - 1, 0);         /* her own move goes on: she falls */
    s_holds[oid].until = gameStep() + (int)STAYS_AWAY;
    s_holds[oid].goesOn = true;
    balance::thrown(oid, LOSES);
    if (pc.m_actor == nullptr || achr == nullptr)
        return STAGGER;
    /* back, away from her. Where she falls he goes aside, away from the one who struck */
    float       his[4] = {}, other[4] = {};
    const float out = pc.m_actor->m_rotate[1] + (behind ? PI : 0.0f), falls_ = pc.m_actor->m_rotate[1] + (s_onBack ? PI : 0.0f);
    achr->getPos(his);
    utlGetObjPos(other, s_by);
    const float left = wrap(std::atan2(other[0] - his[0], other[2] - his[2]) - out) > 0.0f ? -0.5f * PI : 0.5f * PI;
    const bool  inWay = std::fabs(wrap(out - falls_)) < 0.5f * PI;
    const float tries[2][4] = { { 0.0f, left * 0.5f, -left * 0.5f, left }, { left, -left, left * 0.7f, -left * 0.7f } };
    for (const float by_ : tries[inWay ? 1 : 0])
        if (const int goes = goesThere(oid, wrap(out + by_)); goes != 0)
            return goes;
    return STAGGER;
}

int stumblesOn(unsigned oid)
{
    Hold           &hold = s_holds[oid];
    const DogActor *her = she().m_actor;
    const ACHRstat *achr = g_gamMan.getAchr(oid);
    if (!hold.goesOn || her == nullptr || achr == nullptr)
        return 0;
    hold.goesOn = false;
    const float from = std::atan2(achr->m_pos[0] - her->m_trans[0], achr->m_pos[2] - her->m_trans[2]);
    for (const float by_ : { 0.0f, 0.6f, -0.6f })
        if (const int goes = goesThere(oid, wrap(from + by_)); goes != 0)
            return goes;
    return 0;
}

bool mayGrab(unsigned oid)
{
    if (!on())
        return true;
    const auto it = s_holds.find(oid);
    const int  left = it != s_holds.end() ? it->second.until - gameStep() : 0;
    return held() == 0 && s_free >= (int)(s_fell ? AFTER_A_FALL : STANDS_FREE) && (left <= 0 || left > (int)STAYS_AWAY);
}

bool lies()
{
    return s_does == FALLS && she().m_state == 14;      /* with the switch off as well */
}

bool goes(MagLifePC *pc)
{
    if (s_does == NOTHING || !on() || pc->m_actor == nullptr)
        return false;
    DogActor &who = *pc->m_actor;
    float     way;
    s_since++;
    if (s_does == FALLS && (s_since < lasts() || !asked(*pc, &way) || !begins(*pc, way)))
        return false;
    s_t++;
    if (s_does == ROLLS)
    {
        const float goes_ = s_roll.far * (done((float)s_t / (float)s_last) - done((float)(s_t - 1) / (float)s_last));
        const float move[4] = { s_roll.way.x * goes_, 0.0f, s_roll.way.z * goes_, 1.0f }, was[2] = { who.m_trans[0], who.m_trans[2] };
        faces(who, s_roll.from + s_roll.by * ease((float)s_t / (float)s_last));
        pc->moveBy(move, height(who), 0.0f);
        s_far += std::hypot(who.m_trans[0] - was[0], who.m_trans[2] - was[1]);
        if (s_t < s_last)
            return true;
        s_does = RISES;
        s_t = 0;
        who.setMotionSpeed(UP_PACE / 60.0f);
        return true;
    }
    if (who.getMotionFrame() >= UP_TO || s_t > 45)
        rises(*pc);
    else
        pc->m_mode_damage.applyRootMotion(pc);
    return true;
}

bool passes(unsigned oid)
{
    return s_does == ROLLS && oid != g_gamMan.m_pcPtr->m_oid && g_emyManager.findEmy(oid) != nullptr;
}

bool rolls() { return s_does == ROLLS || overs() || sprawl::on(); }

/* ---- out of a sprint: over her shoulder and up into the run ---- */

namespace
{
struct Over
{
    bool  on = false, weak = false, holds = false;
    int   t = 0, last = 1;
    float low = 0.0f;
    int   pushes = -1;                          /* the foot she pushes off with: it stands there until she has gone over it */
    V     stands = { 0, 0, 0 };
    Body  lay, tuck;                            /* in the world's directions of the step it began in: she looks where she goes */
} s_over;

/* What she holds is turned in her hand until its tip points that way, and her left hand goes to it if it is one for both (the numbers of acts.cpp: where a handle goes through her
 * hands). much: how much of that. How low it reaches: y of her model, down is more. */
constexpr float NOTHING_THERE = -1.0e6f;
float lays(DogActor *who, M *all, V to, float much)
{
    constexpr V GRIP = { 6.5f, 1.7f, 0.0f }, GRIP_UP = { 0.10f, 0.05f, -0.99f }, PALM = { 7.2f, 1.8f, 0.0f }, PALM_UP = { 0.07f, 0.15f, 0.985f };
    constexpr int LONG = 3;
    const figure::Figure *const f = figure::of(who);
    const int                   holds_ = who->getNodeIndexByName("p_hn_r");
    if (f == nullptr || holds_ < 0 || g_gamMan.m_equipItem == 0xa00 || g_gamMan.m_equipItem <= 0)
        return NOTHING_THERE;
    const int hand = f->arm[0].end, left = f->arm[1].end;
    const R   right_ = upright(all[hand].turn()), hangs = upright(all[holds_].turn());
    const V   palm = back(all[hand].at() + by(PALM, right_) - all[holds_].at(), hangs), up = back(by(PALM_UP, right_), hangs);
    const carry::Thing *thing = carry::thing(who, &palm.x, &up.x);
    if (thing == nullptr)
        return NOTHING_THERE;
    const V axis = { thing->axis[0], thing->axis[1], thing->axis[2] }, middle = { thing->middle[0], thing->middle[1], thing->middle[2] };
    /* small as she is it lies before her shins, or it would go through her neck: there her right hand takes it */
    const auto  half = [&](int figure::Limb::*of, int figure::Limb::*and_, float t) { return mix(mix(all[f->leg[0].*of].at(), all[f->leg[1].*of].at(), 0.5f), mix(all[f->leg[0].*and_].at(), all[f->leg[1].*and_].at(), 0.5f), t); };
    const V     shin = half(&figure::Limb::lower, &figure::Limb::end, OVER_SHIN), front = whole(half(&figure::Limb::upper, &figure::Limb::lower, 1.0f) - half(&figure::Limb::upper, &figure::Limb::lower, 0.0f));
    const V     goal = shin + front * OVER_BEFORE + V{ OVER_ASIDE, 0.0f, 0.0f };
    /* it swings there before her: the shortest way from her left side to her right one went through her */
    const V     via = whole(by(axis, hangs) * (1.0f - much) + to * much + V{ 0.0f, 0.0f, OVER_ROUND * 4.0f * much * (1.0f - much) });
    const auto  points = [&] { f->tree.moves(all, hand, all[hand].at(), arc(by(axis, upright(all[holds_].turn())), via, 1.0f)); };
    points();
    for (int i = 0; i < 2 && much > 0.0f; i++)
    {
        const figure::Limb &arm = f->arm[0];
        const V             is_ = all[holds_].at() + by(middle, upright(all[holds_].turn()));
        f->tree.bends(all, arm.upper, arm.lower, arm.end, all[hand].at() + (goal - is_) * much, all[arm.lower].at() - mix(all[arm.upper].at(), all[hand].at(), 0.5f));
        points();
    }
    const R lies_ = upright(all[holds_].turn());
    if (she().m_weapon_type == LONG && much > 0.0f)                 /* her left hand is nearer to the end of the handle, as in acts.cpp */
    {
        const figure::Limb &arm = f->arm[1];
        const V             tip = by(axis, lies_);
        const R             had = upright(all[left].turn()), grips = mix(had, then(had, arc(by(GRIP_UP, had), tip)), much);
        const V             there = all[holds_].at() + by(middle, lies_) - tip * std::clamp(thing->butt - 4.0f, 9.0f, OVER_APART) - by(GRIP, grips);
        f->tree.bends(all, arm.upper, arm.lower, arm.end, mix(all[left].at(), there, much), all[arm.lower].at() - mix(all[arm.upper].at(), all[left].at(), 0.5f));
        f->tree.faces(all, left, grips);
    }
    float low = NOTHING_THERE;
    for (const std::array<float, 3> &p : thing->points)
        low = std::max(low, by(V{ p[0], p[1], p[2] }, lies_).y + all[holds_].at().y);
    return low;
}

/* The time in her run at which her left foot comes down, in 1/60 of a second. -1: she has no such motion. */
float footComes(DogActor *who, float all)
{
    Body  b;
    float low = -1.0e6f, was = 0.0f;
    constexpr int LOOKS = 40;
    float high[LOOKS];
    for (int i = 0; i < LOOKS; i++)
    {
        if (!poses::of(who, "run__x", all * (float)i / (float)LOOKS, &b))
            return -1.0f;
        high[i] = b.foot[1].y;
        low = std::max(low, high[i]);
    }
    was = high[LOOKS - 1];
    for (int i = 0; i < LOOKS; was = high[i++])
        if (high[i] > low - 2.0f && was <= low - 2.0f)
            return all * (float)i / (float)LOOKS;
    return 0.0f;
}
} // namespace

bool overs() { return s_over.on && she().m_state == 3 && moves::rolls(); }     /* one a blow has broken off is not a part of the next move */
float overHolds() { return sprawl::on() ? sprawl::holds() : overs() ? 1.0f - share((float)s_over.t / (float)s_over.last, OVER_UP, 1.0f) : 0.0f; }
float overView() { return sprawl::on() ? sprawl::view() : overs() && s_over.t < (int)(OVER_UP * (float)s_over.last) ? OVER_VIEW : 0.0f; }
bool overSafe() { return overs() && s_over.t <= (int)(s_over.weak ? 0.5f * OVER_SAFE : OVER_SAFE); }

void over(MagLifePC *pc, bool weak)
{
    DogActor &who = *pc->m_actor;
    s_over.on = false;
    Body stands;
    if (who.getNodeMatrixPtr(0) == nullptr || !poses::of(&who, "wait", 0.0f, &stands))
        return;
    const M *all = reinterpret_cast<const M *>(who.getNodeMatrixPtr(0));
    s_over = { true, weak, false, 0, (int)std::lround(weak ? OVER_WEAK : OVER_LASTS), 0.0f, -1, {}, poses::seen(&who, all), small(stands, true) };
    s_over.low = poses::lowest(&who, all) + who.m_trans_ofs[1];
    const V feet[2] = { s_over.lay.foot[0], s_over.lay.foot[1] };
    if (const int lower_ = feet[0].y > feet[1].y ? 0 : 1; feet[lower_].y + who.m_trans_ofs[1] > -12.0f)
        s_over.pushes = lower_, s_over.stands = figure::toWorld(&who, feet[lower_]);
    for (int i = poses::UPPER_R; i <= poses::FINGERS_L; i++)        /* her arms round her knees, not in them */
        s_over.tuck.turn[i] = then(s_over.tuck.turn[i], around(SIDE, OVER_ARMS * GRAD));
    for (int i = 6; i < poses::CLOTH; i++)      /* her skirt stays round her legs when she is upside down, at her sides and behind too */
        s_over.tuck.cloth[i] = then(s_over.tuck.cloth[i], around(SIDE, (i < 10 ? OVER_SKIRT * 0.5f : OVER_SKIRT) * GRAD));
    const float pace = moves::run() * feel().run_speed / 60.0f;
    pc->changeMotion(pace, "run__x", 0x45, nullptr, 0);
    const float whole = who.getMotionLength(who.m_motion.getNo()) * 60.0f, foot = footComes(&who, whole);
    if (whole > 1.0f)                           /* under it all she runs: her left foot comes down when the roll sets her on it */
        who.setMotionTime(std::fmod(std::fmod(foot - 120.0f * pace * OVER_FEET * (float)s_over.last, whole) + whole, whole) / 60.0f);
}

bool overSteps()
{
    if (!s_over.on)
        return false;
    if (++s_over.t < s_over.last)
        return true;
    s_over.on = false;
    return false;
}

float overPace(float comes, float leaves)
{
    const float u = (float)s_over.t / (float)s_over.last, rolls_ = share(u, 0.0f, 0.3f) * (1.0f - share(u, OVER_FEET - 0.12f, OVER_FEET + 0.03f));
    return (comes + (leaves - comes) * u + (OVER_PACE - comes) * rolls_) * (s_over.weak ? 1.0f - (1.0f - OVER_SLOW) * rolls_ : 1.0f);
}

/* As poses::lowest, and the tips of her feet, which point down when she is small. */
static float lowestOf(DogActor *who, const M *all)
{
    float low = poses::lowest(who, all);
    for (const char *const toe : { "Bip01 R Toe0", "Bip01 L Toe0" })
        if (const int no = who->getNodeIndexByName(toe); no >= 0)
            low = std::max(low, all[no].at().y + 1.5f);
    return low;
}

static void overShape(DogActor *who)
{
    using namespace poses;
    M          *all = reinterpret_cast<M *>(who->getNodeMatrixPtr(0));
    const Body  up = seen(who, all);
    const float u = std::clamp((float)s_over.t / (float)s_over.last, 0.0f, 1.0f), ends = lowest(who, all) + who->m_trans_ofs[1];
    const float in = share(u, 0.0f, OVER_DOWN), out = share(u, OVER_UP, 1.0f), round = share(u, OVER_FROM, OVER_TO), turned = 2.0f * PI * (0.35f * ease(round) + 0.65f * round);
    const float small_ = in * (1.0f - out), twist = -OVER_TWIST * GRAD * share(u, 0.0f, OVER_DOWN) * (1.0f - share(u, OVER_UP, 0.95f));
    const V     across = cross(UP, { 0.0f, 0.0f, 1.0f });
    const R     root = then(then(mix(s_over.lay.turn[ROOT], up.turn[ROOT], share(u, OVER_UP, 1.0f)), heading(twist)), around(across, turned));
    Body        b = u < OVER_UP ? jointly(s_over.lay, s_over.tuck, in, root) : jointly(s_over.tuck, up, out, root);
    b.root = up.root;
    const V     aside = { 1.0f, 0.0f, 0.0f };          /* the tip of what she holds: out to her right, her other hand is further down on the handle */
    wears(who, all, b);
    walksOn(who, all, b);
    const float thing = lays(who, all, aside, in);
    b.root.y += s_over.low + (ends - s_over.low) * share(u, 0.0f, 0.3f) - OVER_HOP * std::sin(PI * share(u, 0.05f, 0.35f)) - std::max(lowestOf(who, all), thing) - who->m_trans_ofs[1];
    wears(who, all, b);
    walksOn(who, all, b);
    if (const figure::Figure *f = figure::of(who); f != nullptr)       /* a foot on the ground stands still: the one she pushes off with, and the one she comes up on */
        for (int foot = 0; foot < 2; foot++)
        {
            const figure::Limb &leg = f->leg[foot];
            const V             is_ = all[leg.end].at(), knee = all[leg.lower].at() - mix(all[leg.upper].at(), is_, 0.5f);
            const float         off = foot == s_over.pushes ? 1.0f - share((float)s_over.t, OVER_PUSHES, OVER_PUSHES + 3.0f) : 0.0f, comes_ = foot == 1 ? share(u, OVER_FEET - 0.06f, OVER_FEET + 0.03f) : out;
            const V             to = off > 0.0f ? mix(is_, figure::toHer(who, s_over.stands), off) : mix(is_, up.foot[foot], comes_);
            if (off <= 0.0f && comes_ <= 0.0f)
                continue;
            f->tree.bends(all, leg.upper, leg.lower, leg.end, to, length(knee) > 2.0f ? knee : V{ 0.0f, 0.0f, 1.0f });
            f->tree.faces(all, leg.end, mix(upright(all[leg.end].turn()), off > 0.0f ? s_over.lay.turn[FOOT_R + foot] : up.turn[FOOT_R + foot], std::max(off, comes_)));
        }
    lays(who, all, aside, in);
    if (s_log)
        std::fprintf(stderr, "ror15over %d step %d of %d, turned %.0f, root %.1f, thing %.1f, ofs %.1f\n", gameStep(), s_over.t, s_over.last, (double)(turned / GRAD), (double)b.root.y, (double)thing, (double)who->m_trans_ofs[1]);
}

void shape(DogActor *who)
{
    if (who != nullptr && who == she().m_actor && sprawl::on() && who->getNodeMatrixPtr(0) != nullptr)
    {
        sprawl::shape(who);
        return;
    }
    if (who != nullptr && who == she().m_actor && overs() && who->getNodeMatrixPtr(0) != nullptr)
    {
        overShape(who);
        return;
    }
    if (s_does != ROLLS || who == nullptr || who != she().m_actor || who->getNodeMatrixPtr(0) == nullptr)
        return;
    using namespace poses;
    M          *all = reinterpret_cast<M *>(who->getNodeMatrixPtr(0));
    const Body  up = seen(who, all);            /* how she comes up: the motion under it stands there and waits */
    const float u = std::clamp((float)s_t / (float)s_last, 0.0f, 1.0f), is = who->m_rotate[1], ends = lowest(who, all) + who->m_trans_ofs[1];
    const bool  ahead_ = s_roll.tucks && s_roll.turns > 4.0f;       /* from her face over her head: first her knees come up, or her legs would fly through the air */
    const float turns_ = s_roll.turns * (ahead_ ? done(std::clamp((u - KNEES_FIRST) / (1.0f - KNEES_FIRST), 0.0f, 1.0f)) : done(u)), small_ = ahead_ ? CURLED_LATE : CURLED;
    const V     over = cross(UP, s_roll.way);
    R           rolled = then(then(s_roll.lay.turn[ROOT], heading(s_roll.pivot * ease(PIVOTS * u))), around(over, turns_));
    if (!s_roll.tucks)                          /* over her side: she lies level. On her face her hips are aslant, and half round that would lift her head off the floor */
    {
        const V along = by(back(UP, s_roll.tuck.turn[ROOT]), rolled);
        rolled = then(rolled, arc(along, { along.x, 0.0f, along.z }, share(u, 0.0f, LEVEL)));
    }
    const R     root = then(mix(rolled, then(up.turn[ROOT], heading(is)), share(u, COMES_UP, 1.0f)), heading(-is));
    Body        b = s_roll.turns == 0.0f ? jointly(s_roll.lay, up, ease(u), root) : u < small_ ? jointly(s_roll.lay, s_roll.tuck, ease(u / small_), root)
                                                                                                    : jointly(s_roll.tuck, up, ease(ahead_ ? (u - 0.6f) / 0.4f : (u - small_) / (1.0f - small_)), root);
    const V     at = by(mix(s_roll.root, by(up.root, heading(is)), ease(u)), heading(-is));
    b.root = { at.x, up.root.y, at.z };
    wears(who, all, b);
    walksOn(who, all, b);
    b.root.y += s_roll.low + (ends - s_roll.low) * ease(u) - lowest(who, all) - who->m_trans_ofs[1];
    wears(who, all, b);
    walksOn(who, all, b);
}

void tick()
{
    static unsigned s_loads;
    if (s_loads != loads())
    {
        s_loads = loads();
        rested();
    }
    const MagLifePC &pc = she();
    const int        hold = held(), now = gameStep();
    if (pc.m_state != 14)
        s_does = NOTHING;
    if (hold > 0 && s_was == 0)
    {
        s_fell = false;
        const bool again_ = s_watches && !s_waits && now - s_blowAt - s_acts <= (int)TWICE;
        s_again += again_;
        if (s_watches && !s_waits)
            s_next = now - s_blowAt - s_acts;
        s_watches = s_watches && s_waits;
        if (s_log)
            std::fprintf(stderr, "ror15tumble %d somebody holds her%s\n", now, again_ ? ", again" : "");
    }
    s_was = hold;
    const bool stands = pc.m_state >= 1 && pc.m_state <= 6;
    if (hold > 0)
        s_free = 0;
    else if (stands || pc.m_state == 10)
        s_free = std::min(s_free + 1, 1000);
    if (s_waits && hold == 0 && stands)
    {
        s_waits = false;
        s_acts = now - s_blowAt;
        if (s_log)
            std::fprintf(stderr, "ror15tumble %d free and on her feet %d steps after the blow\n", now, s_acts);
    }
}

void rested()
{
    s_does = NOTHING;
    s_holds.clear();
    s_free = 1000;
    s_was = s_falls = s_acts = s_next = s_again = 0;
    s_blowAt = -1000;
    s_waits = s_watches = s_fell = false;
    s_far = 0.0f;
}

const char *does()
{
    static constexpr const char *WORDS[] = { "no", "falls", "rolls", "rises" };
    return WORDS[s_does];
}

int   held() { return she().m_mode_hold.m_04; }
int   falls() { return s_falls; }
int   acts() { return s_acts; }
int   next() { return s_next; }
int   again() { return s_again; }
float far() { return s_far; }
} // namespace ror15::tumble
