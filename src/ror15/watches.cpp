/* The mended rabbit watches (watches.h).
 *
 * Left and right are those of the picture she is seen in, so it is right in all three views: whoever is on her left as the player sees it is on the rabbit's left on the paper. Up is further away than
 * she is, down is nearer to the camera, which behind her and through her eyes means behind her back. Brown isn't watched: he belongs to her. */
#include "ror15/watches.h"

#include "ror15/child.h"
#include "ror15/feel.h"
#include "ror15/hide.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ror15::watches
{
namespace
{
constexpr float NEAR = 1000.0f, STOREY = 220.0f;                /* cm: nobody further away than that, and nobody on another floor */
constexpr const char *RABBIT = "flat-rabbit-mended";

const char *s_way = "ahead";                                    /* where it looked the moment before she opened the bag: in there the camera is another one */

struct Somebody { float away = NEAR, x = 0.0f, z = 0.0f; const char *who = "nobody"; };

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }

Somebody nearest()
{
    Somebody   one;
    const float *she = her()->m_trans;
    const auto takes = [&](const float *at, const char *who) {
        const float away = std::hypot(at[0] - she[0], at[2] - she[2]);
        if (away < one.away && away > 1.0f && std::fabs(at[1] - she[1]) < STOREY)
            one = { away, at[0] - she[0], at[2] - she[2], who };
    };
    for (SeqNode<ACHRstat *> *node = g_gamMan.m_achrList.m_used.begin(); node != g_gamMan.m_achrList.m_used.end(); node = node->m_next)
    {
        ACHRstat *who = node->m_data;
        if (who->m_actor < 0 || who == g_gamMan.m_pcPtr || who == g_gamMan.m_dogPtr || g_magSystem.m_scene.m_actors[who->m_actor].isHide())
            continue;
        bool enemy = false, lives = true;
        for (EmyMain *emy : g_emyManager.m_emy)
            if (emy != nullptr && emy->GetOid() == who->m_oid)
            {
                u_short life = 0;
                g_gamMan.getObjParam(who->m_oid, 0x1b, &life);
                enemy = true, lives = life != 0;
            }
        float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        who->getPos(at);
        if (lives && (enemy || (short)who->m_kind != -1))       /* -1: scenery that moves */
            takes(at, enemy ? "enemy" : "somebody");
    }
    for (const auto &at : child::around())
        takes(at.data(), "child");
    if (float at[3]; hide::nears(at))                           /* also behind the next door: then it looks at the door */
        takes(at, "boy");
    return one;
}

const char *way(const Somebody &one)
{
    if (one.away >= NEAR)
        return "ahead";
    /* the camera's right and its way ahead, along the floor: what a step to there changes in the picture */
    const float *she = her()->m_trans, x[3] = { she[0] + 100.0f, she[1], she[2] }, z[3] = { she[0], she[1], she[2] + 100.0f };
    float        o[4], ox[4], oz[4];
    toClip(she, o), toClip(x, ox), toClip(z, oz);
    const float right[2] = { ox[0] - o[0], oz[0] - o[0] }, ahead[2] = { ox[3] - o[3], oz[3] - o[3] };
    const float wide = std::hypot(right[0], right[1]), deep = std::hypot(ahead[0], ahead[1]);
    if (wide < 0.001f || deep < 0.001f)                         /* no picture yet, or one from straight above */
        return "ahead";
    const float a = (one.x * right[0] + one.z * right[1]) / wide, b = (one.x * ahead[0] + one.z * ahead[1]) / deep;
    return std::fabs(a) > std::fabs(b) * 0.8f ? (a < 0.0f ? "left" : "right") : b > 0.0f ? "up" : "down";
}
} // namespace

void step()
{
    if ((int)g_magSystem.m_scene.m_menu_id == -1)               /* no page of the game's is open */
        s_way = her() != nullptr ? way(nearest()) : "ahead";
}

std::string picture(const std::string &name)
{
    if (name != RABBIT || feel().rabbit_watches == 0.0f)
        return name;
    const std::string to = s_way;
    return to == "ahead" ? name : name + "-" + to;
}

void facts(std::map<std::string, std::string> *f)
{
    if (her() == nullptr)
        return;
    const Somebody one = nearest();
    char           away[16];
    std::snprintf(away, sizeof(away), "%.0f", (double)one.away);
    (*f)["rabbit.looks"] = feel().rabbit_watches != 0.0f ? s_way : "ahead";
    (*f)["rabbit.at"] = one.who;
    (*f)["rabbit.away"] = away;
}
} // namespace ror15::watches
