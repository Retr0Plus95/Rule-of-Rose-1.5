/* Locking on: while the weapon is up, the nearest in front of her; right stick or mouse to the
 * next one; the same in all three views. She keeps facing him, a step to his side goes round him, and the two new views look at him.
 *
 * No button of its own: raising the weapon is it. Never through a wall, never on a dead one, never in a scene. One that has fallen keeps
 * it as long as nobody else is near, so she can stamp on him.
 *
 * The game already had the half of this: beginAttack chooses the nearest one as the weapon goes up (m_target_no), and she turns to him
 * once. Then he walks on, and she goes on looking at where he was. */
#include "ror15/controls.h"
#include "ror15/lockon.h"
#include "ror15/tuned.h"

#include "bed/bedpad.h"
#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "ror15/boss.h"
#include "ror15/feel.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/ui.h"
#include "utl/utlgame.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace ror15::lockon
{
namespace
{
constexpr float PI = 3.14159265f;
TUNED float SEES = 800.0f, KEEPS = 1000.0f, BESIDE = 200.0f;        /* cm: one that far away; the one she has; one behind her */
TUNED float IN_THE_DARK = 260.0f;                                   /* a boss who hides in the dark is only felt when he is close */
constexpr int   BLIND = 30, DOWN = 45;                                  /* steps out of sight, or on the floor with another one near, until she looks for the next */
constexpr int   HURT = 45;                                             /* steps he stays the one while a blow has her, and nobody asks here */
TUNED float TURNS = 0.32f;                                          /* radians a step */

unsigned s_who, s_last;                 /* now; and the one before the weapon went down */
int      s_lastAt = -1000, s_unseen, s_down, s_tickAt = -1000;
bool     s_frontOnly, s_stickRests = true;
int      s_next, s_up;                  /* asked for: to the right 1, to the left -1; up, down */
float    s_push[2];
int      s_pushRests;
float    s_ring;                        /* how far away he is while she goes round him; 0: she doesn't */
int      s_ringAt = -1000;

const Forgets s_forgets([] { s_last = 0, s_lastAt = -1000; });          /* the one she fought before */

float wrap(float a)
{
    return std::remainder(a, 2.0f * PI);
}

bool on()
{
    return feel().lock_on != 0.0f;
}

EmyMain *find(unsigned oid)
{
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && emy->GetOid() == oid && g_gamMan.getAchr(oid) != nullptr && g_gamMan.getActorNo(oid) >= 0)
            return emy;
    return nullptr;
}

struct One
{
    unsigned oid;
    float    at[4];
    float    away, turn;                /* from her: cm, and radians from the way she looks */
    bool     stands;
};

/* Everybody she could be locked on, walls not looked at yet: a ray costs time. */
std::vector<One> all(MagLifePC *pc, float front)
{
    std::vector<One> out;
    const float     *me = pc->m_actor->m_trans;
    const bool       dark = boss::fights() && boss::light() < 0.6f;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || g_gamMan.getActorNo(emy->GetOid()) < 0)
            continue;
        One     one = {};
        u_short life = 0;
        one.oid = emy->GetOid();
        g_gamMan.getObjParam(one.oid, 0x1b, &life);
        if (life == 0 || g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(one.oid)].isHide())
            continue;
        emy->getBasePos(one.at);
        one.at[3] = 1.0f;
        one.away = std::hypot(one.at[0] - me[0], one.at[2] - me[2]);
        one.turn = wrap(std::atan2(one.at[0] - me[0], one.at[2] - me[2]) - front);
        one.stands = g_emyManager.testEmyHittable(one.oid);
        if (one.away <= (dark ? IN_THE_DARK : KEEPS) && std::fabs(one.at[1] - me[1]) < 250.0f)
            out.push_back(one);
    }
    return out;
}

/* The way that counts as "in front": where the player looks, else where she does. */
float front(MagLifePC *pc)
{
    float yaw = 0.0f;
    return viewRotY(&yaw) ? yaw : pc->m_actor->m_rotate[1];
}

/* The nearest in front of her. One at the side counts as further away, one behind her only when he is close. */
unsigned nearest(MagLifePC *pc, unsigned but)
{
    std::vector<std::pair<float, const One *>> order;
    const std::vector<One>                     here = all(pc, front(pc));
    for (const One &one : here)
    {
        const float side = std::fabs(one.turn) / (PI * 0.5f);
        if (one.oid == but || one.away > SEES || (side > 1.0f && (s_frontOnly || one.away > BESIDE)))
            continue;
        order.emplace_back(one.away + 130.0f * side * side + (one.stands ? 0.0f : 250.0f) - (one.oid == s_last && gameStep() - s_lastAt < 60 ? 150.0f : 0.0f), &one);
    }
    std::sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &[much, one] : order)
        if (!wallBetween(pc->m_actor->m_trans, one->at))
            return one->oid;
    return 0;
}

/* The next one that way. In the new views it goes round her, in the classic one across the picture, as it is seen. */
unsigned next(MagLifePC *pc, int right, int up)
{
    const std::vector<One> here = all(pc, front(pc));
    const auto             now = std::find_if(here.begin(), here.end(), [](const One &one) { return one.oid == s_who; });
    if (now == here.end())
        return 0;
    const bool       round = moves::viewTurns();
    DogCamera       &cam = g_magSystem.m_scene.m_camera_entity;
    const float      yaw = cam.getRotY();
    const auto       place = [&](const One &one, float *x, float *y) {           /* in the classic picture; y down */
        const float dx = one.at[0] - cam.m_trans[0], dz = one.at[2] - cam.m_trans[2];
        const float deep = std::max(dx * std::sin(yaw) + dz * std::cos(yaw), 30.0f);
        *x = (dx * std::cos(yaw) - dz * std::sin(yaw)) / deep;
        *y = (one.at[1] - cam.m_trans[1]) / deep;
    };
    float x = 0.0f, y = 0.0f;
    place(*now, &x, &y);
    std::vector<std::pair<float, const One *>> order;
    for (const One &one : here)
    {
        if (one.oid == s_who || !one.stands || one.away > SEES)
            continue;
        if (round)
        {
            const float to = wrap(one.turn - now->turn) * (float)right;
            order.emplace_back(right == 0 ? std::fabs(to) : to > 0.0f ? to : to + 2.0f * PI, &one);
            continue;
        }
        float ox = 0.0f, oy = 0.0f;
        place(one, &ox, &oy);
        const float gx = ox - x, gy = oy - y, far = std::max(std::hypot(gx, gy), 0.001f), along = (gx * (float)right - gy * (float)up) / far;
        order.emplace_back(along > 0.3f ? far / along : 100.0f - far * -along, &one);          /* nobody there: the outermost on the other side */
    }
    std::sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &[much, one] : order)
        if (!wallBetween(pc->m_actor->m_trans, one->at))
            return one->oid;
    return 0;
}

void changes(unsigned to, const char *why)
{
    if (to == s_who)
        return;
    std::fprintf(stderr, "ror15lock %d %x, %s\n", gameStep(), to, why);
    s_who = to;
    s_unseen = s_down = 0;
    s_ring = 0.0f;
}

/* A push of the right stick, once until it rests again. */
void stick(const BedPad *pad)
{
    const float x = pad->getRightX(), y = pad->getRightY(), much = std::hypot(x, y);
    if (much < 0.35f)
        s_stickRests = true;
    if (much < 0.65f || !s_stickRests)
        return;
    s_stickRests = false;
    s_next = std::fabs(x) >= std::fabs(y) ? (x > 0.0f ? 1 : -1) : 0;
    s_up = s_next != 0 ? 0 : y < 0.0f ? 1 : -1;
}
} // namespace

unsigned who()
{
    return on() && gameStep() - s_tickAt <= HURT && find(s_who) != nullptr ? s_who : 0;
}

bool at(float *trunk)
{
    if (who() == 0 || find(s_who) == nullptr)
        return false;
    float pos[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    g_magSystem.m_scene.m_pc.getTargetSpinePos(pos, s_who, 0);
    std::copy_n(pos, 3, trunk);
    return true;
}

void turnsAway()
{
    if (who() == 0)
        return;
    changes(0, "she turns around");
    s_last = 0;
    s_frontOnly = true;
}

bool toward(unsigned oid, float *to)
{
    EmyMain *emy = oid != 0 ? find(oid) : nullptr;
    if (emy == nullptr || g_magSystem.m_scene.m_pc.m_actor == nullptr)
        return false;
    float        at[4] = {};
    const float *me = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    emy->getBasePos(at);
    if (std::hypot(at[0] - me[0], at[2] - me[2]) < 12.0f)
        return false;
    *to = std::atan2(at[0] - me[0], at[2] - me[2]);
    return true;
}

/* The nearest behind her back; one more to the side counts as further away. The one she fights now is before her. */
unsigned behind(MagLifePC *pc, float *to)
{
    if (!on())
        return 0;
    std::vector<std::pair<float, const One *>> order;
    const std::vector<One>                     here = all(pc, pc->m_actor->m_rotate[1]);
    for (const One &one : here)
    {
        const float side = (PI - std::fabs(one.turn)) / (PI * 0.5f);
        if (one.oid == who() || one.away > SEES || side > 0.88f)
            continue;
        order.emplace_back(one.away + 130.0f * side * side + (one.stands ? 0.0f : 250.0f), &one);
    }
    std::sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &[much, one] : order)
        if (!wallBetween(pc->m_actor->m_trans, one->at) && toward(one->oid, to))
            return one->oid;
    return 0;
}

void over(unsigned oid)
{
    changes(oid, "she turns round to him");
    s_tickAt = gameStep();
    s_frontOnly = false;
}

/* A hand moves the mouse a little all the time: only a clear pull to one side counts, and once. */
void pushed(float right, float down)
{
    s_pushRests = std::max(s_pushRests - 1, 0);
    s_push[0] = s_push[0] * 0.8f + right;
    s_push[1] = s_push[1] * 0.8f + down;
    const bool across = std::fabs(s_push[0]) >= std::fabs(s_push[1]);
    if (s_pushRests > 0 || std::fabs(s_push[across ? 0 : 1]) < 0.22f)
        return;
    s_next = across ? (s_push[0] > 0.0f ? 1 : -1) : 0;
    s_up = across ? 0 : s_push[1] < 0.0f ? 1 : -1;
    s_push[0] = s_push[1] = 0.0f;
    s_pushRests = 9;
}

void tick(MagLifePC *pc, BedPad *pad)
{
    const int  state = pc->m_state;
    const bool up = on() && pc->m_stance != 0 && (state == 5 || state == 6 || state == 10 || state == 11) && pc->m_mode != 1 && pc->m_mode != 3 && !sceneRuns();
    stick(pad);
    if (!up)
    {
        if (s_who != 0 && on() && state > 6 && !sceneRuns() && gameStep() - s_tickAt <= HURT)
            return;                         /* she is hit, or thrown: he is still the one */
        if (s_who != 0)
        {
            s_last = s_who;
            s_lastAt = gameStep();
            changes(0, "the weapon goes down");
        }
        if (pc->m_stance == 0)
            s_frontOnly = false;
        s_next = s_up = 0;
        return;
    }
    s_tickAt = gameStep();
    if (s_who != 0)
    {
        const std::vector<One> here = all(pc, front(pc));
        const auto             now = std::find_if(here.begin(), here.end(), [](const One &one) { return one.oid == s_who; });
        if (now == here.end())
        {
            const unsigned gone = s_who;
            changes(nearest(pc, gone), "the last one is gone");
        }
        else
        {
            s_unseen = gameStep() % 5 != 0 ? s_unseen : wallBetween(pc->m_actor->m_trans, now->at) ? s_unseen + 5 : 0;
            s_down = now->stands ? 0 : s_down + 1;
            if (s_unseen >= BLIND)
                changes(nearest(pc, s_who), "a wall is between them");
            else if (s_down >= DOWN && s_down % 10 == 0)
            {
                const unsigned other = nearest(pc, s_who);
                const auto     he = std::find_if(here.begin(), here.end(), [&](const One &one) { return one.oid == other; });
                if (he != here.end() && he->stands && he->away < 400.0f)
                    changes(other, "the last one is down");
            }
        }
    }
    if (s_who == 0 && (gameStep() % 4 == 0 || pc->m_mode_frame <= 1))
        changes(nearest(pc, 0), "the nearest");
    if (s_who != 0 && (s_next != 0 || s_up != 0))
        if (const unsigned other = next(pc, s_next, s_up); other != 0)
        {
            changes(other, s_next > 0 ? "to the right" : s_next < 0 ? "to the left" : s_up > 0 ? "further up" : "further down");
            controls::did(controls::NEXT_DOES);
        }
    s_next = s_up = 0;
    if (s_who == 0)
        return;
    pc->m_target_no = (int)s_who;
    if ((state != 5 && state != 6) || moves::freeEyes())        /* a blow turns her by itself; through her eyes the view does */
        return;
    float     at[4] = {};
    DogActor *she = pc->m_actor;
    find(s_who)->getBasePos(at);
    if (std::hypot(at[0] - she->m_trans[0], at[2] - she->m_trans[2]) < 12.0f)
        return;
    const float off = wrap(std::atan2(at[0] - she->m_trans[0], at[2] - she->m_trans[2]) - she->m_rotate[1]);
    const float step = std::clamp(off * 0.45f, -TURNS, TURNS), now = wrap(she->m_rotate[1] + step);
    she->m_rotate[1] = now >= PI ? -PI : now;
    she->m_dirty = 1;
    she->addBaseRotY(step);
}

float round(float heading, bool walks)
{
    EmyMain *emy = who() != 0 ? find(s_who) : nullptr;
    if (emy == nullptr)
        return heading;
    float        at[4] = {};
    const float *me = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    emy->getBasePos(at);
    const float away = std::hypot(at[0] - me[0], at[2] - me[2]), to = std::atan2(at[0] - me[0], at[2] - me[2]), off = wrap(heading - to);
    const float beside = std::fabs(std::fabs(off) - PI * 0.5f);
    if (away < 40.0f || beside > 0.6f)
    {
        s_ring = 0.0f;
        return heading;
    }
    if (gameStep() - s_ringAt > 3)
        s_ring = 0.0f;
    s_ringAt = gameStep();
    s_ring = s_ring == 0.0f ? away : s_ring;
    const float closer = std::clamp((away - s_ring) / 40.0f, -0.4f, 0.4f), side = off > 0.0f ? 1.0f : -1.0f;
    /* at a slant it is the stick's own way again, little by little: it used to jump by a third of a right angle there */
    const float rounds = !walks || feel().light_feet == 0.0f ? 1.0f : std::clamp((0.6f - beside) / 0.3f, 0.0f, 1.0f);
    const float way = wrap(heading + rounds * wrap(to + side * (PI * 0.5f - closer) - heading));
    return way >= PI ? -PI : way;
}

int pick(const UtlEnemyInfoBuf &all, int nearest)
{
    if (who() == 0)
        return nearest;
    for (int i = 0; i < all.m_count; i++)
        if (all.m_info[i].m_obj_id == s_who)
            return nearest < 0 || all.m_info[i].m_dist <= 200.0f ? i : nearest;        /* he is out of reach, and another one isn't */
    return nearest;
}

/* A small ring, drawn by hand, on the middle of him. */
void draw()
{
    static float    s_shown;
    static unsigned s_on;
    static ImVec2   s_at;
    float           trunk[4] = { 0.0f, 0.0f, 0.0f, 1.0f }, c[4];
    ImVec2          a, b;
    const float     dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
    if (!at(trunk) || (int)g_magSystem.m_scene.m_menu_id != -1 || sceneRuns())
    {
        s_shown = std::max(s_shown - 6.0f * dt, 0.0f);
        s_on = s_shown > 0.0f ? s_on : 0;
        return;
    }
    toClip(trunk, c);
    if (c[3] <= 1.0f)
        return;
    ui::picture(&a, &b);
    const ImVec2 now(a.x + (c[0] / c[3] + 1.0f) * 0.5f * (b.x - a.x), a.y + (c[1] / c[3] + 1.0f) * 0.5f * (b.y - a.y));
    if (now.x < a.x || now.x > b.x || now.y < a.y || now.y > b.y)
        return;
    const float u = (b.y - a.y) / 720.0f, follow = s_on == 0 || s_shown <= 0.0f ? 1.0f : std::min(1.0f, dt * 26.0f);
    s_on = s_who;                               /* it goes over to the next one, it doesn't jump */
    s_at = ImVec2(s_at.x + (now.x - s_at.x) * follow, s_at.y + (now.y - s_at.y) * follow);
    s_shown = std::min(s_shown + 5.0f * dt, 1.0f);
    const float size = std::clamp(2600.0f / c[3], 8.0f, 17.0f) * u * (1.6f - 0.6f * s_shown);
    const int   beat = (int)(ImGui::GetTime() * 5.0);
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    for (int layer = 0; layer < 2; layer++)     /* dark below, so it is seen on white cloth as well */
    {
        const ImU32 color = crayon::faded(layer == 0 ? IM_COL32(20, 14, 12, 255) : crayon::CHALK, s_shown * (layer == 0 ? 0.35f : 0.75f));
        ImVec2      from;
        for (int i = 0; i <= 11; i++)           /* a little more than once round, and not quite back where it began */
        {
            const float  way = -1.9f + (float)i * 0.62f, far = size * (0.94f + 0.02f * (float)i + 0.05f * crayon::wobble(beat, i));
            const ImVec2 to(s_at.x + std::cos(way) * far, s_at.y + std::sin(way) * far);
            if (i > 0)
                draw->AddLine(from, to, color, (layer == 0 ? 4.4f : 2.2f) * u);
            from = to;
        }
    }
}
} // namespace ror15::lockon
