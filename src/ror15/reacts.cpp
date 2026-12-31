/* How somebody takes a blow of hers (reacts.h). Whether it hits and what it costs him is decided elsewhere. */
#include "ror15/reacts.h"
#include "ror15/brawl.h"
#include "ror15/tuned.h"
#include "ror15/balance.h"
#include "ror15/blows.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/fights.h"
#include "ror15/hits.h"
#include "ror15/poseorder.h"
#include "ror15/ror15.h"
#include "ror15/strays.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "i3d/i3mpose.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace ror15::reacts
{
namespace
{
using enum hits::Part;
struct Bends
{
    hits::Part  part;
    const char *bone, *to;
    float       degrees;
};
#define BENDS(part, bone, to, degrees) { part, bone, to, degrees },
#define SPRINGS(...)
#define PART(name, value, words)
constexpr Bends ALL[] = {
#include "ror15/reacts.def"
};
#undef BENDS
#undef SPRINGS
#define BENDS(part, bone, to, degrees)
#define SPRINGS(...) constexpr float SPRING[] = { __VA_ARGS__ };
#undef PART
#define PART(name, value, words) TUNED float name = value;
#include "ror15/reacts.def"
#undef BENDS
#undef SPRINGS
#undef PART

constexpr int   RECORD = 0x30, TURN = 0x10;     /* of a bone's pose: its turn */
constexpr float PI = 3.14159265f;
enum { STAGGERS = 0, FRONT = 5000, BACK = 5001, LEFT = 5002, RIGHT = 5003, ON_HIS_BACK = 20, ON_HIS_FACE = 30 };

struct Q
{
    float x, y, z, w;
};
Q times(Q a, Q b)
{
    return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
             a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}

struct Blow
{
    hits::Part part;
    float      way[3], much;                    /* in the world; 0 to 1 */
    int        frame;
};
std::map<const DogActor *, Blow> s_blows;
std::map<const DogActor *, float> s_turned;     /* for tests: how far the part that was struck really turned, degrees */

DogActor *actorOf(unsigned oid)
{
    const int no = g_gamMan.getAchr(oid) != nullptr ? g_gamMan.getActorNo(oid) : -1;
    return no < 0 ? nullptr : &g_magSystem.m_scene.m_actors[no];
}

/* The bone points from its joint to the next one, in the world and as it was drawn last. The head: straight up. */
void pointsTo(DogActor *who, int node, const char *to, float *out)
{
    const int next = to[0] != '\0' ? who->getNodeIndexByName(to) : -1;
    out[0] = out[2] = 0.0f;
    out[1] = -1.0f;                             /* up is the smaller number */
    if (next < 0)
        return;
    float a[4], b[4];
    who->getNodeWorldPos(a, node);
    who->getNodeWorldPos(b, next);
    const float far = std::max(std::hypot(b[0] - a[0], b[1] - a[1], b[2] - a[2]), 0.01f);
    for (int i = 0; i < 3; i++)
        out[i] = (b[i] - a[i]) / far;
}
} // namespace

void struck(unsigned oid)
{
    EmyMain          *emy = g_emyManager.findEmy(oid);
    const DogActor   *he = actorOf(oid), *she = g_magSystem.m_scene.m_pc.m_actor;
    const hits::Touch at = hits::touched(oid);
    if (feel().enemy_reacts == 0.0f || emy == nullptr || he == nullptr || she == nullptr || gameStep() - at.frame > 3)
        return;
    /* half of it the way the weapon goes, half away from her: nobody is pulled towards her */
    const float x = he->m_trans[0] - she->m_trans[0], z = he->m_trans[2] - she->m_trans[2], far = std::max(std::hypot(x, z), 1.0f), fast = std::hypot(at.way[0], at.way[2]);
    float       to[2] = { x / far, z / far };
    if (fast > 3.0f)
    {
        to[0] += at.way[0] / fast;
        to[1] += at.way[2] / fast;
    }
    const float whole = std::hypot(to[0], to[1]);
    if (whole < 0.2f)
        return;
    const float much = std::min(AT_LEAST + (1.0f - AT_LEAST) * std::max(balance::weighs(), brawl::heavy()) / ALL_OF_IT, 1.0f) * (emy->GetType() > 2 ? BIG_ONES : 1.0f);
    s_blows[he] = { at.part, { to[0] / whole, 0.0f, to[1] / whole }, much, gameStep() };
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (s_log)
        std::fprintf(stderr, "ror15reacts %d %x %s goes with it %.2f, %.0f degrees from where he looks\n", gameStep(), oid, hits::partName(at.part), (double)much,
                     (double)(std::remainder(std::atan2(to[0], to[1]) - const_cast<DogActor *>(he)->getRotY(), 2.0f * PI) * 57.3f));
}

float pace()
{
    return blows::shoves() ? PUSHED_PACE : 1.0f;
}

bool roomFor(unsigned oid, const float *from, float way, float far)
{
    float at[4] = { from[0] + std::sin(way) * far, from[1], from[2] + std::cos(way) * far, 1.0f };
    return g_gamMan.pickSectaCell(at, 0) != nullptr && emyCanReach(from, at) != 0 && strays::mayGo(from, at) && !wallBetween(from, at) && g_gamMan.testHitAt(at, oid, 0, 0, nullptr) == 0;
}

int stumbles(unsigned oid, bool behind)
{
    DogActor  *he = actorOf(oid);
    ACHRstat  *achr = g_gamMan.getAchr(oid);
    const auto blow = he != nullptr ? s_blows.find(he) : s_blows.end();
    if (feel().enemy_reacts == 0.0f || achr == nullptr || blow == s_blows.end() || gameStep() - blow->second.frame > 15)       /* the world stood still in between */
        return -1;
    const float heavy = brawl::heavy() > 0.0f ? brawl::heavy() : balance::weighs() + (blows::asksWide() ? WIDE : 0.0f), needs = STUMBLES * ((achr->m_attr[0] & 0xc00) != 0 ? LIGHT : 1.0f);
    if (heavy < needs)
        return STAGGERS;
    const float faces = he->getRotY(), to = std::remainder(std::atan2(blow->second.way[0], blow->second.way[2]) - faces, 2.0f * PI);
    const bool  shoved = blows::shoves();       /* a push: straight back, or on ahead when it comes from behind */
    const int   goes = shoved ? (std::fabs(to) < PI * 0.35f ? FRONT : BACK) : std::fabs(to) < PI * 0.25f ? FRONT : std::fabs(to) > PI * 0.75f ? BACK : to > 0.0f ? LEFT : RIGHT;
    /* where his feet will be (the numbers of 2006): is there a floor, and nobody and nothing on it? */
    const float dist = goes == BACK ? 60.6f : goes == FRONT ? 43.3f : 49.6f, side = goes == FRONT ? 0.0f : goes == BACK ? PI : goes == LEFT ? PI * 0.5f : -PI * 0.5f, a = faces + to;
    float       at[4] = { he->m_trans[0] + std::sin(a) * dist, he->m_trans[1], he->m_trans[2] + std::cos(a) * dist, 1.0f };
    const bool  free = g_gamMan.pickSectaCell(at, 0) != nullptr && emyCanReach(he->m_trans, at) != 0 && strays::mayGo(he->m_trans, at) && !wallBetween(he->m_trans, at);
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (s_log)
        std::fprintf(stderr, "ror15stumbles %d %x weight %.2f, goes %d%s\n", gameStep(), oid, (double)heavy, goes, free ? "" : ", but something is in the way");
    float      rot[4] = { 0.0f, std::remainder(faces + to - side, 2.0f * PI), 0.0f, 0.0f };
    g_gamMan.setObjRot(oid, rot);               /* he is turned by it, so that he goes exactly that way; the motion blends in */
    unsigned   other = 0;
    if (free && g_gamMan.testHitAt(at, oid, 0, 0, nullptr) == 0)
        return goes;
    if (free && !blows::shoves())
        return STAGGERS;                        /* another one stands there and holds him */
    if (free)                                   /* a push: he takes that one along */
    {
        float best = 90.0f;
        for (EmyMain *emy : g_emyManager.m_emy)
        {
            float there[4] = {};
            if (emy == nullptr || emy->GetOid() == oid || g_gamMan.getAchr(emy->GetOid()) == nullptr)
                continue;
            emy->getBasePos(there);
            if (const float gap = std::hypot(there[0] - at[0], there[2] - at[2]); gap < best)
            {
                best = gap;
                other = emy->GetOid();
            }
        }
        if (other == 0)
            return STAGGERS;
        balance::thrown(other, INTO_WALL);
    }
    debug::tell(other != 0 ? "He falls against another one" : "He is thrown against something and falls");
    balance::thrown(oid, INTO_WALL);
    standsStill((int)WALL_STANDS);
    makeNoise(he->m_trans, 500.0f);
    return behind ? ON_HIS_FACE : ON_HIS_BACK;
}

int bent(unsigned oid)
{
    const auto it = s_blows.find(actorOf(oid));
    const int  since = it != s_blows.end() ? gameStep() - it->second.frame : -1;
    float      most = 0.0f;
    for (const Bends &b : ALL)
        if (since >= 0 && since < (int)std::size(SPRING) && b.part == it->second.part)
            most = std::max(most, std::fabs(b.degrees * it->second.much * SPRING[since]));
    return (int)std::lround(most);
}

int turned(unsigned oid)
{
    const auto it = s_turned.find(actorOf(oid));
    return it != s_turned.end() ? (int)std::lround(it->second) : 0;
}

/* The angle between a bone before and after, by the matrices that are drawn. */
static float angle(const sceVu0FMATRIX &a, const sceVu0FMATRIX &b)
{
    float trace = 0.0f;
    for (int i = 0; i < 3; i++)
        trace += (a[i][0] * b[i][0] + a[i][1] * b[i][1] + a[i][2] * b[i][2]) / std::max(std::hypot(a[i][0], a[i][1], a[i][2]) * std::hypot(b[i][0], b[i][1], b[i][2]), 0.01f);
    return std::acos(std::clamp((trace - 1.0f) * 0.5f, -1.0f, 1.0f)) * 180.0f / PI;
}

static void bendNow(DogActor *who, unsigned char *poses, int count);

/* His head goes to what he has noticed (stealth.cpp), the neck with it. */
static void turnsHead(DogActor *who, unsigned char *poses, int count)
{
    const float way = headOf(who);
    if (way == 0.0f || who->getNodeMatrixPtr(0) == nullptr)
        return;
    for (const auto &[bone, part] : { std::pair("Bip01 Neck", 0.4f), std::pair("Bip01 Head", 0.6f) })
    {
        const int node = who->getNodeIndexByName(bone), place = placeInPose(who, node, count);
        if (place < 0)
            continue;
        sceVu0FMATRIX m;
        who->getNodeWorldMatrix(m, node);
        const float half = way * part * 0.5f, s = std::sin(half);
        float       own[3];
        for (int i = 0; i < 3; i++)
            own[i] = m[i][1] / std::max(std::hypot(m[i][0], m[i][1], m[i][2]), 0.01f);
        Q &turn = *reinterpret_cast<Q *>(poses + place * RECORD + TURN);
        turn = times(turn, Q{ own[0] * s, own[1] * s, own[2] * s, std::cos(half) });
    }
}

void bend(DogActor *who, unsigned char *poses, int count)
{
    turnsHead(who, poses, count);
    static const bool s_tested = std::getenv("ROR15_ASK") != nullptr;
    const auto        it = s_blows.find(who);
    if (it == s_blows.end())
        return;
    if (!s_tested)
    {
        bendNow(who, poses, count);
        return;
    }
    struct alignas(16) Bones { sceVu0FMATRIX m[256]; };
    static Bones     s_before, s_after;
    const hits::Part part = it->second.part;
    i3mPoseToMatrices(poses, s_before.m, who->m_assign_tbl);
    bendNow(who, poses, count);
    i3mPoseToMatrices(poses, s_after.m, who->m_assign_tbl);
    float &most = s_turned[who] = 0.0f;
    for (const Bends &b : ALL)
        if (const int node = b.part == part ? who->getNodeIndexByName(b.bone) : -1; node >= 0 && node < 256 && placeInPose(who, node, count) >= 0)
            most = std::max(most, angle(s_before.m[node], s_after.m[node]));
}

static void bendNow(DogActor *who, unsigned char *poses, int count)
{
    const auto it = s_blows.find(who);
    if (it == s_blows.end())
        return;
    const Blow &blow = it->second;
    const int   since = gameStep() - blow.frame;
    if (since < 0 || since >= (int)std::size(SPRING) || feel().enemy_reacts == 0.0f || who->getNodeMatrixPtr(0) == nullptr)
    {
        s_blows.erase(it);
        return;
    }
    for (const Bends &b : ALL)
    {
        const int node = b.part == blow.part ? who->getNodeIndexByName(b.bone) : -1, place = placeInPose(who, node, count);
        if (place < 0)
            continue;
        float bone[3];
        pointsTo(who, node, b.to, bone);
        const float *w = blow.way;
        float        axis[3] = { bone[1] * w[2] - bone[2] * w[1], bone[2] * w[0] - bone[0] * w[2], bone[0] * w[1] - bone[1] * w[0] };       /* around it the bone's end goes with the blow */
        const float  long_ = std::hypot(axis[0], axis[1], axis[2]);
        if (long_ < 0.1f)                       /* struck along the bone */
            continue;
        sceVu0FMATRIX m;
        who->getNodeWorldMatrix(m, node);
        const float half = b.degrees * blow.much * SPRING[since] * PI / 360.0f, s = std::sin(half);
        float       own[3];
        for (int i = 0; i < 3; i++)             /* the same axis, as the bone itself sees it */
            own[i] = (m[i][0] * axis[0] + m[i][1] * axis[1] + m[i][2] * axis[2]) / long_ / std::max(std::hypot(m[i][0], m[i][1], m[i][2]), 0.01f);
        Q &turn = *reinterpret_cast<Q *>(poses + place * RECORD + TURN);
        turn = times(turn, Q{ own[0] * s, own[1] * s, own[2] * s, std::cos(half) });
    }
}
} // namespace ror15::reacts
