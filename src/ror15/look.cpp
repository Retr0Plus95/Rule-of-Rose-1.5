/* The mouse in the two new views: it looks around, its left button strikes and its right one raises the weapon. With the tools
 * around the picture it belongs to them until somebody clicks into the picture, and Alt gives it back. */
#include "ror15/home.h"
#include "ror15/controls.h"
#include "ror15/crouch.h"
#include "ror15/eyes.h"
#include "ror15/feel.h"
#include "ror15/markkey.h"
#include "ror15/marks.h"
#include "ror15/moves.h"
#include "ror15/furnish.h"
#include "ror15/ror15.h"
#include "ror15/session.h"
#include "ror15/ui/ui.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>
#include <imgui.h>

#include <algorithm>

#include "mag/magsystem.h"
#include "rosepan/os/rosepan_host.h"

namespace ror15::look
{
namespace
{
SDL_Window *s_window;
bool        s_ours, s_clicked;
float       s_right, s_down;
bool        s_walks, s_ctrl;                    /* Caps Lock (without crouching also Ctrl, tapped): it stays so. Ctrl, held: the other one of the two */
Uint64      s_ctrlAt;
unsigned    s_buttons;                          /* 1: left, 2: right */

/* She listens, in a view the mouse is good for. */
bool wanted()
{
    if (furnish::building())
        return false;                           /* the mouse sets down furniture */
    float yaw;
    const bool looks = feel().view != VIEW_ORIGINAL && viewRotY(&yaw), strikes = feel().view == VIEW_ORIGINAL && feel().lock_on != 0.0f;      /* the classic view: only for the fight */
    return feel().mouse_look > 0.0f && (looks || strikes) && controlFrame() + 45 >= gameStep();
}

void give(bool ours)
{
    if (s_ours == ours || s_window == nullptr)
        return;
    s_ours = ours;
    s_right = s_down = 0.0f;
    s_buttons = 0;
    RosePan_HostRunOnMainThread([](void *) { SDL_SetWindowRelativeMouseMode(s_window, s_ours); }, nullptr);
}
} // namespace

/* Somebody sits here: beside ROR's other files a file "played" that was touched just now. The tests that run by themselves keep out
 * of the way of somebody who plays, but not of a ROR that was only left open (tools/gently.py). */
static Uint64 s_playedAt;
static int    s_withPad = -1;

bool withPad()
{
    static const char *const s_told = std::getenv("ROR15_DEVICE");          /* a test: pad or keys */
    if (s_told != nullptr)
        return SDL_strcmp(s_told, "pad") == 0;
    return s_withPad < 0 ? SDL_HasGamepad() : s_withPad != 0;
}

Uint64 playedAt()
{
    return s_playedAt;
}

static void somebody(const SDL_Event *e)
{
    const bool keys = e->type == SDL_EVENT_KEY_DOWN && !ImGui::GetIO().WantTextInput && (e->key.scancode < SDL_SCANCODE_F1 || e->key.scancode > SDL_SCANCODE_F12) &&
                      e->key.scancode != SDL_SCANCODE_PAGEUP && e->key.scancode != SDL_SCANCODE_PAGEDOWN && e->key.scancode != SDL_SCANCODE_ESCAPE && e->key.scancode != SDL_SCANCODE_TAB &&
                      (SDL_GetModState() & (SDL_KMOD_CTRL | SDL_KMOD_ALT)) == 0;
    if (keys || e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && std::abs((int)e->gaxis.value) > 12000))
    {
        s_playedAt = SDL_GetTicks();
        s_withPad = keys ? 0 : 1;
    }
    static const char *const s_last = home::setting("ROR15_LAST");
    static Uint64            s_told;
    const bool               does = e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_WHEEL || e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
                                    (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && std::abs((int)e->gaxis.value) > 12000);
    if (s_last == nullptr || !does || (s_told != 0 && SDL_GetTicks() - s_told < 10000))
        return;
    s_told = SDL_GetTicks();
    std::ofstream(std::filesystem::path(s_last).replace_filename("played")) << "1\n";
}

bool event(const SDL_Event *e)
{
    if (markkey::takes(e))
        return true;
    somebody(e);
    const bool frozen = markkey::frozen();                                      /* a mark asks: nothing of it is for the game */
    switch (e->type)
    {
    case SDL_EVENT_MOUSE_MOTION:
        if (!s_ours)
            return false;
        if (frozen)
            return true;
        s_right += e->motion.xrel;
        s_down += e->motion.yrel;
        return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    {
        const unsigned bit = e->button.button == SDL_BUTTON_LEFT ? 1u : e->button.button == SDL_BUTTON_RIGHT ? 2u : 0u;
        if (s_ours)
        {
            s_buttons = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ? s_buttons | bit : s_buttons & ~bit;
            return true;
        }
        if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && bit == 1u && wanted() && !frozen)
        {
            ImVec2 a, b;
            ui::picture(&a, &b);
            const bool inside = e->button.x > a.x && e->button.x < b.x && e->button.y > a.y && e->button.y < b.y;
            if (inside && !ImGui::GetIO().WantCaptureMouse)
            {
                s_window = SDL_GetWindowFromID(e->button.windowID);
                s_clicked = true;
            }
        }
        return false;
    }
    case SDL_EVENT_KEY_UP:
        if (e->key.scancode == SDL_SCANCODE_LCTRL)
        {
            s_ctrl = false;
            if (SDL_GetTicks() - s_ctrlAt < 220 && !frozen && feel().crouch != 0.0f)
                crouch::tap();
            else if (SDL_GetTicks() - s_ctrlAt < 220 && !frozen)
            {
                s_walks = !s_walks;
                note(s_walks ? "walks from now on" : "runs from now on");
            }
        }
        return false;
    case SDL_EVENT_KEY_DOWN:
        if (e->key.scancode == SDL_SCANCODE_CAPSLOCK && !e->key.repeat && !frozen && feel().walk_key != 0.0f && !ImGui::GetIO().WantTextInput)
        {
            s_walks = !s_walks;                 /* it stays so until it is pressed again, whatever the light on the keyboard says */
            controls::did(controls::PACE_DOES);
            note(s_walks ? "walks from now on" : "runs from now on");
        }
        if (e->key.scancode == SDL_SCANCODE_LCTRL && !e->key.repeat && !frozen)
        {
            s_ctrl = true;
            s_ctrlAt = SDL_GetTicks();
        }
        if (e->key.scancode == SDL_SCANCODE_LALT || e->key.scancode == SDL_SCANCODE_F3)
            s_clicked = false;
        return false;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        s_clicked = false;
        give(false);
        return false;
    default:
        return false;
    }
}

/* A click is needed in any case: a window that takes the mouse by itself is a trap. */
void tick()
{
    give(s_clicked && wanted() && !markkey::frozen());         /* a mark asks: the mouse draws a ring round the spot */
}

static float s_more[2];

void turn(float right, float down)
{
    s_more[0] += right;
    s_more[1] += down;
}

void take(float *right, float *down)
{
    static float s_late[2];
    const float  each = 0.0021f * feel().mouse_look;
    const float  now[2] = { s_right * each + s_more[0], s_down * each + s_more[1] };
    s_right = s_down = s_more[0] = s_more[1] = 0.0f;
    /* a little of it a picture later: the hand jumps, a head doesn't. Through her eyes every bit of it would be felt, and there it
     * is even already, picture by picture */
    const float soft = feel().view == VIEW_EYES ? 0.0f : std::min(0.3f * feel().view_smooth, 0.6f);
    *right = now[0] * (1.0f - soft) + s_late[0];
    *down = now[1] * (1.0f - soft) + s_late[1];
    s_late[0] = now[0] * soft;
    s_late[1] = now[1] * soft;
    if (marks::playing())                       /* not this hand: the one of then */
        return marks::turns(right, down);
    if (*right != 0.0f || *down != 0.0f)
    {
        marks::turned(*right, *down);
        session::turned(*right, *down);
    }
}

void waits(float *right, float *down)
{
    float moved[2] = {};
    *right = *down = 0.0f;
    if (marks::playing() || markkey::frozen())
        return;
    if (s_ours)
        RosePan_HostMouseWaiting(&moved[0], &moved[1]);
    const float each = 0.0021f * feel().mouse_look;
    *right = (s_right + moved[0]) * each + s_more[0];
    *down = (s_down + moved[1]) * each + s_more[1];
}

bool walks()
{
    return s_withPad != 1 && s_ctrl != s_walks;             /* the stick of a controller says itself how far it is pushed */
}

void walks(bool on)
{
    s_walks = on;
}

unsigned buttons()
{
    return s_ours ? s_buttons : 0u;
}
} // namespace ror15::look
