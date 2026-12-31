#include "ror15/notice.h"
#include "ror15/salon.h"
#include "ror15/home.h"
#include "ror15/tumble.h"
#include "ror15/controls.h"
#include "ror15/crouch.h"
#include "ror15/markkey.h"
#include "ror15/brawl.h"
#include "ror15/blows.h"
#include "ror15/tuned.h"
#include "ror15/camera.h"
#include "ror15/chain.h"
#include "ror15/ror15.h"
#include "ror15/about.h"
#include "ror15/acts.h"
#include "ror15/ajar.h"
#include "ror15/debug.h"
#include "ror15/dens.h"
#include "ror15/begs.h"
#include "ror15/lastly.h"
#include "ror15/launcher.h"
#include "ror15/kept.h"
#include "ror15/doorway.h"
#include "ror15/feel.h"
#include "ror15/furnish.h"
#include "ror15/eyes.h"
#include "ror15/lockon.h"
#include "ror15/mirror.h"
#include "ror15/step.h"
#include "ror15/moves.h"
#include "ror15/painted.h"
#include "ror15/ask.h"
#include "ror15/swing.h"
#include "ror15/sewing.h"
#include "ror15/sick.h"
#include "ror15/yard.h"

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <set>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rosepan_eventtest.h"
#include "sequence/sequence.h"
#include "utl/utlmath.h"

namespace ror15
{
namespace
{

constexpr float PI = 3.14159265f;

/* Every number of the file: its name and how far it goes. */
struct Number
{
    const char   *name;
    float Feel::*value;
    float         was, now, low, high;          /* was: in 2006 */
    const char   *help;
};
constexpr Number NUMBERS[] = {
#define SLIDER(name, old, now, low, high, label, help) { #name, &Feel::name, old, now, low, high, help },
#include "ror15/feel.def"
};
const Number *numberCalled(const char *name)
{
    for (const Number &n : NUMBERS)
        if (std::strcmp(n.name, name) == 0)
            return &n;
    return nullptr;
}

/* "name = value   # comment", one per line. A name the game doesn't know or a value out of range is said in the log and
 * left as it was. */
Feel readFeel(std::istream &in, Feel out, std::string *wrong = nullptr, std::set<std::string> *named = nullptr)
{
    std::string line;
    const auto  no = [&](const char *format, auto... what) {
        char words[160];
        std::snprintf(words, sizeof(words), format, what...);
        std::fprintf(stderr, "ror15: %s\n", words);
        if (wrong != nullptr && wrong->empty())
            *wrong = words;
    };
    for (int n = 1; std::getline(in, line); n++)
    {
        line = line.substr(0, line.find('#'));
        char name[64], value[64];
        if (std::sscanf(line.c_str(), " %63[a-z_] = %63s", name, value) != 2)
        {
            if (line.find_first_not_of(" \t\r") != std::string::npos)
                no("line %d isn't \"name = value\"", n);
            continue;
        }
        if (std::strcmp(name, "view") == 0)
        {
            const std::string v = value;
            if (v == "original" || v == "behind" || v == "eyes")
                out.view = v == "behind" ? VIEW_BEHIND : v == "eyes" ? VIEW_EYES : VIEW_ORIGINAL;
            else
                no("line %d: view is original, behind or eyes", n);
            continue;
        }
        if (std::strcmp(name, "place_names") == 0 || std::strcmp(name, "hunt_tries") == 0 || std::strcmp(name, "hints") == 0 || std::strcmp(name, "buttons") == 0 || std::strcmp(name, "door_marks") == 0)          /* switches of before: the names in crayon and all scraps with buttons are gone, and the hunt belongs to the backyard */
            continue;
        const Number *known = numberCalled(name);
        char         *end = nullptr;
        const float   v = std::strtof(value, &end);
        if (named != nullptr)
            named->insert(name);
        if (known == nullptr)
            no("line %d: nothing is called %s", n, name);
        else if (end == value || *end != '\0' || !(v >= known->low && v <= known->high))
            no("line %d: %s goes from %g to %g", n, name, known->low, known->high);
        else
            out.*known->value = v;
    }
    std::fprintf(stderr, "ror15: sprint %.2f fear %.0f run %.2f walk %.2f turn %.2f turn_animation %.0f dodge %.0f view %d\n", out.sprint_speed, out.fear, out.run_speed,
                 out.walk_speed, out.turn_speed, out.turn_animation, out.dodge, out.view);
    return out;
}

float wrap(float a)
{
    return std::remainder(a, 2.0f * PI);
}

/* The view's own heading and pitch: the right stick turns it. */
float s_yaw, s_pitch;
float s_turn, s_tilt, s_swing;    /* what the stick still turns, and how far it swings after her, a picture */
int   s_idle;                     /* pictures since a hand turned it */
bool  s_active;
bool  s_flip;           // after a turn-around: the stick still held back means "straight on" until it is let go
constexpr int TURN = 11;    // frames a turn-around takes
float s_flipStick;      // the classic view: where the stick pointed then
int   s_viewLeft;       // of these, still to go for the view
int   s_along = -100;   // the last step in which it went along with her turning round, weapon up (about.cpp)
float s_alongSet, s_glideTo = NAN;      // how it stood then; where it still has to go when something ended that turn early
float s_viewEnd;        // and where it will look then

/* 0..1, slow at both ends: how much of a turn is done with this many of its frames left. */
float turned(int left)
{
    const float t = 1.0f - (float)left / (float)TURN;
    return t * t * (3.0f - 2.0f * t);
}
float s_seen[3];        // where she was last frame: a jump means a new room or a scripted move
int   s_settle;         // frames the view still follows her heading after one
int   s_rests;          // for tests, viewRests(): pictures in which everything in the view is where it wants to be

/* The dodge: STEP frames of moving, the first few of them untouchable, then a rest before she can act. A hit that
 * misses because of it takes the rest away: good timing earns the first strike. The numbers are in chain.def. */
constexpr int STEP = (int)chain::STEP_LASTS, IN_A_ROW = (int)chain::STEP_ROW, PAUSE = (int)chain::STEP_CALM;
int         s_step = -1;        // the frame of the dodge, -1 without one
int         s_row, s_since = PAUSE;
bool        s_aside;        // it began with her hands down
bool        s_trips, s_hurt;    // the third in a row; badly hurt: a little shorter, safe a little less long
bool        s_weak;         // without breath: shorter, and safe for a moment only
bool        s_missed;
bool        s_ownStep;      // it is one of acts.cpp
float       s_stepRotY, s_stepSpeed, s_from[2];
float       s_stepTo, s_stepTurn;           // the way she goes, and how far that is from the way she looks: one of eight
const char *s_stepMotion;

bool s_sprint;
int  s_sprintHeld;      // frames the button has been down; a short tap keeps her sprinting until she stops
int  s_fear;            // frames of it left
int  s_controlFrame;    // the last frame she listened to the buttons
int  s_calm = 1000;     // frames without danger; fear comes once per danger, not again and again
constexpr int   FEAR = 180, CALM_AGAIN = 600, FEAR_BREATH = 400;
TUNED float NEAR_CM = 800.0f;


/* How far away the nearest living enemy is, in cm. */
float nearestEnemy(const DogActor *pc)
{
    float nearest = 1.0e9f;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        float pos[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (emy == nullptr || !g_emyManager.testEmyHittable(emy->GetOid()))
            continue;
        g_gamMan.getObjPos(emy->GetOid(), pos);
        nearest = std::min(nearest, std::hypot(pos[0] - pc->m_trans[0], pos[2] - pc->m_trans[2]));
    }
    return nearest;
}

/* for tests: every frame and every hit in the log, to measure the feel */
const bool s_log = std::getenv("ROR15_LOG") != nullptr;

/* Every picture that goes to the screen, also the ones between two steps of the game. */
struct Pace
{
    std::chrono::steady_clock::time_point last, since;
    int                                   pictures = 0, slow = 0, uneven = 0, cuts = 0;
    double                                worst = 0.0;
    std::string                           words;
} s_pace;
float       s_gaps[1200];                       /* milliseconds from each picture to the next, the last twenty seconds */
std::size_t s_gapsAt;

/* What just happened, for the test window. */
std::mutex               s_noteLock;
std::vector<std::string> s_notes;
} // namespace

void note(const char *what)
{
    if (std::getenv("ROR15_TITLE") == nullptr)
        return;
    const std::lock_guard<std::mutex> guard(s_noteLock);
    s_notes.push_back(std::to_string(gameStep()) + "  " + what);
    if (s_notes.size() > 6)
        s_notes.erase(s_notes.begin());
}

namespace
{
Feel        s_feel, s_fileFeel;
bool        s_testFeel;         // a test plays with its own numbers
/* Asked when it is needed: before main the folders aren't known yet. */
const char *feelPath()
{
    static const char *const s_path = home::setting("ROR15_FEEL");
    return s_path;
}
}

Feel presetFeel(bool modern, const Feel &now)
{
    Feel out;
    out.view = now.view;
    out.endless_breath = now.endless_breath;
    out.record_sessions = now.record_sessions;          /* these two are tools, no part of how it plays */
    out.controls = now.controls;
    out.controls_form = now.controls_form;
    out.controls_size = now.controls_size;
    out.controls_strength = now.controls_strength;
    for (const Number &n : NUMBERS)
        if (std::strncmp(n.name, "view_", 5) == 0)
            out.*n.value = now.*n.value;
        else if (modern)
            out.*n.value = n.now != TRIED ? n.now : now.*n.value;
    return out;
}

std::string feelNumbers()
{
    std::string all;
    char        one[80];
    for (const Number &n : NUMBERS)
        if (std::strcmp(n.name, "record_sessions") != 0)
        {
            std::snprintf(one, sizeof(one), "%s%s = %g", all.empty() ? "" : "; ", n.name, (double)(feel().*n.value));
            all += one;
        }
    return all;
}

std::string feelUnusual()
{
    std::string all;
    char        one[120];
    for (const Number &n : NUMBERS)
        if (const float usual = n.now != TRIED ? n.now : n.was; std::fabs(feel().*n.value - usual) >= 0.004f)       /* what is still being tried is as in 2006 for most */
        {
            std::snprintf(one, sizeof(one), "%s = %g, usually %g\n", n.name, (double)(feel().*n.value), (double)usual);
            all += one;
        }
    return all;
}

bool sameFeel(const Feel &a, const Feel &b)
{
    return std::all_of(std::begin(NUMBERS), std::end(NUMBERS), [&](const Number &n) { return std::fabs(a.*n.value - b.*n.value) < 0.004f; });
}

Feel &editFeel()
{
    feel();
    return s_feel;
}

std::string testFeel(const std::string &numbers)
{
    endTestFeel();
    std::string lines = numbers;
    std::replace(lines.begin(), lines.end(), ';', '\n');
    std::istringstream in(lines);
    s_fileFeel = editFeel();
    std::string wrong;
    s_feel = readFeel(in, s_fileFeel, &wrong);
    s_testFeel = true;
    return wrong;
}

void endTestFeel()
{
    if (s_testFeel)
        s_feel = s_fileFeel;
    s_testFeel = false;
}

void saveFeel()
{
    if (feelPath() == nullptr || s_testFeel)
        return;
    std::string           all;
    std::set<std::string> there;
    std::ifstream         in(feelPath());
    for (std::string line; std::getline(in, line);)
    {
        char name[64] = "";
        int  from = 0, to = 0;
        if (std::sscanf(line.c_str(), " %63[a-z_] = %n%*[^# \t]%n", name, &from, &to) == 1 && to > from)
        {
            char       value[32] = "";
            const Number *known = numberCalled(name);
            if (known != nullptr)
                std::snprintf(value, sizeof(value), "%g", std::round(s_feel.*known->value * 100.0f) / 100.0f);
            else if (std::strcmp(name, "view") == 0)
                std::snprintf(value, sizeof(value), "%s", s_feel.view == VIEW_BEHIND ? "behind" : s_feel.view == VIEW_EYES ? "eyes" : "original");
            if (value[0] != '\0')
            {
                std::string new_value = value;
                std::size_t room = (std::size_t)(to - from);
                while (room < line.size() - (std::size_t)from && line[(std::size_t)from + room] == ' ')
                    room++;                                     /* the comment stays in its column */
                if ((std::size_t)from + room < line.size())
                    new_value.resize(std::max(room, new_value.size() + 1), ' ');
                line.replace((std::size_t)from, room, new_value);
            }
        }
        if (const Number *known = numberCalled(name); known != nullptr && to > from)
            there.insert(name);
        all += line + "\n";
    }
    in.close();
    for (const Number &n : NUMBERS)                     /* new since the file was written */
    {
        if (there.empty() || there.count(n.name) != 0)
            continue;
        char        line[64];
        std::string help = n.help;
        std::replace(help.begin(), help.end(), '\n', ' ');
        std::snprintf(line, sizeof(line), "%-14s = %-9g # ", n.name, std::round(s_feel.*n.value * 100.0f) / 100.0f);
        all += line + help + "\n";
    }
    /* whole or not at all: the game reads it while it runs */
    const std::string fresh = std::string(feelPath()) + ".new";
    std::ofstream     out(fresh);
    out << all;
    out.close();
    std::error_code ec;
    if (out)
        std::filesystem::rename(fresh, feelPath(), ec);
    if (!out || ec)
        std::fprintf(stderr, "ror15: %s wasn't saved\n", feelPath());
}

void nextView()
{
    Feel &f = editFeel();
    f.view = f.view == VIEW_ORIGINAL ? VIEW_BEHIND : f.view == VIEW_BEHIND ? VIEW_EYES : VIEW_ORIGINAL;
    if (!wandering())               /* the tester presses V too: that isn't what the player chose */
        saveFeel();
}

const Feel &feel()
{
    using Clock = std::chrono::steady_clock;
    static Clock::time_point               s_next;
    static std::filesystem::file_time_type s_time;

    if (feelPath() != nullptr && !s_testFeel && Clock::now() >= s_next)
    {
        s_next = Clock::now() + std::chrono::seconds(1);
        std::error_code ec;
        const auto      t = std::filesystem::last_write_time(feelPath(), ec);
        if (!ec && t != s_time)
        {
            s_time = t;
            std::ifstream in(feelPath());
            std::set<std::string> named;                /* what it doesn't name is as in 1.5, and ROR writes it down there */
            s_feel = readFeel(in, presetFeel(true, Feel()), nullptr, &named);
            static const bool s_station = home::setting("ROR15_STATION") != nullptr;
            if (s_station && !named.empty() && std::any_of(std::begin(NUMBERS), std::end(NUMBERS), [&](const Number &k) { return named.count(k.name) == 0; }))
                saveFeel();
        }
    }
    return s_feel;
}

TUNED float DANGER_TURNS = 2.2f;          /* somebody is after her: turning right round she is as quick as before turn_even */
float motionSpeed(const MagLifeControlChara *who, const char *name)
{
    if (who != &g_magSystem.m_scene.m_pc)
        return 1.0f;
    if (std::strstr(name, "turn_r180") != nullptr)
        return std::max(feel().turn_animation, feel().turn_even != 0.0f && feel().turn_animation > 1.0f && notice::danger() ? DANGER_TURNS : 0.5f);
    if (std::strncmp(name, "run", 3) == 0)
        return feel().run_speed * moves::run();
    if (std::strncmp(name, "walk", 4) == 0)
        return feel().walk_speed * moves::walk();
    return 1.0f;
}

namespace
{
/* 0 no door, 1 it opens, 2 skipped, 3 the old picture stays: until the picture is back in the new room */
int       s_door;
DogActor *s_doorActor;          // her, while the door motion runs
bool      s_doorQuick;          // a button while it opens: twice as fast
float     s_doorHurry = 1.0f;   // over 1: a slow door
const void *s_doorThread;       // the script thread that opened it

void logDoor(const char *what, int number)
{
    if (s_log)
        std::fprintf(stderr, "ror15door %d %s %d\n", gameStep(), what, number);
    char words[64];
    std::snprintf(words, sizeof(words), "door: %s %d", what, number);
    note(words);
}
}

/* After an effort she needs a moment, longer when she had nothing left; then it comes back quickly: from empty to full in about
 * three and a half seconds standing, five walking, ten with her fists up, and slowly even at a normal run. */
static int   s_before = FULL, s_pause;      /* refill: her breath a step ago; steps until it comes back */
static float s_part, s_longer;              /* s_longer: what the mended rabbit has saved of an effort, less than one yet */

void freshBreath()
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    pc.m_stamina = s_before = FULL;
    pc.m_stamina_tick = s_pause = 0;
    s_part = s_longer = 0.0f;
    moves::tired({ false, 0 });
    s_fear = 0;
    s_calm = 1000;
}

std::string breathKept()
{
    const MagLifePC   &pc = g_magSystem.m_scene.m_pc;
    const moves::Tired t = moves::tired();
    char               words[96];
    std::snprintf(words, sizeof(words), "%d %d %d %d %.3f %d %d %d %d", pc.m_stamina, pc.m_stamina_tick, s_before, s_pause, (double)s_part, s_fear, s_calm, (int)t.winded, t.rested);
    return words;
}

void breathGive(const std::string &words)
{
    int   n[8];
    float part;
    if (std::sscanf(words.c_str(), "%d %d %d %d %f %d %d %d %d", &n[0], &n[1], &n[2], &n[3], &part, &n[4], &n[5], &n[6], &n[7]) != 9)
        return;
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    pc.m_stamina = std::clamp(n[0], 0, FULL);
    pc.m_stamina_tick = n[1];
    s_before = n[2];
    s_pause = n[3];
    s_part = part;
    s_fear = n[4];
    s_calm = n[5];
    moves::tired({ n[6] != 0, n[7] });
}

static void refill(MagLifePC *pc)
{
    const float  times = feel().breath_refill;
    const int    spent = s_before - pc->m_stamina;
    if (feel().effort_only != 0.0f && times > 0.0f)
    {
        s_part += times * moves::rests(pc, s_sprint || moves::leaping() || pc->m_stamina < s_before - 10);
        const int whole = (int)s_part;
        s_part -= (float)whole;
        pc->m_stamina = std::min(pc->m_stamina + whole, FULL);
    }
    else if (times > 0.0f && pc->m_stamina < FULL)
    {
        /* the game's own running takes 10 at a time; sprint, dodge, a heavy blow and tearing loose are an effort */
        if (s_sprint || pc->m_stamina < s_before - 10)
        {
            s_pause = pc->m_stamina <= TIRED + 40 ? 36 : 16;
            s_part = 0.0f;
        }
        else if (s_pause > 0)
            s_pause--;
        else
        {
            const int state = pc->m_state;
            s_part += times * (state == 1 ? 6.0f : state == 2 ? 4.7f : state == 3 ? 2.4f : state == 5 || state == 6 ? 2.3f : 0.0f);
            const int whole = (int)s_part;
            s_part -= (float)whole;
            pc->m_stamina = std::min(pc->m_stamina + whole, FULL);
        }
    }
    if (const float longer = sewing::breath(); spent > 0 && longer > 1.0f && pc->m_stamina > TIRED)          /* a bar that is a tenth longer, drawn as long as ever: each effort takes a tenth less of it */
    {
        s_longer += (float)spent * (1.0f - 1.0f / longer);
        const int whole = (int)s_longer;
        s_longer -= (float)whole;
        pc->m_stamina = std::min(pc->m_stamina + whole, FULL);
    }
    s_before = pc->m_stamina;
}

bool sprints()
{
    return s_sprint;
}

/* Weapon up and the sprint button held: she lets it sink to her side and runs, as if R1 were let go. Without breath, without the stick, or with a blow or a block it comes up again. */
void lowers(MagLifePC *pc, BedPad *pad)
{
    constexpr int R1 = 0x800, L1 = 0x400, SPRINT = 2, BLOWS = 0xf000;
    static bool   s_down;
    const int     state = pc->m_state;
    const bool    was = s_down;
    s_down = s_feel.armed_sprint != 0.0f && s_feel.sprint_speed > 1.0f && (pad->m_hold & R1) != 0 && (pad->m_hold & SPRINT) != 0 && (pad->m_hold & (L1 | BLOWS)) == 0 && pc->m_health < 2 && pc->m_stick_mag > 0.6f
             && !acts::on() && (was ? pc->m_stamina > TIRED && state >= 1 && state <= 6 : pc->m_stamina > TIRED + 2 * PETAL && (state == 5 || state == 6));
    if (s_down)
        pad->m_hold = (unsigned short)(pad->m_hold & ~R1), pad->m_trig = (unsigned short)(pad->m_trig & ~R1);
    else if (was && (pad->m_hold & R1) != 0)
        pad->m_trig = (unsigned short)(pad->m_trig | R1);
}

void breathe(MagLifePC *pc, BedPad *pad)
{
    moves::chosen(pad);
    s_controlFrame = gameStep();
    s_door = 0;                         /* she can move: whatever door it was, it's over */
    crouch::step(pc, (pad->m_trig & 4) != 0, !markkey::r3IsPad());       /* R3, which the game itself has no use for */
    const Feel &f = feel();
    moves::buttons(pc, pad, s_sprint);
    lowers(pc, pad);
    moves::watchCuts(pc);
    if (f.sprint_speed > 1.0f)
    {
        bool want = s_sprint;
        if (pad->m_trig & 2)            /* L3 */
        {
            want = true;
            s_sprintHeld = 0;
        }
        else if (pad->m_hold & 2)
            s_sprintHeld++;
        else if (s_sprintHeld >= 10 || f.sprint_tap == 0.0f)        /* let go; with sprint_tap a short tap keeps her sprinting */
        {
            want = false;
            s_sprintHeld = 0;
        }
        const bool running = (pc->m_state == 3 || (s_step >= 0 && s_aside)) && pc->m_stick_mag > 0.0f;
        if (keepsSprint() && pc->m_stick_mag > 0.0f && (f.sprint_tap != 0.0f || (pad->m_hold & 2)))         /* out of a door she ran through */
            want = true;
        else if (!running && !(pad->m_hold & 2))
            want = false;
        if (pc->m_stamina <= TIRED || (want && !s_sprint && moves::winded()))       /* all spent: a petal has to come back first */
            want = false;
        if (want != s_sprint)
        {
            s_sprint = want;
            if (want)
                controls::did(controls::SPRINT_DOES);
        }
        if (s_sprint && running)
        {
            blows::comes(blows::SPRINT);
            pc->m_stamina = std::max(pc->m_stamina - (f.effort_only != 0.0f ? (int)std::lround(chain::breath(chain::SPRINT) * (float)PETAL) : 2), 0);
        }
        else if (f.breath_refill == 0.0f && (pc->m_state == 1 || pc->m_state == 2) && !acts::on())      /* standing or walking: faster than the game's own rest */
            pc->m_stamina = std::min(pc->m_stamina + 1, FULL);
    }
    {
        const float was = moves::run();
        if (s_step < 0 || !s_aside)             /* a step aside doesn't slow her run */
            moves::eases(pc, s_sprint);
        if (f.pace_eases == 0.0f && pc->m_state == 3)       /* the run already playing changes pace */
            pc->m_actor->m_motion.m_speed *= moves::run() / was;
    }
    doorRan(pc, s_sprint);
    refill(pc);
    pc->m_stamina = std::min(pc->m_stamina, FULL - costPetals() * (FULL - TIRED) / 6);          /* the rose has six */
    if (f.endless_breath != 0.0f)
        pc->m_stamina = FULL;

    if (f.fear == 0.0f)
        s_fear = 0;
    else
    {
        const bool danger = (float)pc->getPcParam1b() <= 0.3f * (float)pc->getPcParam1c() && nearestEnemy(pc->m_actor) < NEAR_CM;
        if (danger && s_calm >= CALM_AGAIN)
        {
            s_fear = FEAR;
            pc->m_stamina = std::min(pc->m_stamina + FEAR_BREATH, FULL);
            std::fprintf(stderr, "ror15: fear, breath %d\n", pc->m_stamina);
            note("afraid: her breath comes back");
        }
        s_calm = danger ? 0 : s_calm + 1;
        if (s_fear > 0)
            s_fear--;
    }
}

bool afraid()
{
    return s_fear > 0;
}

bool turnAround(MagLifePC *pc, BedPad *pad)
{
    constexpr int TAP = 8;
    static int    s_left, s_held = -1;      // frames she still turns; frames the button is down, -1: not a tap for this

    const bool standing = pc->m_stick_mag == 0.0f;
    if (standing || (s_flip && !s_active && std::fabs(wrap(std::atan2(pc->m_stick_x, pc->m_stick_y) - s_flipStick)) > 0.8f))
        s_flip = false;
    const bool free = pc->m_state == 1 || pc->m_state == 2 || pc->m_state == 3 || pc->m_state == 5 || pc->m_state == 6;
    if (about::tick(pc, pad, s_step < 0))
        return true;
    if (s_viewLeft > 0)
    {
        s_viewLeft--;
        s_yaw = wrap(s_viewEnd - PI * (1.0f - turned(s_viewLeft)));
    }
    if (feel().quick_turn == 0.0f || !free || s_step >= 0 || about::ours(pc))
    {
        s_left = 0;
        s_held = -1;
        return false;
    }
    if (s_left == 0)
    {
        if (!moves::taps() && s_held < 0 && about::thrown(pc, pad))
            return true;
        bool       go = false;
        const bool here = about::mayHere(pc);
        if (moves::taps() && standing)
            go = true;
        else if (moves::taps() && here)             /* she turns where she is, and then goes the other way. The classic view: the stick means that until it is let go */
        {
            const float faces = pc->m_actor->m_rotate[1], off = moves::freeEyes() ? 0.0f : wrap(moves::stickHeading(pc) - faces);
            if (!s_active)
            {
                s_flip = !s_flip;
                s_flipStick = std::atan2(pc->m_stick_x, pc->m_stick_y);
                pc->m_stick_roty = wrap(pc->m_stick_roty + PI);
                if (pc->m_stick_roty >= PI)
                    pc->m_stick_roty = -PI;
            }
            else
                s_flip = false;
            about::here(pc, pad, PI + (std::fabs(off) < 1.0f ? off : 0.0f));       /* into the way she was turning to already */
            return true;
        }
        else if (moves::taps() && s_active)         /* she runs where the view looks: it turns, and she with it */
        {
            s_flip = false;
            s_viewLeft = TURN;
            s_viewEnd = wrap(s_yaw + PI);
            note("turns around, running");
            controls::did(controls::CORNER_DOES);
            blows::comes(blows::TURN);
        }
        else if (moves::taps())                     /* the classic view: the stick means the other way until it is let go */
        {
            s_flip = !s_flip;
            s_flipStick = std::atan2(pc->m_stick_x, pc->m_stick_y);
            pc->m_stick_roty = wrap(pc->m_stick_roty + PI);
            if (pc->m_stick_roty >= PI)
                pc->m_stick_roty = -PI;
            note("turns around, running");
            controls::did(controls::CORNER_DOES);
            blows::comes(blows::TURN);
        }
        else if (pad->m_trig & 2)
        {
            s_held = standing ? 0 : -1;
            /* the new views, the stick pulled towards the player: she turns by herself, only the view must follow */
            if (s_active && !s_flip && !standing && pc->m_stick_y > 0.7f * pc->m_stick_mag)
            {
                s_flip = true;
                s_viewLeft = TURN;
                s_viewEnd = wrap(s_yaw + PI);
                note("turns around, running");
            }
        }
        else if (s_held >= 0)
        {
            if (!standing || ++s_held > TAP)
                s_held = -1;                /* she is about to sprint, or it is held down */
            else if (!(pad->m_hold & 2))
            {
                go = true;
                s_held = -1;
            }
        }
        if (!go)
            return false;
        if (here)
        {
            about::here(pc, pad, PI);
            return true;
        }
        note("turns around");
        controls::did(controls::TURN_DOES);
        lockon::turnsAway();
        blows::comes(blows::TURN);
        if (s_active)
        {
            s_viewLeft = TURN;
            s_viewEnd = wrap(s_yaw + PI);
        }
        if (pc->m_state <= 3 && pc->m_health < 2 && feel().turn_animation > 0.0f)
        {
            pc->m_move_level_prev = 0;      /* the game's own move for it, from standing */
            pc->changeState(4, 0, 0);
            return true;
        }
        s_left = TURN;
    }
    const float step = PI * (turned(s_left - 1) - turned(s_left));
    s_left--;
    pc->m_actor->m_rotate[1] = wrap(pc->m_actor->m_rotate[1] + step);
    if (pc->m_actor->m_rotate[1] >= PI)
        pc->m_actor->m_rotate[1] = -PI;
    pc->m_actor->m_dirty = 1;
    pc->m_actor->addBaseRotY(step);         /* the heading her motions start from */
    return true;
}

static float s_rate, s_sharp;           // how fast she turns now, radians a frame; how much of her pace the turn costs
static int   s_steered = -100;          // the last frame the stick steered her

bool viewNow(float *yaw)
{
    *yaw = s_yaw;
    return s_active;
}

float viewAlong(float now, float end)
{
    const float hand = gameStep() - s_along <= 12 ? wrap(s_yaw - s_alongSet) : 0.0f;       /* the player has turned it meanwhile */
    s_along = gameStep();
    s_yaw = s_alongSet = wrap(now + hand);
    s_viewEnd = wrap(end + hand);
    s_viewLeft = 1;                         /* the stick means the way it will look */
    s_glideTo = NAN;
    return hand;
}

void viewAlone()
{
    if (gameStep() - s_along > 100)
        return;
    s_along = -1000;
    s_viewLeft = 0;
    s_glideTo = std::fabs(wrap(s_viewEnd - s_yaw)) > 0.01f ? s_viewEnd : NAN;
}

float runsFrom(bool running)
{
    if (crouch::on())                   /* down there she only walks */
        return 2.0f;
    const float from = feel().run_from;
    return from >= 0.97f ? 0x1.f0a3d6p-1f : running ? from - 0.1f : from;
}

static void curveCosts(float *move)
{
    static float s_costs;
    s_costs += ((gameStep() == s_steered ? s_sharp : 0.0f) - s_costs) * 0.35f;
    if (feel().turn_lean <= 0.0f || gameStep() != s_steered)
        return;
    move[0] *= 1.0f - s_costs;
    move[2] *= 1.0f - s_costs;
}

void turnStep(float *move)
{
    moves::step(&g_magSystem.m_scene.m_pc, move);
    curveCosts(move);
}

void leanTick()
{
    static float     s_lean;
    static DogActor *s_who;
    DogActor        *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she != s_who)
        s_lean = 0.0f;
    s_who = she;
    const bool  runs = g_magSystem.m_scene.m_pc.m_state == 3 && gameStep() - s_steered <= 1;
    const bool  calm = feel().turn_calm != 0.0f;
    const float most = calm ? 0.13f + 0.08f * std::clamp((moves::run() - 1.0f) * 3.3f, 0.0f, 1.0f) : 0.13f;                /* sprinting she leans twelve degrees */
    const float want = runs ? std::clamp(s_rate * (calm ? 0.75f + 1.6f * (most - 0.13f) / 0.08f : 0.75f), -most, most) * feel().turn_lean : 0.0f;
    if (she == nullptr || (want == 0.0f && s_lean == 0.0f))
        return;
    s_lean += (want - s_lean) * 0.22f;
    if (want == 0.0f && std::fabs(s_lean) < 0.002f)
        s_lean = 0.0f;
    she->m_rotate[2] = s_lean;
    she->m_dirty = 1;
}

TUNED float SPRINT_TURNS = 0.36f, RUN_TURNS = 0.36f, OLD_TURNS = 0.55f;          /* how fast she turns sprinting, and running; running before turn_even */
TUNED float RUN_GAIN = 0.18f, SETS_TURNS = 0.85f, SETS_GAIN = 0.4f;      /* running: this part of what is left in each step, so that keys pressed one after the other make one even curve (932). Setting off she turns first, quickly (930) */
TUNED float SHARPER = 1.2f;               /* a stick thrown far round asks for a tight turn, one led round for a wide one: sprinting, 140 degrees took her 175 cm aside, behind the furniture */
TUNED float WALK_TURNS = 0.5f, SETS_WALKING = 0.9f, HARD_TURNS = 0.36f;        /* the same walking: at 15 degrees a step she spun on the spot while her legs walked (941); and sprinting */
TUNED int   SETS_OFF_LONG = 9;                              /* steps */

float turnLimit(float original, float d)
{
    const float speed = feel().turn_speed;
    if (speed == 1.0f)
        return original;
    if (feel().turn_lean > 0.0f)
    {
        /* she gets into the turn and out of it again, and at a run it is a curve */
        const bool  runs = g_magSystem.m_scene.m_pc.m_state == 3;
        const bool  tight = moves::corners();
        /* sprinting she went round a corner of 60 degrees in seven steps, a quarter of a second, and hardly leant (920): the faster she is, the wider the curve */
        const float hard = runs && !tight && feel().turn_calm != 0.0f && feel().sprint_speed > 1.0f ? std::clamp((moves::run() - 1.0f) / (feel().sprint_speed - 1.0f), 0.0f, 1.0f) : 0.0f;
        const bool  even = !tight && feel().turn_even != 0.0f;
        static int  s_setOff = -100;
        if (gameStep() - s_steered > 2)
            s_rate = 0.0f, s_setOff = std::hypot(moves::pace()[0], moves::pace()[1]) < 4.0f ? gameStep() : -100;       /* out of a step aside she is on her way already */
        const bool  sets = even && gameStep() - s_setOff < SETS_OFF_LONG;
        const float run = even ? RUN_TURNS : OLD_TURNS, hardest = even ? HARD_TURNS : SPRINT_TURNS;
        const float sharper = even && runs ? 1.0f + std::clamp((std::fabs(d) - 1.2f) * SHARPER, 0.0f, 0.6f) : 1.0f;
        const float most = sharper * original * speed * (tight ? 1.25f : sets ? (runs ? SETS_TURNS : SETS_WALKING) : runs ? run - (run - hardest) * hard : even ? WALK_TURNS : 0.9f);
        const float want = std::clamp(d * (tight ? 0.5f : sets ? SETS_GAIN : even ? RUN_GAIN : 0.25f - 0.07f * hard), -most, most);
        s_steered = gameStep();
        s_rate += (want - s_rate) * (tight ? 0.8f : sets ? 0.6f : even ? 0.35f : runs ? 0.4f : 0.55f);
        s_sharp = runs && !tight ? std::clamp((std::fabs(d) - 0.5f) * 0.4f, 0.0f, 0.35f) : 0.0f;
        return s_rate * d <= 0.0f ? 0.0f : std::min(std::fabs(s_rate), std::fabs(d));
    }
    return std::clamp(std::fabs(d) * 0.32f, original * 0.5f, original * speed * 1.1f);
}

void keepTime()
{
    using Clock = std::chrono::steady_clock;
    static Clock::time_point s_due;
    constexpr auto           PERIOD = std::chrono::nanoseconds(1000000000 / 60);
    const auto               now = Clock::now();
    if (hurries())                          /* nobody looks at an even beat then */
    {
        s_due = now;
        return;
    }
    /* a little earlier each time: after a late one, the beat finds back to as early as the game allows */
    s_due += PERIOD - std::chrono::microseconds(30);
    if (now < s_due && s_due - now < PERIOD)
        SDL_DelayPrecise((Uint64)std::chrono::nanoseconds(s_due - now).count());
    else
        s_due = now;
}

void presented()
{
    Pace        &p = s_pace;
    const auto   now = std::chrono::steady_clock::now();
    if (p.pictures++ == 0 && p.words.empty())
        p.last = p.since = now;
    const double gap = std::chrono::duration<double, std::milli>(now - p.last).count();
    const double all = std::chrono::duration<double>(now - p.since).count();
    p.last = now;
    s_gaps[s_gapsAt++ % std::size(s_gaps)] = (float)gap;
    watchPicture(gap);
    p.worst = std::max(p.worst, gap);
    p.slow += gap > 50.0;
    p.uneven += std::fabs(gap - 1000.0 / 60.0) > 4.0;
    if (all < 5.0)
        return;
    char words[80];
    std::snprintf(words, sizeof(words), "%.0f pictures a second, longest wait %.0f ms", p.pictures / all, p.worst);
    if (s_log || std::getenv("ROR15_TITLE") != nullptr)
        std::fprintf(stderr, "ror15pace %.1f worst %.0f slow %d uneven %d of %d cuts %d\n", p.pictures / all, p.worst, p.slow, p.uneven,
                     p.pictures, p.cuts);
    p = { now, now, 0, 0, 0, 0, 0.0, words };
}

bool cameraCut(const float *view, const float *next, const float *projection, const float *next_projection)
{
    float turned = 0.0f, moved = 0.0f;      /* rows are the axes: the trace of the turn between them is 1 + 2 cos */
    for (int row = 0; row < 3; row++)
        for (int col = 0; col < 3; col++)
            turned += view[row * 4 + col] * next[row * 4 + col];
    for (int row = 0; row < 3; row++)       /* where the eye is: -t times the turned-back axes */
    {
        float a = 0.0f, b = 0.0f;
        for (int col = 0; col < 3; col++)
        {
            a -= view[12 + col] * view[row * 4 + col];
            b -= next[12 + col] * next[row * 4 + col];
        }
        moved += (b - a) * (b - a);
    }
    const float cosine = (turned - 1.0f) * 0.5f, zoom = projection[0] != 0.0f ? next_projection[0] / projection[0] : 1.0f;
    const bool  cut = cosine < 0.85f || moved > 80.0f * 80.0f || zoom > 1.15f || zoom < 0.87f;       /* over 32 degrees, 80 cm, 15 % */
    s_pace.cuts += cut;
    if (cut)
        watchCut();
    return cut;
}

std::string paceLately(double seconds)
{
    double all = 0.0, worst = 0.0;
    int    count = 0, late = 0;
    for (std::size_t i = s_gapsAt; i > 0 && s_gapsAt - i < std::size(s_gaps) && all < seconds * 1000.0; i--)
    {
        const double gap = s_gaps[(i - 1) % std::size(s_gaps)];
        all += gap;
        worst = std::max(worst, gap);
        late += gap > 25.0;
        count++;
    }
    char words[120];
    std::snprintf(words, sizeof(words), "%.0f pictures a second in the last %.0f s, the longest stood %.0f ms, late: %d", all > 0.0 ? count * 1000.0 / all : 0.0, all / 1000.0, worst, late);
    return words;
}

std::string pace()
{
    return s_pace.words;
}

int controlFrame()
{
    return s_controlFrame;
}

std::vector<std::string> lastNotes()
{
    const std::lock_guard<std::mutex> guard(s_noteLock);
    return s_notes;
}

float breathLeft()
{
    const MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (feel().breath_bar == 0.0f || feel().sprint_speed <= 1.0f || pc.m_actor == nullptr || (int)g_magSystem.m_scene.m_menu_id != -1)
        return -1.0f;
    return std::clamp((float)(pc.m_stamina - TIRED) / (float)(FULL - TIRED), 0.0f, 1.0f);
}

void evenStep(float *move)
{
    static constexpr float SHARE[] = { 0.6f, 1.15f, 1.35f, 1.3f, 1.2f, 1.1f, 1.0f, 0.9f, 0.75f, 0.65f };       /* off quickly, down softly: 10 in all */
    if (s_step < 0 || s_step >= STEP || feel().dodge == 0.0f)
        return;
    const float way = s_stepSpeed * 2.35f * SHARE[s_step * (int)std::size(SHARE) / STEP] * (float)std::size(SHARE) / (float)STEP;
    move[0] = std::sin(s_stepTo) * way;
    move[2] = std::cos(s_stepTo) * way;
}

bool dodge(MagLifePC *pc, BedPad *pad)
{
    static const char *const MOTIONS[8] = { "atk_walk", "atk_step_fr", "atk_step_r", "atk_step_br",
                                            "atk_walk_b", "atk_step_bl", "atk_step_l", "atk_step_fl" };
    doorway::goesOn(pc);
    if (s_log)
        std::fprintf(stderr, "ror15move %d %d %.1f %.1f %.3f %.2f %d %d %.0f\n", gameStep(), pc->m_state, pc->m_actor->m_trans[0],
                     pc->m_actor->m_trans[2], pc->m_actor->m_rotate[1], pc->m_stick_mag, pc->m_stamina, pc->getPcParam1b(),
                     std::min(nearestEnemy(pc->m_actor), 99999.0f));
    if (s_log && gameStep() % 30 == 0)                 /* who is here: type, kind, state, how far; when that changes */
    {
        static std::string s_who;
        std::string        who;
        for (EmyMain *emy : g_emyManager.m_emy)
        {
            if (emy == nullptr || !g_emyManager.testEmyHittable(emy->GetOid()))
                continue;
            who += " " + std::to_string(emy->GetType()) + "/" + std::to_string(emy->m_name) + "/" + std::to_string(emy->m_state);
        }
        if (who != s_who)
            std::fprintf(stderr, "ror15enemies %d %d%s\n", g_gamMan.m_chapter, g_gamMan.m_wrdNo, who.c_str());
        s_who = who;
    }
    if (s_log && gameStep() % 90 == 0)
        for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
        {
            int param[4], room[2];
            if (gamOidType(node->m_data->m_oid) != 9)
                continue;
            node->m_data->getParam(0x41, param);
            g_gamMan.ctlObjParam((u_int)param[0], 0xc, room, 0);
            float at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
            node->m_data->getPos(at);
            std::fprintf(stderr, "ror15doors %.0f %.0f rooms %d %d\n", at[0], at[2], room[0], room[1]);
        }
    logMinds();
    unstick(pc);
    lockon::tick(pc, pad);
    const bool ready = pc->m_state == 5 || pc->m_state == 6 || swing::over(pc);     /* the weapon raised, standing or stepping, or a blow that has counted */
    const bool aside = feel().step_aside != 0.0f && pc->m_stance == 0 && pc->m_state >= 1 && pc->m_state <= 3 && pc->m_health < 3;
    const moves::Wish wish = feel().dodge != 0.0f ? moves::asks(pc) : moves::NOTHING;
    const bool        presses = wish == moves::STEP;
    if (moves::strikes(pc))
        return true;
    const bool own = feel().own_moves != 0.0f;
    if (s_step < 0 && (moves::busy() || (wish > moves::STEP && aside && (pc->m_state == 3 || (own && wish != moves::DIVE))) || (wish == moves::LEAP && own && ready)))
    {
        const bool  going = moves::busy(), low = going ? !moves::leaping() : wish == moves::DIVE;
        float       to = pc->m_actor->m_rotate[1];
        moves::askedWay(pc, &to);
        if (low ? moves::dive(pc, true, to) : moves::leap(pc, true, to))
        {
            if (!going)
                moves::answered();
            return true;
        }
    }
    if (swing::raised(pc, pad))
        return true;
    if (s_step < 0)
    {
        if (++s_since >= PAUSE)
            s_row = 0;
        static int s_last = -100;               /* light feet: she walks on before the step is quite over. The next one comes no sooner for that */
        if (feel().light_feet != 0.0f && ready && presses && gameStep() - s_last < 13 && gameStep() >= s_last)
            return false;
        float asked = NAN;
        moves::askedWay(pc, &asked);
        const bool wants = swing::dodges(pc, pad, &asked) && ready;
        if (feel().dodge == 0.0f || (!wants && !(presses && (ready || aside))) || s_row > IN_A_ROW || (s_row == IN_A_ROW && feel().step_aside == 0.0f))
            return false;
        s_trips = s_row == IN_A_ROW;            /* the third in a row: her feet don't follow any more */
        moves::answered();
        s_aside = !ready;
        s_weak = !moves::effort(pc, chain::breath(chain::STEP)) || s_trips || moves::stumbles();
        s_hurt = pc->m_health == 2;
        const float facing = pc->m_actor->m_rotate[1];
        const float to = !std::isnan(asked) ? lockon::round(asked) : wrap(facing + PI);        /* no direction: back; to the side of the one she is locked on: round him */
        const int   dir = (int)std::lround(wrap(to - facing) / (PI / 4.0f)) & 7;
        s_stepMotion = MOTIONS[dir];
        s_stepSpeed = chain::STEP_PACE * (s_weak ? chain::WEAK_PACE : s_hurt ? chain::HURT_PACE : 1.0f);
        s_stepTo = to;
        s_stepTurn = (float)(dir > 4 ? dir - 8 : dir) * PI / 4.0f;
        s_stepRotY = wrap(to - s_stepTurn);
        if (s_stepRotY >= PI)           /* the game wants -pi..pi, pi itself not included */
            s_stepRotY = -PI;
        s_from[0] = pc->m_actor->m_trans[0];
        s_from[1] = pc->m_actor->m_trans[2];
        s_step = 0;
        s_last = gameStep();
        s_ownStep = acts::start(pc, acts::ASIDE, to, s_weak ? chain::WEAK_PACE : s_hurt ? chain::HURT_PACE : 1.0f, !s_aside);
        s_missed = false;
        s_row++;
        if (!s_ownStep && pc->m_state != (s_aside ? 2 : 6))
            pc->changeState(s_aside ? 2 : 6, 0, 0);
    }
    else if (!(s_aside ? aside : ready))        /* something else took her: an event, a scene, or she raises her weapon */
    {
        acts::stops();
        s_step = -1;
        s_since = 0;
        return false;
    }
    swing::inDodge(pad);
    if (s_ownStep)
        acts::go(pc);
    const int length = s_ownStep ? acts::length() : STEP;                   /* after it: with the stick held it may just have become shorter */
    if (!s_ownStep && !s_aside && s_step > 0 && s_step < STEP)            /* round the one she is locked on, not past him */
    {
        s_stepTo = lockon::round(s_stepTo);
        s_stepRotY = wrap(s_stepTo - s_stepTurn);
        if (s_stepRotY >= PI)
            s_stepRotY = -PI;
    }
    if (!s_ownStep && s_step < STEP)
        /* not times getHealthMotionStep, as the game does: that reads the speed set here a frame ago */
        pc->moveStanceStep(s_stepRotY, s_stepSpeed, s_stepMotion);
    if (s_ownStep && acts::frees() && !s_weak && s_step + 1 < length)         /* asked for a blow: she stands, off it goes */
    {
        blows::comes(s_missed ? blows::DODGED : blows::STEP);
        if (swing::strikes(pc))
        {
            s_step = -1;
            s_since = 0;
            return true;
        }
    }
    if (++s_step == length)
    {
        std::fprintf(stderr, "ror15: dodge %s, %.0f cm%s\n", s_stepMotion,
                     std::hypot(pc->m_actor->m_trans[0] - s_from[0], pc->m_actor->m_trans[2] - s_from[1]),
                     s_missed ? ", an attack missed" : s_weak ? ", without breath" : "");
        if (s_trips)
        {
            s_step = -1;
            s_since = 0;
            moves::falls(pc);
            return true;
        }
        if (s_weak)                     /* she nearly falls over her own feet */
            pc->changeMotion(1.6f / 60.0f, "yoroke", 0, nullptr, 4);
        else if (s_ownStep)
            ;                           /* she runs on already, or stands */
        else if (s_aside && pc->m_stick_mag > 0.0f)
        {
            moves::keeps(pc, chain::KEEPS_STEP);
            pc->changeState(pc->m_move_level == 2 ? 3 : 2, 0, 0);
        }
        else
            pc->changeState(s_aside ? 1 : 5, 0, 0);
    }
    const float feet = chain::from(chain::STEP, chain::BLOW);
    const int   rest = s_ownStep && !s_weak ? 0 : (int)(s_weak ? feet + chain::WEAK_REST : !s_aside ? feet : chain::from(chain::STEP, pc->m_stick_mag > 0.0f ? chain::STILL : chain::STEP));
    if (s_step >= length + rest || (s_step >= length + (int)chain::from(chain::DODGED, chain::BLOW) && s_missed && !s_weak))
    {
        s_step = -1;
        s_since = 0;
        if (s_weak)
            pc->changeState(s_aside ? 1 : 5, 0, 0);
        if (!s_weak && (s_missed || std::strncmp(s_stepMotion, "atk_step", 8) == 0))
            blows::comes(s_missed ? blows::DODGED : blows::STEP);
        if (!s_aside)
            swing::strikes(pc);
    }
    return true;
}

bool dodged(const char *what)
{
    if (s_log)
        std::fprintf(stderr, "ror15: a %s arrives, dodge frame %d\n", what, s_step);
    if (!moves::safe() && (s_step < 0 || s_step > (int)(s_weak ? chain::WEAK_SAFE : s_hurt ? chain::HURT_SAFE : chain::STEP_SAFE)))
        return false;
    s_missed = true;
    note(std::strcmp(what, "grab") == 0 ? "dodged a grab" : "dodged a hit");
    return true;
}

/* The sliding doors of the ship take 120 steps where all others take 90: hurried until they are even, hers and the door's motion alike. */
static float doorHurry(DogActor *who, int motion, float speed)
{
    const float length = motion >= 0 && speed > 0.0f ? who->getMotionLength(motion) / speed : 0.0f;
    return feel().door_speed > 1.0f ? std::clamp(length / 90.0f, 1.0f, 1.45f) : 1.0f;
}

/* Behind some doors stands a child: it looks out at her and shuts the door again. Three moves for one scene, hers, the child's and the leaf's, begun in one step and made for
 * one pace. Faster doors made hers and the leaf's faster and not the child's, and the leaf went through it. So all of it keeps the pace it was made for. */
static bool s_child;

/* A leaf is told to open whenever she tries it: only her own move, which comes in the same step, says whether it does or is locked and shakes. Nothing is to be seen
 * behind a locked one, and over a low fence the next room came and went with every try. */
static unsigned s_opens;

void leafOpens(const char *hers)
{
    const unsigned oid = std::exchange(s_opens, 0u);
    if (oid != 0 && (hers == nullptr || std::strstr(hers, "locked") == nullptr))
        doorOpens(oid);
}

float doorMotion(DogActor *who, int motion, float speed)
{
    const char *name = motion >= 0 ? who->getMotionName(motion) : nullptr;
    if (name != nullptr && (std::strstr(name, "door") != nullptr || doorRunning()))
        leafOpens(name);
    if (s_log)
        std::fprintf(stderr, "ror15door %d motion %d %s\n", gameStep(), motion, name != nullptr ? name : "-");
    if (name == nullptr || (std::strstr(name, "door") == nullptr && !(doorRunning() && (std::strstr(name, "run") != nullptr || std::strstr(name, "walk") != nullptr))))
        return speed;
    note("opens a door");
    doorway::measures();
    s_door = 1;
    s_doorQuick = false;
    s_doorActor = who;
    s_doorThread = g_seqThread != nullptr ? &g_seqThread->m_data : nullptr;
    if (doorRunning())
        return speed * (doorWalking() ? feel().walk_speed : feel().run_speed * (s_sprint ? feel().sprint_speed : 1.0f));
    if (s_child)
        return speed;
    s_doorHurry = doorHurry(who, motion, speed) * doorRunSpeed();
    return speed * feel().door_speed * s_doorHurry;
}

bool atDoor()
{
    return s_door != 0;
}

static int s_again;

int gameStep()
{
    return g_magSystem.m_frame - s_again;
}

void drawnAgain()
{
    s_again++;
}

static int s_begins;

static std::vector<void (*)()> &forgotten()
{
    static std::vector<void (*)()> s_all;
    return s_all;
}

int sinceBegin()
{
    return gameStep() - s_begins;
}

void stepsBegin()
{
    s_begins = gameStep();
    for (void (*what)() : forgotten())
        what();
}

Forgets::Forgets(void (*what)())
{
    forgotten().push_back(what);
}

/* Both counts, with and without the pictures of the same step once more; never back. */
void stepsRound()
{
    constexpr int ROUND = 1440, SECONDS = 900;
    s_again -= s_again % ROUND;
    g_magSystem.m_frame += (ROUND - g_magSystem.m_frame % ROUND) % ROUND;
    g_gamMan.m_vcount += (SECONDS - g_gamMan.m_vcount % SECONDS) % SECONDS;     /* the clock of the scripts and the enemies: every 25, 60 and 180 of them something is looked at */
}

void sameLuck()
{
    utlRandSeed(0x15151515);
    std::srand(1515);
}

DogActor *doorOpener()
{
    return s_door != 0 ? s_doorActor : nullptr;
}

float doorObject(unsigned oid, int motion, float speed)
{
    if (gamOidType(oid) != 9)
        return speed;
    logDoor("the door's motion", motion);
    doorRunLeaf(oid, motion);
    FCHRstat   *door = g_gamMan.getFchr(oid);
    const char *name = door != nullptr && door->m_actor >= 0 && motion >= 0 ? g_magSystem.m_scene.m_actors[door->m_actor].getMotionName(motion) : nullptr;
    s_opens = oid;
    s_child = name != nullptr && std::strstr(name, "_susp") != nullptr;
    if (s_child)
        return speed;
    return speed * feel().door_speed *
           (door != nullptr && door->m_actor >= 0 ? doorHurry(&g_magSystem.m_scene.m_actors[door->m_actor], motion, speed) : 1.0f);
}

void doorSkip(DogActor *who)
{
    constexpr u_int ANY = 0x1000 | 0x2000 | 0x4000 | 0x8000;    /* triangle, circle, cross, square */
    if (s_door != 0 && who == s_doorActor)
        doorRunStep(who);
    if (s_door != 1 || who != s_doorActor || s_child || doorRunning() || feel().door_skip == 0.0f || !(g_magSystem.m_pad[0].m_trig & ANY))
        return;
    if (doorway::joined())              /* nothing is left out: she does it twice as fast */
    {
        if (!s_doorQuick)
        {
            who->m_motion.m_speed *= 2.0f;
            doorLeafQuicker(2.0f);
        }
        s_doorQuick = true;
        return;
    }
    s_door = 2;
    who->m_motion.m_speed = 1.0f;       /* a second of it in each frame */
    logDoor("skipped", 0);
}

int doorFade(int frames, bool in)
{
    logDoor(in ? "fade in" : "fade out", frames);
    if (s_door == 0)
    {
        if (in)
            meltAway();
        return frames;
    }
    if (doorway::joined() && s_door != 2)                   /* no picture goes dark: she walks on */
    {
        if (in)
        {
            doorway::arrives();
            meltDrop();
        }
        else
            doorway::walksOn(s_doorActor);
        s_door = in ? 0 : 3;
        return 2;
    }
    if (feel().door_melt != 0.0f)
    {
        if (in)
            meltAway();
        else
            meltHold();
        s_door = in ? 0 : 3;
        return 2;
    }
    const int quick = frames <= 2 ? frames : s_door == 2 ? 2 : std::max((int)std::lround((float)frames / feel().door_speed), 2);
    if (in)
        s_door = 0;
    return quick;
}

int doorWait(const void *thread, int frames, bool fresh)
{
    if (s_door == 0 || thread != s_doorThread || frames <= 2)
        return frames;
    if (s_door >= 2)
        return fresh ? std::max(doorway::waits(), 2) : doorway::walking() ? frames : 2;
    if (!fresh)
        return s_doorQuick && frames > 3 ? frames - 1 : frames;
    if (s_child)
        return frames;
    if (doorRunning())
        return std::max(doorRunWait(frames), 2);
    const int steps = doorway::opens((int)std::lround((float)doorRunWait(frames) / feel().door_speed / s_doorHurry)) + doorLate();
    return std::max(steps / (s_doorQuick ? 2 : 1), 2);
}

void viewLooks(float *yaw, float *pitch)
{
    *yaw = s_yaw;
    *pitch = s_pitch;
}

void lookFrom(float yaw, float pitch)
{
    s_yaw = yaw;
    s_pitch = pitch;
    s_settle = 0;
}

std::string viewKept()
{
    char words[80];
    std::snprintf(words, sizeof(words), "%.9g %.9g %.9g %d", (double)s_turn, (double)s_tilt, (double)s_swing, std::min(s_idle, 9999));
    return words;
}

void viewGive(const std::string &words)
{
    float turn, tilt, swing;
    int   idle;
    if (std::sscanf(words.c_str(), "%f %f %f %d", &turn, &tilt, &swing, &idle) == 4)
        s_turn = turn, s_tilt = tilt, s_swing = swing, s_idle = idle;
}

float viewDown()
{
    return s_active ? s_pitch : 0.0f;
}

bool viewRotY(float *rot)
{
    if (s_active)
        *rot = wrap((s_viewLeft > 0 ? s_viewEnd : s_yaw) + (s_flip ? PI : 0.0f));
    else
    {
        camera::held(rot);              /* the picture hasn't cut yet: the way it looks, not the way the game's next camera does */
        if (s_flip || moves::keptTurn() != 0.0f)
            *rot = wrap(*rot + moves::keptTurn() + (s_flip ? PI : 0.0f));
    }
    return s_active;
}

namespace
{
float s_reach = 1000.0f;        // how far the camera is from her now, cm
int   s_gone;                   // steps since "mark" in which the view from behind didn't show her
int   s_hides;                  // of seven places on her: behind something painted

TUNED float TIGHT_FROM = 105.0f, TIGHT_ALL = 45.0f;        /* nearer than that the camera from behind begins to rise; there it has risen */
TUNED float TIGHT_UP = 50.0f, TIGHT_DOWN = 0.55f, TIGHT_WIDE = 0.33f;        /* cm over the place where it would be; so far down it looks, radians; so much wider */

/* How far a thing the size of the camera can go from `from` toward `to` before a wall: 0..1.
 * high: the walls count up to the ceiling. Those one bumps into end at about 2 m, 2.5 m at most, lower than the ones one sees, and a camera that looks down on her went out over them. So a line that
 * rises is tried level, too, at the height it begins; what isn't upright there, stairs or a slope, doesn't count. */
float freeWay(MagScene *scene, const float *from, const float *to, const float *side, int corners = 5, bool high = false)
{
    static const float CORNERS[5][2] = { { 0.0f, 0.0f }, { 14.0f, 10.0f }, { 14.0f, -10.0f }, { -14.0f, 10.0f }, { -14.0f, -10.0f } };
    float              best = 1.0f;
    for (int c = 0; c < corners; c++)
    {
        const float *corner = CORNERS[c];
        float pos[4] = { from[0], from[1], from[2], 1.0f }, dir[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        for (int i = 0; i < 3; i++)
            dir[i] = to[i] + side[i] * corner[0] + (i == 1 ? corner[1] : 0.0f) - from[i];
        MagSceneRayHit hit = {};
        for (const MagSceneTenkyu &map : scene->m_tenkyu)           /* the room and its neighbours */
        {
            DogModel *walls = const_cast<DogModel *>(&map.m_model[2]);
            if (map.m_id < 0 || !walls->isAlive())
                continue;
            const float t = walls->castRay(&hit, pos, dir);
            if (t >= 0.0f)
                best = std::min(best, t);
            if (!high || dir[1] >= 0.0f || corner[1] < 0.0f)
                continue;
            const float    level[4] = { dir[0], 0.0f, dir[2], 1.0f };
            MagSceneRayHit wall = {};
            if (const float w = walls->castRay(&wall, pos, level); w >= 0.0f && std::fabs(wall.m_vec[1][1]) < 0.5f)
                best = std::min(best, w);
        }
        dir[1] = 0.0f;
        const float t = scene->castWalls(&hit, pos, dir);           /* closed doors and the like */
        if (t >= 0.0f)
            best = std::min(best, t);
    }
    return best;
}
}

void softStick(unsigned char *x, unsigned char *y)
{
    constexpr float FULL = 127.0f, WALKS = 0.7f;
    if (!look::walks() || moves::sprintDown())      /* walking, the sprint button makes her sprint; let go, she walks again */
        return;
    /* two keys at once push the stick into its corner, 1.4 times as far as one: at a slant and in every turn she broke into a run */
    const float right = (float)*x - FULL, down = (float)*y - FULL, far = std::hypot(right, down), part = far > FULL ? WALKS * FULL / far : WALKS;
    *x = (unsigned char)(FULL + std::trunc(right * part));
    *y = (unsigned char)(FULL + std::trunc(down * part));
}

/* The game of 2006 takes a quarter away from each side of the stick by itself: a small push is nothing at all, and a push 20 degrees beside straight on
 * becomes one of 8. Turning the stick evenly in a circle she stood still at each of the four sides and hurried across the slants between them. Here the
 * whole push counts, not its two parts. From half way on it is as strong as it was, so she walks and runs where she did. */
float stickRound(unsigned char x, unsigned char y, int which, float old)
{
    if (feel().stick_round == 0.0f)
        return old;
    constexpr float MIDDLE = 127.5f, REST = 0.14f, HALF = 0.5f;
    const float     part[2] = { ((float)x - MIDDLE) / MIDDLE, ((float)y - MIDDLE) / MIDDLE };
    const float     far = std::hypot(part[0], part[1]);
    if (far <= REST)
        return 0.0f;
    const auto  was = [](float push) { return (push - 0.25f) / 0.75f; };
    const float is = std::min(far >= HALF ? was(far) : was(HALF) * (far - REST) / (HALF - REST), 1.0f);
    return part[which] / far * is;
}

int viewGone(bool again)
{
    if (again)
        s_gone = 0;
    return s_gone;
}

int viewHides()
{
    return s_hides;
}

bool wallBetween(const float *a, const float *b)
{
    const float from[3] = { a[0], a[1] - 90.0f, a[2] }, to[3] = { b[0], b[1] - 90.0f, b[2] }, side[3] = {};
    return freeWay(&g_magSystem.m_scene, from, to, side, 1) < 1.0f;
}

bool seenOver(const float *a, const float *b, float highA, float highB)
{
    if (feel().crouch == 0.0f)
        return false;
    MagSceneRayHit hit = {};
    const float    pos[4] = { a[0], a[1] - highA, a[2], 1.0f }, dir[4] = { b[0] - a[0], b[1] - highB - pos[1], b[2] - a[2], 1.0f };
    if (const float t = g_magSystem.m_scene.castWalls(&hit, pos, dir); t >= 0.0f && t < 1.0f)       /* a door that is shut */
        return false;
    const float        far = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    const float        way[3] = { dir[0] / std::max(far, 1.0f), dir[1] / std::max(far, 1.0f), dir[2] / std::max(far, 1.0f) };
    const furnish::Hit there = furnish::look(pos, way);
    return there.kind == furnish::Hit::NOTHING || there.far > far - 25.0f;
}

float freeShare(const float *from, const float *to)
{
    const float side[3] = {};
    return freeWay(&g_magSystem.m_scene, from, to, side, 1);
}

static bool s_unseen;                    /* the camera is in her head: her picture is left out, she herself goes on */

static bool s_bodyOnly;                  /* the same, but her body is drawn, without the head */

bool throughHerEyes(const DogActor *who)
{
    return s_bodyOnly && (who == g_magSystem.m_scene.m_pc.m_actor || (g_magSystem.m_scene.m_pc.m_actor == nullptr && who == s_doorActor));
}

/* The stick, softly: nothing near the middle, slow at first, full just before the edge. */
static float soft(float x)
{
    const float a = std::clamp((std::fabs(x) - 0.12f) / 0.83f, 0.0f, 1.0f);
    return std::copysign(a * (0.35f + 0.65f * a), x);
}

/* The share of the way to go in one frame: all of it when nothing is to be smooth. */
void viewBegins(int pictures)
{
    s_settle = std::max(s_settle, pictures);
}

void stepRests()
{
    acts::ends();
    moves::rested();
    about::rested();
    tumble::rested();
    s_step = -1;
    s_row = 0;
    s_since = PAUSE;
}

void viewRests()
{
    s_rests = 2;
    s_idle = std::max(s_idle, 26);          /* and nobody has turned it for a while: it swings after her as soon as she goes */
}

static float share(float quick)
{
    const float s = feel().view_smooth;
    return s <= 0.0f ? 1.0f : std::pow(quick, std::max(s, 0.05f));
}

void moves::lookAsShe()
{
    s_active = false;
    s_flip = false;
    s_viewLeft = 0;
    s_along = -1000;
    s_glideTo = NAN;
}

/* ---- a film from another view than the one that was played (truth.h) ---- */

struct Seeing                               /* all that belongs to one pair of eyes */
{
    float yaw, pitch, turn, tilt, swing, glide_to;
    int   idle, left, settle;
    bool  active, flip;
};
static Seeing s_others = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, NAN, 0, 0, 0, false, false }, s_theirs;
static bool   s_other;                      /* the picture is seen from there just now: no hand turns that one */

static Seeing seeing()
{
    return { s_yaw, s_pitch, s_turn, s_tilt, s_swing, s_glideTo, s_idle, s_viewLeft, s_settle, s_active, s_flip };
}

static void sees(const Seeing &its)
{
    s_yaw = its.yaw, s_pitch = its.pitch, s_turn = its.turn, s_tilt = its.tilt, s_swing = its.swing, s_glideTo = its.glide_to;
    s_idle = its.idle, s_viewLeft = its.left, s_settle = its.settle, s_active = its.active, s_flip = its.flip;
}

int viewOther(MagScene *scene, int view)
{
    const int was = feel().view;
    float     from[3];
    std::copy_n(s_seen, 3, from);
    {
        const ViewGuard own(scene);         /* the one that was played goes on, whoever looks: the way she goes hangs on it */
    }
    if (std::hypot(from[0] - s_seen[0], from[1] - s_seen[1], from[2] - s_seen[2]) < 30.0f)
        std::copy_n(from, 3, s_seen);       /* and both see her go. After a door she is counted from the other room, and only once */
    s_theirs = seeing();
    s_other = true;
    editFeel().view = view;
    const DogActor *she = scene->m_pc.m_actor != nullptr ? scene->m_pc.m_actor : s_door != 0 ? s_doorActor : nullptr;
    if (view == VIEW_ORIGINAL || she == nullptr)
        return was;
    if (view == VIEW_BEHIND && was == VIEW_EYES)            /* behind her is where she looks to */
        s_others.yaw = s_theirs.yaw, s_others.pitch = std::clamp(s_theirs.pitch, -0.6f, 0.6f);
    else if (s_others.active)
    {
        s_others.yaw = wrap(s_others.yaw + wrap(she->m_rotate[1] - s_others.yaw) * (view == VIEW_EYES ? 0.35f : 0.07f));
        s_others.pitch *= 0.9f;
    }
    sees(s_others);
    return was;
}

void viewOwn(int was)
{
    s_others = seeing();
    sees(s_theirs);
    s_other = false;
    editFeel().view = was;
}

ViewGuard::ViewGuard(MagScene *scene)
{
    eyes::leaves();
    eyes::spins = 0.0f;
    if (float eye[3], there[4] = { 0.0f, 0.0f, 0.0f, 1.0f }, lens = 0.72f; askStage(eye, there) || salon::view(eye, there, &lens) || furnish::view(eye, there, &lens) || yard::view(eye, there, &lens) || dens::view(eye, there, &lens) || begs::view(eye, there, &lens) || lastly::view(eye, there, &lens) || kept::view(eye, there, &lens))      /* a test looks from a place of its own, and who builds */
    {
        DogCamera &cam = scene->m_camera_entity;
        std::memcpy(m_trans, cam.m_trans, sizeof(m_trans));
        std::memcpy(m_rotate, cam.m_rotate, sizeof(m_rotate));
        m_angle = cam.m_angle;
        m_scene = scene;
        std::copy_n(eye, 3, cam.m_trans);
        cam.m_angle = lens;
        cam.m_dirty = 1;
        cam.lookAt(there, 0);
        cam.transform();
        return;
    }
    const int view = launcher::shows() ? VIEW_ORIGINAL : feel().view;         /* behind the start page she is to be seen */
    DogActor *pc = scene->m_pc.m_actor;
    float     way = 0.0f, over[3] = {};
    const bool opens = pc == nullptr && atDoor() && doorAhead(&way);        /* the game has taken her, to open a door */
    if (opens)
        pc = s_doorActor;
    if (view == VIEW_ORIGINAL || !(scene->getDrawFlags() & 1) || pc == nullptr || !pc->isAlive())
    {
        s_active = false;
        if (float mouse[2]; view == VIEW_ORIGINAL && !s_other)
        {
            look::take(&mouse[0], &mouse[1]);
            lockon::pushed(mouse[0], mouse[1]);
        }
        DogCamera &cam = scene->m_camera_entity;
        std::memcpy(m_trans, cam.m_trans, sizeof(m_trans));
        std::memcpy(m_rotate, cam.m_rotate, sizeof(m_rotate));
        m_angle = cam.m_angle;
        if (view == VIEW_ORIGINAL && moves::classic(scene))
            m_scene = scene;                        /* the game's own camera comes back after the picture */
        return;
    }
    static float s_was[3], s_carry[3], s_beside = 1.0f, s_pivot[3], s_height;
    static bool  s_inside;
    const bool   crossed = !opens && crossDoor(pc->m_trans, over);
    if (crossed)                    /* another room, the same place in the world: everything goes on */
    {
        for (int i = 0; i < 3; i++)
        {
            s_seen[i] = feel().door_one != 0.0f ? s_seen[i] + over[i] : pc->m_trans[i];
            s_pivot[i] += over[i];
            s_was[i] += over[i];
        }
        s_height += over[1];
        s_settle = 0;
        s_active = true;
    }
    const float moved = std::hypot(pc->m_trans[0] - s_seen[0], pc->m_trans[1] - s_seen[1], pc->m_trans[2] - s_seen[2]);
    const float runs[2] = { pc->m_trans[0] - s_seen[0], pc->m_trans[2] - s_seen[2] };         /* since the last picture */
    std::copy_n(pc->m_trans, 3, s_seen);
    if (!s_active || moved > 100.0f)
        s_settle = 20;              // starts looking where she looks, also in a new room
    s_active = true;
    const BedPad &pad = g_magSystem.m_pad[0];
    const float   x = s_other ? 0.0f : pad.getRightX(), y = s_other ? 0.0f : pad.getRightY();
    float         mouse[2] = {};
    if (!s_other)
        look::take(&mouse[0], &mouse[1]);
    if (s_settle > 0 && (about::low() || (s_settle < 19 && feel().turn_even != 0.0f && g_magSystem.m_scene.m_pc.m_stick_mag > 0.0f)))        /* she turns round already, or is steered: the view stays where it is, not half round with her */
        s_settle = 0;
    if (s_settle > 0)
    {
        s_settle--;
        s_yaw = pc->m_rotate[1];
        s_pitch = 0.0f;
    }
    const bool   rests = s_rests > 0;
    s_rests -= rests;
    const bool   eyes = view == VIEW_EYES, jump = s_settle > 0 || rests;
    static bool  s_jumped;
    const bool   fresh = !s_jumped || s_settle >= 19;       /* the first picture of these */
    s_jumped = jump;
    float        foe[3];
    if (s_viewLeft > 0 && !about::on() && gameStep() - s_along < 100)      /* something ended her turning round: the view goes on alone */
        viewAlone();
    if (jump || opens)
        s_glideTo = NAN;
    const bool   locked = !opens && !jump && s_viewLeft == 0 && lockon::at(foe);
    if (locked)                     /* stick and mouse choose the next one now, they don't turn the view */
    {
        lockon::pushed(mouse[0], mouse[1]);
        mouse[0] = mouse[1] = 0.0f;
        s_glideTo = NAN;
    }
    if (!std::isnan(s_glideTo))
    {
        const float left = wrap(s_glideTo - s_yaw);
        s_yaw = wrap(s_yaw + std::clamp(left * 0.4f, -0.35f, 0.35f));
        s_glideTo = std::fabs(left) < 0.02f || s_viewLeft > 0 ? NAN : s_glideTo;
    }
    static float s_lean[2];
    if (opens && (feel().door_one != 0.0f ? meltHeld() && !doorway::walking(true) : melting()))         /* the rooms change behind the held picture, walls and all: the camera stays where it is */
    {
        float target[4] = { 0.0f, std::sin(s_pitch), std::cos(s_pitch), 1.0f };
        utlVecRotMatY(s_yaw, target);
        DogCamera &cam = scene->m_camera_entity;
        m_scene = scene;
        std::memcpy(m_trans, cam.m_trans, sizeof(m_trans));
        std::memcpy(m_rotate, cam.m_rotate, sizeof(m_rotate));
        m_angle = cam.m_angle;
        for (int i = 0; i < 3; i++)
        {
            cam.m_trans[i] = s_was[i];
            target[i] = s_was[i] + target[i] * 300.0f;
        }
        cam.m_dirty = 1;
        cam.lookAt(target, 0);
        cam.transform();
        m_hidden = s_unseen = s_inside;
        return;
    }
    const bool holds = askHolds();  /* the same step once more: what the stick turns would be turned twice */
    if (!holds)
    {
        s_turn = jump ? 0.0f : s_turn + ((locked ? 0.0f : soft(x) * 0.1f * feel().view_speed) - s_turn) * share(0.4f);
        s_tilt = jump ? 0.0f : s_tilt + ((locked ? 0.0f : soft(y) * 0.055f * feel().view_speed) - s_tilt) * share(0.4f);
        s_idle = soft(x) != 0.0f || soft(y) != 0.0f || mouse[0] != 0.0f || mouse[1] != 0.0f || s_settle > 0 || locked ? 0 : s_idle + 1;
    }
    /* nobody turns it: it swings after her, most when she goes sideways, not at all when she comes toward it */
    const int   state = scene->m_pc.m_state;
    const bool  goes = !eyes && !opens && s_idle > 25 && s_viewLeft == 0 && !s_flip && (state == 2 || state == 3) && scene->m_pc.m_stick_mag > 0.0f;
    const float after = goes ? std::sin(wrap(pc->m_rotate[1] - s_yaw)) * (state == 3 ? 0.026f : 0.014f) * feel().view_follow : 0.0f;
    s_swing = jump ? 0.0f : holds ? s_swing : s_swing + (after - s_swing) * 0.1f;
    if (opens && !holds)            /* in line with the door by the time she goes through */
        s_yaw = wrap(s_yaw + (doorHurried() ? std::clamp(wrap(way - s_yaw) * 0.2f, -0.2f, 0.2f) : std::clamp(wrap(way - s_yaw) * 0.09f, -0.1f, 0.1f)));
    const float to_right = feel().view_flip != 0.0f ? -1.0f : 1.0f;         /* a greater angle is further to the right */
    mouse[0] *= to_right;
    s_yaw = wrap(s_yaw + (holds ? 0.0f : s_turn * to_right + s_swing) + mouse[0]);
    static float s_pitchWas;        /* before she was locked on: it goes back there */
    static float s_toRight = 65.0f; /* so far beside her the camera from behind really stands, walls and all */
    static bool  s_pitchBack;
    if (locked)
    {
        /* from behind: he is in the middle of the picture, and she beside him. Nearer to her than the camera stands beside her that can't be: then he is
         * between her and the middle, or it would go round them for ever */
        const float dx = foe[0] - pc->m_trans[0], dz = foe[2] - pc->m_trans[2], far = std::hypot(dx, dz), beside = eyes ? 0.0f : std::asin(std::clamp(s_toRight / std::max(far, 1.0f), 0.0f, 0.4f)), down = foe[1] - (pc->m_trans[1] - 145.0f);
        if (!s_pitchBack)
            s_pitchWas = s_pitch;
        s_pitchBack = true;
        const float off = far > 12.0f ? wrap(std::atan2(dx, dz) - beside - s_yaw) : 0.0f, quick = share(eyes ? 0.35f : 0.2f);
        s_yaw = wrap(s_yaw + std::clamp(off * quick, -0.24f, 0.24f));
        s_pitch += (std::clamp(std::atan2(down, std::max(far, 60.0f) + (eyes ? 0.0f : 120.0f)) * 0.75f, -0.3f, 0.5f) - s_pitch) * 0.12f;
    }
    else if (s_pitchBack)
    {
        s_pitch += (s_pitchWas - s_pitch) * 0.1f;
        s_pitchBack = std::fabs(s_pitchWas - s_pitch) > 0.01f && soft(y) == 0.0f && mouse[1] == 0.0f && !jump;
    }
    s_beside += ((opens || crossing() ? 0.1f : 1.0f) - s_beside) * (jump ? 1.0f : 0.08f);
    s_pitch = std::clamp(s_pitch + (holds ? 0.0f : s_tilt) + mouse[1], eyes ? -1.25f : -0.9f, eyes ? 1.25f : 0.9f);

    DogCamera &cam = scene->m_camera_entity;
    m_scene = scene;
    std::memcpy(m_trans, cam.m_trans, sizeof(m_trans));
    std::memcpy(m_rotate, cam.m_rotate, sizeof(m_rotate));
    m_angle = cam.m_angle;

    float     head[4] = { pc->m_trans[0], pc->m_trans[1] - 145.0f, pc->m_trans[2], 1.0f };   // y points down, 1 is a cm
    const int node = pc->getNodeIndexByName("Bip01 Head");
    if (node >= 0)
        pc->getNodeWorldPos(head, node);
    /* the head nods at every step; the camera only follows where it is on the whole, and how high */
    /* in the first picture of another room her head is still counted from the one before: it threw the camera a metre away */
    const bool  lost = crossed && feel().door_one != 0.0f;
    const float to[3] = { lost ? s_lean[0] : head[0] - pc->m_trans[0], lost ? s_height : eyes ? head[1] : std::min(head[1], pc->m_trans[1] - 80.0f), lost ? s_lean[1] : head[2] - pc->m_trans[2] };    /* she lies there: the view stays over her */
    s_height = jump ? to[1] : s_height + (to[1] - s_height) * share(eyes || tumble::overView() > 0.0f ? 0.3f : 0.16f);
    const float along = !eyes && tumble::overView() > 0.0f ? 0.5f : 1.0f;         /* thrown to the ground, her head goes further than her feet: the picture goes along with the middle of her, for her head may be at a wall */
    for (int i = 0; i < 2; i++)
        s_lean[i] = jump ? to[i * 2] : s_lean[i] + (to[i * 2] * along - s_lean[i]) * share(eyes ? 0.25f : along < 1.0f ? 0.3f : 0.1f);
    head[0] = pc->m_trans[0] + s_lean[0];
    head[1] = s_height;
    head[2] = pc->m_trans[2] + s_lean[1];
    const bool  walks = eyes && moves::freeEyes() && (opens || (scene->m_pc.m_actor == pc && scene->m_pc.m_state >= 1 && (scene->m_pc.m_state <= 6 || scene->m_pc.m_state == 10 || scene->m_pc.m_state == 11)));
    moves::Sway sways = {};
    static float s_glide[2], s_trail[2];
    static float s_level, s_own;                    /* her eyes over the floor while she is on her feet; how much the view is her own */
    s_own += ((walks ? 1.0f : 0.0f) - s_own) * (jump ? 1.0f : 0.2f);
    if (eyes)
    {
        const float lift = moves::lift(), over = pc->m_trans[1] - to[1] - lift + crouch::eyes();        /* crouched: as if she stood, and then as far down as she is */
        s_level = jump || s_level == 0.0f ? over : s_level + (over - s_level) * (std::fabs(over - s_level) > 14.0f ? 0.3f : 0.04f);
        const float right_of = runs[0] * std::cos(s_yaw) - runs[1] * std::sin(s_yaw);
        if (scene->m_pc.m_actor == pc)              /* a door has her: nobody to ask how she steps */
            sways = moves::sway(&scene->m_pc, std::hypot(runs[0], runs[1]), right_of);
        /* on her feet the view hangs on her neck, not on every nod of the motion: a little before her, always the same height */
        const float neck[3] = { pc->m_trans[0] + std::sin(s_yaw) * 9.0f, pc->m_trans[1] - s_level - lift + crouch::eyes(), pc->m_trans[2] + std::cos(s_yaw) * 9.0f };
        for (int i = 0; i < 3; i++)
            head[i] += (neck[i] - head[i]) * s_own;
        /* a head has weight: it sets off and stops a little later than her feet */
        const float late = acts::on() ? 9.0f : 14.0f;               /* in a step her hands would come too near */
        for (int i = 0; i < 2; i++)
        {
            s_glide[i] += (runs[i] - s_glide[i]) * share(0.45f) - s_trail[i] * 0.1f;
            s_trail[i] = jump || crossed || s_own < 0.01f ? 0.0f : std::clamp(s_trail[i] + s_glide[i] - runs[i], -late, late);
            if (jump)
                s_glide[i] = 0.0f;
            head[i * 2] += s_trail[i];
        }
    }
    static float s_sinks;                           /* she rolls: from behind her the camera goes down with her, or she would roll out of the picture below */
    s_sinks = jump || eyes ? 0.0f : s_sinks + (tumble::overView() - s_sinks) * share(0.16f);
    head[1] += s_sinks;
    if (!eyes)                                      /* and a little late, as somebody walking behind her would */
        for (int i = 0; i < 3; i += 2)
            head[i] = s_pivot[i] = jump ? head[i] : std::clamp(s_pivot[i] + (head[i] - s_pivot[i]) * share(0.45f), head[i] - 30.0f, head[i] + 30.0f);
    else
        std::copy_n(head, 3, s_pivot);
    const float pitch = s_pitch + sways.tilt * s_own + (eyes ? 0.0f : brawl::lower());
    float ahead[4] = { 0.0f, std::sin(pitch), std::cos(pitch), 1.0f };
    float side[4] = { 1.0f, 0.0f, 0.0f, 1.0f };
    utlVecRotMatY(s_yaw, ahead);
    utlVecRotMatY(s_yaw, side);
    static float s_aim;                             /* locked on: further aside and up, so she doesn't hide him; right before her there is no need */
    const float  apart = locked && !eyes ? 0.25f + 0.75f * std::clamp((std::hypot(foe[0] - pc->m_trans[0], foe[2] - pc->m_trans[2]) - 60.0f) / 80.0f, 0.0f, 1.0f) : 0.0f;
    s_aim = jump ? 0.0f : s_aim + (apart - s_aim) * 0.09f;
    static float s_guard;                           /* her weapon is up: the view goes back and down a little, so her hands are in it */
    static float s_raise;
    const float  raised = walks && (scene->m_pc.m_state >= 5 || scene->m_pc.m_stance != 0) ? 1.0f : 0.0f;
    s_raise = jump ? raised : std::clamp(s_raise + (raised > 0.0f ? 0.1f : -0.08f), 0.0f, 1.0f);
    s_guard = s_raise * s_raise * (3.0f - 2.0f * s_raise);
    static float s_past;                            /* somebody looks out of a door far ahead, and her back would hide him: the camera goes to her other side */
    float        shown[4], clear = 0.0f, past = 0.0f;
    if (!eyes && !locked && !opens && !crossing() && ajar::peeks(shown, &clear))
    {
        const float dx = shown[0] - pc->m_trans[0], dz = shown[2] - pc->m_trans[2], beside = dx * std::cos(s_yaw) - dz * std::sin(s_yaw), before = dx * std::sin(s_yaw) + dz * std::cos(s_yaw), far = 170.0f * std::cos(pitch);
        if (before > 150.0f && std::fabs(beside) < before * 0.8f)
        {
            const float k = far / (before + far), here = 35.0f * (1.0f - k) + beside * k, other = -35.0f * (1.0f - k) + beside * k;     /* so far beside her middle one sees him, from her right and from her left */
            if (std::fabs(here) < clear)
                past = std::fabs(other) > std::fabs(here) ? std::max(std::min((-clear - beside * k) / (1.0f - k), 35.0f), -60.0f) - 35.0f : std::min((clear - beside * k) / (1.0f - k), 80.0f) - 35.0f;
        }
    }
    s_past = jump ? 0.0f : s_past + std::clamp((past - s_past) * 0.07f, -3.0f, 3.0f);
    static float s_narrow;                          /* locked on with a wall right behind the camera: her back would hide him, so it looks over her shoulder from higher up */
    s_narrow = jump ? 0.0f : s_narrow + ((locked && !eyes ? 1.0f - std::clamp((s_reach - 70.0f) / 70.0f, 0.0f, 1.0f) : 0.0f) - s_narrow) * 0.09f;
    const float back = eyes ? -8.0f + 24.0f * s_guard * feel().eyes_body : 170.0f, right = eyes ? sways.side * s_own : 35.0f * s_beside + 30.0f * s_aim + s_past, up = eyes ? 8.0f + sways.up * s_own - 9.0f * s_guard * feel().eyes_body : 15.0f + 20.0f * s_aim + 32.0f * s_narrow;
    float       target[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    float       wanted[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    for (int i = 0; i < 3; i++)
        wanted[i] = head[i] - ahead[i] * back + side[i] * right - (i == 1 ? up : 0.0f);
    /* from the middle of her body, at the height of her eyes: that point is never inside a wall */
    float       from[4] = { pc->m_trans[0], head[1], pc->m_trans[2], 1.0f };
    if (opens)
        beforeDoor(from);
    /* her eyes go through a door with her: the walls know nothing of an open one */
    const bool  through = eyes && opens && feel().door_one != 0.0f;
    if (through)
        std::copy_n(head, 3, from);
    const float whole = std::hypot(wanted[0] - from[0], wanted[1] - from[1], wanted[2] - from[2]);
    float       free = through ? whole : std::max(whole * freeWay(scene, from, wanted, side, 5, true) - 8.0f, 0.0f);
    static int   s_covered;                         /* so many steps something painted would hide her: a post she only passes isn't worth a move of the camera */
    if (!eyes && !opens && !crossing() && feel().beam_view != 0.0f)
    {
        const float there[4] = { from[0] + (wanted[0] - from[0]) * free / std::max(whole, 1.0f), from[1] + (wanted[1] - from[1]) * free / std::max(whole, 1.0f), from[2] + (wanted[2] - from[2]) * free / std::max(whole, 1.0f), 1.0f };
        const float shown = painted::free(scene, from, there, side);
        s_covered = rests ? (shown < 1.0f ? 20 : 0) : shown < 1.0f ? std::min(s_covered + 1, 40) : std::max(s_covered - 2, 0);
        if (shown < 1.0f && (jump || s_covered > 8))
            free = std::max(free * shown - 12.0f, 0.0f);
    }
    else
        s_covered = 0;
    float       soon = free;                                        /* a wall that is about to get between them: it comes closer in time */
    if (!eyes && !jump && !opens && share(0.5f) < 1.0f && moved > 2.0f)         /* not at a door: the walls know nothing of the way through it */
        for (const float frames : { 4.0f, 8.0f, 12.0f })            /* where she will be if she goes on like this */
        {
            const float x = runs[0] * frames, z = runs[1] * frames;
            const float here[4] = { from[0] + x, from[1], from[2] + z, 1.0f }, there[4] = { wanted[0] + x, wanted[1], wanted[2] + z, 1.0f };
            if (freeWay(scene, from, here, side, 1) < 1.0f)         /* she can't get there */
                break;
            const float way = std::max(whole * freeWay(scene, here, there, side, 3, true) - 8.0f, 0.0f);
            soon = std::min(soon, way + (whole - way) * frames / 16.0f);
        }
    if (!eyes && share(0.5f) < 1.0f)
        for (const float turn : { -0.45f, -0.22f, 0.22f, 0.45f })
        {
            const float c = std::cos(turn), s = std::sin(turn), x = wanted[0] - from[0], z = wanted[2] - from[2];
            const float there[4] = { from[0] + x * c + z * s, wanted[1], from[2] - x * s + z * c, 1.0f };
            const float way = std::max(whole * freeWay(scene, from, there, side, 1, true) - 8.0f, 0.0f), far = std::fabs(turn) / 0.45f;
            soon = std::min(soon, way + (whole - way) * far * (jump ? 0.4f : 0.8f));          /* the first pictures of a room: nothing can come closer little by little yet */
        }
    static float s_pace;                                            /* how fast it comes closer or goes away, cm a frame */
    if (crossing() && !eyes)        /* through the doorway behind her; it waits there while she stands, and comes closer when she goes aside */
    {
        s_reach = std::clamp(s_reach + (doorwayTight() ? -7.0f : s_reach < 110.0f ? 2.0f : 0.0f), 0.0f, whole);
        s_pace = 0.0f;
    }
    else if (eyes || (jump && (fresh || rests || free < s_reach)))      /* in a new room at once where it belongs; what gets free behind her after that is taken slowly, as always */
    {
        s_reach = soon;                                             /* not just free: behind a door it stood back in the recess, and the wall beside that pushed it in by 28 cm in one picture */
        s_pace = 0.0f;
    }
    else
    {
        const float to_ = soon - s_reach, want = to_ < 0.0f ? std::max(to_ * 0.35f, -26.0f) : std::min(to_ * 0.1f, 5.0f);
        s_pace += (want - s_pace) * (to_ < 0.0f ? 0.6f : 0.2f);
        s_reach = std::min(std::max(s_reach + s_pace, 0.0f), free); /* never a frame inside a wall */
    }
    const float part = whole > 0.0f ? std::min(s_reach / whole, 1.0f) : 0.0f;
    s_toRight += (right * part - s_toRight) * (jump ? 1.0f : 0.2f);
    /* A wall right behind her: on the straight way the camera would be in her head. So it goes up instead, looks over her head and down, a little wider, and she stays in the
     * picture. Who looks up with the stick or the mouse gets the ceiling. */
    static float s_tight;
    const bool   may = !eyes && !opens && !crossing() && feel().wall_view != 0.0f;
    const float  tight = may ? std::clamp((TIGHT_FROM - s_reach) / (TIGHT_FROM - TIGHT_ALL), 0.0f, 1.0f) * std::clamp(1.0f + (s_pitch + 0.15f) * 2.5f, 0.0f, 1.0f) : 0.0f;
    s_tight = jump ? tight : s_tight + std::clamp((tight - s_tight) * 0.3f, -0.05f, 0.12f);
    const float  eased = s_tight * s_tight * (3.0f - 2.0f * s_tight);
    float        rise = 0.0f;
    if (eased > 0.0f)
    {
        float here[4] = { 0.0f, 0.0f, 0.0f, 1.0f }, above[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        for (int i = 0; i < 3; i++)
            here[i] = above[i] = from[i] + (wanted[i] - from[i]) * part;
        above[1] -= TIGHT_UP * eased + 14.0f;
        rise = std::max((TIGHT_UP * eased + 14.0f) * freeWay(scene, here, above, side, 1) - 14.0f, 0.0f);     /* under a low ceiling not so far */
        const float down = std::clamp(TIGHT_DOWN * eased, 0.0f, std::max(0.85f - pitch, 0.0f));
        ahead[0] = ahead[2] = 0.0f;
        ahead[1] = std::sin(pitch + down);
        ahead[2] = std::cos(pitch + down);
        utlVecRotMatY(s_yaw, ahead);
    }
    for (int i = 0; i < 3; i++)
    {
        cam.m_trans[i] = from[i] + (wanted[i] - from[i]) * part - (i == 1 ? rise : 0.0f);
        const float goes = feel().door_one != 0.0f && i != 1 ? runs[i / 2] : 0.0f;         /* her step over the doorstep is the camera's too */
        s_carry[i] = crossed ? s_was[i] + goes - cam.m_trans[i] : jump ? 0.0f : s_carry[i] * 0.9f;
        cam.m_trans[i] += s_carry[i];
    }
    throughDoorway(from, cam.m_trans);
    for (int i = 0; i < 3; i++)
    {
        s_was[i] = cam.m_trans[i];
        target[i] = cam.m_trans[i] + ahead[i] * 300.0f;
    }
    const bool  carried = std::hypot(s_carry[0], s_carry[1], s_carry[2]) > 6.0f;          /* still on its way through a door: it isn't where its reach says, and she was gone for three pictures after each door she ran through (915) */
    const float close = opens || carried || eased > 0.0f ? std::hypot(cam.m_trans[0] - head[0], cam.m_trans[1] - head[1], cam.m_trans[2] - head[2]) : s_reach;
    const bool  inside = !eyes && close < (eased > 0.0f ? 30.0f : 45.0f);      /* so close that it would look into her head */
    if (s_log)
        std::fprintf(stderr, "ror15cam %d %.0f of %.0f at %.1f %.1f %.1f her %.1f %.1f%s looks %.4f %.4f%s\n", gameStep(), s_reach, whole, cam.m_trans[0],
                     cam.m_trans[1], cam.m_trans[2], pc->m_trans[0], pc->m_trans[2], debug::stands() ? " still" : "", s_yaw, s_pitch, locked ? " locked" : "");
    cam.m_dirty = 1;
    cam.lookAt(target, 0);
    if (eyes)
    {
        static float s_wide;                        /* a little wider while she sprints */
        cam.m_rotate[2] += sways.roll * s_own;
        s_wide += ((s_sprint && scene->m_pc.m_state == 3 ? 5.0f : 0.0f) - s_wide) * 0.08f;
        if (feel().eyes_wide > 0.0f)
            cam.m_angle = (std::max(feel().eyes_wide, 40.0f) + s_wide * std::min(feel().eyes_sway, 1.0f)) * PI / 180.0f;
    }
    if (eased > 0.0f)
        cam.m_angle *= 1.0f + TIGHT_WIDE * eased;
    if (!eyes)                                      /* for tests: is she in the picture? Her head or her shoulders are, and nothing painted is before her */
    {
        const float way[3] = { head[0] - cam.m_trans[0], head[1] - cam.m_trans[1], head[2] - cam.m_trans[2] }, before = way[0] * std::sin(s_yaw) + way[2] * std::cos(s_yaw), aside = way[0] * std::cos(s_yaw) - way[2] * std::sin(s_yaw);
        const float look = std::atan2(ahead[1], std::hypot(ahead[0], ahead[2])), high = std::atan2(way[1] - 12.0f, before) - look, wide = std::atan2(aside, std::max(before, 1.0f));
        s_hides = painted::hides(scene, from, cam.m_trans, side);
        s_gone += inside || before < 0.0f || std::fabs(high) > cam.m_angle * 0.5f || std::fabs(wide) > cam.m_angle * 0.8f || s_hides >= 5;
    }
    const bool near = !eyes && askClose(pc, cam.m_trans, target);  /* a test looks at a piece of her from close by */
    if (near)
    {
        cam.lookAt(target, 0);
        cam.m_angle = 0.6f;
    }
    cam.transform();
    static float s_yawLast, s_pitchLast;
    eyes::spins = jump ? 0.0f : std::min(1.5f * std::max(std::fabs(wrap(s_yaw - s_yawLast)), std::fabs(pitch - s_pitchLast)), 0.4f);
    s_yawLast = s_yaw;
    s_pitchLast = pitch;
    if (eyes)
        eyes::step({ s_yaw, pitch, pc->m_rotate[1], { pc->m_trans[0], pc->m_trans[1], pc->m_trans[2] }, { cam.m_trans[0], cam.m_trans[1], cam.m_trans[2] }, { s_trail[0], s_trail[1] }, { mouse[0], mouse[1] },
                     s_guard, s_own, !opens && !locked && !jump }, jump || crossed);
    s_bodyOnly = eyes && feel().eyes_body != 0.0f;
    m_hidden = s_inside = (eyes || inside) && !near;
    s_unseen = (inside && !near) || (eyes && !s_bodyOnly);
    if (eyes && std::hypot(s_carry[0], s_carry[1], s_carry[2]) > 6.0f)     /* it is still on its way through a door: she would be seen from behind */
    {
        s_bodyOnly = false;
        s_unseen = true;
    }
}

/* It hangs on her, and isn't one of them that holds her. */
static bool hangs(const DogActor *who, const DogActor *she)
{
    if (she == nullptr || const_cast<DogActor *>(who)->getParent() != she)
        return false;
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && &g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(emy->GetOid())] == who)
            return false;
    return true;
}

int lacks()
{
    int all = 0;
    for (const DogActor &one : g_magSystem.m_scene.m_actors)
        all += one.isAlive() && one.isHide() != 0 && hangs(&one, g_magSystem.m_scene.m_pc.m_actor);
    return all;
}

static bool inHand(const DogActor *who)
{
    const int no = g_gamMan.m_pcEquipItemChrID;
    return no >= 0 && &g_magSystem.m_scene.m_actors[no] == who;
}

static const DogActor *herself()
{
    return g_magSystem.m_scene.m_pc.m_actor != nullptr ? g_magSystem.m_scene.m_pc.m_actor : atDoor() ? s_doorActor : nullptr;
}

int eyes::kindOf(const DogActor *who)
{
    return !s_bodyOnly || mirror::on() || !hangs(who, herself()) ? NOT_HERS : inHand(who) ? WEAPON : BODY;
}

bool unseen(const DogActor *who)
{
    if (doorBetween(who))
        return true;
    if (mirror::on())
        return false;
    if (yard::unseen() || sick::unseen() || lastly::busy() || begs::busy())                     /* what is seen then is what she sees. Not with setHide: the game hides what hangs on her as well then, her brooch, the weapon in her hand, and never shows it again */
        return who == herself() || hangs(who, herself());
    if (s_bodyOnly && (eyes::away() || tumble::rolls()))       /* rolling, her skirt would go over her eyes */
        return who == herself() || hangs(who, herself());
    if (s_bodyOnly)
        return eyes::noBody() && hangs(who, herself()) && !inHand(who);
    return s_unseen && (who == herself() || hangs(who, herself()));
}

int viewShows()
{
    const DogActor *she = herself();
    if (she == nullptr || unseen(she))
        return 0;
    int all = 0;
    for (const char *bone : { "Bip01 Head", "Bip01 Neck", "Bip01 Spine1", "Bip01 L Clavicle", "Bip01 R Clavicle", "Bip01 L UpperArm", "Bip01 R UpperArm", "Bip01 L Hand", "Bip01 R Hand" })
    {
        float at[4] = {}, c[4];
        if (s_bodyOnly && bone[6] == 'H')                       /* through her own eyes her head is never drawn */
            continue;
        emyGetNodePos(g_magSystem.m_scene.m_pc_no, bone, at);
        bool in = false;
        for (float up = 0.0f; up < (bone[6] == 'H' ? 25.0f : 1.0f); up += 6.0f, at[1] -= 6.0f)     /* her head begins at the neck and is as high as that */
        {
            toClip(at, c);
            in |= c[3] > 1.0f && std::fabs(c[0]) < c[3] && std::fabs(c[1]) < c[3];
        }
        all += in;
    }
    return all;
}

namespace
{
float s_lookedTo[4], s_lens = 0.72f;
float s_ears[2][4];                 /* where the camera of the last picture stood, and how it was turned */
int   s_earsAt = -100;
}

void viewLast(float *eye, float *at, float *lens)
{
    std::copy_n(s_ears[0], 3, eye);
    std::copy_n(s_lookedTo, 3, at);
    *lens = s_lens;
}

bool behindHer(const float *at)
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (feel().view != VIEW_BEHIND || she == nullptr || s_unseen || gameStep() - s_earsAt > 6 || gameStep() < s_earsAt)
        return false;
    const float *eye = s_ears[0], way[2] = { at[0] - eye[0], at[2] - eye[2] }, far = std::hypot(way[0], way[1]), hers[2] = { she->m_trans[0] - eye[0], she->m_trans[2] - eye[2] };
    const float t = far > 1.0f ? (hers[0] * way[0] + hers[1] * way[1]) / (far * far) : 0.0f;
    if (t <= 0.0f || t >= 1.0f)
        return false;
    const float over = she->m_trans[1] - (eye[1] + (at[1] - eye[1]) * t), beside = std::fabs(hers[0] * way[1] - hers[1] * way[0]) / far;
    return over < 168.0f && beside < (over > 135.0f ? 13.0f : 26.0f);           /* her head is narrower than her shoulders */
}

/* What has a place in the room is heard from where the picture is seen from. 2006 listens at the camera it keeps, and in the two new views nobody sees through that one: a step on the left came from the right. */
void viewHears(float *eye, float *rot)
{
    if (feel().view == VIEW_ORIGINAL || gameStep() - s_earsAt > 6 || gameStep() < s_earsAt)
        return;
    std::copy_n(s_ears[0], 3, eye);
    std::copy_n(s_ears[1], 3, rot);
}

ViewGuard::~ViewGuard()
{
    if (m_scene == nullptr)
        return;
    DogCamera &cam = m_scene->m_camera_entity;
    std::copy_n(cam.m_trans, 4, s_ears[0]);
    for (int i = 0; i < 3; i++)
        s_lookedTo[i] = cam.m_trans[i] + cam.m_matrix[2][i] * 200.0f;
    s_lens = cam.m_angle;
    std::copy_n(cam.m_rotate, 4, s_ears[1]);
    s_earsAt = gameStep();
    std::memcpy(cam.m_trans, m_trans, sizeof(m_trans));
    std::memcpy(cam.m_rotate, m_rotate, sizeof(m_rotate));
    cam.m_angle = m_angle;
    cam.m_dirty = 1;
    cam.transform();
    s_unseen = s_bodyOnly = false;
}

namespace
{
/* ROR15_WANDER = "number:seconds a room". The number makes the same walk again. */
struct Wander
{
    bool     on = false;
    unsigned number = 1, seconds = 25;
    unsigned until = 0, held = 0;       // the presses now, one bit each, and the read they end at
    unsigned roomSince = 0, controlSince = 0, stillSince = 0, titleSince = 0, busySince = 0;
    int      chapter = -1, next = 0, shown = -1;
    int      frameSeen = 0;
    int      calm = 0;                  // reads in a row in which she listened; 10: the walk begins
    int      startStage = 0, startRoom = 0;
    float    at[3] = {};
    std::chrono::steady_clock::time_point last;
} s_wander;

unsigned dice(unsigned sides)
{
    s_wander.number = s_wander.number * 1664525u + 1013904223u;
    return (s_wander.number >> 12) % sides;
}

void problem(const RosePanEventStatus &status, const char *what)
{
    const std::string steps = trace();
    if (!steps.empty() && s_wander.calm >= 10)
        std::fprintf(stderr, "ror15trace %d %d %s %s\n", s_wander.startStage, s_wander.startRoom,
                     feel().view == VIEW_BEHIND ? "behind" : feel().view == VIEW_EYES ? "eyes" : "original", steps.c_str());
    std::fprintf(stderr, "ror15problem %d %d %s\n", status.stage, status.room, what);
    note(what);
}

void nextRoom(unsigned read)
{
    Wander                     &w = s_wander;
    const RosePanEventChapter  *chapter = RosePanEventTest_Chapter(w.chapter);
    for (int tries = 0; chapter == nullptr || w.next >= (int)chapter->rooms.size(); tries++)       /* the next chapter; after the last, the first */
    {
        if (tries > 20)
        {
            w.on = false;
            return;
        }
        w.chapter = chapter == nullptr ? 0 : w.chapter + 1;
        w.next = 0;
        chapter = RosePanEventTest_Chapter(w.chapter);
    }
    RosePanEventJump jump;
    jump.stage = chapter->stage;
    jump.room = chapter->rooms[w.next].room;
    jump.label = chapter->rooms[w.next].name;
    w.next++;
    /* no rooms to walk in: the opening film, and the start of each chapter: "Would you like to save?" (NO_ROOMS in tools/tester.py) */
    static const int NO_ROOMS[][2] = { { 1, 164 }, { 2, 0 }, { 3, 246 }, { 4, 246 }, { 5, 193 }, { 6, 193 }, { 7, 193 }, { 8, 128 },
                                       { 10, 55 }, { 11, 27 }, { 12, 56 }, { 13, 171 } };
    for (const auto &no : NO_ROOMS)
        if (jump.stage == no[0] && jump.room == no[1])
            return nextRoom(read);
    RosePanEventTest_Request(jump);
    w.roomSince = w.controlSince = w.stillSince = w.titleSince = w.busySince = read;
    w.calm = 0;
}

/* Once per read of the pad, about 30 a second: looks for trouble, moves on to the next room, chooses the next presses. */
void wanderOn(unsigned read)
{
    enum { TRIANGLE = 4, CROSS = 5, CIRCLE = 7, L1 = 8, R1 = 10, L3 = 14, R3 = 15, UP = 16, DOWN, LEFT, RIGHT };
    constexpr unsigned SECOND = 30;
    Wander            &w = s_wander;
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);

    const auto   now = std::chrono::steady_clock::now();
    const double gap = std::chrono::duration<double>(now - w.last).count();
    w.last = now;
    if (playedSince())          /* a recorded test had the pad: on with the next room */
    {
        w.shown = -1;
        w.held = 0;
        if (w.chapter >= 0)
            nextRoom(read);
        return;
    }
    if (read > 1 && gap > 1.0 && !status.busy && w.chapter >= 0)
        problem(status, "the picture stood still for over a second");

    if (w.chapter < 0)          /* the first room comes from the command line; the others follow it */
    {
        if (status.busy || RosePanEventTest_ChapterOfStage(status.stage) < 0)
            return;
        w.chapter = RosePanEventTest_ChapterOfStage(status.stage);
        const RosePanEventChapter *chapter = RosePanEventTest_Chapter(w.chapter);
        while (chapter != nullptr && w.next < (int)chapter->rooms.size() && chapter->rooms[w.next].room <= status.room)
            w.next++;
        w.roomSince = w.controlSince = w.stillSince = w.titleSince = w.busySince = read;
    }
    if (status.busy)
    {
        /* an open text keeps her in the room until somebody presses "go on" */
        w.held = read - w.busySince > 60 && read % 45 < 3 ? 1u << CROSS : 0u;
        w.roomSince = w.controlSince = w.stillSince = w.titleSince = read;
        if (read - w.busySince > 25 * SECOND)
        {
            problem(status, "the way to the next room never ended");
            RosePanEventTest_Cancel();
            nextRoom(read);
        }
        return;
    }
    w.busySince = read;
    if (RosePanEventTest_ChapterOfStage(status.stage) < 0)      /* the title: she died, or a chapter ended */
    {
        w.held = 0;
        if (read - w.titleSince > 6 * SECOND)
            nextRoom(read);
        return;
    }
    w.titleSince = read;
    if (status.room != w.shown)
    {
        w.shown = status.room;
        std::fprintf(stderr, "ror15wander %d %d\n", status.stage, status.room);
    }

    if (w.calm < 10)            /* the walk begins once she listens; until then only "go on" */
    {
        w.calm = s_controlFrame != w.frameSeen ? w.calm + 1 : 0;
        w.held = w.calm == 0 && read - w.roomSince > 60 && read % 45 < 3 ? 1u << CROSS : 0u;
        w.frameSeen = s_controlFrame;
        if (w.calm == 10 && places().empty())
        {
            std::fprintf(stderr, "ror15wander %d %d has no floor: only scenes play there\n", status.stage, status.room);
            return nextRoom(read);
        }
        if (w.calm == 10)
        {
            w.startStage = status.stage;
            w.startRoom = status.room;
            w.roomSince = w.controlSince = w.stillSince = w.until = read;
            startTrace();
        }
        else if (read - w.controlSince > 40 * SECOND)
        {
            problem(status, "no control for 40 seconds");
            nextRoom(read);
        }
        return;
    }
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she != nullptr && s_controlFrame != w.frameSeen)
    {
        w.frameSeen = s_controlFrame;
        if (read - w.controlSince > 5)                      /* a text or a scene: that isn't standing still */
            w.stillSince += read - w.controlSince;
        w.controlSince = read;
        const float *p = she->m_trans;
        if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]))
            problem(status, "she is nowhere");
        else if (std::fabs(p[1]) > 5000.0f)
        {
            problem(status, "she fell out of the room");
            return nextRoom(read);
        }
        if (std::hypot(p[0] - w.at[0], p[2] - w.at[2]) > 40.0f)
        {
            std::copy_n(p, 3, w.at);
            w.stillSince = read;
        }
        else if (read > w.stillSince && read - w.stillSince > 20 * SECOND)
        {
            problem(status, "she can't get away from where she stands");
            return nextRoom(read);
        }
    }
    else if (read - w.controlSince > 40 * SECOND)
    {
        problem(status, "no control for 40 seconds");
        return nextRoom(read);
    }
    /* ROR15_RELOAD=load or die: every room is also left and entered again that way, and she has to come back */
    static const char *const s_reload = std::getenv("ROR15_RELOAD");
    if (s_reload != nullptr)
    {
        static unsigned s_loadsBefore;
        static int      s_step;             /* 0 walking, 1 on the way back */
        static float    s_door[2];
        Autosave        door;
        if (s_step == 1 && loads() != s_loadsBefore)
        {
            s_step = 0;
            const float way = std::hypot(she->m_trans[0] - s_door[0], she->m_trans[2] - s_door[1]);
            std::fprintf(stderr, "ror15back %d %d %.0f cm from the door\n", status.stage, status.room, way);
            if (!autosave(0, &door) || door.room != status.room || way > 120.0f)
                problem(status, "loading didn't bring her back to the door");
            return nextRoom(read);
        }
        static int s_roomBefore = -1;
        if (s_step == 0 && s_roomBefore != status.room && autosave(0, &door) && door.room == status.room)
        {
            s_roomBefore = status.room;     /* where she stands first */
            s_door[0] = she->m_trans[0];
            s_door[1] = she->m_trans[2];
        }
        if (s_step == 0 && s_roomBefore == status.room && read - w.roomSince > w.seconds * SECOND && read - w.controlSince < 5)
        {
            s_loadsBefore = loads();
            s_step = 1;
            w.calm = 0;
            w.held = 0;
            w.roomSince = w.controlSince = w.stillSince = read;
            if (std::strcmp(s_reload, "die") == 0)
                dieNow();
            else
                loadAutosave(0);
            return;
        }
    }
    else if (read - w.roomSince > w.seconds * SECOND && read - w.controlSince < SECOND)
        return nextRoom(read);

    if (doorTesting())
    {
        bool press = false, more = doorTest(read - w.controlSince < 3, &press);
        w.held = press ? 1u << CROSS : 0u;
        w.roomSince = w.stillSince = read;
        if (!more)
            nextRoom(read);
        return;
    }
    if (read < w.until)
        return;
    const unsigned choice = dice(100);
    w.held = 0;
    if (choice < 62)            /* walk or run somewhere */
    {
        static const unsigned WAYS[8] = { 1u << UP, 1u << UP | 1u << RIGHT, 1u << RIGHT, 1u << DOWN | 1u << RIGHT,
                                          1u << DOWN, 1u << DOWN | 1u << LEFT, 1u << LEFT, 1u << UP | 1u << LEFT };
        w.held = WAYS[dice(8)] | (dice(3) == 0 ? 1u << L3 : 0u);
        w.until = read + 12 + dice(50);
    }
    else if (choice < 82)       /* look at, open, talk, go on */
    {
        w.held = 1u << CROSS;
        w.until = read + 3;
    }
    else if (choice < 90)       /* the weapon up and a dodge or a swing */
    {
        w.held = 1u << R1 | (dice(2) ? 1u << (dice(2) ? CIRCLE : CROSS) : 0u) | (dice(2) ? 1u << (UP + dice(4)) : 0u);
        w.until = read + 14;
    }
    else if (choice < 93)
    {
        w.held = 1u << L3;
        w.until = read + 3;
    }
    else if (choice < 95)
    {
        w.held = 1u << R3;
        w.until = read + 3;
    }
    else                        /* let go; also closes what is open */
    {
        w.held = choice < 98 ? 1u << CIRCLE : 0u;
        w.until = read + 6;
    }
}
}

void reportProblem(const char *what)
{
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    problem(status, what);
}

bool wandering()
{
    static const bool s_ready = [] {
        const char *env = std::getenv("ROR15_WANDER");
        s_wander.on = env != nullptr && std::sscanf(env, "%u:%u", &s_wander.number, &s_wander.seconds) == 2;
        return s_wander.on;
    }();
    return s_ready;
}

bool wanderHeld(int button, unsigned read)
{
    static unsigned s_read = 0;
    if (read != s_read)
    {
        s_read = read;
        if (s_wander.on)
            wanderOn(read);
        else
            s_wander.held = 0;
    }
    return s_wander.held >> button & 1;
}

} // namespace ror15
