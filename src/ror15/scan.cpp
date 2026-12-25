/* Facts before tuning: what the disc says about an enemy, and what its moves really do. Nothing here changes anything. */
#include "ror15/scan.h"
#include "ror15/balance.h"
#include "ror15/hits.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <vector>

namespace ror15::scan
{
namespace
{
std::vector<hits::Bone> s_was;
float                   s_from[4], s_faces;
int                     s_motion = -1, s_step;
const EmyMain          *s_who;

std::string line(const char *format, ...)
{
    char    out[400];
    va_list args;
    va_start(args, format);
    std::vsnprintf(out, sizeof(out), format, args);
    va_end(args);
    return out;
}

DogActor *actorOf(EmyMain *emy)
{
    const int no = g_gamMan.getAchr(emy->GetOid()) != nullptr ? g_gamMan.getActorNo(emy->GetOid()) : -1;
    return no < 0 ? nullptr : &g_magSystem.m_scene.m_actors[no];
}

int number(unsigned oid, int which)
{
    u_short v = 0;
    g_gamMan.getObjParam(oid, which, &v);
    return v;
}
} // namespace

std::string enemies()
{
    std::string all;
    std::vector<int> told;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        DogActor *actor = emy != nullptr ? actorOf(emy) : nullptr;
        if (actor == nullptr)
            continue;
        const unsigned        oid = emy->GetOid();
        ACHRstat             *achr = g_gamMan.getAchr(oid);
        std::vector<hits::Bone> bones = hits::body(g_gamMan.getActorNo(oid), 0.0f);
        float top = 0.0f, trunk = 0.0f;
        for (const hits::Bone &b : bones)
        {
            top = std::max({ top, actor->m_trans[1] - b.a[1] + b.radius, actor->m_trans[1] - b.b[1] + b.radius });
            trunk = std::max(trunk, b.radius);
        }
        all += line("  scan enemy type=%d kind=%x oid=%x life=%d most=%d strength=%d armour=%d", emy->GetType(), (unsigned)(u_short)emy->m_name, oid, number(oid, 0x1b), number(oid, 0x1c),
                    number(oid, 0x1d), number(oid, 0x1e));
        float sees = 0.0f, mind = 0.0f;
        achr->getParam(0x5f, &sees);
        achr->getParam(0x5b, &mind);
        all += line(" sees=%.0f p5b=%.2f p5a=%d p5e=%d p63=%d p68=%d p69=%d row=%d holds=%x attr=%x,%x", (double)sees, (double)mind, number(oid, 0x5a), number(oid, 0x5e), number(oid, 0x63),
                    number(oid, 0x68), number(oid, 0x69), number(oid, 0x6a), number(oid, 0x66), achr->m_attr[0], achr->m_attr[1]);
        all += line(" tall=%.0f thick=%.0f pace=%.2f state=%d x=%.0f z=%.0f\n", (double)top, (double)trunk, (double)emy->m_agl, emy->GetState(), (double)actor->m_trans[0], (double)actor->m_trans[2]);
        if (std::find(told.begin(), told.end(), emy->GetType()) != told.end())
            continue;
        told.push_back(emy->GetType());
        for (int i = 0; i < actor->m_max_motion; i++)
        {
            const char *name = actor->m_motion_data[i].m_i3m_root != nullptr ? actor->getMotionName(i) : nullptr;
            if (name != nullptr)
                all += line("  scan move type=%d n=%d name=%s frames=%.0f\n", emy->GetType(), i, name, (double)actor->getMotionLength(i) * 60.0);
        }
    }
    return all.empty() ? "  scan nobody\n" : all;
}

void begins(EmyMain *emy, int motion)
{
    s_motion = motion;
    s_who = emy;
    s_step = 0;
    s_was.clear();
    if (const DogActor *actor = actorOf(emy); actor != nullptr)
    {
        std::copy_n(actor->m_trans, 3, s_from);
        s_faces = const_cast<DogActor *>(actor)->getRotY();
    }
}

/* ahead and aside are seen from where it stood when the move began: that is what somebody before it has to get out of. */
void step(EmyMain *emy)
{
    DogActor *actor = actorOf(emy);
    if (actor == nullptr || s_motion < 0 || emy != s_who)
        return;
    const std::vector<hits::Bone> now = hits::body(g_gamMan.getActorNo(emy->GetOid()), 0.0f);
    const float s = std::sin(s_faces), c = std::cos(s_faces);
    const auto  ahead = [&](const float *at) { return (at[0] - s_from[0]) * s + (at[2] - s_from[2]) * c; };
    const auto  aside = [&](const float *at) { return (at[0] - s_from[0]) * c - (at[2] - s_from[2]) * s; };
    float       fast = 0.0f, far = 0.0f, side = 0.0f, high = 0.0f, low = 1.0e6f;
    int         node = -1;
    for (std::size_t i = 0; i < now.size() && s_was.size() == now.size(); i++)
        for (const auto &[is, was] : { std::pair{ now[i].a, s_was[i].a }, std::pair{ now[i].b, s_was[i].b } })
        {
            const float v = std::hypot(is[0] - was[0], is[1] - was[1], is[2] - was[2]);
            if (v < 6.0f)
                continue;
            const float up = actor->m_trans[1] - is[1];
            low = std::min(low, up);
            high = std::max(high, up);
            side = std::max(side, std::fabs(aside(is)));
            if (ahead(is) + now[i].radius > far)
                far = ahead(is) + now[i].radius;
            if (v > fast)
            {
                fast = v;
                node = now[i].node;
            }
        }
    if (s_step == 1)                            /* its own way from the first to the last picture, whether the game uses that or not */
    {
        float way[4] = {}, turn[4] = {}, hips[4] = {};
        actor->getMotionMove(0.0f, actor->getMotionLength(s_motion) * 60.0f - 0.1f, way, turn, hips);
        std::fprintf(stderr, "scan way n=%d ahead=%.0f aside=%.0f\n", s_motion, (double)way[2], (double)way[0]);
    }
    std::fprintf(stderr, "scan pose n=%d step=%d frame=%.0f fast=%.1f node=%s reach=%.0f side=%.0f low=%.0f high=%.0f gone=%.0f turned=%.0f\n", s_motion, s_step++, (double)actor->getMotionFrame(),
                 (double)fast, node >= 0 ? static_cast<DogModel *>(actor)->getNodeName(node) : "-", (double)far, (double)side, low > high ? 0.0 : (double)low, (double)high,
                 (double)ahead(actor->m_trans), (double)(std::remainder(actor->getRotY() - s_faces, 6.2831853f) * 57.2958f));
    s_was = now;
}
} // namespace ror15::scan
