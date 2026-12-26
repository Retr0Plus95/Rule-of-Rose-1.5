/* The button that does something right now, drawn in crayon on a scrap of paper where it does it: at the door, over the thing on the floor, at him who has lost
 * his balance. Keyboard or controller, whichever was used last. It gets rarer with everything she has done that way: buttons.txt beside the autosaves. */
#include "ror15/ajar.h"
#include "ror15/balance.h"
#include "ror15/controls.h"
#include "ror15/buttons.h"
#include "ror15/debug.h"
#include "ror15/eyes.h"
#include "ror15/feel.h"
#include "ror15/fists.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/yard.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/ui.h"

#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "game/gamtrg.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/io/rosepan_paths.h"
#include "task/tsk_man.h"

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
enum Kind { DOOR, THING, LOOK, FINISH, SHOVE, KINDS };
const char *const      NAMES[KINDS] = { "door", "thing", "look", "finish", "shove" };
constexpr crayon::Icon ICONS[KINDS] = { crayon::DOORWAY, crayon::HAND, crayon::EYE, crayon::BURST, crayon::HAND };
constexpr int          SECOND = 30, NEW = 4, KNOWN = 14;        /* used so often: from then on later, and much later */

struct Mark
{
    int      kind = -1;
    unsigned id = 0;                                            /* the same one as before? */
    float    at[3] = {};
    bool     known = false;                                     /* a door that opens by itself when she walks into it */
    int      icon = -1;                                         /* another small drawing than its kind has */
};
Mark s_found, s_now;
int  s_foundAt = -100, s_there, s_uses[KINDS];
bool s_read, s_counted, s_shown;

std::filesystem::path file()
{
    static const char *const s_folder = std::getenv("ROR15_SAVES");
    return (s_folder != nullptr ? std::filesystem::path(s_folder) : std::filesystem::path(RosePan_PathUserDir()) / "autosave") / "buttons.txt";
}

void read()
{
    s_read = true;
    std::ifstream in(file());
    std::string   name;
    for (int uses; in >> name >> uses;)
        for (int i = 0; i < KINDS; i++)
            if (name == NAMES[i])
                s_uses[i] = uses;
}

void write()
{
    std::error_code ec;
    std::filesystem::create_directories(file().parent_path(), ec);
    std::ofstream out(file());
    for (int i = 0; i < KINDS; i++)
        out << NAMES[i] << ' ' << s_uses[i] << '\n';
}

/* What her hands are free for, the nearest first. */
Mark looksFor(MagLifePC &pc)
{
    static bool s_finishes;                     /* the blow under way was announced as the finishing one: no push over somebody who has just had it */
    s_finishes = s_finishes && pc.m_state == 10;
    if (balance::near())
        for (EmyMain *emy : g_emyManager.m_emy)
            if (emy != nullptr && balance::broken(emy->GetOid()))
            {
                Mark  m = { FINISH, emy->GetOid() };
                float at[4] = {};
                emy->getBasePos(at);
                if (std::hypot(at[0] - pc.m_actor->m_trans[0], at[2] - pc.m_actor->m_trans[2]) > 190.0f)
                    continue;
                m.at[0] = at[0], m.at[1] = at[1] - 120.0f, m.at[2] = at[2];
                s_finishes = true;
                return m;
            }
    const bool strikes = pc.m_state == 10 && !s_finishes && s_uses[SHOVE] < NEW && !fists::pushing();       /* the first times it stays through her blows too: between two of them there is no time to read it */
    if (((pc.m_state >= 1 && pc.m_state <= 3) || pc.m_state == 5 || pc.m_state == 6 || strikes) && !sprints())
        if (const unsigned oid = fists::before(); oid != 0)
        {
            Mark  m = { SHOVE, oid };
            float at[4] = {};
            g_emyManager.findEmy(oid)->getBasePos(at);
            m.at[0] = at[0], m.at[1] = at[1] - 80.0f, m.at[2] = at[2];
            return m;
        }
    if (pc.m_state < 1 || pc.m_state > 3)
        return {};
    float lies[4] = {};
    if (leftLies(pc.m_actor->m_trans, lies) || (costLies(lies) && std::hypot(lies[0] - pc.m_actor->m_trans[0], lies[2] - pc.m_actor->m_trans[2]) < 70.0f))
        return { THING, 1, { lies[0], lies[1] - 45.0f, lies[2] } };
    MagLifePCItemData things[10] = {};
    if (pc.collectNearItems(50.0f, things, 10) > 0)
        return { THING, (unsigned)things[0].m_obj_id, { things[0].m_pos[0], things[0].m_pos[1] - 45.0f, things[0].m_pos[2] } };
    Mark ours = { LOOK, 0 };
    if (int id = 0; yard::offers(&id, ours.at, &ours.icon))
    {
        ours.id = (unsigned)id;
        return ours;
    }
    if (int id = 0; ajar::offers(&id, ours.at))                             /* she can knock */
    {
        ours.id = (unsigned)id, ours.icon = crayon::HAND;
        return ours;
    }
    if (gameStep() - s_foundAt <= 1)
        return s_found;
    return {};
}
} // namespace

/* Everything this place asks for is there, only the press on Cross isn't (gamtrg.cpp). */
void pressWorks(const GamAreaTrg &t)
{
    if ((g_gamMan.m_flags & 4) == 0 || (g_gamMan.m_flags & 0x8000) != 0 || (unsigned)(g_magSystem.getPCStateClass() - 5) >= 3 || g_taskMan.getTask(g_gamMan.m_itemUseTaskId) != 0 ||
        t.m_entry == 0 || g_magSystem.m_scene.m_pc.m_actor == nullptr)
        return;
    const float *her = g_magSystem.m_scene.m_pc.m_actor->m_trans;
    float        mid[2] = { (t.m_rect[0] + t.m_rect[2]) * 0.5f, (t.m_rect[1] + t.m_rect[3]) * 0.5f };
    if ((t.m_flags & 0x40000) != 0)
        for (int i = 0; i < 2; i++)
            mid[i] = (t.m_rect[i] + t.m_rect[i + 2] + t.m_pt2[i] + t.m_pt3[i]) * 0.25f;
    Mark     m = { LOOK, t.m_id, { mid[0], her[1] - 100.0f, mid[1] } };
    unsigned oid = 0;
    if (nearestDoor(mid[0], mid[1], &oid) < 60.0f)
    {
        if (feel().door_marks == 0.0f)
            return;
        float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        g_gamMan.getFchr(oid)->getPos(at);
        m = { DOOR, oid, { at[0], at[1] - 115.0f, at[2] }, doorKnown(at) };
    }
    else if ((t.m_flags & 0x103) == 0)                          /* no place of its own: around an object, or anywhere */
    {
        if (const int actor = t.m_oid != 0 && g_gamMan.isObj(t.m_oid) != 0 ? g_gamMan.getActorNo(t.m_oid) : -1; actor >= 0)
        {
            const float *at = g_magSystem.m_scene.m_actors[actor].m_trans;
            m.at[0] = at[0], m.at[1] = at[1] - 100.0f, m.at[2] = at[2];
        }
        else
            m.at[0] = her[0], m.at[1] = her[1] - 175.0f, m.at[2] = her[2];
    }
    if (gameStep() == s_foundAt && s_found.kind == DOOR)
        return;
    s_found = m;
    s_foundAt = gameStep();
}

/* She pressed and it did something. */
void buttonUsed()
{
    controls::did(controls::USE_DOES);
    if (s_now.kind < 0 || s_counted)
        return;
    s_counted = true;
    s_uses[s_now.kind]++;
    write();
}

const char *buttonNow()
{
    return s_shown && s_now.kind >= 0 ? NAMES[s_now.kind] : "none";
}

void buttonTick()
{
    static int s_frame = -1;
    if (s_frame == gameStep())
        return;
    s_frame = gameStep();
    if (!s_read)
        read();
    MagScene  &scene = g_magSystem.m_scene;
    const int  how = (int)std::lround(feel().buttons);
    const bool plays = how > 0 && !yard::looks() && scene.m_pc.m_actor != nullptr && (int)scene.m_menu_id == -1 && !sceneRuns() && gameStep() - controlFrame() < 6 && g_gamMan.m_chapter > 0 && g_gamMan.m_chapter < 90;
    const Mark m = plays ? looksFor(scene.m_pc) : Mark();
    if (m.kind != s_now.kind || m.id != s_now.id)
    {
        s_there = 0;
        s_counted = false;
    }
    s_now = m;
    if (m.kind < 0)
    {
        s_shown = false;
        return;
    }
    s_there++;
    const int uses = s_uses[m.kind], waits = how >= 2 || m.kind == FINISH || m.kind == SHOVE ? 1 : uses < NEW ? 5 : uses < KNOWN ? SECOND * 5 / 4 : SECOND * 3;
    const bool show = s_there >= (how < 2 && m.known ? std::max(waits, SECOND * 2) : waits);
    if (show && !s_shown)
        std::fprintf(stderr, "ror15button %d %s, used %d times\n", gameStep(), NAMES[m.kind], uses);
    s_shown = show;
}

/* What is written on a button of the controller that is there; its place when that is unknown. */
std::string padName(int button)
{
    static Uint64          s_asked;
    static SDL_GamepadType s_type = SDL_GAMEPAD_TYPE_UNKNOWN;
    if (s_asked == 0 || SDL_GetTicks() - s_asked > 2000)
    {
        s_asked = SDL_GetTicks() + 1;
        int             count = 0;
        SDL_JoystickID *all = SDL_HasGamepad() ? SDL_GetGamepads(&count) : nullptr;
        s_type = all != nullptr && count > 0 ? SDL_GetGamepadTypeForID(all[0]) : SDL_GAMEPAD_TYPE_PS3;
        SDL_free(all);
    }
    switch (SDL_GetGamepadButtonLabelForType(s_type, (SDL_GamepadButton)button))
    {
    case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
    case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
    case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
    case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Cross";
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Circle";
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Square";
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
    default: return button == SDL_GAMEPAD_BUTTON_SOUTH ? "A" : button == SDL_GAMEPAD_BUTTON_EAST ? "B" : button == SDL_GAMEPAD_BUTTON_WEST ? "X" : "Y";
    }
}

/* ---- the drawing ---- */
namespace
{
/* One button, its middle at c: pressed again and again, with small rays. How wide it is comes back. */
float drawOne(ImDrawList *draw, ImVec2 c, float u, const std::string &name, float alpha, bool pressed, bool really)
{
    const int   seed = (int)(ImGui::GetTime() * 4.0) * 17 + (int)name[0];
    const float down = pressed ? 3.0f * u : 0.0f, r = 17.0f * u;
    const auto  ink = [&](ImU32 color) { return crayon::faded(color, alpha); };
    const auto  line = [&](float x, float y, float z, float w, ImU32 color, float wide) { crayon::line(draw, ImVec2(x, y), ImVec2(z, w), ink(color), wide * u, seed + (int)(x + y)); };
    float       half = r;
    if (really)
    {
        constexpr ImU32 BLUE = IM_COL32(70, 98, 150, 255), PINK = IM_COL32(178, 92, 128, 255);
        draw->AddCircleFilled(ImVec2(c.x + 1.5f * u, c.y + 4.0f * u), r, IM_COL32(43, 42, 38, (int)(90.0f * alpha)), 24);
        draw->AddCircleFilled(ImVec2(c.x, c.y + down), r, ink(IM_COL32(236, 226, 203, 255)), 24);
        for (int i = 0; i < 10; i++)
        {
            const float a = (float)i * 0.6283f, b = a + 0.68f;
            line(c.x + std::cos(a) * r, c.y + down + std::sin(a) * r, c.x + std::cos(b) * r, c.y + down + std::sin(b) * r, crayon::INK, 2.0f);
        }
        const float s = r * 0.5f, x = c.x, y = c.y + down;
        if (name == "Cross")
        {
            line(x - s, y - s, x + s, y + s, BLUE, 3.2f);
            line(x + s, y - s, x - s, y + s, BLUE, 3.2f);
        }
        else if (name == "Circle")
            for (int i = 0; i < 8; i++)
                line(x + std::cos((float)i * 0.785f) * s * 1.1f, y + std::sin((float)i * 0.785f) * s * 1.1f, x + std::cos((float)i * 0.785f + 0.85f) * s * 1.1f, y + std::sin((float)i * 0.785f + 0.85f) * s * 1.1f,
                     crayon::ROSE, 3.2f);
        else if (name == "Square")
        {
            line(x - s, y - s, x + s, y - s, PINK, 3.2f);
            line(x + s, y - s, x + s, y + s, PINK, 3.2f);
            line(x + s, y + s, x - s, y + s, PINK, 3.2f);
            line(x - s, y + s, x - s, y - s, PINK, 3.2f);
        }
        else if (name == "Triangle")
        {
            line(x, y - s * 1.2f, x + s * 1.15f, y + s * 0.8f, crayon::LEAF, 3.2f);
            line(x + s * 1.15f, y + s * 0.8f, x - s * 1.15f, y + s * 0.8f, crayon::LEAF, 3.2f);
            line(x - s * 1.15f, y + s * 0.8f, x, y - s * 1.2f, crayon::LEAF, 3.2f);
        }
        else
        {
            crayon::pushHand(26.0f * u);
            const ImVec2 words = ImGui::CalcTextSize(name.c_str());
            draw->AddText(ImVec2(x - words.x * 0.5f, y - words.y * 0.5f), ink(crayon::ROSE), name.c_str());
            crayon::popHand();
        }
    }
    else
    {
        crayon::pushHand((name.size() > 1 ? 21.0f : 25.0f) * u);
        const ImVec2 words = ImGui::CalcTextSize(name.c_str());
        half = std::max(r, words.x * 0.5f + 11.0f * u);
        const ImVec2 a(c.x - half, c.y - r + down), b(c.x + half, c.y + r * 0.8f + down);
        draw->AddRectFilled(ImVec2(a.x, a.y + 3.0f * u), ImVec2(b.x, c.y + r * 0.8f + 5.0f * u), ink(IM_COL32(172, 158, 128, 255)), 5.0f * u);      /* its side */
        draw->AddRectFilled(a, b, ink(IM_COL32(236, 226, 203, 255)), 5.0f * u);
        line(a.x + 2.0f * u, a.y, b.x - 2.0f * u, a.y, crayon::INK, 2.0f);
        line(b.x, a.y + 2.0f * u, b.x, b.y, crayon::INK, 2.0f);
        line(b.x - 1.0f * u, b.y, a.x + 1.0f * u, b.y, crayon::INK, 2.0f);
        line(a.x, b.y, a.x, a.y + 2.0f * u, crayon::INK, 2.0f);
        draw->AddText(ImVec2(c.x - words.x * 0.5f, (a.y + b.y - words.y) * 0.5f), ink(crayon::INK), name.c_str());
        crayon::popHand();
    }
    if (pressed)
        for (int i = 0; i < 5; i++)
        {
            const float a = -2.5f + (float)i * 0.47f, x = std::cos(a), y = std::sin(a), wide = half + 5.0f * u;
            line(c.x + x * wide, c.y + y * (r + 4.0f * u), c.x + x * (wide + 7.0f * u), c.y + y * (r + 11.0f * u), crayon::ROSE, 2.2f);
        }
    return half * 2.0f;
}
} // namespace

void drawGoOn(ImDrawList *draw, ImVec2 c, float u, float alpha)
{
    const bool pad = look::withPad();
    drawOne(draw, c, u, controls::buttonName(controls::CROSS), alpha, std::fmod(ImGui::GetTime(), 1.15) > 0.82, pad);
}

void drawButtons()
{
    static Mark   s_mark;
    static float  s_in;
    static ImVec2 s_at;
    static const char *const s_all = std::getenv("ROR15_BUTTONS");          /* a test: always this one */
    const float   dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
    const bool    same = s_shown && (s_in <= 0.0f || (s_mark.kind == s_now.kind && s_mark.id == s_now.id));
    ImVec2        a, b, at;
    ui::picture(&a, &b);
    if (same)
    {
        s_mark = s_now;
        if (!debug::onScreen(s_mark.at, a, b, &at))
            at = ImVec2((a.x + b.x) * 0.5f, b.y - (b.y - a.y) * 0.16f);
    }
    else if (s_all != nullptr)
        for (int i = 0; i < KINDS; i++)
            if (SDL_strcmp(s_all, "all") == 0 ? (int)(ImGui::GetTime() / 2.5) % KINDS == i : SDL_strcmp(s_all, NAMES[i]) == 0)
            {
                s_mark.kind = i;
                at = ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
            }
    const bool there = same || s_all != nullptr;
    const float before = s_in;
    s_in = std::clamp(s_in + (there ? 4.5f : -5.0f) * dt, 0.0f, 1.0f);
    if (s_in <= 0.0f || s_mark.kind < 0)
        return;
    if (there)
        s_at = before <= 0.0f ? at : ImVec2(s_at.x + (at.x - s_at.x) * std::min(1.0f, dt * 14.0f), s_at.y + (at.y - s_at.y) * std::min(1.0f, dt * 14.0f));

    const bool        pad = look::withPad();
    const double      time = ImGui::GetTime();
    const float       u = (b.y - a.y) / 720.0f, pop = s_in * (1.0f + 0.35f * std::sin(s_in * 3.14159f)), s = u * std::max(0.05f, pop), alpha = std::min(1.0f, s_in * 1.6f);
    const bool        push = s_mark.kind == SHOVE;
    const std::string cross = controls::buttonName(push ? controls::TRIANGLE : controls::CROSS), guard = controls::buttonName(controls::R1);
    const bool        two = s_mark.kind == FINISH, pressed = std::fmod(time, 1.15) > 0.82;
    crayon::pushHand(21.0f * s);
    const float key = pad ? 34.0f * s : std::max(34.0f * s, ImGui::CalcTextSize(cross.c_str()).x + 22.0f * s), first = two ? std::max(34.0f * s, ImGui::CalcTextSize(guard.c_str()).x + 22.0f * s) + 14.0f * s : push ? 26.0f * s : 0.0f;
    crayon::popHand();
    const float  w = 16.0f * s + 38.0f * s + 12.0f * s + first + key + 14.0f * s, h = 58.0f * s;
    const float  sway = std::sin((float)time * 1.7f) * 2.2f * u;
    const ImVec2 c(std::clamp(s_at.x, a.x + w * 0.5f + 12.0f * u, b.x - w * 0.5f - 12.0f * u), std::clamp(s_at.y + sway, a.y + h * 0.5f + 12.0f * u, b.y - h * 0.5f - 12.0f * u));
    const ImVec2 p(c.x - w * 0.5f, c.y - h * 0.5f), q(c.x + w * 0.5f, c.y + h * 0.5f);
    ImDrawList  *draw = ImGui::GetBackgroundDrawList();
    draw->PushClipRect(a, b, true);
    draw->AddRectFilled(ImVec2(p.x + 4.0f * u, p.y + 5.0f * u), ImVec2(q.x + 4.0f * u, q.y + 5.0f * u), IM_COL32(0, 0, 0, (int)(90.0f * alpha)), 3.0f);
    constexpr int TEARS = 9;                                    /* a torn scrap */
    for (int i = 0; i < TEARS; i++)
    {
        const float x = p.x + w * (float)i / TEARS;
        draw->AddRectFilled(ImVec2(x, p.y + crayon::wobble(s_mark.kind + 3, i) * 2.6f * u), ImVec2(x + w / TEARS + 1.0f, q.y + crayon::wobble(s_mark.kind + 8, i) * 3.0f * u), crayon::faded(crayon::PAPER, alpha));
    }
    crayon::icon(draw, ImVec2(p.x + 12.0f * s, c.y - 19.0f * s), 38.0f * s, s_mark.icon >= 0 ? (crayon::Icon)s_mark.icon : ICONS[s_mark.kind], crayon::faded(crayon::INK, alpha));
    float x = p.x + 66.0f * s;
    if (push)                                                   /* away with him */
    {
        const float  go = pressed ? 4.0f * s : 0.0f, l = x - 8.0f * s + go, r = l + 20.0f * s, y = c.y - 1.0f * s;
        const ImU32  rose = crayon::faded(crayon::ROSE, alpha);
        crayon::line(draw, ImVec2(l, y), ImVec2(r, y), rose, 3.0f * s, 3);
        crayon::line(draw, ImVec2(r - 8.0f * s, y - 7.0f * s), ImVec2(r, y), rose, 3.0f * s, 4);
        crayon::line(draw, ImVec2(r - 8.0f * s, y + 7.0f * s), ImVec2(r, y), rose, 3.0f * s, 5);
        x += first;
    }
    if (two)
    {
        drawOne(draw, ImVec2(x + (first - 14.0f * s) * 0.5f, c.y - 1.0f * s), s, guard, alpha, true, false);
        x += first;
    }
    drawOne(draw, ImVec2(x + key * 0.5f, c.y - 1.0f * s), s, cross, alpha, pressed, pad);
    draw->PopClipRect();
}
} // namespace ror15
