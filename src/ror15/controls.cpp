/* The list of controls over the game, for trying them out: every button drawn, key and controller beside each other, with what it does right now. A press
 * lights it up; a tick says that the game has done it, a small empty ring that it has not. It takes no clicks, and moves to the other side when
 * Jennifer stands behind it. The lines stand in controls.def (no ROM counterpart). */
#include "ror15/tumble.h"
#include "ror15/controls.h"
#include "ror15/dens.h"
#include "ror15/tuned.h"
#include "ror15/session.h"
#include "ror15/acts.h"
#include "ror15/aid.h"
#include "ror15/ask.h"
#include "ror15/block.h"
#include "ror15/blows.h"
#include "ror15/brawl.h"
#include "ror15/buttons.h"
#include "ror15/chain.h"
#include "ror15/debug.h"
#include "ror15/eyes.h"
#include "ror15/launcher.h"
#include "ror15/feel.h"
#include "ror15/fists.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/ui.h"

#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/io/rosepan_input.h"

#include <SDL3/SDL.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <set>
#include <string>

namespace ror15::controls
{
namespace
{
constexpr int NONE = -1;
#define KEYS(...) { __VA_ARGS__ }
struct Line
{
    const char *name;
    When        when;
    int         keys[3];
    int         count;
    const char *words;
};
template <int N> constexpr Line line(const char *name, When when, const int (&keys)[N], const char *words)
{
    Line l = { name, when, { -1, -1, -1 }, N, words };
    for (int i = 0; i < N; i++)
        l.keys[i] = keys[i];
    return l;
}
constexpr Line LINES[] = {
#define CONTROL(name, when, keys, move, counts, words) line(#name, when, keys, words),
#include "ror15/controls.def"
#undef CONTROL
};

/* Every move of hers has a line, or this doesn't build. STILL is none, and DODGED is a step that made a blow miss. */
namespace moved
{
constexpr int NONE = -1, STILL = chain::STILL, SPRINT = chain::SPRINT, STEP = chain::STEP, DIVE = chain::DIVE, TURN = chain::TURN, LEAP = chain::LEAP, JUMP = chain::JUMP, HOP = chain::HOP,
              BLOW = chain::BLOW, CHARGE = chain::CHARGE, KICK = chain::KICK;
constexpr int ALL[] = {
#define CONTROL(name, when, keys, move, counts, words) moved::move,
#include "ror15/controls.def"
#undef CONTROL
};
constexpr bool complete()
{
    for (int m = 0; m < chain::MOVES; m++)
    {
        bool there = m == chain::STILL || m == chain::DODGED;
        for (const int has : ALL)
            there = there || has == m;
        if (!there)
            return false;
    }
    return true;
}
} // namespace moved
static_assert(moved::complete(), "a move of chain.def has no line in controls.def");

bool counts(int which)
{
    constexpr bool ALWAYS = true;
    switch (which)
    {
#define CONTROL(name, when, keys, move, counts, words) case name##_DOES: return counts;
#include "ror15/controls.def"
#undef CONTROL
    }
    return false;
}

TUNED double SHINES = 0.5, ANSWERS = 0.75, SHOWS = 1.0, LONG = 0.35;        /* seconds: a press fades; the game may take so long to answer; tick and ring stay; "held" */
struct Now
{
    double lit = -10.0, asked = -10.0, did = -10.0, nothing = -10.0;
    bool   down = false, waits = false;         /* waits: pressed, and the game hasn't answered yet */
};
Now              s_lines[CONTROLS];
double           s_key[BUTTONS], s_pad[BUTTONS], s_since[BUTTONS];              /* when it was down last, on each of the two; since when it is */
float            s_much[BUTTONS];                                               /* how far a trigger or a stick is pushed */
bool             s_down[BUTTONS];
float            s_stick[2][2];
When             s_when = WALK;
std::set<int>    s_held;                                                        /* keys a test holds */
bool             s_began;

double clock()                                  /* in a test, however fast it runs, a second is thirty steps */
{
    const double t = askClock();
    if (t >= 0.0)
        return t;
    static Uint64 s_stood, s_since;             /* with F5 the lights and ticks stand too, to look at them */
    const Uint64  now = SDL_GetTicks();
    if (debug::stands())
    {
        s_since = s_since == 0 ? now : s_since;
        return (double)(s_since - s_stood) / 1000.0;
    }
    if (s_since != 0)
        s_stood += now - s_since;
    s_since = 0;
    return (double)(now - s_stood) / 1000.0;
}

const MagLifePC &her()
{
    return g_magSystem.m_scene.m_pc;
}

/* What moment is it? */
When moment()
{
    const MagScene &scene = g_magSystem.m_scene;
    if ((int)scene.m_menu_id != -1 || sceneAsks())
        return MENU;
    if (g_gamMan.isMsgBusy() != 0 || scene.m_sub_mode.m_mode == 5)
        return READS;
    if (sceneRuns())
        return SCENE;
    if (her().m_state == 8 || her().m_state == 9)
        return HELD;
    if (tumble::lies())
        return FLOOR;
    if (dens::busy())
        return HIDES;
    return her().m_stance != 0 || her().m_state == 10 ? FIGHT : WALK;
}

/* ---- what is pressed ---- */

float amount(int button, bool onPad)            /* 0 to 1, of the thing itself */
{
    if (button < 16)
    {
        RosePan_InputButtonBinding b;
        if (!onPad && RosePan_InputGetButtonBinding(button, &b))
            for (const RosePan_InputSource &src : b.src)
                if (src.kind == ROSEPAN_SRC_KEY && s_held.count(src.code) != 0)
                    return 1.0f;
        return RosePan_InputAmount(button, onPad ? 1 : 0);
    }
    if (button == LS || button == RS)
        return RosePan_InputStickAmount(button == LS ? 0 : 1, onPad ? 1 : 0);
    return 0.0f;
}

bool holds(const Line &l)
{
    for (int i = 0; i < l.count; i++)
    {
        const int key = l.keys[i];
        if (key == MARK || key == SINK || key == SEES || key == SHEET || key == TOOLS || key == CAPS)                        /* the game never gets it: markkey.cpp says when */
            return false;
        if (key == HOLD ? s_since[l.keys[i - 1]] < 0.0 || clock() - s_since[l.keys[i - 1]] < LONG : key == ANY ? !(s_down[CROSS] || s_down[CIRCLE] || s_down[SQUARE] || s_down[TRIANGLE] || s_down[L1] || s_down[R1])
                        : key == LS && l.when == MENU ? !(s_down[LS] || s_down[UP] || s_down[DOWN] || s_down[LEFT] || s_down[RIGHT]) : !s_down[key])
            return false;
    }
    return true;
}

/* Another one asks for the same and more: with L1 and the stick it isn't L1 alone. */
bool isPartOf(const Line &small, const Line &big)
{
    if (small.count >= big.count || small.when != big.when)
        return false;
    for (int i = 0; i < small.count; i++)
        if (std::find(big.keys, big.keys + big.count, small.keys[i]) == big.keys + big.count)
            return false;
    return true;
}
} // namespace

void pad(const unsigned char *report)
{
    const double   now = clock();
    const unsigned up = (unsigned)report[0] << 8 | report[1];                    /* a bit is 0 while its button is down */
    static constexpr unsigned BITS[16] = { 0x1000, 0x4000, 0x8000, 0x2000, 0x0010, 0x0040, 0x0080, 0x0020, 0x0004, 0x0001, 0x0008, 0x0002, 0x0800, 0x0100, 0x0200, 0x0400 };
    static double s_last;
    if (now < s_last - 0.01)                    /* a test begins or ends, and with it another clock: what was lit then would shine until this one is as far */
    {
        std::fill(std::begin(s_lines), std::end(s_lines), Now());
        s_began = false;
    }
    s_last = now;
    if (!s_began)
    {
        s_began = true;
        std::fill(std::begin(s_key), std::end(s_key), -10.0);
        std::fill(std::begin(s_pad), std::end(s_pad), -10.0);
        std::fill(std::begin(s_since), std::end(s_since), -1.0);
    }
    for (int i = 0; i < 2; i++)                                                  /* the right stick comes first in the report */
        for (int k = 0; k < 2; k++)
            s_stick[i][k] = std::clamp(((float)report[(i == 0 ? 4 : 2) + k] - 127.0f) / 127.0f, -1.0f, 1.0f);
    bool fresh = false;
    bool freshly[BUTTONS] = {};
    for (int i = 0; i < ANY; i++)
    {
        const float push = i == LS || i == RS ? std::hypot(s_stick[i - LS][0], s_stick[i - LS][1]) : 0.0f;
        const float key = amount(i, false), really = amount(i, true);
        const bool  down = i < 16 ? (up & BITS[i]) == 0 : push > 0.3f;
        s_much[i] = i < 16 ? std::max(really, down ? 1.0f : 0.0f) : std::min(push, 1.0f);
        if (down && !s_down[i])
        {
            freshly[i] = fresh = true;
            s_since[i] = now;
        }
        else if (!down)
            s_since[i] = -1.0;
        s_down[i] = down;
        /* which of the two was it? A test presses neither: then it is the one that is being used */
        if (key > 0.3f || (down && really <= 0.3f && !look::withPad()))
            s_key[i] = now;
        if (really > 0.3f || (down && key <= 0.3f && look::withPad()))
            s_pad[i] = now;
    }
    for (const int c : { CROSS, CIRCLE, SQUARE, TRIANGLE })
        s_key[ANY] = std::max(s_key[ANY], s_key[c]), s_pad[ANY] = std::max(s_pad[ANY], s_pad[c]);

    for (int i = 0; i < CONTROLS; i++)
    {
        const Line &l = LINES[i];
        Now        &n = s_lines[i];
        const bool  down = (l.when == s_when || (l.when == FIGHT && s_when == WALK && s_down[R1])) && counts(i) && holds(l);
        bool        asks = down && !n.down && (fresh || l.keys[l.count - 1] == HOLD);
        if (down && fresh && !asks)                                              /* pressed again while the rest stayed down */
            asks = freshly[l.keys[l.count - 1]] || (l.keys[0] == ANY && (freshly[CROSS] || freshly[CIRCLE] || freshly[SQUARE] || freshly[TRIANGLE]));
        for (int k = 0; asks && k < CONTROLS; k++)
            asks = !(isPartOf(l, LINES[k]) && counts(k) && holds(LINES[k]) && LINES[k].keys[LINES[k].count - 1] != HOLD);
        n.down = down;
        if (down)
            n.lit = now;
        if (asks)
        {
            n.asked = now;
            n.waits = true;
        }
    }
}

/* Could one press have meant both? The stick and R1 don't count: she runs or keeps her weapon up all the time, and that answers no other button. */
static bool samePress(const Line &a, const Line &b)
{
    if (a.name == b.name)
        return true;
    for (int i = 0; i < a.count; i++)
        if (a.keys[i] != LS && a.keys[i] != RS && a.keys[i] != R1 && a.keys[i] != HOLD && std::find(b.keys, b.keys + b.count, a.keys[i]) != b.keys + b.count)
            return true;
    return false;
}

void did(Control which)
{
    const double now = clock();
    if (now - s_lines[which].did > 0.25 && s_lines[which].waits)
    {
        std::fprintf(stderr, "ror15control %d %s\n", gameStep(), LINES[which].name);
        session::event("did", LINES[which].name);
    }
    s_lines[which].did = now;
    if (which == KEEP_DOES || which == PACE_DOES)
        s_lines[which].lit = now;
    for (int i = 0; i < CONTROLS; i++)                                           /* the same press may have meant several of them: it is answered */
        if (samePress(LINES[i], LINES[which]) && now - s_lines[i].asked <= ANSWERS)
            s_lines[i].waits = false;
}

void sound()
{
    if (s_when != MENU && s_when != READS)
        return;
    for (int i = 0; i < CONTROLS; i++)
        if (s_lines[i].waits && LINES[i].when == s_when && clock() - s_lines[i].asked < 0.3)
            return did((Control)i);
}

/* What is she doing? Everything that can be seen in her is read here, the rest says it by itself: did(). */
void step()
{
    static int s_at = -1, s_view = -1, s_menu = -1;
    if (gameStep() == s_at)
        return;
    s_at = gameStep();
    const double     now = clock();
    const MagLifePC &pc = her();
    const When       when = moment();
    const int        menu = (int)g_magSystem.m_scene.m_menu_id;
    if (menu != s_menu && menu == 0x10000)
        did(BAG_DOES);
    if (menu != s_menu && menu == 0x10001)
        did(MAP_DOES);
    if (s_when == READS && when != READS)
        did(READ_DOES);
    if (s_when == MENU && when != MENU)
        did(s_lines[BACK_DOES].waits ? BACK_DOES : YES_DOES);
    if (s_when == WALK && when != WALK && when != FIGHT && s_lines[USE_DOES].waits)       /* a thing looked at: there is something to read */
        did(USE_DOES);
    s_menu = menu;
    s_when = when;
    if (sceneStands())
        did(WAIT_DOES);
    if (sceneHurries())
        did(PAGES_DOES);
    if (s_view >= 0 && s_view != feel().view)
        did(VIEW_DOES);
    s_view = feel().view;
    if (pc.m_actor != nullptr && (when == WALK || when == FIGHT))
    {
        const int state = pc.m_state;
        if (acts::on())
            did(acts::kind() == acts::LEAP ? LEAP_DOES : acts::small() ? DIVE_DOES : acts::kind() == acts::RUNS ? JUMP_DOES : acts::kind() == acts::SPOT ? HOP_DOES : pc.m_stance != 0 ? DODGE_DOES : s_down[LS] ? STEP_DOES : HOP_DOES);
        else if (moves::leaping())
            did(JUMP_DOES);
        else if (moves::busy())
            did(DIVE_DOES);
        else if ((state == 2 || state == 3) && pc.m_stance == 0)
            did(RUN_DOES);
        if (pc.m_stance != 0)
            did(RAISE_DOES);
        if (block::blocks())
            did(BLOCK_DOES);
        if (state == 10)
            did(fists::kicks() ? BOOT_DOES : fists::pushing() ? PUSH_DOES : blows::shoves() ? SHOVE_DOES : blows::heldBack() ? CHARGE_DOES : brawl::doing() ? (blows::asksWide() ? KICK_DOES : BLOW_DOES) : g_gamMan.m_equipItem == 0xa00 && blows::row() == 2 ? THIRD_DOES : blows::asksWide() ? WIDE_DOES : BLOW_DOES);
        if (state == 20)
            did(RELOAD_DOES);
        if (s_down[RS] && feel().view != VIEW_ORIGINAL)
            did(LOOK_DOES);
    }
    for (Now &n : s_lines)
        if (n.waits && now - n.asked > ANSWERS)
        {
            n.waits = false;
            n.nothing = now;
            session::event("nothing", LINES[&n - s_lines].name);
        }
}

/* ---- names ---- */

namespace
{
enum Kind { NO_PAD, PLAYSTATION, SWITCH_PAD, OTHER_PAD };
Kind        s_kind = NO_PAD;
std::string s_called;                           /* the controller, by its own name */

void lookAtPad()
{
    static Uint64 s_next;
    if (SDL_GetTicks() < s_next)
        return;
    s_next = SDL_GetTicks() + 1000;
    char name[80] = "";
    if (!SDL_HasGamepad() || !RosePan_InputGetActiveGamepad(name, (int)sizeof(name), nullptr, 0))
    {
        s_kind = NO_PAD;
        s_called.clear();
        return;
    }
    int             count = 0;
    SDL_JoystickID *all = SDL_GetGamepads(&count);
    SDL_GamepadType type = SDL_GAMEPAD_TYPE_UNKNOWN;
    for (int i = 0; all != nullptr && i < count; i++)
        if (const char *its = SDL_GetGamepadNameForID(all[i]); type == SDL_GAMEPAD_TYPE_UNKNOWN || (its != nullptr && SDL_strcmp(its, name) == 0))
            type = SDL_GetGamepadTypeForID(all[i]);
    SDL_free(all);
    s_kind = type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5 ? PLAYSTATION
           : type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO || type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR ? SWITCH_PAD : OTHER_PAD;
    s_called = name;
}

std::string shortKey(int scancode)
{
    const std::string name = SDL_GetScancodeName((SDL_Scancode)scancode);
    static constexpr std::pair<const char *, const char *> SHORT[] = { { "Left Shift", "Shift" }, { "Right Shift", "R Shift" }, { "Left Ctrl", "Ctrl" }, { "Right Ctrl", "R Ctrl" }, { "Left Alt", "Alt" },
                                                                        { "Escape", "Esc" }, { "Return", "Enter" }, { "Backspace", "Back" }, { "Mouse Left", "Mouse" } };
    for (const auto &[is, says] : SHORT)
        if (name == is)
            return says;
    return name;
}
} // namespace

std::string sourceName(int kind, int code)
{
    if (kind == ROSEPAN_SRC_KEY)
        return shortKey(code);
    if (kind == ROSEPAN_SRC_NONE)
        return "-";
    lookAtPad();
    static constexpr const char *PS[] = { "Up", "Down", "Left", "Right", "", "", "", "", "L1", "L2", "R1", "R2", "Start", "Select", "L3", "R3" };
    static constexpr const char *SW[] = { "Up", "Down", "Left", "Right", "", "", "", "", "L", "ZL", "R", "ZR", "+", "-", "L stick", "R stick" };
    static constexpr const char *XB[] = { "Up", "Down", "Left", "Right", "", "", "", "", "LB", "LT", "RB", "RT", "Menu", "View", "LS", "RS" };
    int button = -1;
    if (kind == ROSEPAN_SRC_PAD_AXIS)
        button = code == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? L2 : code == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER ? R2 : -1;
    else
        switch (code)
        {
        case SDL_GAMEPAD_BUTTON_SOUTH:
        case SDL_GAMEPAD_BUTTON_EAST:
        case SDL_GAMEPAD_BUTTON_WEST:
        case SDL_GAMEPAD_BUTTON_NORTH: return padName((SDL_GamepadButton)code);
        case SDL_GAMEPAD_BUTTON_DPAD_UP: button = UP; break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: button = DOWN; break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: button = LEFT; break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: button = RIGHT; break;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: button = L1; break;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: button = R1; break;
        case SDL_GAMEPAD_BUTTON_START: button = START; break;
        case SDL_GAMEPAD_BUTTON_BACK: button = SELECT; break;
        case SDL_GAMEPAD_BUTTON_LEFT_STICK: button = L3; break;
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: button = R3; break;
        }
    if (button < 0)                             /* a paddle, a touch pad */
        return "button " + std::to_string(code);
    return s_kind == SWITCH_PAD ? SW[button] : s_kind == OTHER_PAD ? XB[button] : PS[button];
}

std::string buttonName(int button, bool onPad)
{
    lookAtPad();
    if (onPad)
    {
        switch (button)
        {
        case LS: return "left stick";
        case RS: return "right stick";
        case ANY: return "any";
        case HOLD: return "held";
        case MARK: return buttonName(SELECT, true) + "+" + buttonName(R1, true);
        case SINK: return buttonName(R3, true);
        case SEES: return buttonName(SELECT, true) + "+" + buttonName(R3, true);
        case SHEET: return buttonName(SELECT, true) + " held, " + buttonName(TRIANGLE, true);
        case TOOLS: return buttonName(SELECT, true) + " held";
        case CAPS: return "-";
        }
        if (button < 0 || button > R3)
            return "";
        RosePan_InputButtonBinding b;
        if (RosePan_InputGetButtonBinding(button, &b))
            for (const RosePan_InputSource &src : b.src)
                if (src.kind == ROSEPAN_SRC_PAD_BUTTON || src.kind == ROSEPAN_SRC_PAD_AXIS)
                    return sourceName(src.kind, src.code);
        return "-";
    }
    if (button == ANY)
        return "any";
    if (button == HOLD)
        return "held";
    if (button == MARK)
        return "F12";
    if (button == SHEET)
        return "F9";
    if (button == TOOLS)
        return "F3";
    if (button == SINK)
        return "Ctrl";
    if (button == CAPS)
        return "Caps Lock";
    if (button == SEES)
        return buttonName(R3, false);
    if (button == LS || button == RS)
    {
        std::string                all;
        const int                  first = button == LS ? 0 : 2;
        RosePan_InputStickBinding  x, y;
        if (!RosePan_InputGetStickBinding(first, &x) || !RosePan_InputGetStickBinding(first + 1, &y))
            return "";
        for (const RosePan_InputSource &src : { y.neg, x.neg, y.pos, x.pos })
            all += src.kind == ROSEPAN_SRC_KEY ? shortKey(src.code) : "";
        return button == RS && feel().mouse_look > 0.0f && feel().view != VIEW_ORIGINAL ? "Mouse" : all;
    }
    RosePan_InputButtonBinding b;
    if (button >= 0 && button < 16 && RosePan_InputGetButtonBinding(button, &b))
        for (const RosePan_InputSource &src : b.src)
            if (src.kind == ROSEPAN_SRC_KEY)
                return shortKey(src.code);
    return "-";
}

std::string buttonName(int button)
{
    return buttonName(button, look::withPad());
}

/* ---- the drawing ---- */

namespace
{
constexpr const char *TITLES[WHENS] = { "Walking", "Weapon up", "Somebody holds her", "A scene", "Something to read", "A menu", "Hiding", "On the floor" };
float                 s_row = 27.0f;            /* a line; closer together when all of them are shown, so the letters can be bigger */
constexpr float   LEAST = 0.6f;                 /* below it the letters are smaller than ten pixels */
TUNED float       KEYS_WIDE = 128.0f, PAD_WIDE = 104.0f, WORDS_WIDE = 236.0f, WHOLE = KEYS_WIDE + PAD_WIDE + WORDS_WIDE + 46.0f;

bool                  s_one;                    /* over the game: only the keys or only the controller, whichever is used */

float middle()                                  /* where the words begin */
{
    return s_one ? KEYS_WIDE : KEYS_WIDE + PAD_WIDE;
}

float shines(double last)
{
    return std::clamp(1.0f - (float)((clock() - last) / SHINES), 0.0f, 1.0f);
}

/* One button, small: a key, a round one with its sign, a stick that leans. Its right end comes back. */
float drawKey(ImDrawList *draw, ImVec2 at, float u, int button, bool onPad, float light, float alpha)
{
    const float grows = 1.0f + 0.18f * light, high = 9.5f * u * grows;
    const auto  ink = [&](ImU32 c, float much = 1.0f) { return crayon::faded(c, alpha * much); };
    const ImU32 face = light > 0.01f ? IM_COL32(242, 196 + (int)(20.0f * (1.0f - light)), 92 + (int)(110.0f * (1.0f - light)), 255) : IM_COL32(236, 226, 203, 255);
    if (button == HOLD || button == ANY)
    {
        const char  *says = button == ANY ? "any" : "...";
        const ImVec2 wide = ImGui::CalcTextSize(says);
        draw->AddText(ImVec2(at.x, at.y - wide.y * 0.5f), ink(crayon::INK), says);
        return at.x + wide.x + 4.0f * u;
    }
    if (onPad && (button == LS || button == RS || (button >= TRIANGLE && button <= CIRCLE)))
    {
        const ImVec2 c(at.x + 10.0f * u, at.y);
        draw->AddCircleFilled(ImVec2(c.x + 1.0f * u, c.y + 1.5f * u), high, IM_COL32(43, 42, 38, (int)(80.0f * alpha)), 20);
        draw->AddCircleFilled(c, high, ink(face), 20);
        draw->AddCircle(c, high, ink(light > 0.0f ? crayon::ROSE : crayon::INK), 20, 1.4f * u);
        if (button == LS || button == RS)                                        /* leans as far as it is pushed */
        {
            const float *push = s_stick[button - LS];
            const float  far = s_down[button] || s_much[button] > 0.05f ? 5.0f * u : 0.0f;
            draw->AddCircleFilled(ImVec2(c.x + push[0] * far, c.y + push[1] * far), 4.4f * u, ink(light > 0.0f ? crayon::ROSE : crayon::FADED), 12);
        }
        else
        {
            const std::string name = buttonName(button, true);
            const float       s = 4.6f * u * grows;
            const auto        stroke = [&](float x, float y, float z, float w, ImU32 color) { draw->AddLine(ImVec2(c.x + x * s, c.y + y * s), ImVec2(c.x + z * s, c.y + w * s), ink(color), 2.0f * u); };
            constexpr ImU32   BLUE = IM_COL32(70, 98, 150, 255), PINK = IM_COL32(178, 92, 128, 255);
            if (name == "Cross")
                stroke(-0.9f, -0.9f, 0.9f, 0.9f, BLUE), stroke(0.9f, -0.9f, -0.9f, 0.9f, BLUE);
            else if (name == "Circle")
                draw->AddCircle(c, s, ink(crayon::ROSE), 14, 2.0f * u);
            else if (name == "Square")
                draw->AddRect(ImVec2(c.x - s * 0.85f, c.y - s * 0.85f), ImVec2(c.x + s * 0.85f, c.y + s * 0.85f), ink(PINK), 0.0f, 0, 2.0f * u);
            else if (name == "Triangle")
                draw->AddTriangle(ImVec2(c.x, c.y - s), ImVec2(c.x + s, c.y + s * 0.75f), ImVec2(c.x - s, c.y + s * 0.75f), ink(crayon::LEAF), 2.0f * u);
            else
            {
                const ImVec2 wide = ImGui::CalcTextSize(name.c_str());
                draw->AddText(ImVec2(c.x - wide.x * 0.5f, c.y - wide.y * 0.5f), ink(crayon::ROSE), name.c_str());
            }
        }
        return at.x + 23.0f * u;
    }
    const std::string name = buttonName(button, onPad);
    const ImVec2      wide = ImGui::CalcTextSize(name.c_str());
    const float       half = std::max(9.0f * u, wide.x * 0.5f + 5.0f * u);
    const ImVec2      a(at.x - (grows - 1.0f) * half, at.y - high), b(at.x + half * (1.0f + grows), at.y + high);
    draw->AddRectFilled(ImVec2(a.x + 1.0f, a.y + 2.5f * u), ImVec2(b.x + 1.0f, b.y + 2.0f * u), ink(IM_COL32(150, 136, 108, 255)), 3.5f * u);
    draw->AddRectFilled(a, b, ink(face), 3.5f * u);
    if ((button == L2 || button == R2) && onPad && s_much[button] > 0.02f)         /* a trigger fills as far as it is pulled */
        draw->AddRectFilled(ImVec2(a.x, b.y - (b.y - a.y) * s_much[button]), b, ink(IM_COL32(224, 140, 60, 255), 0.7f), 3.5f * u);
    draw->AddRect(a, b, ink(light > 0.0f ? crayon::ROSE : crayon::INK), 3.5f * u, 0, 1.3f * u);
    draw->AddText(ImVec2(at.x + half - wide.x * 0.5f, at.y - wide.y * 0.5f), ink(crayon::INK), name.c_str());
    return at.x + half * 2.0f + 4.0f * u;
}

/* key, button, words, and what became of it */
void drawLine(ImDrawList *draw, ImVec2 at, float u, int which, float wide)
{
    const Line  &l = LINES[which];
    const Now   &n = s_lines[which];
    const bool   onPad = look::withPad(), ours = l.when == s_when;
    const double now = clock();
    const float  light = shines(n.lit), y = at.y + s_row * u * 0.5f;
    if (light > 0.0f)
        draw->AddRectFilled(ImVec2(at.x - 5.0f * u, at.y + 1.0f * u), ImVec2(at.x + wide, at.y + (s_row - 1.0f) * u), IM_COL32(236, 184, 74, (int)(120.0f * light)), 3.0f * u);
    for (const bool side : { false, true })
    {
        if (s_one && side != onPad)
            continue;
        float       x = at.x + (side && !s_one ? KEYS_WIDE * u : 0.0f);
        const float strong = side == onPad ? 1.0f : side && s_kind == NO_PAD ? 0.22f : 0.42f;
        for (int i = 0; i < l.count; i++)
            x = drawKey(draw, ImVec2(x, y), u, l.keys[i], side, l.keys[i] >= MARK ? light : l.keys[i] >= ANY ? 0.0f : ours ? shines(side ? s_pad[l.keys[i]] : s_key[l.keys[i]]) : 0.0f, strong);
    }
    const float  x = at.x + middle() * u;
    const ImVec2 words = ImGui::CalcTextSize(l.words);
    draw->AddText(ImVec2(x, y - words.y * 0.5f), light > 0.0f ? crayon::ROSE : ours ? crayon::INK : crayon::FADED, l.words);
    const ImVec2 mark(at.x + wide - 17.0f * u, y);
    if (now - n.did < SHOWS)
        crayon::mark(draw, ImVec2(mark.x - 8.0f * u, mark.y - 8.0f * u), 16.0f * u, crayon::GOOD, crayon::LEAF);
    else if (now - n.nothing < SHOWS)                                             /* pressed, and nothing came of it */
    {
        draw->AddCircle(mark, 6.0f * u, crayon::faded(crayon::ROSE, 0.9f), 14, 1.8f * u);
        draw->AddText(ImVec2(mark.x - ImGui::CalcTextSize("nothing").x - 9.0f * u, y - words.y * 0.5f), crayon::ROSE, "nothing");
    }
    /* for the click tests */
    const ImVec2 b(at.x + wide, at.y + s_row * u);
    crayon::spotAt((std::string("control ") + l.name).c_str(), at, b);
    if (light > 0.0f)
        crayon::spotAt((std::string("lit ") + l.name).c_str(), at, b);
    if (now - n.did < SHOWS)
        crayon::spotAt((std::string("done ") + l.name).c_str(), at, b);
    if (now - n.nothing < SHOWS)
        crayon::spotAt((std::string("nothing ") + l.name).c_str(), at, b);
}

/* The two columns: what is plugged in, and which of the two is being used. */
float drawHead(ImDrawList *draw, ImVec2 at, float u, float wide)
{
    lookAtPad();
    const bool  onPad = look::withPad();
    const auto  says = [&](float x, const std::string &text, bool used, float room) {
        ImGui::PushStyleColor(ImGuiCol_Text, used ? crayon::ROSE : crayon::FADED);
        ImGui::RenderTextEllipsis(draw, ImVec2(at.x + x, at.y), ImVec2(at.x + x + room, at.y + 22.0f * u), at.x + x + room, text.c_str(), text.c_str() + text.size(), nullptr);
        ImGui::PopStyleColor();
        if (used)
            crayon::line(draw, ImVec2(at.x + x, at.y + 18.0f * u), ImVec2(at.x + x + std::min(room, ImGui::CalcTextSize(text.c_str()).x), at.y + 18.0f * u), crayon::ROSE, 1.6f * u, 55);
    };
    if (s_one)
        says(0.0f, !onPad ? "Keyboard" : s_called.empty() ? "Controller" : s_called, true, wide - 8.0f * u);
    else
        says(0.0f, "Keyboard", !onPad, KEYS_WIDE * u);
    if (!s_one)
        says(KEYS_WIDE * u, s_kind == NO_PAD ? "no controller" : s_called, onPad, (wide - KEYS_WIDE * u) - 8.0f * u);
    crayon::spotAt(onPad ? "uses the controller" : "uses the keyboard", at, ImVec2(at.x + wide, at.y + 20.0f * u));
    return 26.0f * u;
}

int rows(bool all, int *titles)
{
    int  count = 0;
    bool seen[WHENS] = {};
    for (int i = 0; i < CONTROLS; i++)
        if (counts(i) && (all || LINES[i].when == s_when))
        {
            count++;
            seen[LINES[i].when] = true;
        }
    *titles = (int)std::count(std::begin(seen), std::end(seen), true);
    return count;
}

/* Below them the one thing that is chosen here. */
void drawHelp(ImDrawList *draw, ImVec2 at, float u, float wide)
{
    const float  y = at.y + s_row * u * 0.5f, high = 9.5f * u;
    const ImVec2 key = ImGui::CalcTextSize("H"), a(at.x, y - high), b(at.x + key.x + 11.0f * u, y + high);
    draw->AddRectFilled(ImVec2(a.x + 1.0f * u, a.y + 1.5f * u), ImVec2(b.x + 1.0f * u, b.y + 1.5f * u), IM_COL32(43, 42, 38, 80), 3.0f * u);
    draw->AddRectFilled(a, b, IM_COL32(236, 226, 203, 255), 3.0f * u);
    draw->AddRect(a, b, crayon::INK, 3.0f * u, 0, 1.3f * u);
    draw->AddText(ImVec2((a.x + b.x - key.x) * 0.5f, y - key.y * 0.5f), crayon::INK, "H");
    const std::string words = std::string("Puzzle help: ") + aid::name();
    draw->AddText(ImVec2(at.x + middle() * u, y - ImGui::CalcTextSize(words.c_str()).y * 0.5f), crayon::INK, words.c_str());
    crayon::spotAt((std::string("puzzle help ") + aid::name()).c_str(), at, ImVec2(at.x + wide, at.y + s_row * u));
}

/* Who has just begun has this list beside the picture without having asked for it: how it goes away stands below it, large. */
constexpr float FOOT = 62.0f;
void drawFoot(ImDrawList *draw, ImVec2 at, float u, float wide)
{
    const ImVec2 a = at;
    crayon::line(draw, ImVec2(at.x, at.y + 6.0f * u), ImVec2(at.x + wide - 8.0f * u, at.y + 6.0f * u), crayon::faded(crayon::INK, 0.5f), 1.4f * u, 91);
    crayon::pushHand(25.0f * u);
    const bool onPad = look::withPad();
    float      x = at.x;
    const float y = at.y + (onPad ? 22.0f : 36.0f) * u;
    const auto says = [&](const char *words, float by) {
        const ImVec2 size = ImGui::CalcTextSize(words);
        draw->AddText(ImVec2(x, by - size.y * 0.5f), crayon::INK, words);
        x += size.x + 7.0f * u;
    };
    if (onPad)
    {
        says("Hold", y);
        x = drawKey(draw, ImVec2(x, y), u * 1.3f, SELECT, true, 0.0f, 1.0f) + 5.0f * u;
        says("then", y);
        drawKey(draw, ImVec2(x, y), u * 1.3f, TRIANGLE, true, 0.0f, 1.0f);
        x = at.x;
        says("turns this list off", y + 27.0f * u);
    }
    else
    {
        x = drawKey(draw, ImVec2(x, y), u * 1.5f, SHEET, false, 0.0f, 1.0f) + 8.0f * u;
        says("turns this list off", y);
    }
    crayon::popHand();
    crayon::spotAt(onPad ? "list off by Select held" : "list off by F9", a, ImVec2(at.x + wide, at.y + FOOT * u));
}

float drawLines(ImDrawList *draw, ImVec2 at, float u, float wide, bool all)
{
    const float top = at.y;
    at.y += drawHead(draw, at, u, wide);
    int last = -1;
    for (int i = 0; i < CONTROLS; i++)
    {
        const Line &l = LINES[i];
        if (!counts(i) || (!all && l.when != s_when))
            continue;
        if (l.when != last)
        {
            last = l.when;
            crayon::pushHand(20.0f * u);
            draw->AddText(ImVec2(at.x, at.y), l.when == s_when ? crayon::ROSE : crayon::FADED, TITLES[l.when]);
            crayon::popHand();
            at.y += 24.0f * u;
        }
        drawLine(draw, at, u, i, wide);
        at.y += s_row * u;
    }
    drawHelp(draw, at, u, wide);
    return at.y + s_row * u - top;
}
} // namespace

namespace
{
/* Over the game it is the slate of her bag, not paper: dark, so that the game is seen through it, and light chalk that can be read on whatever lies
 * behind. What was drawn for the paper is turned round here: ink to chalk, light keys to dark ones like the L1 and R1 of 2006. */
ImU32 onSlate(ImU32 c)
{
    int       r = (int)(c >> IM_COL32_R_SHIFT & 255), g = (int)(c >> IM_COL32_G_SHIFT & 255), b = (int)(c >> IM_COL32_B_SHIFT & 255);
    const int a = (int)(c >> IM_COL32_A_SHIFT & 255), most = std::max({ r, g, b }), least = std::min({ r, g, b });
    if (r == 150 && g == 136 && b == 108)                                          /* the edge below a key */
        return IM_COL32(10, 11, 13, a);
    if (most - least < 46)
    {
        const int grey = 34 + std::max(0, 232 - (r + g + b) / 3) * 9 / 10;
        return IM_COL32(grey, grey, grey + (grey < 60 ? 6 : 0), a);
    }
    if (most > 215)                                                               /* a key that is pressed: its letter is chalk now */
        return IM_COL32(r * 6 / 10, g * 5 / 10, b * 4 / 10, a);
    return IM_COL32(std::min(255, r * 13 / 10 + 24), std::min(255, g * 13 / 10 + 24), std::min(255, b * 13 / 10 + 24), a);
}
} // namespace

int size()
{
    const Feel &f = feel();
    return f.controls < 0.5f ? 0 : f.controls > 1.5f || f.controls_form > 1.5f ? 2 : 1;         /* until 28 December one number was both, and 2 meant all */
}

void shows()
{
    Feel     &f = editFeel();
    const int was = size();
    if (was != 0)
        f.controls_form = (float)was;
    f.controls = was != 0 ? 0.0f : 1.0f;
    saveFeel();
}

void form()
{
    Feel &f = editFeel();
    f.controls_form = size() == 2 || (size() == 0 && f.controls_form > 1.5f) ? 1.0f : 2.0f;
    f.controls = std::min(f.controls, 1.0f);
    saveFeel();
}

void helps()
{
    editFeel().puzzle_help = (float)((aid::how() + 2) % 3);                       /* early, late, never */
    saveFeel();
}

void draw()
{
    ImVec2 a, b;
    ui::picture(&a, &b);
    const float u = (b.y - a.y) / 720.0f;
    if (size() == 0 || u < 0.45f || launcher::shows())
        return;
    const bool  all = size() == 2;
    int         titles = 0;
    const int   count = rows(all, &titles) + 1;                                  /* and puzzle help */
    s_row = all ? 20.5f : 27.0f;
    const float free = b.y - a.y - 24.0f * u, wants = 26.0f + 24.0f * (float)titles + s_row * (float)count + 18.0f, foot = launcher::on() ? FOOT * u : 0.0f, v = std::min(std::max((all ? u * 0.95f : u) * feel().controls_size, LEAST), (free - foot) / wants), wide = (WHOLE - PAD_WIDE) * v, high = wants * v + foot;
    /* it doesn't stand before her */
    static float s_side;                                                          /* 0: left, 1: right */
    static float s_to;
    ImVec2       she;
    if (const DogActor *actor = her().m_actor; actor != nullptr && debug::onScreen(actor->m_trans, a, b, &she))
    {
        if (she.x < a.x + wide + 70.0f * u && s_to < 0.5f && she.x < (a.x + b.x) * 0.5f - 20.0f * u)
            s_to = 1.0f;
        if (she.x > b.x - wide - 70.0f * u && s_to > 0.5f && she.x > (a.x + b.x) * 0.5f + 20.0f * u)
            s_to = 0.0f;
    }
    s_side += (s_to - s_side) * std::min(1.0f, ImGui::GetIO().DeltaTime * 9.0f);
    const float  left = a.x + 12.0f * u + s_side * (b.x - a.x - wide - 24.0f * u);
    const ImVec2 p(left, a.y + 12.0f * u), q(left + wide, p.y + high);
    ImDrawList  *draw = ImGui::GetBackgroundDrawList();
    draw->PushClipRect(a, b, true);
    draw->AddRectFilled(p, q, IM_COL32(16, 16, 17, (int)(235.0f * std::clamp(feel().controls_strength, 0.0f, 1.0f))), 2.0f);
    const int first = draw->VtxBuffer.Size;
    crayon::edge(draw, p, q, crayon::faded(crayon::INK, 0.5f));
    crayon::pushHand(17.0f * v);
    s_one = true;
    const float lines = drawLines(draw, ImVec2(p.x + 12.0f * v, p.y + 8.0f * v), v, wide - 18.0f * v, all);
    if (foot > 0.0f)
        drawFoot(draw, ImVec2(p.x + 12.0f * v, q.y - foot), u, wide - 18.0f * v);      /* as large as the picture allows, however small the list is */
    s_one = false;
    crayon::popHand();
    for (int i = first; i < draw->VtxBuffer.Size; i++)
        draw->VtxBuffer[i].col = onSlate(draw->VtxBuffer[i].col);
    draw->PopClipRect();
}

float drawAll(ImDrawList *draw, ImVec2 at, float wide)
{
    const float u = std::clamp(wide / WHOLE, 0.45f, 1.25f);
    s_row = 27.0f;
    crayon::pushHand(17.0f * u);
    const float high = drawLines(draw, ImVec2(at.x + 6.0f, at.y), u, wide - 12.0f, true);
    crayon::popHand();
    return high;
}

/* ---- for tests ---- */

namespace
{
template <class Has> std::string those(Has has)
{
    std::string all;
    for (int i = 0; i < CONTROLS; i++)
        if (has(s_lines[i]))
            all += (all.empty() ? "" : " ") + std::string(LINES[i].name);
    return all.empty() ? "none" : all;
}
} // namespace

std::string lit()
{
    return those([](const Now &n) { return n.down; });
}

std::string done()
{
    return those([](const Now &n) { return clock() - n.did < SHOWS; });
}

std::string nothing()
{
    return those([](const Now &n) { return clock() - n.nothing < SHOWS; });
}

void holds(int scancode, bool down)
{
    down ? (void)s_held.insert(scancode) : (void)s_held.erase(scancode);
}
} // namespace ror15::controls
