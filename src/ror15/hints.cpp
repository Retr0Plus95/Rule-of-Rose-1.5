/* Each new move is shown once, at the moment it helps: a scrap of paper slides in with a child's drawing of her doing it, and
 * the button written under it. As soon as she has done it, it is ticked off and never comes back. If she doesn't, it comes a
 * second time some other day, and then not again. What she knows stands in hints.txt beside the autosaves. */
#include "ror15/ror15.h"
#include "ror15/controls.h"
#include "ror15/eyes.h"
#include "ror15/feel.h"
#include "ror15/fists.h"
#include "ror15/lockon.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/slate.h"
#include "ror15/ui/ui.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/io/rosepan_paths.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace ror15
{
namespace
{
constexpr int SECOND = 30, SHOWS = 8 * SECOND, LEAST = 3 * SECOND, REST = 12 * SECOND, TIMES = 2;

const char *const NAMES[HINTS] = { "loose", "shove", "hands", "dodge", "lock", "breath", "sprint", "weapon", "turn", "leap", "corner", "door" };    /* the most urgent first */

struct Known
{
    int  shown = 0;
    bool done = false;
    bool today = false;         /* shown since the game was started */
};
Known s_known[HINTS];
bool  s_read;
int   s_now = -1, s_since, s_last = -100000, s_doneAt;      /* what is shown, from which frame; when the last one went; when she did it */
int   s_ran, s_stood;

std::filesystem::path file()
{
    static const char *const s_folder = std::getenv("ROR15_SAVES");
    return (s_folder != nullptr ? std::filesystem::path(s_folder) : std::filesystem::path(RosePan_PathUserDir()) / "autosave") / "hints.txt";
}

void read()
{
    s_read = true;
    std::ifstream in(file());
    std::string   name;
    for (int shown, done; in >> name >> shown >> done;)
        for (int i = 0; i < HINTS; i++)
            if (name == NAMES[i])
                s_known[i] = { shown, done != 0 };
}

void write()
{
    std::error_code ec;
    std::filesystem::create_directories(file().parent_path(), ec);
    std::ofstream out(file());
    for (int i = 0; i < HINTS; i++)
        out << NAMES[i] << ' ' << s_known[i].shown << ' ' << (int)s_known[i].done << '\n';
}

void show(int which)
{
    if (s_now >= 0)
        s_last = gameStep();
    s_now = which;
    s_since = gameStep();
    s_doneAt = 0;
    if (which < 0)
        return;
    s_known[which].shown++;
    s_known[which].today = true;
    write();
    std::fprintf(stderr, "ror15hint %d %s\n", gameStep(), NAMES[which]);
}

/* The nearest one alive; how many stand within that far? */
float nearest(float within = 0.0f, int *count = nullptr)
{
    float        best = 1.0e9f;
    const float *she = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        u_short left = 0;
        if (emy == nullptr || emy->GetType() > 2)
            continue;
        g_gamMan.getObjParam(emy->m_oid, 0x1b, &left);
        float at[4] = {};
        emy->getBasePos(at);
        const float far = std::hypot(at[0] - she[0], at[2] - she[2]);
        if (left > 0)
            best = std::min(best, far);
        if (left > 0 && far < within && count != nullptr)
            ++*count;
    }
    return best;
}

int weapons()
{
    int count = 0;
    for (int i = 0; i < 12; i++)
    {
        const int id = g_gamMan.getItemHavePtr()->m_begin[i].m_id;
        int       kind = 0;
        if (id != 0xa00)
            g_gamMan.m_sysData.getField((short)id, 0x27, &kind);
        count += kind >= 3 && kind <= 9;
    }
    return count;
}

/* Would this one help her now? */
bool helps(int which, const MagLifePC &pc)
{
    const Feel &f = feel();
    const bool  free = pc.m_state >= 1 && pc.m_state <= 6, bare = g_gamMan.m_equipItem == 0xa00;
    switch (which)
    {
    case HINT_LOOSE:
        return f.hands != 0.0f && pc.m_state == 8;
    case HINT_SHOVE:                                            /* somebody stands right before her, and she knows how to strike */
        return free && !sprints() && fists::before() != 0 && (!bare || s_known[HINT_HANDS].done || s_known[HINT_HANDS].shown > 0);
    case HINT_HANDS:
        return f.hands != 0.0f && free && bare && nearest() < 450.0f;
    case HINT_DODGE:
        return f.dodge != 0.0f && free && nearest() < 450.0f && (!bare || s_known[HINT_HANDS].done);
    case HINT_LOCK:                                             /* she faces one and there is another */
    {
        int   count = 0;
        float at[3];
        if (f.lock_on == 0.0f || !lockon::at(at))
            return false;
        nearest(800.0f, &count);
        return count > 1;
    }
    case HINT_BREATH:
        return f.breath_bar != 0.0f && free && breathLeft() >= 0.0f && breathLeft() < 0.35f;
    case HINT_SPRINT:
        return f.sprint_speed > 1.01f && s_ran > 3 * SECOND;
    case HINT_WEAPON:
        return f.weapon_button != 0.0f && free && weapons() > 1 && nearest() > 900.0f && s_stood > SECOND;
    case HINT_LEAP:
        return f.leap != 0.0f && s_known[HINT_SPRINT].done && s_ran > 2 * SECOND && nearest() > 900.0f && breathLeft() > 0.5f;
    case HINT_CORNER:
        return f.turn_button != 0.0f && s_known[HINT_SPRINT].done && s_ran > SECOND && nearest() < 900.0f;
    case HINT_DOOR:
        return f.door_marks != 0.0f && someoneComes() && free;
    case HINT_TURN:
        return f.quick_turn != 0.0f && s_known[HINT_SPRINT].done && s_stood > 2 * SECOND && nearest() > 900.0f;
    }
    return false;
}

/* ---- the drawings ---- */
struct P
{
    float x, y;
};
struct Pose                 /* in a box 0..1; y goes down */
{
    P head, neck, hip, elbow1, hand1, elbow2, hand2, knee1, foot1, knee2, foot2;
};

struct Pen
{
    ImDrawList *draw;
    ImVec2      at;
    float       size, alpha;
    int         beat;
    int         stroke = 0;

    ImVec2 to(P p) const { return ImVec2(at.x + p.x * size, at.y + p.y * size); }
    void   line(P a, P b, ImU32 color, float width = 0.022f)
    {
        const int seed = beat * 31 + stroke++ * 7;
        if (slate::ready())
            slate::stroke(draw, { to(a), ImVec2((to(a).x + to(b).x) * 0.5f + crayon::wobble(seed, 1) * 0.006f * size, (to(a).y + to(b).y) * 0.5f + crayon::wobble(seed, 2) * 0.006f * size), to(b) }, size / 122.0f,
                          slate::faded(slate::like(color), alpha), seed, false, std::clamp(width / 0.022f, 0.8f, 2.6f));
        else
            crayon::line(draw, to(a), to(b), crayon::faded(color, alpha), width * size, seed);
    }
    void ring(P c, float r, ImU32 color, float width = 0.02f)
    {
        for (int i = 0; i < 9; i++)
        {
            const float a = (float)i * 0.698f, b = a + 0.75f;
            line({ c.x + std::cos(a) * r, c.y + std::sin(a) * r }, { c.x + std::cos(b) * r, c.y + std::sin(b) * r }, color, width);
        }
    }
    void arrow(P a, P b, ImU32 color)
    {
        const float way = std::atan2(b.y - a.y, b.x - a.x);
        line(a, b, color, 0.026f);
        line(b, { b.x - std::cos(way - 0.55f) * 0.09f, b.y - std::sin(way - 0.55f) * 0.09f }, color, 0.026f);
        line(b, { b.x - std::cos(way + 0.55f) * 0.09f, b.y - std::sin(way + 0.55f) * 0.09f }, color, 0.026f);
    }
};

/* Jennifer, as a child would draw her: a round head with short hair, a brown dress. */
void she(Pen &pen, const Pose &p, float right = 0.0f, bool ghost = false)
{
    const ImU32 ink = ghost ? crayon::FADED : crayon::INK, dress = ghost ? crayon::FADED : IM_COL32(120, 84, 52, 255);
    const auto  m = [&](P q) { return P{ q.x + right, q.y }; };
    pen.ring(m(p.head), 0.072f, ink);
    if (!ghost)
        for (int i = 0; i < 5; i++)                             /* her hair */
            pen.line(m({ p.head.x - 0.07f + 0.035f * (float)i, p.head.y - 0.055f }), m({ p.head.x - 0.085f + 0.04f * (float)i, p.head.y - 0.105f + 0.01f * (float)(i % 2) }), IM_COL32(150, 88, 38, 255), 0.03f);
    pen.line(m(p.neck), m(p.hip), dress, 0.05f);
    const float lean = p.hip.x - p.neck.x;
    pen.line(m({ p.neck.x + lean * 0.5f, (p.neck.y + p.hip.y) * 0.5f }), m({ p.hip.x - 0.075f, p.hip.y + 0.07f }), dress, 0.03f);
    pen.line(m({ p.neck.x + lean * 0.5f, (p.neck.y + p.hip.y) * 0.5f }), m({ p.hip.x + 0.075f, p.hip.y + 0.07f }), dress, 0.03f);
    pen.line(m({ p.hip.x - 0.08f, p.hip.y + 0.07f }), m({ p.hip.x + 0.08f, p.hip.y + 0.07f }), dress, 0.026f);
    pen.line(m(p.neck), m(p.elbow1), ink);
    pen.line(m(p.elbow1), m(p.hand1), ink);
    pen.line(m(p.neck), m(p.elbow2), ink);
    pen.line(m(p.elbow2), m(p.hand2), ink);
    pen.line(m({ p.hip.x - 0.02f, p.hip.y + 0.06f }), m(p.knee1), ink);
    pen.line(m(p.knee1), m(p.foot1), ink);
    pen.line(m({ p.hip.x + 0.02f, p.hip.y + 0.06f }), m(p.knee2), ink);
    pen.line(m(p.knee2), m(p.foot2), ink);
}

/* An imp: small, with a paper bag over its head. */
void imp(Pen &pen, float x, float y, float reach)
{
    const ImU32 bag = IM_COL32(158, 120, 70, 255), coat = IM_COL32(58, 52, 60, 255);
    pen.line({ x - 0.055f, y }, { x + 0.055f, y - 0.01f }, bag);
    pen.line({ x + 0.055f, y - 0.01f }, { x + 0.06f, y + 0.12f }, bag);
    pen.line({ x + 0.06f, y + 0.12f }, { x - 0.06f, y + 0.125f }, bag);
    pen.line({ x - 0.06f, y + 0.125f }, { x - 0.055f, y }, bag);
    for (const float eye : { -0.024f, 0.024f })
        pen.draw->AddCircleFilled(pen.to({ x + eye, y + 0.055f }), 0.014f * pen.size, slate::ready() ? slate::faded(slate::CHALK, pen.alpha) : crayon::faded(crayon::INK, pen.alpha));
    pen.line({ x, y + 0.13f }, { x, y + 0.3f }, coat, 0.075f);
    pen.line({ x, y + 0.16f }, { x + reach, y + 0.17f }, coat);
    pen.line({ x, y + 0.19f }, { x + reach * 0.9f, y + 0.24f }, coat);
    pen.line({ x - 0.015f, y + 0.3f }, { x - 0.045f, y + 0.42f }, coat);
    pen.line({ x + 0.015f, y + 0.3f }, { x + 0.045f, y + 0.42f }, coat);
}

const Pose STAND = { { .5f, .18f }, { .5f, .27f }, { .5f, .5f }, { .42f, .37f }, { .41f, .48f }, { .58f, .37f }, { .59f, .48f }, { .47f, .7f }, { .46f, .86f }, { .53f, .7f }, { .54f, .86f } };
const Pose RUN1 = { { .55f, .17f }, { .52f, .26f }, { .47f, .48f }, { .43f, .35f }, { .5f, .43f }, { .62f, .34f }, { .69f, .25f }, { .6f, .6f }, { .58f, .76f }, { .39f, .66f }, { .25f, .7f } };
const Pose RUN2 = { { .55f, .16f }, { .52f, .25f }, { .47f, .47f }, { .56f, .36f }, { .64f, .31f }, { .42f, .34f }, { .37f, .44f }, { .43f, .66f }, { .3f, .8f }, { .57f, .6f }, { .67f, .72f } };
const Pose GUARD = { { .34f, .2f }, { .34f, .29f }, { .33f, .51f }, { .4f, .37f }, { .45f, .3f }, { .28f, .37f }, { .37f, .34f }, { .28f, .7f }, { .24f, .86f }, { .4f, .7f }, { .43f, .86f } };
const Pose PUNCH = { { .38f, .2f }, { .37f, .29f }, { .33f, .51f }, { .47f, .3f }, { .59f, .31f }, { .29f, .38f }, { .38f, .37f }, { .27f, .7f }, { .22f, .86f }, { .42f, .68f }, { .45f, .86f } };
const Pose SHOVE = { { .42f, .22f }, { .39f, .31f }, { .31f, .52f }, { .5f, .35f }, { .62f, .36f }, { .48f, .39f }, { .61f, .43f }, { .22f, .68f }, { .13f, .86f }, { .42f, .66f }, { .43f, .86f } };
const Pose KICK = { { .3f, .2f }, { .31f, .29f }, { .35f, .5f }, { .24f, .37f }, { .19f, .3f }, { .4f, .36f }, { .42f, .27f }, { .48f, .55f }, { .62f, .52f }, { .34f, .7f }, { .33f, .86f } };
const Pose TUG1 = { { .43f, .19f }, { .44f, .28f }, { .47f, .5f }, { .35f, .31f }, { .28f, .22f }, { .52f, .38f }, { .59f, .44f }, { .43f, .7f }, { .39f, .86f }, { .52f, .7f }, { .55f, .86f } };
const Pose TUG2 = { { .53f, .19f }, { .52f, .28f }, { .48f, .5f }, { .44f, .36f }, { .36f, .33f }, { .56f, .38f }, { .61f, .46f }, { .43f, .7f }, { .38f, .86f }, { .53f, .7f }, { .57f, .86f } };

void picture(Pen &pen, int which, int part)
{
    const bool other = part % 2 != 0;
    switch (which)
    {
    case HINT_SPRINT:
        she(pen, other ? RUN2 : RUN1, 0.08f);
        for (int i = 0; i < 4; i++)
            pen.line({ 0.02f + 0.05f * (float)((i + part) % 2), 0.28f + 0.13f * (float)i }, { 0.22f, 0.27f + 0.13f * (float)i }, crayon::FADED, 0.016f);
        break;
    case HINT_LEAP:
    {
        Pose up = other ? RUN1 : RUN2;
        if (other)
            for (P *p = reinterpret_cast<P *>(&up); p != reinterpret_cast<P *>(&up + 1); p++)
                p->y -= 0.12f;
        she(pen, up, 0.04f);
        pen.line({ .42f, .93f }, { .42f, .84f }, crayon::FADED, 0.03f);
        pen.line({ .42f, .84f }, { .62f, .84f }, crayon::FADED, 0.03f);
        pen.line({ .62f, .84f }, { .62f, .93f }, crayon::FADED, 0.03f);
        pen.arrow({ .12f, .78f }, { .3f, .62f }, crayon::ROSE);
        break;
    }
    case HINT_CORNER:
        she(pen, other ? RUN2 : RUN1, -0.06f);
        pen.line({ .3f, .93f }, { .8f, .93f }, crayon::ROSE);
        pen.line({ .8f, .93f }, { .9f, .8f }, crayon::ROSE);
        pen.arrow({ .9f, .8f }, { .84f, .55f }, crayon::ROSE);
        break;
    case HINT_TURN:
        she(pen, STAND);
        for (int i = 0; i < 7; i++)
        {
            const float a = 2.6f - (float)i * 0.75f, b = a - 0.75f;
            const P     from{ .5f + std::cos(a) * .3f, .84f + std::sin(a) * .1f }, to{ .5f + std::cos(b) * .3f, .84f + std::sin(b) * .1f };
            if (i == 6)
                pen.arrow(from, to, crayon::ROSE);
            else if (i <= 1 + part % 6)
                pen.line(from, to, crayon::ROSE, 0.026f);
        }
        break;
    case HINT_DODGE:
        if (other)
        {
            she(pen, GUARD, 0.12f, true);
            she(pen, GUARD, -0.16f);
            pen.arrow({ .46f, .93f }, { .2f, .93f }, crayon::ROSE);
        }
        else
            she(pen, GUARD, 0.12f);
        imp(pen, .84f, .4f, other ? -.26f : -.1f);
        break;
    case HINT_LOCK:                                             /* the ring goes from one to the other */
        she(pen, GUARD, -0.24f);
        imp(pen, .56f, .42f, -.06f);
        imp(pen, .86f, .36f, -.06f);
        pen.ring({ other ? .86f : .56f, other ? .42f : .48f }, .13f, crayon::ROSE, 0.024f);
        if (other)
            pen.arrow({ .56f, .2f }, { .84f, .2f }, crayon::ROSE);
        break;
    case HINT_HANDS:
        she(pen, part % 3 == 2 ? KICK : part % 3 == 1 ? PUNCH : GUARD);
        imp(pen, part % 3 == 2 ? .82f : .74f, .42f, -.08f);
        if (part % 3 != 0)
            for (int i = 0; i < 4; i++)
            {
                const float a = 0.5f + (float)i * 1.57f;
                pen.line({ .655f + std::cos(a) * .035f, (part % 3 == 2 ? .5f : .34f) + std::sin(a) * .035f }, { .655f + std::cos(a) * .08f, (part % 3 == 2 ? .5f : .34f) + std::sin(a) * .08f }, crayon::ROSE);
            }
        break;
    case HINT_SHOVE:
        she(pen, other ? SHOVE : GUARD, other ? 0.0f : 0.04f);
        imp(pen, other ? .82f : .7f, .42f, other ? .2f : -.08f);
        if (other)
        {
            pen.arrow({ .74f, .93f }, { .95f, .93f }, crayon::ROSE);
            pen.line({ .66f, .3f }, { .7f, .24f }, crayon::ROSE);
            pen.line({ .67f, .39f }, { .72f, .39f }, crayon::ROSE);
        }
        break;
    case HINT_LOOSE:
        she(pen, other ? TUG2 : TUG1);
        imp(pen, .64f, .4f, -.2f);
        pen.line({ .2f, .12f }, { .26f, .16f }, crayon::ROSE);
        pen.line({ .3f, .05f }, { .33f, .11f }, crayon::ROSE);
        pen.line({ .17f, .25f }, { .23f, .25f }, crayon::ROSE);
        break;
    case HINT_WEAPON:
    {
        const ImU32 wood = IM_COL32(132, 94, 56, 255), steel = IM_COL32(104, 110, 116, 255);
        const int   first = part % 3;
        const auto  dim = [&](int i, ImU32 c) { return i == first ? c : crayon::FADED; };
        const auto  up = [&](int i) { return i == first ? -.06f : 0.0f; };
        pen.line({ .2f, .8f + up(0) }, { .2f, .28f + up(0) }, dim(0, steel), .045f);
        pen.line({ .5f, .8f + up(1) }, { .5f, .32f + up(1) }, dim(1, wood), .035f);
        pen.line({ .5f, .34f + up(1) }, { .62f, .3f + up(1) }, dim(1, steel), .06f);
        pen.line({ .62f, .27f + up(1) }, { .62f, .44f + up(1) }, dim(1, steel), .035f);
        pen.line({ .8f, .8f + up(2) }, { .8f, .6f + up(2) }, dim(2, wood), .05f);
        pen.line({ .8f, .58f + up(2) }, { .84f, .32f + up(2) }, dim(2, steel), .035f);
        pen.arrow({ .22f + .3f * (float)first, .93f }, { .4f + .3f * (float)(first % 2), .93f }, crayon::ROSE);
        break;
    }
    case HINT_BREATH:
        for (int i = 0; i < 6; i++)
        {
            const float a = (float)i * 1.047f + .2f;
            const bool  fallen = i < 3;
            const P     c = fallen ? P{ .3f + .2f * (float)i, .72f + .04f * (float)((i + part) % 3) } : P{ .5f + std::cos(a) * .13f, .3f + std::sin(a) * .13f };
            pen.ring(c, fallen ? .045f : .07f, crayon::ROSE, .02f);
        }
        pen.ring({ .5f, .3f }, .05f, crayon::ROSE);
        pen.line({ .5f, .42f }, { .52f, .88f }, crayon::LEAF, .03f);
        break;
    }
}

/* The buttons by the names on the pad that is plugged in, else the keys as the settings have them. */
std::string words(int which)
{
    using namespace controls;
    const bool        onPad = look::withPad();
    const std::string guard = buttonName(R1), cross = buttonName(CROSS), jump = buttonName(L1), sprint = buttonName(L3);
    switch (which)
    {
    case HINT_SPRINT: return onPad ? "Hold the left stick down: run!" : "Hold " + sprint + ": run!";
    case HINT_TURN: return "Standing, " + (onPad ? "press the left stick" : "tap " + sprint) + ": turn round";
    case HINT_DODGE: return feel().step_aside != 0.0f ? jump + " and a direction: step aside" : "Hold " + guard + ", then " + buttonName(CIRCLE) + ": step aside";
    case HINT_LOCK: return std::string("She keeps facing him. ") + (onPad ? "Right stick" : "Mouse to the side") + ": the next one";
    case HINT_LEAP:
        if (feel().own_moves != 0.0f)
            return "Running, " + jump + ": jump. With " + sprint + " held: leap far, for emergencies";
        return "Running, " + jump + ": leap. Sprinting, " + buttonName(TRIANGLE) + ": dive";
    case HINT_CORNER: return buttonName(R2) + ": turn round. Held: tight corners";
    case HINT_DOOR: return cross + " at the door: slam it. Stand there: hold it shut";
    case HINT_HANDS: return "Hold " + guard + ", then " + cross + " three times";
    case HINT_SHOVE: return "Somebody right before her, " + buttonName(TRIANGLE) + ": push him away";
    case HINT_LOOSE: return "Any button, quickly!";
    case HINT_WEAPON: return buttonName(L2) + ": the next weapon";
    case HINT_BREATH: return "Out of breath: stand still a moment";
    }
    return "";
}
} // namespace

void ui::running(ImDrawList *draw, ImVec2 at, float size, double time)
{
    Pen pen = { draw, at, size, 1.0f, (int)(time * 5.0) };
    picture(pen, HINT_SPRINT, (int)(time * 5.0));
}

void hintDone(Hint which)
{
    switch (which)                      /* whoever says this has carried it out: the list of controls ticks it */
    {
    case HINT_SPRINT: controls::did(controls::SPRINT_DOES); break;
    case HINT_TURN: controls::did(controls::TURN_DOES); break;
    case HINT_CORNER: controls::did(controls::CORNER_DOES); break;
    case HINT_WEAPON: controls::did(controls::WEAPON_DOES); break;
    case HINT_LOOSE: controls::did(controls::SHAKE_DOES); break;
    case HINT_LOCK: controls::did(controls::NEXT_DOES); break;
    default: break;
    }
    if (!s_read)
        read();
    if (s_known[which].done)
        return;
    s_known[which].done = true;
    if (s_now == which)
        s_doneAt = gameStep();
    write();
    std::fprintf(stderr, "ror15hint %d %s done\n", gameStep(), NAMES[which]);
}

void hintsAgain()
{
    for (Known &k : s_known)
        k = Known();
    s_read = true;
    s_last = -100000;
    write();
}

void hintTick()
{
    leftTells();
    static int s_frame = -1;
    if (s_frame == gameStep())
        return;
    s_frame = gameStep();
    if (!s_read)
        read();
    MagScene  &scene = g_magSystem.m_scene;
    MagLifePC &pc = scene.m_pc;
    const bool plays = feel().hints != 0.0f && pc.m_actor != nullptr && (int)scene.m_menu_id == -1 && gameStep() - controlFrame() < 45 && g_gamMan.m_chapter > 0 && g_gamMan.m_chapter < 90;
    s_ran = plays && pc.m_state == 3 ? s_ran + 1 : s_ran;
    s_stood = plays && pc.m_state == 1 ? s_stood + 1 : 0;
    if (s_now >= 0)
    {
        const int since = gameStep() - s_since;
        if (s_now == HINT_BREATH && breathLeft() > 0.8f)
            hintDone(HINT_BREATH);
        if (!plays || since > SHOWS || (s_known[s_now].done && since > LEAST && gameStep() - s_doneAt > SECOND))
            show(-1);
    }
    if (!plays || enemiesHeld())                                /* a test sets them down: for one step they stand right next to her */
        return;
    for (int i = 0; i < HINTS; i++)
    {
        if (s_known[i].done || s_known[i].shown >= TIMES || s_known[i].today || i == s_now)
            continue;
        const bool urgent = i <= HINT_LOCK;
        if (s_now >= 0 && !(i == HINT_LOOSE))                   /* being held can't wait for a drawing about running */
            continue;
        if (gameStep() - s_last < (urgent ? SECOND : REST) || !helps(i, pc))
            continue;
        show(i);
        return;
    }
}

const char *hintNow()
{
    return s_now >= 0 ? NAMES[s_now] : "none";
}

void drawHints()
{
    static float s_in;
    static int   s_drawn = -1;
    static const char *const s_all = std::getenv("ROR15_HINTS");             /* a test: the one with this name, or all of them in turn, two and a half seconds each */
    static const int         s_one = s_all != nullptr ? (int)(std::find(NAMES, NAMES + HINTS, std::string(s_all)) - NAMES) : HINTS;
    const float  dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
    const int    now = s_one < HINTS ? s_one : s_all != nullptr ? (int)(ImGui::GetTime() / 2.5) % HINTS : s_now;
    if (now >= 0 && (s_drawn == now || s_in <= 0.0f))
        s_drawn = now;
    if (s_all != nullptr && s_drawn != now)
        std::fprintf(stderr, "ror15hint shows %s\n", NAMES[now]);
    if (s_all != nullptr)
        s_drawn = now;
    s_in = std::clamp(s_in + (now >= 0 && s_drawn == now ? 2.6f : -3.2f) * dt, 0.0f, 1.0f);
    if (s_in <= 0.0f || s_drawn < 0)
        return;
    ImVec2 a, b;
    ui::picture(&a, &b);
    const float u = (b.y - a.y) / 720.0f, w = 268.0f * u, h = 262.0f * u, ease = 1.0f - (1.0f - s_in) * (1.0f - s_in);
    const float sway = std::sin((float)ImGui::GetTime() * 1.3f) * 2.0f * u;
    const ImVec2 at(b.x - (w + 26.0f * u) * ease + (1.0f - ease) * 20.0f * u, a.y + (b.y - a.y) * 0.16f + sway), end(at.x + w, at.y + h);
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    if (const std::string text = words(s_drawn); slate::ready() && slate::knows(text))     /* a small slate: like the pages of her bag it comes out of nothing, and stays where it is */
    {
        const float  v = slate::unit(a, b), inside = 14.0f * v;
        const ImVec2 p(b.x - w - 26.0f * u, a.y + (b.y - a.y) * 0.16f), size = slate::textSize(text, v, w - 2.0f * inside), q(p.x + w, p.y + 200.0f * u + size.y + 2.0f * inside);
        slate::board(draw, p, q, v, s_in * 0.94f);
        slate::frame(draw, ImVec2(p.x + 7.0f * v, p.y + 7.0f * v), ImVec2(q.x - 7.0f * v, q.y - 7.0f * v), v, slate::faded(slate::CHALK, s_in), 11);
        Pen pen = { draw, ImVec2(p.x + w * 0.5f - 98.0f * u, p.y + 12.0f * u), 196.0f * u, s_in, slate::version(0) };
        picture(pen, s_drawn, (int)(ImGui::GetTime() * 2.0));
        slate::text(draw, ImVec2(p.x + (w - size.x) * 0.5f, q.y - inside - size.y), v, text, slate::faded(slate::PLAIN, s_in), w - 2.0f * inside);
        if (s_known[s_drawn].done)              /* a tick, as she would make one */
            slate::stroke(draw, { ImVec2(q.x - 34.0f * v, p.y + 20.0f * v), ImVec2(q.x - 28.0f * v, p.y + 27.0f * v), ImVec2(q.x - 14.0f * v, p.y + 12.0f * v) }, v, slate::faded(slate::BRIGHT, s_in), 3, true, 1.6f);
        return;
    }
    draw->PushClipRect(a, b, true);
    draw->AddRectFilled(ImVec2(at.x + 6.0f * u, at.y + 8.0f * u), ImVec2(end.x + 6.0f * u, end.y + 8.0f * u), IM_COL32(0, 0, 0, 90), 3.0f);
    /* torn along its edges */
    constexpr int TEARS = 14;
    for (int i = 0; i < TEARS; i++)
    {
        const float x = at.x + w * (float)i / TEARS, step = w / TEARS;
        draw->AddRectFilled(ImVec2(x, at.y + crayon::wobble(5, i) * 3.5f * u), ImVec2(x + step + 1.0f, end.y + crayon::wobble(9, i) * 4.0f * u), crayon::PAPER);
    }
    crayon::sheet(draw, at, end, at, end);
    const double time = ImGui::GetTime();
    Pen          pen = { draw, ImVec2(at.x + w * 0.5f - 98.0f * u, at.y + 8.0f * u), 196.0f * u, 1.0f, (int)(time * 5.0) };
    picture(pen, s_drawn, (int)(time * 2.0));
    crayon::pushHand(22.0f * u);
    const std::string text = words(s_drawn);
    const ImVec2      size = ImGui::CalcTextSize(text.c_str(), nullptr, false, w - 20.0f * u);
    draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(at.x + (w - size.x) * 0.5f, end.y - 12.0f * u - size.y), crayon::INK, text.c_str(), nullptr, w - 20.0f * u);
    crayon::popHand();
    if (s_known[s_drawn].done)
        crayon::mark(draw, ImVec2(end.x - 34.0f * u, at.y + 30.0f * u), 24.0f * u, crayon::GOOD, crayon::LEAF);
    draw->PopClipRect();
}
} // namespace ror15
