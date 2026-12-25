/* Somebody who plays the boss as he is meant to be played: for the test that he can be beaten without being hit. "lead boss" in ask.cpp.
 * It sees only what a player sees (what he does, where he looks) and answers no sooner than somebody can. */
#include "ror15/boss.h"

#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"
#include "ror15/ask.h"
#include "ror15/fights.h"
#include "ror15/ror15.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace ror15::boss
{
namespace
{
constexpr int REACTS = 9;                       /* steps: 0.3 s */
enum { CROSS = 5, CIRCLE = 7, L1 = 8, R1 = 10, L3 = 14 };

struct Stick
{
    unsigned char *x, *y;
    float          heading;
    void push(float way, float how) const
    {
        *x = (unsigned char)std::clamp(127.5f + std::sin(way - heading) * how * 127.5f, 0.0f, 255.0f);
        *y = (unsigned char)std::clamp(127.5f - std::cos(way - heading) * how * 127.5f, 0.0f, 255.0f);
    }
};

/* The way that leads farthest from him, and isn't into a corner. */
float wayOut(const float *me, const float *his)
{
    static float s_way;
    float        best = -1e9f, way = s_way;
    for (int i = 0; i < 16; i++)
    {
        const float a = (float)i * 0.3927f;
        float       free = 0.0f;
        for (float d = 50.0f; d <= 250.0f; d += 50.0f)
        {
            const float to[4] = { me[0] + std::sin(a) * d, me[1], me[2] + std::cos(a) * d, 1.0f };
            if (g_gamMan.pickSectaCell(const_cast<float *>(to), 0) == nullptr || emyCanReach(me, to) == 0)
                break;
            free = d;
        }
        const float to[2] = { me[0] + std::sin(a) * free, me[2] + std::cos(a) * free };
        const float worth = std::hypot(to[0] - his[0], to[1] - his[2]) + free * 0.4f + std::cos(a - s_way) * 40.0f - (free < 60.0f ? 400.0f : 0.0f);
        if (worth > best)
        {
            best = worth;
            way = a;
        }
    }
    return s_way = way;
}

/* What somebody does who isn't perfect. Decided once for each of his blows, so that a fight with the same number goes the same way. */
enum Answer { WELL, BLOCKS, ASIDE_, LATE, EARLY, GREEDY };
int      s_errs, s_blocks;
unsigned s_dice = 1;

int percent()
{
    s_dice = s_dice * 1103515245u + 12345u;
    return (int)((s_dice >> 16) % 100);
}

std::vector<int> s_food;

/* She opens the bag and eats, when a third is left. The bag stops the world, so it can be at any moment in which she isn't hit. */
void eats(const MagLifePC &pc)
{
    static int s_calm;
    u_short    life = 0, full = 0;
    g_gamMan.getPcParam(0x1b, &life);
    g_gamMan.getPcParam(0x1c, &full);
    s_calm = pc.m_state >= 1 && pc.m_state <= 6 ? s_calm + 1 : 0;
    if (s_food.empty() || s_calm < 12 || life == 0 || life > full * 35 / 100)
        return;
    const auto one = std::max_element(s_food.begin(), s_food.end());
    life = (u_short)std::min((int)full, (int)life + (int)full * *one / 100);
    g_gamMan.setPcParam(0x1b, &life);
    std::fprintf(stderr, "ror15person %d eats %d percent, %d left\n", g_magSystem.m_frame, *one, (int)s_food.size() - 1);
    s_food.erase(one);
}

Answer chooses()
{
    if (percent() < s_errs)
        return percent() < 45 ? LATE : percent() < 60 ? EARLY : GREEDY;
    if (percent() < s_blocks)
        return percent() < 25 ? ASIDE_ : BLOCKS;
    return WELL;
}
} // namespace

void person(int errs, int blocks, unsigned seed)
{
    s_errs = errs;
    s_blocks = blocks;
    s_dice = seed * 7919u + 1u;
}

void carries(const std::vector<int> &food)
{
    s_food = food;
}

/* Imps, pigs and goats. She goes for the nearest one, strikes while nobody lifts an arm, and answers the blow she sees coming. */
bool leadCrowd(MagLifePC &pc, unsigned *buttons, unsigned char *stick_x, unsigned char *stick_y)
{
    static unsigned s_oid;
    static int      s_last = -100, s_since, s_press, s_rests;
    static Answer   s_answer;
    static bool     s_stepped;
    if (pc.m_actor == nullptr)
        return true;
    eats(pc);
    s_press++;
    if (pc.m_state == 8)                        /* held: five or six tugs a second */
    {
        *buttons |= s_press % 5 < 2 ? 1u << CROSS : 0u;
        return true;
    }
    const float *me = pc.m_actor->m_trans;
    EmyMain     *next = nullptr, *comes = nullptr;
    float        near = 1.0e6f, blow = 230.0f, to[4] = {}, from[4] = {};
    int          around = 0;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        u_short left = 0;
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || emy->m_emy_out == nullptr)
            continue;
        g_gamMan.getObjParam(emy->GetOid(), 0x1b, &left);
        if (left == 0)
            continue;
        float at[4] = {};
        emy->getBasePos(at);
        const float gap = std::hypot(at[0] - me[0], at[2] - me[2]);
        around += gap < 160.0f;
        if (gap < near)
            near = gap, next = emy, std::copy_n(at, 3, to);
        const bool strikes = (emy->m_state == 3 && emy->m_emy_out->m_step >= 1) || emy->m_state == 13;
        if (strikes && gap < blow)
            blow = gap, comes = emy, std::copy_n(at, 3, from);
    }
    float heading = pc.m_scene->m_camera_entity.getRotY();
    viewRotY(&heading);
    const Stick stick = { stick_x, stick_y, heading };
    if (comes != nullptr)
    {
        if (comes->GetOid() != s_oid || g_magSystem.m_frame - s_last > 6 || g_magSystem.m_frame < s_last)
        {
            s_oid = comes->GetOid();
            s_since = 0;
            s_answer = chooses();
            s_stepped = false;
        }
        s_last = g_magSystem.m_frame;
        s_since++;
        const int at = s_answer == LATE ? REACTS * 2 + 4 : s_answer == EARLY ? 2 : REACTS;
        if (s_answer != GREEDY)
        {
            *buttons |= 1u << R1;
            if (s_answer == BLOCKS || s_answer == ASIDE_)
                *buttons |= s_since >= REACTS ? 1u << CIRCLE : 0u;
            else if (s_since >= at && !s_stepped)
            {
                stick.push(wayOut(me, from), 1.0f);
                *buttons |= 1u << L1;
                s_stepped = s_since > at + 2;
            }
            return true;
        }
    }
    if (next == nullptr)
        return true;
    const float back = std::fabs(std::remainder(std::atan2(to[0] - me[0], to[2] - me[2]) - pc.m_actor->m_rotate[1], 6.2831853f));
    if (breathLeft() >= 0.0f && breathLeft() < 0.15f)
        s_rests = 45;
    if (s_rests > 0 && near > 60.0f)            /* out of breath, and she knows it */
    {
        s_rests--;
        stick.push(wayOut(me, to), 0.7f);
        return true;
    }
    s_rests = std::max(s_rests - 1, 0);
    if (around > 2 && s_press % 60 < 20 && s_answer != GREEDY)      /* too many at once: she makes room */
        stick.push(wayOut(me, to), 1.0f);
    else if (near > 85.0f)
    {
        static char s_order[48];
        static long s_steps;
        if (s_steps % 30 == 0 || near < 150.0f)             /* he moves: the way to him is looked for once a second */
        {
            std::snprintf(s_order, sizeof(s_order), "go to %.0f %.0f", (double)to[0], (double)to[2]);
            s_steps = 0;
        }
        const GoStep go = near < 150.0f ? GoStep{} : goStep(s_order, s_steps++);
        stick.push(go.push > 0.0f ? go.way : std::atan2(to[0] - me[0], to[2] - me[2]), 1.0f);
    }
    else
    {
        *buttons |= 1u << R1 | (s_press % 9 < 2 && back < 2.2f ? 1u << CROSS : 0u);
        if (back >= 2.2f)
            stick.push(std::atan2(to[0] - me[0], to[2] - me[2]), 0.6f);
    }
    return true;
}

bool lead(MagLifePC &pc, unsigned *buttons, unsigned char *stick_x, unsigned char *stick_y)
{
    eats(pc);
    static const char *s_did = "";
    static int         s_for, s_press;
    static bool        s_dodged, s_greedy;
    static Answer      s_answer;
    const Sign         sign = boss::sign();
    if (sign.part == 0 || pc.m_actor == nullptr)
        return true;
    EmyMain *emy = nullptr;
    for (EmyMain *one : g_emyManager.m_emy)
        if (one != nullptr && one->GetType() == 6)
            emy = one;
    if (emy == nullptr || g_gamMan.getActorNo(emy->GetOid()) < 0)
        return true;
    s_for = std::strcmp(s_did, sign.does) == 0 && sign.since >= s_for ? sign.since : 0;
    if (s_for == 0)
    {
        s_dodged = false;
        s_answer = chooses();
        s_greedy = percent() < s_errs;
        if (s_errs + s_blocks > 0 && std::strcmp(sign.does, "strikes") == 0)
        {
            static constexpr const char *SAY[] = { "steps away", "blocks", "turns it aside", "steps too late", "steps too early", "strikes back" };
            std::fprintf(stderr, "ror15person %d %s\n", g_magSystem.m_frame, SAY[s_answer]);
        }
    }
    s_did = sign.does;
    s_press++;
    const DogActor &him = g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(emy->GetOid())];
    const float    *his = him.m_trans, *me = pc.m_actor->m_trans;
    const float     x = his[0] - me[0], z = his[2] - me[2], gap = std::hypot(x, z), to = std::atan2(x, z);
    const float     sees = std::fabs(std::remainder(std::atan2(-x, -z) - const_cast<DogActor &>(him).getRotY(), 6.2831853f));       /* 0: he looks at her */
    float           heading = pc.m_scene->m_camera_entity.getRotY();
    viewRotY(&heading);
    const Stick stick = { stick_x, stick_y, heading };
    const auto  is = [&](const char *what) { return std::strcmp(sign.does, what) == 0; };
    const auto  away = [&](float how, bool sprints) { stick.push(wayOut(me, his), how); if (sprints) *buttons |= 1u << L3; };
    const auto  dodge = [&]                     /* the weapon up, the stick away from him, L1 */
    {
        *buttons |= 1u << R1;
        stick.push(wayOut(me, his), 1.0f);
        if (!s_dodged)
            *buttons |= 1u << L1;
        s_dodged = true;
    };
    const auto strikes = [&](float how)
    {
        if (gap > 82.0f)
            stick.push(to, how);
        else
            *buttons |= 1u << R1 | (s_press % 6 < 2 ? 1u << CROSS : 0u);
    };
    if (is("strikes") || is("grabs"))
    {
        *buttons |= 1u << R1;                   /* the guard first: without it there is no dodge */
        const bool close = gap < (is("grabs") ? 125.0f : 190.0f);
        const bool seen = sign.since >= REACTS;
        const Answer how = is("grabs") && s_answer != LATE && s_answer != GREEDY ? WELL : s_answer;
        if (how == BLOCKS && seen && sign.comes > -4)
            *buttons |= 1u << CIRCLE;
        else if (how == ASIDE_ && seen && sign.comes <= 2 && sign.comes > -4)
            *buttons |= 1u << CIRCLE;
        else if (how == GREEDY && close)
            strikes(1.0f);
        else if (close && seen && (how == LATE ? sign.comes <= -1 : how == EARLY || (how == WELL && sign.comes > 0 && sign.comes <= 4)))
            dodge();
    }
    else if (sign.part == 4 && is("rests"))     /* nothing hurts him now: only away, and with breath left for the next dodge */
    {
        if (breathLeft() < 0.0f || breathLeft() > 0.3f)
            away(1.0f, breathLeft() > 0.6f);
        else
            *buttons |= 1u << R1;
    }
    else if (is("rests") || is("falls") || is("is worn out"))
    {
        if (sign.left > (s_greedy ? 1 : gap > 82.0f ? 16 : 14))
            strikes(1.0f);
        else                                    /* too late for another one */
            *buttons |= 1u << R1;
    }
    else if (is("changes") || is("comes") || is("waits"))
    {
        if (gap < 260.0f)
            *buttons |= 1u << R1;
        if (gap < 190.0f)
            away(1.0f, false);
    }
    else if (is("seeks") || is("looks"))        /* from behind, quietly */
    {
        if (sees > 1.7f)
            strikes(gap > 200.0f ? 0.7f : 0.45f);
        else if (gap < 330.0f)
            away(0.6f, false);
    }
    else if (gap < 190.0f)                      /* he is upon her */
        *buttons |= 1u << R1;
    else
        away(1.0f, is("runs") && breathLeft() > 0.5f);
    return true;
}
} // namespace ror15::boss
