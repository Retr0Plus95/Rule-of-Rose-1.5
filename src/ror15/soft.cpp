/* From one move into the next (soft.h). In 2006 most motions blend, but some simply replace each other: turning right around while she
 * runs, both halves of it, and an arm was somewhere else from one picture to the next. Here what is left of the old pose fades out,
 * while the new motion runs from its first step on: nothing starts later. The bones only turn, so they keep their lengths. */
#include "ror15/soft.h"
#include "ror15/feel.h"
#include "ror15/ror15.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "dog/dogactor.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

namespace ror15
{
namespace
{
constexpr int   RECORD = 0x30, TURN = 0x10;                 /* a node's place, turn and size */
constexpr float LEFT[] = { 0.80f, 0.56f, 0.33f, 0.15f, 0.04f };             /* of the old pose, in the steps after a change */
constexpr int   STEPS = 5;

struct Q
{
    float x, y, z, w;
};
Q     times(Q a, Q b)
{
    return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
             a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}
Q     back(Q a) { return { -a.x, -a.y, -a.z, a.w }; }
float angle(Q a, Q b)
{
    return 2.0f * std::acos(std::min(std::fabs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w), 1.0f));
}
/* That part of a turn. */
Q part(Q a, float much)
{
    if (a.w < 0.0f)
        a = { -a.x, -a.y, -a.z, -a.w };
    const float half = std::acos(std::min(a.w, 1.0f)), s = std::sin(half);
    if (s < 1.0e-4f)
        return { 0.0f, 0.0f, 0.0f, 1.0f };
    const float k = std::sin(half * much) / s;
    return { a.x * k, a.y * k, a.z * k, std::cos(half * much) };
}

struct Node
{
    Q     raw, shown, old;          /* as the motion has it, as it was drawn, what is left of the pose before */
    float moves, moved;             /* in this step and in the one before, radians */
};
std::vector<Node> s_nodes;
const DogActor   *s_who;
float             s_heading;
int               s_frame = -10, s_motion = -1, s_since = STEPS;
} // namespace

void softPose(DogActor *who, unsigned char *poses, int count)
{
    if (feel().soft_moves == 0.0f || who != g_magSystem.m_scene.m_pc.m_actor || g_magSystem.m_frame - controlFrame() > 45)
        return;
    const int  frame = g_magSystem.m_frame, motion = who->getMotionNo();
    const auto turn = [&](int i) -> Q & { return *reinterpret_cast<Q *>(poses + i * RECORD + TURN); };
    if (frame != s_frame)
    {
        const bool knows = s_who == who && frame == s_frame + 1 && (int)s_nodes.size() == count;
        const bool changes = knows && motion != s_motion && who->getBlendInRate() >= 1.0f;     /* the game blends most of them by itself */
        s_nodes.resize((std::size_t)count);
        for (int i = 0; i < count; i++)
        {
            Node       &node = s_nodes[(std::size_t)i];
            const float moves = knows ? angle(node.raw, turn(i)) : 0.0f;
            node.moved = s_since > 0 || !changes ? node.moves : node.moved;
            node.moves = moves;
            node.raw = turn(i);
        }
        s_since = !knows ? STEPS : changes ? 0 : s_since + 1;
        if (changes)
        {   /* what a limb does at its own speed is no jump: only the rest of the way is faded */
            const float turned = std::remainder(who->m_rotate[1] - s_heading, 6.2831853f);
            float       most = 0.0f;
            int   where = 0;
            for (int i = 0; i < count; i++)
            {
                Node &node = s_nodes[(std::size_t)i];
                /* a motion that turned her hands its turn over to where she looks: the topmost bone turns back by as much, around its own
                 * upright axis. Seen from outside nothing changes, so the old pose goes along */
                if (i == 0 && std::fabs(turned) > 0.02f)
                {
                    const Q was = node.shown;
                    for (const float half : { turned * 0.5f, turned * -0.5f })
                        for (const Q by : { Q{ 0.0f, 0.0f, std::sin(half), std::cos(half) }, Q{ 0.0f, std::sin(half), 0.0f, std::cos(half) } })
                            for (const Q goes : { times(by, was), times(was, by) })
                                if (angle(goes, node.raw) < angle(node.shown, node.raw) - 0.01f)
                                    node.shown = goes;
                }
                const Q     all = times(node.shown, back(node.raw));
                const float far = angle(node.shown, node.raw), over = std::max(far - 1.1f * node.moved, 0.0f);
                node.old = part(all, far > 0.01f ? over / far : 0.0f);
                if (over > most)
                    most = over, where = i;
            }
            static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
            if (s_log)
                std::fprintf(stderr, "ror15soft %d %s -> %s: %.2f at node %d, turned %.2f\n", frame, s_motion >= 0 ? who->m_motion_data[s_motion].m_name : "?", motion >= 0 ? who->m_motion_data[motion].m_name : "?", most, where, turned);
        }
        s_heading = who->m_rotate[1];
        s_who = who;
        s_frame = frame;
        s_motion = motion;
    }
    for (int i = 0; i < count; i++)
    {
        Node &node = s_nodes[(std::size_t)i];
        if (s_since < STEPS)
            turn(i) = times(part(node.old, LEFT[s_since]), turn(i));
        node.shown = turn(i);
    }
}

bool outOfNothing(const DogActor *who)
{
    if ((who->m_mode & 2) == 0 || who->m_motion_prev.m_no != 0 || who->m_motion.m_no == 0 || who->m_max_motion < 2)
        return false;
    const auto ends = [&](int motion, const char *end) {
        const char *name = who->m_motion_data[motion].m_name;
        const auto  long_ = name != nullptr ? std::strlen(name) : 0;
        return long_ >= std::strlen(end) && std::strcmp(name + long_ - std::strlen(end), end) == 0;
    };
    return ends(0, "_base") && ends(1, "_wait");
}
} // namespace ror15
