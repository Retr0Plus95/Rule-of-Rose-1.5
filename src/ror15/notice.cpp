/* What she notices. No sign lies over the picture: what can be picked up flickers as in 2006 (EffFindItem1), what she left and what fell from her too; she turns her
 * head to a thing or a place she can use, softly, never with somebody near; and through her own eyes, where nobody sees her head, the place glints faintly. */
#include "ror15/notice.h"

#include "ror15/about.h"
#include "ror15/acts.h"
#include "ror15/ajar.h"
#include "ror15/begs.h"
#include "ror15/child.h"
#include "ror15/dens.h"
#include "ror15/feel.h"
#include "ror15/kept.h"
#include "ror15/lost.h"
#include "ror15/tricks.h"
#include "ror15/lastly.h"
#include "ror15/sick.h"
#include "ror15/soothes.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/yard.h"

#include "dog/dogactor.h"
#include "eff/effman.h"
#include "game/gamman.h"
#include "game/gamtrg.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ror15::notice
{
namespace
{
constexpr float NEAR = 150.0f, KEEPS = 30.0f;               /* so far she notices something; and so much nearer another one has to be */
constexpr float SIDE = 1.15f, UP = 0.5f, BEHIND = 2.0f;     /* radians: how far her head turns, and from where on she doesn't twist her neck */
constexpr float SOFT = 0.09f, EYES = 142.0f;                /* a step's part of the way; how high her eyes are */
constexpr int   TIRED = 130, AGAIN = 45;                    /* steps: she doesn't stare; gone for so long, it is new again */

struct Sees
{
    int   kind = 0;                                         /* 1 a thing, 2 a place */
    float at[3] = {};
    float far = 1e9f;
};
struct Glitter
{
    std::array<float, 3> at;
    bool                 faint = false;
    int                  no = -1;
    const Eff0          *eff = nullptr;
};
Sees                 s_works, s_now;
int                  s_worksAt = -100, s_looks, s_goneAt = -1000;
float                s_yaw, s_pitch;
std::vector<Glitter> s_glitter;

const float *her() { return g_magSystem.m_scene.m_pc.m_actor->m_trans; }

float door(const float *mid)
{
    unsigned which = 0;
    return nearestDoor(mid[0], mid[1], &which);
}

/* The middle of a place; one without a place of its own is around an object. */
bool middle(const GamAreaTrg &t, float *mid)
{
    if ((t.m_flags & 0x40103) == 0)
    {
        const int actor = t.m_oid != 0 && g_gamMan.isObj(t.m_oid) != 0 ? g_gamMan.getActorNo(t.m_oid) : -1;
        if (actor < 0)
            return false;
        mid[0] = g_magSystem.m_scene.m_actors[actor].m_trans[0], mid[1] = g_magSystem.m_scene.m_actors[actor].m_trans[2];
        return true;
    }
    mid[0] = (t.m_rect[0] + t.m_rect[2]) * 0.5f, mid[1] = (t.m_rect[1] + t.m_rect[3]) * 0.5f;
    if ((t.m_flags & 0x40000) != 0)
        for (int i = 0; i < 2; i++)
            mid[i] = (t.m_rect[i] + t.m_rect[i + 2] + t.m_pt2[i] + t.m_pt3[i]) * 0.25f;
    return true;
}

void takes(Sees *best, int kind, float x, float y, float z)
{
    const float far = std::hypot(x - her()[0], z - her()[2]);
    const bool  same = kind == s_now.kind && std::hypot(x - s_now.at[0], z - s_now.at[2]) < 5.0f;
    const float least = counts(x, z) - (same ? KEEPS : 0.0f);
    if (far > NEAR + (same ? KEEPS : 0.0f) || std::fabs(y - her()[1]) > 260.0f || least >= best->far)
        return;
    *best = { kind, { x, y, z }, least };
}

/* The nearest thing or place that would do something. */
Sees looksFor(MagLifePC &pc)
{
    Sees  best;
    float at[4] = {};
    for (const auto &one : leftLying())
        takes(&best, 1, one[0], one[1] - 5.0f, one[2]);
    if (costLies(at))
        takes(&best, 1, at[0], at[1] - 5.0f, at[2]);
    MagLifePCItemData things[10] = {};
    for (int i = 0, many = pc.collectNearItems(NEAR, things, 10); i < many; i++)
        takes(&best, 1, things[i].m_pos[0], things[i].m_pos[1] - 5.0f, things[i].m_pos[2]);
    for (const lost::Lies &one : lost::lying(g_gamMan.getWrdNo()))
        takes(&best, 1, one.at[0], one.at[1] - 5.0f, one.at[2]);
    for (const auto sees : { yard::sees, dens::sees, kept::sees, tricks::sees, lastly::sees, begs::sees, soothes::sees, ajar::sees })
        if (sees(at))
            takes(&best, 2, at[0], at[1], at[2]);
    if (gameStep() - s_worksAt <= 1)
        takes(&best, 2, s_works.at[0], s_works.at[1], s_works.at[2]);
    return best;
}

bool ours(const Glitter &g)
{
    const EffMan &all = g_magSystem.m_scene.m_eff_man;
    const auto   *one = g.no >= 0 && all.m_eff[g.no] == g.eff ? dynamic_cast<const EffFindItem1 *>(all.m_eff[g.no]) : nullptr;     /* a new room throws them all away */
    return one != nullptr && one->m_pos[0] == g.at[0] && one->m_pos[2] == g.at[2];
}

void glitters(const std::vector<Glitter> &want)
{
    EffMan &all = g_magSystem.m_scene.m_eff_man;
    for (std::size_t i = s_glitter.size(); i-- > 0;)
    {
        const Glitter &g = s_glitter[i];
        const bool     there = ours(g);
        if (there && std::any_of(want.begin(), want.end(), [&](const Glitter &w) { return w.at == g.at && w.faint == g.faint; }))
            continue;
        if (there)
            all.release(g.no);
        s_glitter.erase(s_glitter.begin() + (long)i);
    }
    for (Glitter g : want)
    {
        if (std::any_of(s_glitter.begin(), s_glitter.end(), [&](const Glitter &w) { return w.at == g.at && w.faint == g.faint; }))
            continue;
        EffParam param;
        param.m_kind = 0x32;
        param.m_08 = 0;
        const float data[4] = { g.at[0], g.at[1], g.at[2], g.faint ? std::clamp(0.5f * std::hypot(g.at[0] - her()[0], g.at[2] - her()[2]), 25.0f, 70.0f) : 50.0f };
        std::copy_n(reinterpret_cast<const unsigned char *>(data), sizeof(data), reinterpret_cast<unsigned char *>(param.m_data));
        g.no = all.createEff(&param);
        if (g.no < 0)
            continue;
        g.eff = all.m_eff[g.no];
        s_glitter.push_back(g);
    }
}

void turnsHead(DogActor *she, bool may)
{
    float yaw = 0.0f, pitch = 0.0f;
    if (may && s_now.kind != 0 && s_looks < TIRED)
    {
        const float x = s_now.at[0] - her()[0], z = s_now.at[2] - her()[2];
        yaw = std::remainder(std::atan2(x, z) - she->m_rotate[1], 6.2831853f);
        pitch = std::clamp(-std::atan2(s_now.at[1] - (her()[1] - EYES), std::max(std::hypot(x, z), 30.0f)), -UP, UP);
        if (std::fabs(yaw) > BEHIND)
            yaw = pitch = 0.0f;
        yaw = std::clamp(yaw, -SIDE, SIDE);
    }
    s_yaw += (yaw - s_yaw) * SOFT;
    s_pitch += (pitch - s_pitch) * SOFT;
    child::gaze(she, s_yaw, s_pitch, she->m_rotate[1]);
}
} // namespace

float head()
{
    return s_yaw;
}

float counts(float x, float z)
{
    const float far = std::hypot(x - her()[0], z - her()[2]);
    float       eyes = g_magSystem.m_scene.m_pc.m_actor->m_rotate[1];
    viewNow(&eyes);
    return far < 30.0f ? far : far * (1.0f + std::fabs(std::remainder(std::atan2(x - her()[0], z - her()[2]) - eyes, 6.2831853f)));
}

bool asks(const GamAreaTrg &t, const float **pos)
{
    constexpr u_int CROSS = 0x10, OUTSIDE = 2, SEARCHES = 0x200, FIRED = 0x10000000, COUNTS = 0x4010000;     /* FIRED: it has, and does so again only after she has left it: the game has to see that she does */
    static float    s_at[4];
    const u_int     f = t.m_flags;
    float           mid[2];
    if ((feel().head_turns == 0.0f && feel().glints == 0.0f) || (f & CROSS) == 0 || (f & (OUTSIDE | SEARCHES | FIRED)) != 0 || (f & COUNTS) == 0x4000000 || !middle(t, mid) ||
        g_magSystem.m_pad_ref[0].m_pad->m_trig != 0 || crossLingers() || t.m_entry == 0 || (g_gamMan.m_flags2 & 3) != 0 ||
        std::hypot(mid[0] - (*pos)[0], mid[1] - (*pos)[2]) > NEAR + KEEPS || door(mid) < 60.0f)
        return false;
    std::copy_n(*pos, 4, s_at);
    s_at[0] = mid[0], s_at[2] = mid[1];
    *pos = s_at;
    return true;
}

void works(const GamAreaTrg &t)
{
    float mid[2];
    if ((g_gamMan.m_flags & 4) == 0 || (g_gamMan.m_flags & 0x8000) != 0 || t.m_entry == 0 || g_magSystem.m_scene.m_pc.m_actor == nullptr || !middle(t, mid) || door(mid) < 60.0f)
        return;
    if ((t.m_flags & 8) != 0)                                   /* she has to face it: it stands before the place where she stands */
        mid[0] += 45.0f * std::sin(t.m_angle), mid[1] += 45.0f * std::cos(t.m_angle);
    const float far = std::hypot(mid[0] - her()[0], mid[1] - her()[2]);
    if (gameStep() == s_worksAt && far >= s_works.far)
        return;
    s_works = { 2, { mid[0], her()[1] - 115.0f, mid[1] }, far };
    s_worksAt = gameStep();
}

void tick()
{
    static int s_frame = -1;
    if (s_frame == gameStep())
        return;
    s_frame = gameStep();
    MagScene &scene = g_magSystem.m_scene;
    if (scene.m_pc.m_actor == nullptr || (g_gamMan.m_flags2 & 3) != 0)      /* rooms change */
    {
        s_now = {};
        s_yaw = s_pitch = 0.0f;
        return;
    }
    const bool plays = !sceneRuns() && gameStep() - controlFrame() < 3 && (int)scene.m_menu_id == -1 && !yard::looks() && !dens::busy() && !lastly::busy() && !kept::busy() && !sick::busy() && lost::hand() < 0 && scene.m_pc.m_state >= 1 &&
                       scene.m_pc.m_state <= 3;
    const Sees now = plays ? looksFor(scene.m_pc) : Sees{};
    if (now.kind != 0 && (now.kind != s_now.kind || std::hypot(now.at[0] - s_now.at[0], now.at[2] - s_now.at[2]) > 5.0f || gameStep() - s_goneAt > AGAIN))
        s_looks = 0;
    if (now.kind != 0)
        s_now = now, s_goneAt = gameStep(), s_looks++;
    else if (gameStep() - s_goneAt > AGAIN || !plays)
        s_now = {};
    const bool eyes = feel().view == VIEW_EYES;
    turnsHead(scene.m_pc.m_actor, feel().head_turns != 0.0f && plays && now.kind != 0 && !eyes && !acts::somebody());
    std::vector<Glitter> want;
    if (feel().glints != 0.0f && !sceneRuns())
    {
        float at[4] = {};
        for (const auto &one : leftLying())
            want.push_back({ { one[0], one[1] - 5.0f, one[2] } });
        if (costLies(at))
            want.push_back({ { at[0], at[1] - 5.0f, at[2] } });
        static std::vector<std::array<float, 3>> s_before;       /* only what has come to rest */
        std::vector<std::array<float, 3>>        lies;
        for (const lost::Lies &one : lost::lying(g_gamMan.getWrdNo()))
            lies.push_back({ one.at[0], one.at[1] - 5.0f, one.at[2] });
        for (const auto &one : lies)
            if (std::find(s_before.begin(), s_before.end(), one) != s_before.end())
                want.push_back({ one });
        s_before = lies;
        if (begs::busy())                                       /* it is her own look in every view then: his empty hand glints when she has something for it */
        {
            if (begs::sees(at))
                want.push_back({ { at[0], at[1] - 4.0f, at[2] }, true });
        }
        else if (eyes && now.kind == 2)
            want.push_back({ { now.at[0], now.at[1], now.at[2] }, true });
    }
    glitters(want);
}

float faint(const Eff0 *eff)
{
    for (const Glitter &g : s_glitter)
        if (g.eff == eff)
            return g.faint ? 0.6f : 1.0f;
    return 1.0f;
}

void facts(std::map<std::string, std::string> *f)
{
    static constexpr const char *KINDS[] = { "none", "thing", "place" };
    (*f)["notices"] = KINDS[s_now.kind];
    (*f)["notice.head"] = std::to_string((int)std::lround(s_yaw * 57.29578f));
    (*f)["notice.x"] = std::to_string((int)std::lround(s_now.at[0])), (*f)["notice.z"] = std::to_string((int)std::lround(s_now.at[2]));
    int bright = 0, faints = 0;
    for (const Glitter &g : s_glitter)
        if (ours(g))
            (g.faint ? faints : bright)++;
    int all = 0;                                                /* the game's own as well */
    for (const Eff0 *one : g_magSystem.m_scene.m_eff_man.m_eff)
        all += dynamic_cast<const EffFindItem1 *>(one) != nullptr;
    (*f)["notice.all"] = std::to_string(all);
    (*f)["notice.flickers"] = std::to_string(bright), (*f)["notice.glints"] = std::to_string(faints);
}
} // namespace ror15::notice
