/* A hand for hidden tests: it moves the mouse, clicks controls by their words, types, and asks for pictures. The events go
 * into the game's own queue, so they take the way of real ones. tools/uitest.py writes the file and reads the log.
 *
 *   wait 500 | press LABEL | right LABEL | at X Y | drag X Y DX DY | text WORDS | key PageDown | picture NAME | see LABEL | gone LABEL | wide LABEL 200 |
 *   ask ORDER | add FILE LINE | has FILE WORDS | ready | quit | carry LABEL to X Y | look X Y DX DY | wheel 3 | hold W 500
 * carry: takes what has this label with the mouse and lets go of it there. look: drags with the right button. hold: a key stays down that long.
 * ready: the room is there and she can move. see, press and has wait by themselves until it is so: a "wait" before them only costs time. */
#include "ror15/ask.h"
#include "ror15/debug.h"
#include "ror15/ui/ui.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>

#include "ror15/ror15.h"
#include "ror15/ui/crayon.h"
#include "rosepan/rosepan_eventtest.h"

namespace ror15::ui
{
namespace
{

std::vector<std::string> s_lines;
std::size_t              s_at;
int                      s_phase;
double                   s_since, s_next;
std::string              s_text;

SDL_WindowID window()
{
    int          n = 0;
    SDL_Window **all = SDL_GetWindows(&n);
    const SDL_WindowID id = n > 0 ? SDL_GetWindowID(all[0]) : 0;
    SDL_free(all);
    return id;
}

void move(ImVec2 to)
{
    SDL_Event e = {};
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.windowID = window();
    e.motion.x = to.x;
    e.motion.y = to.y;
    SDL_PushEvent(&e);
}

void button(bool down, int which)
{
    SDL_Event e = {};
    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.windowID = window();
    e.button.button = (Uint8)which;
    e.button.down = down;
    SDL_PushEvent(&e);
}

void key(const char *name, bool down)
{
    SDL_Event e = {};
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.windowID = window();
    if (SDL_strncmp(name, "Ctrl+", 5) == 0)
    {
        name += 5;
        e.key.mod = down ? SDL_KMOD_LCTRL : SDL_KMOD_NONE;
    }
    e.key.key = SDL_GetKeyFromName(name);
    e.key.scancode = SDL_GetScancodeFromName(name);
    e.key.down = down;
    SDL_PushEvent(&e);
}

/* Labels with more behind them ("Build##drawer"), for whoever wrote only the word. */
std::string alike(const std::string &label)
{
    std::string all;
    for (const std::string &other : crayon::spotsLike(label))
        all += (all.empty() ? "it isn't there, but this is: " : ", ") + other;
    return all.empty() ? "it isn't there" : all;
}

void say(bool well, const std::string &line, const char *why = "")
{
    std::fprintf(stderr, "ror15hand %s %s%s%s\n", well ? "ok" : "FAIL", line.c_str(), *why ? ": " : "", why);
    std::fflush(stderr);
}

bool s_poses;

void nextLine()
{
    if (ImGui::GetTime() - s_since > 0.9)       /* which steps make a test slow */
        std::fprintf(stderr, "ror15handtime %.1f %s\n", ImGui::GetTime() - s_since, s_at < s_lines.size() ? s_lines[s_at].c_str() : "");
    s_at++;
    s_phase = 0;
    s_since = ImGui::GetTime();
    s_next = s_since + 0.05;
}

} // namespace

bool poses()
{
    return s_poses;
}

void hand()
{
    static const char *const s_file = std::getenv("ROR15_HAND");
    static const char *const s_out = std::getenv("ROR15_HAND_OUT");
    if (s_file == nullptr)
        return;
    if (s_lines.empty())
    {
        std::ifstream in(s_file);
        for (std::string l; std::getline(in, l);)
            s_lines.push_back(l);
        s_lines.push_back("quit");
        s_since = ImGui::GetTime();
    }
    if (s_at >= s_lines.size() || ImGui::GetTime() < s_next)
        return;
    const std::string line = s_lines[s_at], verb = line.substr(0, line.find(' ')), rest = line.size() > verb.size() ? line.substr(verb.size() + 1) : "";
    const double      waited = ImGui::GetTime() - s_since;
    ImVec2            a, b;
    if (verb == "wait")
    {
        if (waited * 1000.0 >= std::atof(rest.c_str()))
            nextLine();
    }
    else if (verb == "ready")
    {
        static int         s_seen, s_calm;
        RosePanEventStatus status;
        RosePanEventTest_GetStatus(&status);
        s_calm = s_phase++ > 0 && controlFrame() != s_seen && !status.busy ? s_calm + 1 : 0;
        s_seen = controlFrame();
        if (s_calm >= 10 || waited > 40.0)
        {
            say(s_calm >= 10, line);
            nextLine();
        }
    }
    else if (verb == "press" || verb == "right" || verb == "at")
    {
        static ImVec2 s_where;
        const int     which = verb == "right" ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
        if (s_phase == 0)
        {
            float x = 0.0f, y = 0.0f;
            if (verb == "at" && std::sscanf(rest.c_str(), "%f %f", &x, &y) == 2)
                s_where = ImVec2(x, y);
            else if (crayon::findSpot(rest, &a, &b))
            {
                const ImVec2 now(a.x + SDL_min((b.x - a.x) * 0.5f, 60.0f), (a.y + b.y) * 0.5f);
                static int   s_still;               /* it may still move: a map that is being drawn, a list that fills */
                s_still = now.x == s_where.x && now.y == s_where.y ? s_still + 1 : 0;
                s_where = now;
                if (s_still < 4 && waited <= 8.0)
                    return;
                s_still = 0;
            }
            else
            {
                if (waited > 8.0)
                {
                    say(false, line, alike(rest).c_str());
                    nextLine();
                }
                return;
            }
            move(s_where);
        }
        else if (s_phase == 1)
            button(true, which);
        else if (s_phase == 2)
            button(false, which);
        else
        {
            say(true, line);
            return nextLine();
        }
        s_phase++;
        s_next = ImGui::GetTime() + 0.04;
    }
    else if (verb == "drag" || verb == "look")                /* from X Y, by DX DY; look: with the right button */
    {
        const int which = verb == "look" ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
        float     x = 0.0f, y = 0.0f, dx = 0.0f, dy = 0.0f;
        std::sscanf(rest.c_str(), "%f %f %f %f", &x, &y, &dx, &dy);
        if (s_phase == 0)
            move(ImVec2(x, y));
        else if (s_phase == 1)
            button(true, which);
        else if (s_phase <= 11)
            move(ImVec2(x + dx * (float)(s_phase - 1) / 10.0f, y + dy * (float)(s_phase - 1) / 10.0f));
        else if (s_phase == 14)
            button(false, which);
        else if (s_phase > 15)
        {
            say(true, line);
            return nextLine();
        }
        s_phase++;
        s_next = ImGui::GetTime() + 0.05;
    }
    else if (verb == "carry")               /* LABEL to X Y */
    {
        static ImVec2     s_from, s_to;
        const std::size_t to = rest.rfind(" to ");
        if (s_phase == 0)
        {
            const std::string label = rest.substr(0, to);
            if (to == std::string::npos || std::sscanf(rest.c_str() + to + 4, "%f %f", &s_to.x, &s_to.y) != 2 || !crayon::findSpot(label, &a, &b))
            {
                if (waited > 8.0)
                {
                    say(false, line, alike(label).c_str());
                    nextLine();
                }
                return;
            }
            s_from = ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
            move(s_from);
        }
        else if (s_phase == 2)
            button(true, SDL_BUTTON_LEFT);
        else if (s_phase > 2 && s_phase <= 14)
            move(ImVec2(s_from.x + (s_to.x - s_from.x) * (float)(s_phase - 2) / 12.0f, s_from.y + (s_to.y - s_from.y) * (float)(s_phase - 2) / 12.0f));
        else if (s_phase == 17)
            button(false, SDL_BUTTON_LEFT);
        else if (s_phase > 19)
        {
            say(true, line);
            return nextLine();
        }
        s_phase++;
        s_next = ImGui::GetTime() + 0.04;
    }
    else if (verb == "wheel")
    {
        SDL_Event e = {};
        e.type = SDL_EVENT_MOUSE_WHEEL;
        e.wheel.windowID = window();
        e.wheel.y = (float)std::atof(rest.c_str());
        SDL_PushEvent(&e);
        say(true, line);
        nextLine();
    }
    else if (verb == "hold")                /* KEY MILLISECONDS */
    {
        const std::string name = rest.substr(0, rest.find(' '));
        if (s_phase++ == 0)
            key(name.c_str(), true);
        else if (waited * 1000.0 >= std::atof(rest.c_str() + name.size()))
        {
            key(name.c_str(), false);
            say(true, line);
            nextLine();
        }
    }
    else if (verb == "text")
    {
        s_text = rest;
        SDL_Event e = {};
        e.type = SDL_EVENT_TEXT_INPUT;
        e.text.windowID = window();
        e.text.text = s_text.c_str();
        SDL_PushEvent(&e);
        say(ImGui::GetIO().WantTextInput, line, ImGui::GetIO().WantTextInput ? "" : "no box listens");
        nextLine();
    }
    else if (verb == "down" || verb == "up" || verb == "repeats")       /* a key that stays down; "repeats KEY WORDS": what it goes on typing */
    {
        const std::string name = rest.substr(0, rest.find(' '));
        SDL_Event         e = {};
        if (verb != "repeats")
            key(name.c_str(), verb == "down");
        else
        {
            s_text = rest.substr(std::min(rest.size(), name.size() + 1));
            e.type = SDL_EVENT_KEY_DOWN;
            e.key.windowID = window();
            e.key.key = SDL_GetKeyFromName(name.c_str());
            e.key.scancode = SDL_GetScancodeFromName(name.c_str());
            e.key.down = e.key.repeat = true;
            SDL_PushEvent(&e);
            e = {};
            e.type = SDL_EVENT_TEXT_INPUT;
            e.text.windowID = window();
            e.text.text = s_text.c_str();
            SDL_PushEvent(&e);
        }
        say(true, line);
        nextLine();
    }
    else if (verb == "pad")                 /* a button of a controller, by SDL's name: only the window hears it, it now thinks one is being used */
    {
        SDL_Event e = {};
        e.type = s_phase == 0 ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
        e.gbutton.button = (Uint8)SDL_GetGamepadButtonFromString(rest.c_str());
        e.gbutton.down = s_phase == 0;
        SDL_PushEvent(&e);
        if (s_phase++ == 1)
        {
            say(true, line);
            nextLine();
        }
        s_next = ImGui::GetTime() + 0.04;
    }
    else if (verb == "ask")                 /* an order of ask.cpp: to somewhere, a moment, a button of the controller. Then the time stands until the next one */
    {
        bool        good;
        std::string answer;
        if (s_phase == 0)
        {
            askFromInside(rest);
            s_phase = 1;
        }
        else if (askInsideDone(&good, &answer) || waited > 60.0)
        {
            say(good && waited <= 60.0, line + (answer.empty() ? "" : ": " + answer));
            nextLine();
        }
    }
    else if (verb == "key")
    {
        key(rest.c_str(), s_phase == 0);
        if (s_phase++ == 1)
        {
            say(true, line);
            nextLine();
        }
        s_next = ImGui::GetTime() + 0.04;
    }
    else if (verb == "picture" && s_out != nullptr)
    {
        const std::filesystem::path want = std::filesystem::path(s_out) / ("want-" + rest);
        std::error_code             ec;
        if (s_phase == 0)
        {
            std::ofstream(want) << "\n";
            s_phase = 1;
        }
        else if (!std::filesystem::exists(want, ec) || waited > 12.0)
        {
            say(waited <= 12.0, line);
            nextLine();
        }
    }
    else if ((verb == "add" || verb == "has") && s_out != nullptr)      /* tools/uitest.py does it, outside the game */
    {
        const std::filesystem::path want = std::filesystem::path(s_out) / ("do-" + std::to_string(s_at));
        std::error_code             ec;
        if (s_phase == 0)
        {
            const std::filesystem::path fresh = std::filesystem::path(s_out) / "new-step";
            std::ofstream(fresh) << line << "\n";
            std::filesystem::rename(fresh, want, ec);
            s_phase = 1;
        }
        else if (!std::filesystem::exists(want, ec) || waited > 25.0)       /* outside it looks for 20 seconds */
        {
            if (waited > 25.0)
                say(false, line);
            nextLine();
        }
    }
    else if (verb == "still" || verb == "on")       /* the clock stands for a picture */
    {
        debug::pause(verb == "still");
        s_poses = verb == "still";
        nextLine();
    }
    else if (verb == "when" && s_out != nullptr)    /* until the game's log says that (a regular expression), from now on */
    {
        static std::ifstream s_log;
        if (s_phase == 0)
        {
            s_log.close();
            s_log.clear();
            s_log.open(std::filesystem::path(s_out) / "game.log");
            s_log.seekg(0, std::ios::end);
            s_phase = 1;
        }
        const std::regex what(rest);
        bool             said = false;
        for (std::string l; !said && std::getline(s_log, l);)
            said = l.compare(0, 9, "ror15hand") != 0 && std::regex_search(l, what);
        s_log.clear();
        if (said)
            nextLine();
        else if (waited > 20.0)
        {
            say(false, line, "it never happened");
            while (s_at + 1 < s_lines.size() && s_lines[s_at].compare(0, 7, "picture") != 0)     /* no picture of something else */
                s_at++;
            nextLine();
        }
    }
    else if (verb == "see" || verb == "gone")
    {
        const bool there = crayon::findSpot(rest, &a, &b);
        if (there == (verb == "see") || waited > (verb == "see" ? 20.0 : 5.0))
        {
            say(there == (verb == "see"), line);
            nextLine();
        }
    }
    else if (verb == "wide")                /* is it at least that wide? */
    {
        const std::size_t cut = rest.rfind(' ');
        const bool        there = cut != rest.npos && crayon::findSpot(rest.substr(0, cut), &a, &b);
        const float       wide = there ? b.x - a.x : 0.0f;
        if (there || waited > 5.0)
        {
            say(there && wide >= (float)std::atof(rest.c_str() + cut + 1), line, (std::to_string((int)wide) + " wide").c_str());
            nextLine();
        }
    }
    else if (verb == "quit")
    {
        SDL_Event e = {};
        e.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&e);
        s_at = s_lines.size();
    }
    else
    {
        say(false, line, "unknown");
        nextLine();
    }
}

} // namespace ror15::ui
