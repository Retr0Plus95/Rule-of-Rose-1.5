/* What she notices. No sign lies over the picture: what can be picked up flickers as in 2006 (EffFindItem1), what she left and what fell from her too; she turns her
 * head to a thing or a place she can use, softly, from an arm's length, never in a fight and never in a scene of 2006; and through her own eyes, where nobody sees her head, the place glints faintly. */
#include "ror15/notice.h"

#include "ror15/about.h"
#include "ror15/ajar.h"
#include "ror15/begs.h"
#include "ror15/child.h"
#include "ror15/dens.h"
#include "ror15/feel.h"
#include "ror15/kept.h"
#include "ror15/lockon.h"
#include "ror15/lost.h"
#include "ror15/tricks.h"
#include "ror15/tuned.h"
#include "ror15/lastly.h"
#include "ror15/sick.h"
#include "ror15/lamp.h"
#include "ror15/soothes.h"
#include "ror15/tale.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/yard.h"

#include "dog/dogactor.h"
#include "eff/effman.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamtrg.h"
#include "i3d/i3mpose.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace ror15::notice
{
namespace
{
constexpr float NEAR = 150.0f, KEEPS = 30.0f;               /* so far she notices something; and so much nearer another one has to be */
constexpr float SIDE = 1.15f, UP = 0.5f, BEHIND = 2.0f;     /* radians: how far her head turns, and from where on she doesn't twist her neck */
constexpr float SOFT = 0.09f, EYES = 142.0f;                /* a step's part of the way; how high her eyes are */
TUNED float     HEAD = 70.0f;                               /* cm: an arm's length. Only from here on her head goes to it */
constexpr float STAYS = 15.0f;                              /* and so much further off it stays with it */
TUNED float     LETS_GO = 0.5f;                             /* and in a scene: what is left goes in some steps, while the picture grows dark */
TUNED float     TAKES = 5.0f;                               /* so many, then it is gone; over 1000: never, as it was before mark 748 (tools/watcher.py exam) */
constexpr float NOBODY = 500.0f;                             /* cm: with somebody so near she has eyes for him alone */
constexpr int   CALM_AGAIN = 120;                           /* steps after a fight until she has eyes for such things again */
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
Sees                 s_works, s_now, s_head;                 /* what she stands before; what she notices; and what her head goes to */
int                  s_worksAt = -100, s_looks, s_goneAt = -1000, s_fight = -1000, s_taken;
float                s_yaw, s_pitch;
DogActor            *s_she;                                  /* her figure, also while a scene has it */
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

/* The nearest of them, but the one from the step before stays a little longer. */
Sees nearest(const std::vector<Sees> &all, const Sees &was, float reach, float keeps)
{
    Sees best;
    for (const Sees &one : all)
    {
        const float x = one.at[0], z = one.at[2], far = std::hypot(x - her()[0], z - her()[2]);
        const bool  same = one.kind == was.kind && std::hypot(x - was.at[0], z - was.at[2]) < 5.0f;
        const float least = counts(x, z) - (same ? KEEPS : 0.0f);
        if (far > reach + (same ? keeps : 0.0f) || std::fabs(one.at[1] - her()[1]) > 260.0f || least >= best.far)
            continue;
        best = one, best.far = least;
    }
    return best;
}

/* All things and places here that would do something. */
const std::vector<Sees> &looksFor(MagLifePC &pc)
{
    static std::vector<Sees> all;
    const auto               takes = [](int kind, float x, float y, float z) { all.push_back({ kind, { x, y, z } }); };
    float                    at[4] = {};
    all.clear();
    for (const auto &one : leftLying())
        takes(1, one[0], one[1] - 5.0f, one[2]);
    if (costLies(at))
        takes(1, at[0], at[1] - 5.0f, at[2]);
    MagLifePCItemData things[10] = {};
    for (int i = 0, many = pc.collectNearItems(NEAR, things, 10); i < many; i++)
        takes(1, things[i].m_pos[0], things[i].m_pos[1] - 5.0f, things[i].m_pos[2]);
    for (const lost::Lies &one : lost::lying(g_gamMan.getWrdNo()))
        takes(1, one.at[0], one.at[1] - 5.0f, one.at[2]);
    for (const auto sees : { yard::sees, dens::sees, kept::sees, tricks::sees, lastly::sees, begs::sees, soothes::sees, lamp::sees, ajar::sees, tale::sees })
        if (sees(at))
            takes(2, at[0], at[1], at[2]);
    if (gameStep() - s_worksAt <= 1)
        takes(2, s_works.at[0], s_works.at[1], s_works.at[2]);
    return all;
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

/* Somebody alive hunts her, or is near and she could see him. Who lies there dead is nobody; acts::somebody, for her weapon, counts him until she has breathed out. */
bool fights()
{
    if (lockon::who() != 0)
        return true;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        u_short life = 0;
        float   at[4] = {}, alert = 0.0f;
        int     head = 0;
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || !g_emyManager.testEmyHittable(emy->GetOid()))
            continue;
        g_gamMan.getObjParam(emy->GetOid(), 0x1b, &life);
        if (life == 0)
            continue;
        g_gamMan.getObjPos(emy->GetOid(), at);
        const char *mood = moodOf(emy->GetOid(), &alert, &head);
        if (std::strcmp(mood, "hunting") == 0 || std::strcmp(mood, "searching") == 0 || (std::hypot(at[0] - her()[0], at[2] - her()[2]) < NOBODY && !wallBetween(her(), at)))
            return true;
    }
    return false;
}

void turnsHead(DogActor *she, bool may)
{
    float yaw = 0.0f, pitch = 0.0f;
    if (may && s_head.kind != 0 && s_looks < TIRED)
    {
        const float x = s_head.at[0] - her()[0], z = s_head.at[2] - her()[2];
        yaw = std::remainder(std::atan2(x, z) - she->m_rotate[1], 6.2831853f);
        pitch = std::clamp(-std::atan2(s_head.at[1] - (her()[1] - EYES), std::max(std::hypot(x, z), 30.0f)), -UP, UP);
        if (std::fabs(yaw) > BEHIND)
            yaw = pitch = 0.0f;
        yaw = std::clamp(yaw, -SIDE, SIDE);
    }
    s_yaw += (yaw - s_yaw) * SOFT;
    s_pitch += (pitch - s_pitch) * SOFT;
    child::gaze(she, s_yaw, s_pitch, she->m_rotate[1]);
}
} // namespace

/* A scene of 2006 has her, or the script leads her: what is left of the turn goes at once. A scene file takes her figure out of the game's hands (there is no m_actor then), and
 * her head stayed bent the whole scene as it had been in the last step before (mark 748). */
static void letsGo()
{
    s_taken++;
    s_yaw *= LETS_GO, s_pitch *= LETS_GO;
    if ((float)s_taken > TAKES)
        s_yaw = s_pitch = 0.0f;
    if (s_she != nullptr)
        child::gaze(s_she, s_yaw, s_pitch, s_she->m_rotate[1]);
}

bool taken(const DogActor *who)
{
    float      yaw;
    const auto &scene = g_magSystem.m_scene;
    if (TAKES > 1000.0f || who != s_she || who == nullptr || (scene.m_pc.m_actor == who && !sceneRuns()))
        return false;
    return sceneFile() || (feel().view != VIEW_ORIGINAL && !viewNow(&yaw));       /* the picture is the scene's already: nobody sees her head go back. Else it goes back in some steps */
}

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

bool danger()
{
    return fights();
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
        s_now = s_head = {};
        letsGo();
        return;
    }
    s_she = scene.m_pc.m_actor;
    const bool plays = !sceneRuns() && gameStep() - controlFrame() < 3 && (int)scene.m_menu_id == -1 && !yard::looks() && !dens::busy() && !lastly::busy() && !kept::busy() && !sick::busy() && lost::hand() < 0 && scene.m_pc.m_state >= 1 &&
                       scene.m_pc.m_state <= 3;
    if (fights())
        s_fight = gameStep();
    const bool calm = gameStep() - s_fight > CALM_AGAIN || gameStep() < s_fight;
    static const std::vector<Sees> s_nothing;
    const std::vector<Sees>       &all = plays ? looksFor(scene.m_pc) : s_nothing;
    const Sees                     now = nearest(all, s_now, NEAR, KEEPS), close = nearest(all, s_head, HEAD, STAYS);
    static int s_sawAt = -1000;
    if (now.kind != 0)
        s_now = now, s_sawAt = gameStep();
    else if (gameStep() - s_sawAt > AGAIN || !plays)
        s_now = {};
    if (close.kind != 0 && (close.kind != s_head.kind || std::hypot(close.at[0] - s_head.at[0], close.at[2] - s_head.at[2]) > 5.0f || gameStep() - s_goneAt > AGAIN))
        s_looks = 0;
    if (close.kind != 0)
        s_head = close, s_goneAt = gameStep(), s_looks += calm;          /* as long as a fight keeps her from it, she doesn't tire of it */
    else if (gameStep() - s_goneAt > AGAIN || !plays)
        s_head = {};
    const bool eyes = feel().view == VIEW_EYES;
    if (sceneRuns())
        letsGo();
    else
    {
        s_taken = 0;
        turnsHead(scene.m_pc.m_actor, feel().head_turns != 0.0f && plays && close.kind != 0 && !eyes && calm);
    }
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

/* ---- for tests: how far her head is from where the motion of 2006 has it, seen from her chest. All of ours is in it: this turn, soft poses, what a blow does, her feet and her hands. ---- */
namespace
{
struct Off
{
    sceVu0FMATRIX plain;
    bool          knows = false;
    float         now = 0.0f, scene = 0.0f;                 /* degrees; the most in this scene */
    int           steps = 0, at = -1, began = -1, last = -100;          /* so many steps of the scene with more than two degrees, the last of them */
} s_off;

bool measured(const DogActor *who)
{
    static const bool      s_tested = std::getenv("ROR15_ASK") != nullptr;
    static const DogActor *s_was;                               /* a scene file takes her figure out of the game's hands: there is no m_actor then, and it is drawn all the same */
    static int             s_room;
    const DogActor        *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she != nullptr)
        s_was = she, s_room = g_gamMan.m_wrdNo;
    return s_tested && who != nullptr && (who == she || (she == nullptr && who == s_was && s_room == g_gamMan.m_wrdNo));
}
} // namespace

void plain(DogActor *who, const unsigned char *poses)
{
    struct alignas(16) Bones { sceVu0FMATRIX m[256]; };
    static Bones s_bones;
    s_off.knows = s_off.knows && !measured(who);
    if (!measured(who) || who->m_num_posture_node > 256)
        return;
    const int neck = who->getNodeIndexByName("Bip01 Neck"), head = who->getNodeIndexByName("Bip01 Head");
    if (neck < 0 || head < 0 || neck > 255 || head > 255)
        return;
    i3mPoseToMatrices(poses, s_bones.m, who->m_assign_tbl);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
        {
            s_off.plain[i][j] = 0.0f;
            for (int k = 0; k < 3; k++)
                s_off.plain[i][j] += s_bones.m[head][i][k] * s_bones.m[neck][k][j];
        }
    s_off.knows = true;
}

void drawn(DogActor *who)
{
    if (!measured(who) || !s_off.knows || who->m_mat_model == nullptr)
        return;
    const int head = who->getNodeIndexByName("Bip01 Head"), chest = who->getNodeIndexByName("Bip01 Spine1");
    if (head < 0 || chest < 0)
        return;
    const auto &h = who->m_mat_model[head], &c = who->m_mat_model[chest];
    float       trace = 0.0f;
    for (int i = 0; i < 3; i++)
    {
        float is[3], one = 0.0f, two = 0.0f, both = 0.0f;
        for (int j = 0; j < 3; j++)
            is[j] = (h[i][0] * c[j][0] + h[i][1] * c[j][1] + h[i][2] * c[j][2]) / std::max(std::hypot(c[j][0], c[j][1], c[j][2]), 0.01f);
        for (int j = 0; j < 3; j++)
            one += is[j] * is[j], two += s_off.plain[i][j] * s_off.plain[i][j], both += is[j] * s_off.plain[i][j];
        trace += both / std::max(std::sqrt(one * two), 0.01f);
    }
    s_off.now = std::acos(std::clamp((trace - 1.0f) * 0.5f, -1.0f, 1.0f)) * 57.29578f;
    if (s_off.at == gameStep())                                 /* a picture that is kept: the same step once more */
        return;
    if (sceneRuns())
    {
        if (s_off.at < 0 || gameStep() - s_off.last > 30)       /* another scene */
            s_off.scene = 0.0f, s_off.steps = 0, s_off.began = gameStep();
        s_off.last = gameStep();
        s_off.scene = std::max(s_off.scene, s_off.now);
        s_off.steps += s_off.now > 2.0f;
        static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
        if (s_log && s_off.now > 2.0f)
            std::fprintf(stderr, "ror15headoff %d %.1f, step %d of the scene, turned %.0f\n", gameStep(), s_off.now, gameStep() - s_off.began, s_yaw * 57.29578f);
    }
    s_off.at = gameStep();
}

float headOff() { return s_off.knows && gameStep() - s_off.at <= 1 && gameStep() >= s_off.at ? s_off.now : 0.0f; }

void headFacts(std::map<std::string, std::string> *f)
{
    (*f)["head.off"] = std::to_string((int)std::lround(s_off.now)), (*f)["head.scene"] = std::to_string((int)std::lround(s_off.scene)), (*f)["head.scene.steps"] = std::to_string(s_off.steps);
}

void facts(std::map<std::string, std::string> *f)
{
    static constexpr const char *KINDS[] = { "none", "thing", "place" };
    (*f)["notices"] = KINDS[s_now.kind];
    (*f)["notice.calm"] = std::to_string(std::clamp((gameStep() - s_fight) / 30, 0, 99));                /* seconds since the last fight */
    (*f)["notice.near"] = KINDS[s_head.kind];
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
