/* The lengths and the bends of her limbs (limbs.h). */
#include "ror15/limbs.h"
#include "ror15/ror15.h"
#include "ror15/acts.h"
#include "ror15/carry.h"
#include "ror15/skirt.h"
#include "ror15/tuned.h"
#include "ror15/witness.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "dog/dogactor.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

namespace ror15::limbs
{
namespace
{
constexpr int  JOINTS = 14, BONES = 9;
const char *const NAMES[JOINTS] = { "Bip01 R UpperArm", "Bip01 R Forearm", "Bip01 R Hand", "Bip01 L UpperArm", "Bip01 L Forearm", "Bip01 L Hand", "Bip01 R Thigh", "Bip01 R Calf", "Bip01 R Foot",
                                    "Bip01 L Thigh", "Bip01 L Calf", "Bip01 L Foot", "Bip01 Neck", "Bip01 Head" };
const int         BONE[BONES][2] = { { 0, 1 }, { 1, 2 }, { 3, 4 }, { 4, 5 }, { 6, 7 }, { 7, 8 }, { 9, 10 }, { 10, 11 }, { 12, 13 } };

const I3rRoot *s_root;
int            s_node[JOINTS], s_frame = -1, s_last = -1, s_steps, s_wrong;
float          s_rest[BONES], s_hinge[4][3], s_off, s_wrist, s_spread, s_swing, s_were[2][3], s_knee = -99.0f;
std::string    s_worst = "nowhere";
float          s_cross, s_twist, s_whirl, s_looked[3], s_turned[3], s_first[2];      /* turning: see legs() */
bool           s_marked;
Now            s_now;

float length(const float *a, const float *b)
{
    return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
}

void says(const char *what, int joint, float value)
{
    char text[160];
    std::snprintf(text, sizeof(text), "%s %s %.1f in step %d, state %d", NAMES[joint] + 6, what, value, gameStep(), (int)g_magSystem.m_scene.m_pc.m_state);
    s_worst = text;
    std::fprintf(stderr, "ror15limb %s\n", text);
}

/* Turning. Her ankles seen from above, across her hips: do her legs cross? How far does a foot on the ground point away from her hips? And how far have her head,
 * her chest and her hips turned, and how far ahead of her hips are the first two on the way? */
void legs(const DogActor *her, const float *nodes, const int *toes, const int *looks)
{
    const auto room = [&](const float *d) {
        float out[3];
        for (int i = 0; i < 3; i++)
            out[i] = d[0] * her->m_matrix[0][i] + d[1] * her->m_matrix[1][i] + d[2] * her->m_matrix[2][i];
        return std::array<float, 3>{ out[0], out[1], out[2] };
    };
    const auto between = [&](int a, int b) {
        const float *p = nodes + a * 16 + 12, *q = nodes + b * 16 + 12, d[3] = { q[0] - p[0], q[1] - p[1], q[2] - p[2] };
        return room(d);
    };
    const auto wrap = [](float a) { return std::remainder(a, 2.0f * 3.14159265f); };
    const auto hips = between(s_node[9], s_node[6]), feet = between(s_node[11], s_node[8]);
    const float wide = std::max(std::hypot(hips[0], hips[2]), 1.0f), faces = std::atan2(-hips[2], hips[0]);
    s_now.crosses = std::max(0.0f, -(feet[0] * hips[0] + feet[2] * hips[2]) / wide), s_now.twists = 0.0f;
    s_cross = std::max(s_cross, s_now.crosses);
    for (int side = 0; side < 2; side++)
    {
        const auto  foot = between(s_node[side == 0 ? 8 : 11], toes[side]);
        if (acts::stands(side) && std::hypot(foot[0], foot[2]) > 6.0f)
            s_now.twists = std::max(s_now.twists, std::fabs(wrap(std::atan2(foot[0], foot[2]) - faces)) * 57.29578f), s_twist = std::max(s_twist, s_now.twists);
    }
    for (int k = 0; k < 3; k++)
    {
        const auto  d = room(nodes + looks[k] * 16 + (k == 2 ? 8 : 4));
        const float now = std::atan2(d[0], d[2]);
        s_turned[k] = s_marked ? s_turned[k] + wrap(now - s_looked[k]) * 57.29578f : 0.0f;
        if (s_marked && k == 2)
            s_whirl = std::max(s_whirl, std::fabs(wrap(now - s_looked[k])) * 57.29578f);
        s_looked[k] = now;
    }
    s_marked = true;
    for (int k = 0; k < 2; k++)
        s_first[k] = std::max(s_first[k], (s_turned[k] - s_turned[2]) * (s_turned[2] < 0.0f ? -1.0f : 1.0f));
}
} // namespace

/* A fault on purpose, for tools/watcher.py planted: only in the bones that are measured here, never in the picture. 1: her right forearm is too long, 2: her left knee bends
 * forwards, 3: her right hand is turned right back, 4: her feet point backwards, 5: her right arm jumps every twentieth step, 6: her feet have changed places. */
TUNED float BREAK = -1.0f;                       /* -1: none */

const float *broken(DogActor *her, const float *nodes)
{
    static std::vector<float> s_all;
    s_all.assign(nodes, nodes + (std::size_t)her->m_i3r_root->m_item.getChildren()[3].getNumChild() * 16);
    const auto at = [&](int node) { return &s_all[(std::size_t)node * 16 + 12]; };
    const auto mirrored = [&](int root, int mid, int end) {     /* the end of a limb goes over to the other side of its first bone */
        const float *a = at(root), *b = at(mid);
        float       *p = at(end), along[3], on = 0.0f, all = 0.0f;
        for (int i = 0; i < 3; i++)
            along[i] = b[i] - a[i], all += along[i] * along[i], on += along[i] * (p[i] - b[i]);
        for (int i = 0; i < 3; i++)
            p[i] = b[i] + 2.0f * along[i] * on / std::max(all, 1.0f) - (p[i] - b[i]);
    };
    const int kind = (int)BREAK, toe[2] = { her->getNodeIndexByName("Bip01 R Toe0"), her->getNodeIndexByName("Bip01 L Toe0") };
    if (kind == 1)
        for (int i = 0; i < 3; i++)
            at(s_node[2])[i] += (at(s_node[2])[i] - at(s_node[1])[i]) * 0.15f;
    if (kind == 2)
        mirrored(s_node[9], s_node[10], s_node[11]);
    if (kind == 3)
        for (int i = 0; i < 3; i++)
            s_all[(std::size_t)s_node[2] * 16 + (std::size_t)i] = at(s_node[1])[i] - at(s_node[2])[i];
    for (int side = 0; side < 2 && kind == 4; side++)
        if (toe[side] >= 0)
            for (int i = 0; i < 3; i++)
                at(toe[side])[i] = 2.0f * at(s_node[side == 0 ? 8 : 11])[i] - at(toe[side])[i];
    if (kind == 5 && gameStep() % 20 == 0)
        for (int i = 0; i < 3; i++)
            at(s_node[1])[i] = 2.0f * at(s_node[0])[i] - at(s_node[1])[i];
    if (kind == 6)
        std::swap_ranges(at(s_node[8]), at(s_node[8]) + 3, at(s_node[11]));
    return s_all.data();
}

void look(DogActor *her, const float *nodes)
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (s_frame == gameStep())
        return;
    if (witness::on())
        carry::drawn(her, nodes);
    carry::look(her, nodes);
    skirt::look(her, nodes);
    if (s_root != her->m_i3r_root)
    {
        s_root = her->m_i3r_root;
        s_steps = 0;
        for (int i = 0; i < JOINTS; i++)
            s_node[i] = her->getNodeIndexByName(NAMES[i]);
        for (float(&hinge)[3] : s_hinge)
            std::fill_n(hinge, 3, 0.0f);
    }
    s_frame = gameStep();
    if (*std::min_element(s_node, s_node + JOINTS) < 0)
        return;
    if (BREAK > 0.0f && s_steps > 40)           /* first she learns how her limbs are */
        nodes = broken(her, nodes);
    const auto at = [&](int joint) { return nodes + s_node[joint] * 16 + 12; };
    s_now = Now();
    for (int i = 0; i < BONES; i++)
    {
        if (s_steps > 0)
            s_now.off = std::max(s_now.off, std::fabs(length(at(BONE[i][0]), at(BONE[i][1])) / std::max(s_rest[i], 1.0f) - 1.0f) * 100.0f);
        const float now = length(at(BONE[i][0]), at(BONE[i][1]));
        if (s_steps == 0)
            s_rest[i] = now;
        else if (const float off = std::fabs(now / std::max(s_rest[i], 1.0f) - 1.0f) * 100.0f; off > s_off)
        {
            s_off = off;
            if (off > 0.5f)
                says("is off by percent", BONE[i][0], off);
        }
    }
    s_steps++;
    /* elbows and knees: the axis they bend around, seen from the bone above, is learned while they are bent, and it never turns round */
    bool wrong = false;
    for (int k = 0; k < 4; k++)
    {
        const float *top = nodes + s_node[k * 3] * 16, *mid = at(k * 3 + 1), *end = at(k * 3 + 2);
        float        a[3], b[3], n[3], seen[3];
        const float  la = std::max(length(top + 12, mid), 1.0f), lb = std::max(length(mid, end), 1.0f);
        for (int i = 0; i < 3; i++)
            a[i] = (mid[i] - top[12 + i]) / la, b[i] = (end[i] - mid[i]) / lb;
        for (int i = 0; i < 3; i++)
            n[i] = a[(i + 1) % 3] * b[(i + 2) % 3] - a[(i + 2) % 3] * b[(i + 1) % 3];
        for (int i = 0; i < 3; i++)
            seen[i] = n[0] * top[i * 4] + n[1] * top[i * 4 + 1] + n[2] * top[i * 4 + 2];
        const float along = seen[0] * s_hinge[k][0] + seen[1] * s_hinge[k][1] + seen[2] * s_hinge[k][2], knows = std::hypot(s_hinge[k][0], s_hinge[k][1], s_hinge[k][2]);
        if (knows > 0.3f && along / knows < -0.15f)
        {
            wrong = true;
            if (s_wrong == 0)
                says("bends the wrong way:", k * 3 + 1, along / knows);
        }
        if (std::hypot(n[0], n[1], n[2]) > 0.3f)
            for (int i = 0; i < 3; i++)
                s_hinge[k][i] += (seen[i] - s_hinge[k][i]) * 0.03f;
    }
    s_wrong += wrong, s_now.wrong = wrong;
    for (int k = 0; k < 6; k += 3)                  /* the hand's first axis runs along its fingers */
    {
        const float *elbow = at(k + 1), *hand = nodes + s_node[k + 2] * 16;
        float        along = 0.0f;
        for (int i = 0; i < 3; i++)
            along += (hand[12 + i] - elbow[i]) * hand[i];
        const float bent = std::acos(std::clamp(along / std::max(length(hand + 12, elbow) * std::hypot(hand[0], hand[1], hand[2]), 0.001f), -1.0f, 1.0f)) * 180.0f / 3.14159265f;
        if (bent > s_wrist + 5.0f && bent > 80.0f)
            says("is bent by degrees", k + 2, bent);
        s_wrist = std::max(s_wrist, bent), s_now.wrist = std::max(s_now.wrist, bent);
    }
    float out = 1.0f;
    for (int k = 0; k < 6; k += 3)                  /* her model looks along z, x is to the side */
        out = std::min(out, (k == 0 ? 1.0f : -1.0f) * (at(k + 2)[0] - at(k)[0]) / std::max(length(at(k), at(k + 1)) + length(at(k + 1), at(k + 2)), 1.0f));
    s_spread = std::max(s_spread, out * 100.0f);
    for (int k = 0; k < 6; k += 3)
    {
        const float is[3] = { at(k + 1)[0] - at(k)[0], at(k + 1)[1] - at(k)[1], at(k + 1)[2] - at(k)[2] }, *was = s_were[k / 3];
        const float is_ = std::hypot(is[0], is[1], is[2]), was_ = std::hypot(was[0], was[1], was[2]);
        if (gameStep() - s_last == 1 && was_ > 1.0f)
        {
            const float by = std::acos(std::clamp((is[0] * was[0] + is[1] * was[1] + is[2] * was[2]) / std::max(is_ * was_, 0.001f), -1.0f, 1.0f)) * 180.0f / 3.14159265f;
            s_now.swing = std::max(s_now.swing, by);
            if (by > s_swing)
            {
                s_swing = by;
                if (by > 50.0f)
                    says("turned in one step by", k, by);
            }
        }
        std::copy_n(is, 3, s_were[k / 3]);
    }
    s_last = gameStep();
    const int toes[2] = { her->getNodeIndexByName("Bip01 R Toe0"), her->getNodeIndexByName("Bip01 L Toe0") };
    const int looks[3] = { s_node[13], her->getNodeIndexByName("Bip01 Spine1"), her->getNodeIndexByName("Bip01 Pelvis") };
    if (toes[0] >= 0 && toes[1] >= 0 && looks[1] >= 0 && looks[2] >= 0)
        legs(her, nodes, toes, looks);
    for (const int hip : { 6, 9 })
        s_knee = std::max(s_knee, at(hip)[1] - at(hip + 1)[1]);
    if (s_log)
    {
        std::fprintf(stderr, "ror15limbs %d %d %.1f %.1f %.3f", gameStep(), (int)g_magSystem.m_scene.m_pc.m_state, her->m_trans[0], her->m_trans[2], std::atan2(her->m_matrix[2][0], her->m_matrix[2][2]));
        /* seen the way she faces, but upright: running round a corner all of her leans, and her feet seemed to slide by as much */
        const float way = std::atan2(her->m_matrix[2][0], her->m_matrix[2][2]), s = std::sin(way), c = std::cos(way);
        const auto  says_ = [&](const float *p) {
            float d[3];
            for (int i = 0; i < 3; i++)
                d[i] = p[0] * her->m_matrix[0][i] + p[1] * her->m_matrix[1][i] + p[2] * her->m_matrix[2][i];
            std::fprintf(stderr, " %.1f %.1f %.1f", d[0] * c - d[2] * s, d[1], d[0] * s + d[2] * c);
        };
        for (int i = 0; i < JOINTS; i++)
            says_(at(i));
        /* how high the middle of her bones is over the floor, then her toes, and how much lower the ground is there: for tools/joints.py */
        std::fprintf(stderr, " %.1f", her->m_trans[1] - her->m_matrix[3][1]);
        for (const char *toe : { "Bip01 R Toe0", "Bip01 L Toe0" })
            if (const int node = her->getNodeIndexByName(toe); node >= 0)
            {
                float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
                her->getNodeWorldPos(at, node);
                says_(&nodes[node * 16 + 12]);
                std::fprintf(stderr, " %.1f", acts::ground(at[0], at[2], her->m_trans[1]) - her->m_trans[1]);
            }
        std::fprintf(stderr, "\n");
        /* which way her head, her chest and her hips point, degrees in the room: for tools/legs.py, which takes how each of them points while she walks straight on as 0 */
        std::fprintf(stderr, "ror15looks %d", gameStep());
        for (const char *name : { "Bip01 Head", "Bip01 Spine1", "Bip01 Pelvis" })
            if (const int node = her->getNodeIndexByName(name); node >= 0)
            {
                const float *a = nodes + node * 16 + (name[6] == 'P' ? 8 : 4);
                float        d[3];
                for (int i = 0; i < 3; i++)
                    d[i] = a[0] * her->m_matrix[0][i] + a[1] * her->m_matrix[1][i] + a[2] * her->m_matrix[2][i];
                std::fprintf(stderr, " %.1f", std::atan2(d[0], d[2]) * 57.29578f);
            }
        std::fprintf(stderr, "\n");
    }
}

void mark()
{
    s_off = 0.0f;
    s_wrong = 0;
    s_wrist = s_spread = s_swing = 0.0f;
    s_knee = -99.0f;
    s_worst = "nowhere";
    s_cross = s_twist = s_whirl = s_first[0] = s_first[1] = 0.0f;
    s_marked = false;
}

float crosses() { return s_cross; }
float twists() { return s_twist; }
float whirls() { return s_whirl; }
float headFirst() { return s_first[0]; }
float chestFirst() { return s_first[1]; }
float turned() { return s_marked ? std::fabs(s_turned[2]) : 0.0f; }

float off()
{
    return s_off;
}

int wrong()
{
    return s_wrong;
}

float wrist()
{
    return s_wrist;
}

float knee()
{
    return s_knee;
}

float spread()
{
    return s_spread;
}

float swing()
{
    return s_swing;
}

const Now  &now() { return s_now; }
std::string worst()
{
    return s_worst;
}
} // namespace ror15::limbs
