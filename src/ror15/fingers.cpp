/* See fingers.h. The shape comes from mods/ror15/hand.rh15, written by art/hands/make_hands.py in the tools folder; how far the fingers
 * bend, for each weapon, stands in mods/ror15/grips.txt and is read again when it changes. */
#include "ror15/fingers.h"
#include "ror15/tuned.h"

#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/fists.h"
#include "ror15/ror15.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <string>

namespace ror15::fingers
{
namespace
{
constexpr int   JOINTS = 16;                            // the wrist, then thumb, index, middle, ring and little finger with three each
TUNED float DEGREE = 0.017453293f;

using Turn = std::array<float, 12>;                     // three rows of a turn, each with its shift

struct Joint { int parent; float from[3], to[3]; };
struct Point { float place[3], facing[3], uv[2], share[4]; unsigned char joint[4]; };
static_assert(sizeof(Joint) == 28 && sizeof(Point) == 52);

std::vector<Joint>          s_joint;
std::vector<Point>          s_point;
std::vector<unsigned short> s_corner[2];
std::vector<float>          s_uv;
const void                 *s_skin;
Hand                        s_hand[2];
bool                        s_there;

void load()
{
    const std::vector<unsigned char> file = ownFile("hand.rh15");
    std::uint32_t head[6];
    if (file.size() < 28 || std::memcmp(file.data(), "RH15", 4) != 0)
        return;
    std::memcpy(head, file.data() + 4, sizeof(head));
    const auto [version, points, triangles, joints, wide, high] = head;
    const size_t needs = 28 + (size_t)joints * sizeof(Joint) + (size_t)points * sizeof(Point) + (size_t)triangles * 6 + (size_t)wide * high * 3;
    if (version != 1 || joints != JOINTS || points > 65535 || triangles > 100000 || wide > 4096 || high > 4096 || file.size() != needs)
    {
        std::fprintf(stderr, "ror15hands: our file is broken, the disc's hands are used\n");
        return;
    }
    const unsigned char *at = file.data() + 28;
    const auto take = [&at](void *to, size_t bytes) { std::memcpy(to, at, bytes); at += bytes; };
    s_joint.resize(joints);
    take(s_joint.data(), joints * sizeof(Joint));
    s_point.resize(points);
    take(s_point.data(), points * sizeof(Point));
    s_corner[0].resize((size_t)triangles * 3);
    take(s_corner[0].data(), (size_t)triangles * 6);
    for (const Point &p : s_point)
        for (int k = 0; k < 4; k++)
            if (p.joint[k] >= JOINTS)
                return;
    for (const unsigned short c : s_corner[0])
        if (c >= points)
            return;
    s_corner[1] = s_corner[0];
    for (size_t i = 0; i < s_corner[1].size(); i += 3)  /* the left hand is the mirror image */
        std::swap(s_corner[1][i + 1], s_corner[1][i + 2]);
    for (Point &p : s_point)                            /* the wrist: as slim as the disc's, and not far up the arm, which bends in its sleeve */
    {
        const float slim = 0.80f + 0.20f * std::clamp(p.place[0] / 3.5f, 0.0f, 1.0f);
        p.place[1] *= slim, p.place[2] *= slim;
        if (p.place[0] < 0.0f)
            p.place[0] *= 0.4f;
    }
    for (const Point &p : s_point)
        s_uv.insert(s_uv.end(), p.uv, p.uv + 2);
    std::vector<unsigned char> picture((size_t)wide * high * 4, 255);
    for (size_t i = 0; i < (size_t)wide * high; i++)
        std::memcpy(&picture[i * 4], at + i * 3, 3);
    s_skin = RosePan_RendererCreateImageTexture(picture.data(), (int)wide, (int)high);
    s_there = s_skin != nullptr;
    std::fprintf(stderr, "ror15hands: our own, %u points, %u triangles%s\n", points, triangles, s_there ? "" : ", but no picture");
}

Turn round(const float *spot, const float axis[3], float angle)
{
    const float c = std::cos(angle), s = std::sin(angle), k = 1.0f - c, x = axis[0], y = axis[1], z = axis[2];
    Turn t = {c + x * x * k, x * y * k - z * s, x * z * k + y * s, 0, y * x * k + z * s, c + y * y * k, y * z * k - x * s, 0,
              z * x * k - y * s, z * y * k + x * s, c + z * z * k, 0};
    for (int r = 0; r < 3; r++)
        t[r * 4 + 3] = spot[r] - (t[r * 4] * spot[0] + t[r * 4 + 1] * spot[1] + t[r * 4 + 2] * spot[2]);
    return t;
}

Turn after(const Turn &a, const Turn &b)                // first b, then a
{
    Turn t;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++)
            t[r * 4 + c] = a[r * 4] * b[c] + a[r * 4 + 1] * b[4 + c] + a[r * 4 + 2] * b[8 + c] + (c == 3 ? a[r * 4 + 3] : 0.0f);
    return t;
}

void cross(const float a[3], const float b[3], float out[3])
{
    const float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
    const float len = std::max(1e-6f, std::sqrt(x * x + y * y + z * z));
    out[0] = x / len, out[1] = y / len, out[2] = z / len;
}

/* In degrees, knuckle to tip. Relaxed: a hand that hangs. Fist: nothing in it. Grip: round a handle about as thick as a broom's. */
struct Grip { float finger[3], over, thumb[3], back = 0, at = 81; };
/* over: how far the thumb comes across the palm. back: the hand bent back at the wrist. at: so far the disc has turned its one finger bone
 * when the hand is closed like this; round a handle 158 degrees, measured on the iron pipe, and our three joints add up to the same */
Grip                s_relaxed = {{10, 18, 10}, 18, {4, 8, 8}}, s_fist = {{68, 88, 52}, 56, {10, 26, 34}}, s_round = {{50, 55, 55}, 44, {6, 20, 26}, -12, 158};
std::map<int, Grip> s_weapon;                           /* those that lie in her hand in a way of their own */

void grips()
{
    const std::vector<unsigned char> file = ownFile("grips.txt");
    std::istringstream               lines(std::string(file.begin(), file.end()));
    s_weapon.clear();
    for (std::string line, name; std::getline(lines, line);)
    {
        std::istringstream in(line);
        Grip               g;
        if (!(in >> name) || name[0] == '#' || !(in >> g.finger[0] >> g.finger[1] >> g.finger[2] >> g.over >> g.thumb[0] >> g.thumb[1] >> g.thumb[2]))
            continue;
        if (!(in >> g.back >> g.at) || g.at < 10.0f)
            g.back = 0, g.at = 81;
        if (name == "relaxed" || name == "fist" || name == "round")
            (name == "relaxed" ? s_relaxed : name == "fist" ? s_fist : s_round) = g;
        else
            s_weapon[(int)std::strtol(name.c_str(), nullptr, 16)] = g;
    }
}

constexpr float EACH[4] = {0.90f, 1.0f, 1.06f, 1.12f};  // the little finger closes furthest

void bend(float closed, const Grip &shut, std::array<Turn, JOINTS> &all)
{
    static const float across[3] = {1, 0, 0};
    all[0] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    for (int finger = 0; finger < 5; finger++)
        for (int k = 0; k < 3; k++)
        {
            const int    i = 1 + finger * 3 + k;
            const Joint &j = s_joint[(size_t)i];
            const float  way[3] = {j.to[0] - j.from[0], j.to[1] - j.from[1], j.to[2] - j.from[2]};
            float        axis[3], angle;
            Turn         own;
            if (finger == 0)                            /* the thumb: over to the fingers first, then it bends */
            {
                static const float inward[3] = {0, 0.45f, -0.9f};
                cross(way, inward, axis);
                angle = s_relaxed.thumb[k] + (shut.thumb[k] - s_relaxed.thumb[k]) * closed;
                own = round(j.from, axis, angle * DEGREE);
                if (k == 0)
                    own = after(round(j.from, across, -(s_relaxed.over + (shut.over - s_relaxed.over) * closed) * DEGREE), own);
            }
            else
            {
                static const float palm[3] = {0, 1, 0};
                cross(way, palm, axis);
                angle = s_relaxed.finger[k] + (shut.finger[k] - s_relaxed.finger[k]) * closed;
                own = round(j.from, axis, angle * EACH[finger - 1] * DEGREE);
            }
            all[(size_t)i] = after(all[(size_t)j.parent], own);
        }
}
} // namespace

int step()
{
    return gameStep();
}

bool own()
{
    static bool s_tried;
    if (feel().own_hands == 0.0f && !fists::real())
        return false;
    if (!s_tried)
    {
        s_tried = true;
        load();
    }
    static int s_wait;
    if (s_there && s_wait-- <= 0)
    {
        s_wait = 600;
        grips();
    }
    return s_there;
}

Hand &hand(int side, const float *wrist, const float *finger)
{
    Hand &out = s_hand[side];
    out.points = (int)s_point.size();
    out.triangles = (int)(s_corner[0].size() / 3);
    out.uv = s_uv.data();
    out.corner = s_corner[side].data();
    out.skin = s_skin;
    out.place.resize(s_point.size() * 3);
    out.facing.resize(s_point.size() * 3);
    out.colour.resize(s_point.size() * 4);

    float along = 0, out_of_palm = 0;                   /* where the disc's finger bone points, seen from the hand */
    for (int c = 0; c < 3; c++)
        along += finger[c] * wrist[c], out_of_palm += finger[c] * wrist[4 + c];
    float turned = std::atan2(out_of_palm, along) / DEGREE;
    if (turned < -90.0f)                                /* closed further than half round */
        turned += 360.0f;
    std::array<Turn, JOINTS> all;
    const int  holds = side == 0 ? debug::inHand() : 0;
    const auto its = s_weapon.find(holds);
    const Grip &grip = its != s_weapon.end() ? its->second : holds != 0 && holds != 0xa00 ? s_round : s_fist;
    const float closed = std::clamp(turned / grip.at, -0.25f, 1.15f);
    bend(closed, grip, all);
    static const float acrossHand[3] = {0, 0, 1};
    const Turn         back = round(s_joint[0].from, acrossHand, -grip.back * std::clamp(closed, 0.0f, 1.0f) * DEGREE);

    const float mirror = side == 0 ? 1.0f : -1.0f;
    for (size_t i = 0; i < s_point.size(); i++)
    {
        const Point &p = s_point[i];
        float        at[3] = {}, up[3] = {};
        for (int k = 0; k < 4 && p.share[k] > 0.0f; k++)
        {
            const Turn &t = all[p.joint[k]];
            for (int r = 0; r < 3; r++)
            {
                at[r] += p.share[k] * (t[r * 4] * p.place[0] + t[r * 4 + 1] * p.place[1] + t[r * 4 + 2] * p.place[2] + t[r * 4 + 3]);
                up[r] += p.share[k] * (t[r * 4] * p.facing[0] + t[r * 4 + 1] * p.facing[1] + t[r * 4 + 2] * p.facing[2]);
            }
        }
        if (grip.back != 0.0f)                          /* the wrist itself stays in the sleeve */
        {
            const float much = std::clamp((p.place[0] + 0.5f) / 3.5f, 0.0f, 1.0f), a[3] = {at[0], at[1], at[2]}, u[3] = {up[0], up[1], up[2]};
            for (int r = 0; r < 3; r++)
            {
                at[r] += much * (back[r * 4] * a[0] + back[r * 4 + 1] * a[1] + back[r * 4 + 2] * a[2] + back[r * 4 + 3] - a[r]);
                up[r] += much * (back[r * 4] * u[0] + back[r * 4 + 1] * u[1] + back[r * 4 + 2] * u[2] - u[r]);
            }
        }
        at[2] *= mirror, up[2] *= mirror;
        float len = 0;
        for (int c = 0; c < 3; c++)
        {
            out.place[i * 3 + c] = at[0] * wrist[c] + at[1] * wrist[4 + c] + at[2] * wrist[8 + c] + wrist[12 + c];
            out.facing[i * 3 + c] = up[0] * wrist[c] + up[1] * wrist[4 + c] + up[2] * wrist[8 + c];
            len += out.facing[i * 3 + c] * out.facing[i * 3 + c];
        }
        len = std::max(1e-6f, std::sqrt(len));
        for (int c = 0; c < 3; c++)
            out.facing[i * 3 + c] /= len;
    }
    return out;
}
} // namespace ror15::fingers
