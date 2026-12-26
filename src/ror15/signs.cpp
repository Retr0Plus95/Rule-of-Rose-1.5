/* What an enemy thinks, over its head in crayon: a question mark that fills up while it grows sure, a red exclamation mark
 * the moment it has noticed her (it fades: from then on it shows by itself), a dotted eye while it searches. */
#include "ror15/ask.h"
#include "ror15/ror15.h"
#include "ror15/feel.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/slate.h"
#include "ror15/ui/ui.h"

#include "dog/dogactor.h"
#include "mag/magscene.h"
#include <cstdlib>
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <utility>

namespace ror15
{
namespace
{
float s_clip[4][4];
bool  s_have;

} // namespace

void toClip(const float *p, float *c)
{
    for (int i = 0; i < 4; i++)
        c[i] = s_have ? s_clip[0][i] * p[0] + s_clip[1][i] * p[1] + s_clip[2][i] * p[2] + s_clip[3][i] : 0.0f;
}

void fromClip(float x, float y, float *p)
{
    constexpr float AHEAD = 100.0f;
    constexpr int   OF[3] = { 0, 1, 3 };
    const float     want[3] = { x * AHEAD, y * AHEAD, AHEAD };
    float           m[3][4];                    /* three lines of an equation, solved one unknown after the other */
    for (int r = 0; r < 3; r++)
    {
        for (int k = 0; k < 3; k++)
            m[r][k] = s_clip[k][OF[r]];
        m[r][3] = want[r] - s_clip[3][OF[r]];
    }
    for (int k = 0; k < 3; k++)
    {
        int best = k;
        for (int r = k + 1; r < 3; r++)
            if (std::fabs(m[r][k]) > std::fabs(m[best][k]))
                best = r;
        std::swap(m[k], m[best]);
        for (int r = 0; r < 3; r++)
            if (r != k && m[k][k] != 0.0f)
                for (int c = 3; c >= k; c--)
                    m[r][c] -= m[k][c] * m[r][k] / m[k][k];
    }
    for (int k = 0; k < 3; k++)
        p[k] = m[k][k] != 0.0f ? m[k][3] / m[k][k] : 0.0f;
}

namespace
{
/* Where a point of the room is in the picture. False behind the camera or outside. */
bool onPicture(const float *p, ImVec2 *out)
{
    float c[4];
    toClip(p, c);
    if (c[3] <= 1.0f)
        return false;
    const float x = (c[0] / c[3] + 1.0f) * 0.5f, y = (c[1] / c[3] + 1.0f) * 0.5f;       /* 0..1 from the top left: the picture as it is seen, wide or not */
    ImVec2      a, b;
    ui::picture(&a, &b);
    *out = ImVec2(a.x + x * (b.x - a.x), a.y + y * (b.y - a.y));
    return x > 0.0f && x < 1.0f && y > 0.0f && y < 1.0f;
}

struct Shown
{
    ImVec2 at;
    float  alpha = 0.0f, since = 0.0f;
    Mood   mood = CALM;
};
} // namespace

static float s_eye[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

const float *viewAt()
{
    return s_eye;
}

void sceneView(const float (*clip)[4])
{
    std::copy_n(g_magSystem.m_scene.m_camera_entity.m_trans, 3, s_eye);
    for (int i = 0; i < 4; i++)
        std::copy_n(clip[i], 4, s_clip[i]);
    s_have = true;
}

/* What she dropped when she died: fallen petals around it, that catch the light now and then. */
static void drawLost()
{
    static float s_shown;
    float        lies[3];
    bool         there = costLies(lies);
    static const bool s_check = std::getenv("ROR15_MARK") != nullptr;           /* a test: the mark has to be at her own feet */
    if (s_check && g_magSystem.m_scene.m_pc.m_actor != nullptr)
    {
        std::copy_n(g_magSystem.m_scene.m_pc.m_actor->m_trans, 3, lies);
        there = true;
    }
    ImVec2       at, a, b;
    s_shown = std::clamp(s_shown + (there ? 1.5f : -4.0f) * std::min(ImGui::GetIO().DeltaTime, 0.1f), 0.0f, 1.0f);
    if (!there || (int)g_magSystem.m_scene.m_menu_id != -1 || !onPicture(lies, &at))
        return;
    ui::picture(&a, &b);
    const float u = (b.y - a.y) / 720.0f, now = (float)ImGui::GetTime(), glint = std::pow(0.5f + 0.5f * std::sin(now * 2.2f), 3.0f);
    const int   beat = (int)(now * 6.0f);
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    for (int i = 0; i < 5; i++)
    {
        const float  way = (float)i * 1.2566f + 0.5f, far = (15.0f + 5.0f * (float)(i % 2)) * u;
        const ImVec2 from(at.x + std::cos(way) * far, at.y + std::sin(way) * far * 0.45f), to(from.x + std::cos(way + 0.7f) * 8.0f * u, from.y + std::sin(way + 0.7f) * 4.5f * u);
        slate::mark(draw, from, to, crayon::faded(crayon::RED, s_shown * (0.55f + 0.4f * glint)), 4.0f * u, i * 17 + beat);
    }
    slate::mark(draw, ImVec2(at.x, at.y - (6.0f + 8.0f * glint) * u), ImVec2(at.x, at.y + 5.0f * glint * u), crayon::faded(crayon::CHALK, s_shown * glint), 2.6f * u, beat);
    slate::mark(draw, ImVec2(at.x - 8.0f * glint * u, at.y - 2.0f * u), ImVec2(at.x + 8.0f * glint * u, at.y - 2.0f * u), crayon::faded(crayon::CHALK, s_shown * glint), 2.6f * u, beat + 3);
}

/* One outside the picture is about to strike: three red scratches at the picture's edge, on its side. The 2006 cameras hide
 * enemies that stand right behind her. */
static void drawThreats()
{
    static std::map<unsigned, float> s_shown;
    std::map<unsigned, float>        still;
    const float                      dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
    ImVec2                           a, b, at;
    ui::picture(&a, &b);
    const float u = (b.y - a.y) / 720.0f;
    const int   beat = (int)(ImGui::GetTime() * 9.0);
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    if ((int)g_magSystem.m_scene.m_menu_id != -1 || !s_have)
        return;
    for (const Threat &one : threats())
    {
        const bool  seen = onPicture(one.at, &at);
        const auto  old = s_shown.find(one.oid);
        const float alpha = std::clamp((old != s_shown.end() ? old->second : 0.0f) + (seen ? -5.0f : 4.0f) * dt, 0.0f, 1.0f);
        if (alpha <= 0.0f)
            continue;
        still[one.oid] = alpha;
        if (alpha >= 1.0f && old != s_shown.end() && old->second < 1.0f)
            std::fprintf(stderr, "ror15edge %d %x at %.0f, %d in all\n", g_magSystem.m_frame, one.oid, one.near * 100.0f, (int)threats().size());
        float c[4];
        for (int i = 0; i < 4; i++)
            c[i] = s_clip[0][i] * one.at[0] + s_clip[1][i] * one.at[1] + s_clip[2][i] * one.at[2] + s_clip[3][i];
        /* behind the camera everything is mirrored */
        const float w = std::max(std::fabs(c[3]), 1.0f), x = (c[3] < 0.0f ? -c[0] : c[0]) / w, y = (c[3] < 0.0f ? 1.0f : c[1] / w);
        const float most = std::max({ std::fabs(x), std::fabs(y), 0.001f }), ex = x / most, ey = y / most;       /* on the edge, -1..1 */
        const ImVec2 mid((a.x + b.x) * 0.5f + ex * ((b.x - a.x) * 0.5f - 34.0f * u), (a.y + b.y) * 0.5f + ey * ((b.y - a.y) * 0.5f - 34.0f * u));
        const float  out = std::atan2(ey * (b.y - a.y), ex * (b.x - a.x)), size = (17.0f + 22.0f * one.near) * u;
        const float  dx = std::cos(out), dy = std::sin(out);
        for (int i = -1; i <= 1; i++)
        {
            const float  gap = (float)i * 13.0f * u, half = size * (i == 0 ? 1.0f : 0.72f);
            const ImVec2 from(mid.x - dy * gap - dx * half - dy * half * 0.25f, mid.y + dx * gap - dy * half + dx * half * 0.25f);
            const ImVec2 to(mid.x - dy * gap + dx * half + dy * half * 0.25f, mid.y + dx * gap + dy * half - dx * half * 0.25f);
            slate::mark(draw, from, to, crayon::faded(crayon::RED, alpha * (0.45f + 0.5f * one.near)), (3.5f + 2.5f * one.near) * u, (int)(one.oid & 0xff) * 13 + i * 7 + beat);
        }
    }
    s_shown = std::move(still);
}

void drawSigns()
{
    drawLost();
    drawThreats();
    static std::map<unsigned, Shown> s_shown;
    if (feel().signs == 0.0f)
        return;
    const float dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
    ImVec2      a, b;
    ui::picture(&a, &b);
    const float                      u = (b.y - a.y) / 720.0f;
    const int                        beat = (int)(ImGui::GetTime() * 7.0);
    ImDrawList                      *draw = ImGui::GetBackgroundDrawList();
    const std::vector<EnemySign>     signs = enemySigns();
    std::map<unsigned, Shown>        still;
    for (const EnemySign &sign : signs)
    {
        const float head[3] = { sign.head[0], sign.head[1] - 38.0f, sign.head[2] };     /* y goes down */
        ImVec2      at;
        if (!onPicture(head, &at))
            continue;
        const auto  old = s_shown.find(sign.oid);
        Shown       s = old != s_shown.end() ? old->second : Shown{ at, 0.0f, 0.0f, sign.mood };
        const float follow = std::min(1.0f, dt * 18.0f);        /* the picture has steps between, the sign follows softly */
        s.at = ImVec2(s.at.x + (at.x - s.at.x) * follow, s.at.y + (at.y - s.at.y) * follow);
        s.since = s.mood == sign.mood ? s.since + dt : 0.0f;
        s.mood = sign.mood;
        const float want = sign.mood == HUNTING ? std::clamp(1.8f - s.since, 0.0f, 1.0f) : sign.mood == CALM ? sign.alert * 2.0f : 1.0f;
        s.alpha += std::clamp(want - s.alpha, -dt * 3.0f, dt * 6.0f);
        still[sign.oid] = s;
        if (s.alpha < 0.02f)
            continue;
        const float  size = (feel().view != VIEW_ORIGINAL ? 17.0f : 26.0f) * u * (sign.mood == HUNTING ? 1.0f + std::max(0.0f, 0.25f - s.since) * 2.4f : 1.0f);
        const int    seed = (int)(sign.oid & 0xff) * 31 + beat;
        const ImU32  chalk = crayon::faded(crayon::CHALK, s.alpha * 0.45f), full = crayon::faded(sign.mood == HUNTING ? crayon::RED : crayon::YELLOW, s.alpha);
        const auto   p = [&](float x, float y) { return ImVec2(s.at.x + x * size, s.at.y + y * size); };
        if (sign.mood == HUNTING)
        {
            slate::mark(draw, p(0.08f, -1.7f), p(0.0f, -0.35f), full, 5.0f * u, seed);
            slate::mark(draw, p(0.16f, -1.6f), p(0.05f, -0.4f), full, 3.0f * u, seed + 3);
            slate::mark(draw, p(0.02f, 0.02f), p(-0.02f, 0.24f), full, 5.0f * u, seed + 9);
            continue;
        }
        /* the question mark, from its foot upwards: chalk where it isn't sure yet */
        static const float HOOK[][2] = { { 0.0f, -0.3f }, { 0.02f, -0.62f }, { 0.3f, -0.92f }, { 0.46f, -1.22f }, { 0.34f, -1.55f },
                                         { 0.0f, -1.68f }, { -0.34f, -1.55f }, { -0.46f, -1.25f } };
        constexpr int      PARTS = (int)std::size(HOOK) - 1;
        if (slate::marks())                     /* in one go, as a hand writes it: first all of it faint, then as far as it is sure */
        {
            std::vector<ImVec2> way;
            for (const auto &h : HOOK)
                way.push_back(p(h[0], h[1]));
            const float shade = sign.mood == SEARCHING ? 0.7f + 0.3f * std::sin((float)ImGui::GetTime() * 5.0f) : 1.0f;
            const int   sure = sign.mood == SEARCHING ? PARTS : std::clamp((int)std::ceil(sign.alert * (float)PARTS), 0, PARTS), hand = seed - beat;
            const float v = 1.9f * u;
            slate::stroke(draw, way, v, slate::faded(slate::CHALK, s.alpha * 0.45f), hand, true);
            if (sure > 0)
                slate::stroke(draw, std::vector<ImVec2>(way.begin(), way.begin() + sure + 1), v, slate::faded(slate::BRIGHT, s.alpha * shade), hand, true, 1.25f);
            slate::stroke(draw, { p(0.02f, 0.0f), p(-0.02f, 0.22f) }, v, slate::faded(sign.alert > 0.05f ? slate::BRIGHT : slate::CHALK, s.alpha), hand + 9, true, 1.25f);
            continue;
        }
        for (int i = 0; i < PARTS; i++)
        {
            const bool sure = sign.mood == SEARCHING ? (i + beat / 2) % 3 != 0 : sign.alert * (float)PARTS > (float)i;
            slate::mark(draw, p(HOOK[i][0], HOOK[i][1]), p(HOOK[i + 1][0], HOOK[i + 1][1]), sure ? full : chalk, (sure ? 4.2f : 2.6f) * u, seed + i);
        }
        slate::mark(draw, p(0.02f, 0.0f), p(-0.02f, 0.22f), sign.alert > 0.05f ? full : chalk, 4.2f * u, seed + 9);
    }
    s_shown = std::move(still);
}
} // namespace ror15
