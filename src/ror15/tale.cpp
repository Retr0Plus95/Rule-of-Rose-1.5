/* Our own scenes as they are played (tale.h). What a file says is understood in tale_read.cpp.
 *
 * One scene runs at a time. Its lines go one after the other along a clock that begins anew at every "wait". An "if" is looked at once, when its line is reached; a "when" is watched from its
 * line on until the scene is over, and its lines then go along beside the others.
 *
 * The figures and things of every scene that could begin in this room are fetched from the disc when she comes in, and stay unseen until their line: nothing halts in the middle of a scene. */
#include "ror15/home.h"
#include "ror15/tale.h"

#include "ror15/ask.h"
#include "ror15/child.h"
#include "ror15/debug.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/papers.h"
#include "ror15/ror15.h"
#include "ror15/soothes.h"
#include "ror15/ways.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"
#include "sequence/sequence.h"
#include "task/tsk_man.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>

namespace ror15::tale
{
namespace
{
namespace fs = std::filesystem;
constexpr float SECOND = 30.0f, PI = 3.14159265f;
constexpr float ROUND = 1.9f, SEES = 0.62f, FACES = 1.4f;       /* radians: turned so far she has turned round; that is where she looks; so far off she can still knock there */
constexpr float GOES = 1.0f, FAST = 8.0f, FOE = 900.0f;         /* cm a step: from there on she goes, and runs. An enemy within so many cm: her hands stay hers */
constexpr int   STORY = 0x27, SKIP = 27, TAKEN = 90, EACH = 32; /* where the step of the story stands; START held for so many steps; the story has her for so long: it is more than a thing she picks up; things of one scene */
constexpr int   TRIES = 20, REST = 30;                          /* steps: until a voice before this one has made room; between two scenes */

struct Watch                                                    /* since when somebody waits for something, and how she stood then */
{
    int   since = 0;
    float heading = 0.0f;
};
struct Track                                                    /* some lines that go one after the other */
{
    const std::vector<Line> *lines = nullptr;
    std::size_t next = 0;
    int   began = 0, tries = 0;                                 /* its clock */
    bool  waits = false, was = false;                           /* was: what the last "if" came to */
    Watch watch;
};
struct Waits { const Line *line = nullptr; Watch watch; };
struct Again { const Line *line = nullptr; int id = -1, next = 0; };
struct Heard { std::string name; int id = -1; Spot at; bool loops = false, voice = false; };
struct Prop
{
    bool  shown = false, left = false;
    float at[3] = {}, turned = 0.0f, from[3] = {}, to[3] = {}, turnFrom = 0.0f, turnTo = 0.0f;
    int   began = 0, lasts = 0;                                 /* on its way */
};
struct Somebody
{
    child::Body body;
    bool        shown = false;
    int         treads = 0;
    Spot        looks;
};
struct Scene
{
    int                  id = 0;
    fs::file_time_type   time;
    Tale                 tale;
    Watch                watch;                                 /* of "begins when" */
    bool                 ready = false, armed = true;           /* she is in its room and it could begin; it hasn't been played for what she does right now */
    std::string          refused;                               /* why it can't be played in this room now, though its file is right */
    std::vector<std::unique_ptr<Somebody>> people;
    std::vector<Prop>    props;
};
struct Told { int step = 0, line = 0; double clock = 0.0; std::string words; };      /* clock: of the test, for the pictures of tools/scene.py */

std::map<std::string, std::unique_ptr<Scene>> s_all;
Marks                    s_marks;
std::vector<std::string> s_wrong;                               /* of marks.txt */
fs::file_time_type       s_marksTime;
std::string              s_folder;                              /* another one, for a test */
Uint64                   s_looked;
bool                     s_read, s_fresh, s_saved;
int                      s_ids;
unsigned                 s_state = 1;

Scene                   *s_now;                                 /* the one that is played */
int                      s_steps, s_rest;
std::vector<std::vector<Track>> s_tracks;                       /* the main one first; each with the blocks it is in */
std::vector<Waits>       s_when;
std::vector<Again>       s_again;
std::vector<Heard>       s_heard;
std::vector<Told>        s_told;
std::string              s_toldOf = "none", s_waitsFor, s_asked, s_play, s_ended = "none";
bool                     s_stands, s_over, s_anyStep, s_textSpoken;         /* begun by a test, whatever the step of the story is; the text stays as long as the voice */
int                      s_storyHas, s_hands, s_text, s_textTask = -1;       /* so long the story has had her; her hands are free again in so many steps; the text too, and its task */
float                    s_light = 1.0f, s_lightFrom = 1.0f, s_lightTo = 1.0f;
int                      s_lightBegan, s_lightLasts;
bool                     s_storyComes;                          /* a test says so */

std::array<unsigned, MOST_MARKS / 32> s_before;                 /* what she had left behind when she died */
bool                     s_kept;
int                      s_touched;                             /* so often a step of ours has changed a flag or the step of the story: never */
int                      s_still, s_room = -1, s_life = 1;
float                    s_pace, s_was[2];
struct Knock { float x, z; int step; };
std::vector<Knock>       s_knocks;
bool                     s_canKnock, s_swallow, s_down, s_start, s_startUsed;
float                    s_door[3];
int                      s_startAt, s_startGives;

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }
float wrapped(float a) { return std::remainder(a, 2.0f * PI); }
int   steps(float seconds) { return (int)std::lround(seconds * SECOND); }
bool  on() { return feel().own_scenes != 0.0f; }

/* ---- the marks in her save ---- */
unsigned &word(int n) { return g_sequence.m_bits[(MARKS + n) >> 5]; }
bool      has(int n) { return n >= 0 && (word(n) >> ((MARKS + n) & 31) & 1u) != 0; }
void      has(int n, bool so)
{
    if (n < 0 || has(n) == so)
        return;
    const unsigned bit = 1u << ((MARKS + n) & 31);
    word(n) = so ? word(n) | bit : word(n) & ~bit;
    soothes::trusts();                                          /* soothes.cpp watches the free words of the save: this was us */
    s_state++;
}

unsigned long long storyNow()                                   /* everything that belongs to 2006, in one number */
{
    unsigned long long all = 1469598103934665603ull;
    const auto with = [&](unsigned v) { all = (all ^ v) * 1099511628211ull; };
    for (int i = 0; i < 0x360 / 4; i++)
        if (i < MARKS / 32 || i >= (MARKS + MOST_MARKS) / 32)
            with(g_sequence.m_bits[i]);
    with((unsigned)g_sequence.m_global[STORY]);
    return all;
}

void tells(int line, const std::string &words)
{
    s_told.push_back({ s_steps, line, askClock(), words });
    std::fprintf(stderr, "ror15tale %d %s %.2f line %d: %s\n", gameStep(), s_now != nullptr ? s_now->tale.name.c_str() : "-", (double)s_steps / (double)SECOND, line, words.c_str());
}

/* ---- the files ---- */
std::string folder()
{
    const char       *project = home::setting("ROR15_PROJECT");
    const std::string home = project != nullptr ? project : ".";
    return s_folder.empty() ? home + "/mods/ror15/scenes" : s_folder[0] == '/' ? s_folder : home + "/" + s_folder;
}

void ends(const char *why, bool over = false);
void lets(Scene &s);

void reads(bool now)
{
    const Uint64 t = SDL_GetTicks();
    if (s_read && !now && t < s_looked + 1000)
        return;
    s_looked = t;
    s_read = true;
    std::error_code                           ec;
    std::map<std::string, fs::file_time_type> there;
    for (fs::directory_iterator it(folder(), ec), end; !ec && it != end; it.increment(ec))
        if (it->path().extension() == ".txt")
        {
            std::error_code no;
            const auto      time = fs::last_write_time(it->path(), no);
            if (!no)
                there[it->path().stem().string()] = time;
        }
    const auto marksFile = there.find("marks");
    const auto marksTime = marksFile != there.end() ? marksFile->second : fs::file_time_type();
    const bool anew = marksTime != s_marksTime;                 /* a mark that wasn't there is a mistake in a scene, and now it isn't */
    if (anew)
    {
        s_marksTime = marksTime;
        s_wrong.clear();
        std::ifstream in(folder() + "/marks.txt");
        s_marks = marks(in, &s_wrong);
        for (const std::string &w : s_wrong)
            std::fprintf(stderr, "ror15tale %s\n", w.c_str());
    }
    there.erase("marks");
    const auto away = [](Scene &s) {
        if (&s == s_now)
            ends("its file has changed");
        lets(s);
        s_state++;
    };
    for (auto it = s_all.begin(); it != s_all.end();)
        if (there.count(it->first) == 0)
            away(*it->second), it = s_all.erase(it);
        else
            ++it;
    for (const auto &[name, time] : there)
    {
        std::unique_ptr<Scene> &s = s_all[name];
        if (s != nullptr && s->time == time && !anew)
            continue;
        if (s != nullptr)
            away(*s);
        std::ifstream in(folder() + "/" + name + ".txt");
        s = std::make_unique<Scene>();
        s->id = s_ids++;
        s->time = time;
        s->tale = read(name, in, s_marks);
        s->props.resize(s->tale.things.size());
        if (s->props.size() > (std::size_t)EACH)
            s->tale.wrong.push_back("it has more than " + std::to_string(EACH) + " things");
        for (const std::string &w : s->tale.wrong)
        {
            std::fprintf(stderr, "ror15tale %s.txt, %s\n", name.c_str(), w.c_str());
            debug::tell("The scene " + name + ".txt isn't played. " + w);
        }
        s_state++;
    }
}

/* ---- places ---- */
float floorAt(float x, float z)
{
    float p[4] = { x, her()->m_trans[1], z, 1.0f };
    return g_gamMan.pickSectaCell(p, 0) != nullptr ? g_gamMan.getFloorY(p) : p[1];
}

/* high: over the floor, when the file says nothing about it. false: that somebody or something isn't there. */
bool place(const Scene &s, const Spot &spot, float *at, float high)
{
    const DogActor *she = her();
    const float     way = she->m_rotate[1];
    float           ground = she->m_trans[1];
    at[0] = she->m_trans[0], at[2] = she->m_trans[2];
    switch (spot.is)
    {
    case Spot::THERE:
        at[0] = spot.x, at[2] = spot.z;
        ground = floorAt(at[0], at[2]);
        break;
    case Spot::BEHIND:
    case Spot::BEFORE:
    {
        const float by = spot.is == Spot::BEHIND ? -spot.away : spot.away;
        at[0] += std::sin(way) * by, at[2] += std::cos(way) * by;
        ground = floorAt(at[0], at[2]);
        break;
    }
    case Spot::SOMEBODY:
    {
        if ((std::size_t)spot.who >= s.people.size())
            return false;
        const child::Body &b = s.people[(std::size_t)spot.who]->body;
        at[0] = b.at()[0], ground = b.at()[1], at[2] = b.at()[2];
        at[1] = ground - (spot.high >= 0.0f ? spot.high : high);
        return b.there();
    }
    case Spot::THING:
    {
        const Prop &p = s.props[(std::size_t)spot.who];
        at[0] = p.at[0], at[1] = p.at[1] - std::max(spot.high, 0.0f), at[2] = p.at[2];
        return p.shown;
    }
    case Spot::HER:
    case Spot::NOWHERE:
        break;
    }
    at[1] = ground - (spot.high >= 0.0f ? spot.high : high);
    return true;
}

bool follows(const Spot &s) { return s.is != Spot::THERE; }     /* a sound there goes along */

/* ---- what is so ---- */
bool standing()                                                 /* her bag, a text, a paper, a menu: she reads, and so everything of ours stands */
{
    const MagScene &scene = g_magSystem.m_scene;
    return (int)scene.m_menu_id != -1 || scene.m_sub_mode.m_mode == 5 || sceneAsks() || papers::open() || (g_gamMan.isMsgBusy() != 0 && g_gamMan.m_msgTaskId != s_textTask);
}

bool foeNear()
{
    for (const EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && g_emyManager.testEmyHittable(const_cast<EmyMain *>(emy)->GetOid()))
            if (const int no = g_gamMan.getActorNo(const_cast<EmyMain *>(emy)->GetOid()); no >= 0)
            {
                const DogActor &a = g_magSystem.m_scene.m_actors[no];
                if (std::hypot(a.m_trans[0] - her()->m_trans[0], a.m_trans[2] - her()->m_trans[2]) < FOE)
                    return true;
            }
    return false;
}

bool so(const Scene &s, const Ask &a, const Watch &w)
{
    const DogActor *she = her();
    float           at[3];
    const auto      far = [&] { return std::hypot(at[0] - she->m_trans[0], at[2] - she->m_trans[2]); };
    switch (a.is)
    {
    case Ask::NEAR: return place(s, a.at, at, 0.0f) && far() <= a.much;
    case Ask::AWAY: return place(s, a.at, at, 0.0f) && far() > a.much;
    case Ask::LOOKS: return place(s, a.at, at, 0.0f) && std::fabs(wrapped(std::atan2(at[0] - she->m_trans[0], at[2] - she->m_trans[2]) - she->m_rotate[1])) < SEES;
    case Ask::TURNS: return std::fabs(wrapped(she->m_rotate[1] - w.heading)) > ROUND;
    case Ask::STILL: return std::min(s_still, gameStep() - w.since) >= steps(a.much);
    case Ask::WALKS: return s_pace > GOES;
    case Ask::RUNS: return s_pace > FAST;
    case Ask::KNOCKS: return place(s, a.at, at, 0.0f) && std::any_of(s_knocks.begin(), s_knocks.end(), [&](const Knock &k) { return k.step >= w.since && std::hypot(k.x - at[0], k.z - at[2]) < 5.0f; });
    case Ask::HOLDS: return g_gamMan.m_equipItem == a.what;
    case Ask::HAS: return g_gamMan.hasItem((short)a.what, 0) != 0;
    case Ask::READY: return (std::size_t)a.what < s.people.size() && s.people[(std::size_t)a.what]->body.done();
    case Ask::CLOSE:
        return (std::size_t)a.what < s.people.size() && s.people[(std::size_t)a.what]->shown && place(s, { Spot::SOMEBODY, 0, 0, -1, 0, a.what, "" }, at, 0.0f) && far() <= a.much;
    case Ask::OVER: return std::none_of(s_heard.begin(), s_heard.end(), [&](const Heard &h) { return h.name == a.name && (h.loops || ears::sounds(h.id)); });
    case Ask::MARK: return has(a.what);
    }
    return false;
}

bool so(const Scene &s, const Asks &all, const Watch &w)
{
    return std::all_of(all.begin(), all.end(), [&](const Ask &a) { return so(s, a, w) != a.isnt; });
}

Watch fromNow() { return { gameStep(), her()->m_rotate[1] }; }

/* ---- a line happens ---- */
void hush(const std::string &name)
{
    std::erase_if(s_again, [&](const Again &a) { return a.line->name == name; });
    for (const Heard &h : s_heard)
        if (h.name == name)
            ears::ends(h.id);
    std::erase_if(s_heard, [&](const Heard &h) { return h.name == name; });
}

void folds()                                                    /* our text goes, if it is still ours that stands there */
{
    if (s_textTask != -1 && g_gamMan.m_msgTaskId == s_textTask)
        g_gamMan.killMsgTask();
    s_textTask = -1, s_text = 0;
}

void writes(const std::string &words, int lasts)                /* where and how the scenes of 2006 have it */
{
    folds();
    if (words.empty() || g_gamMan.isMsgBusy() != 0)             /* the story has something to say */
        return;
    const int where[8] = { 0x20, 0x140, 0xffff, 0x1c0, 0x50, 0, 0, 0 };
    int       was[8];
    std::copy_n(g_gamMan.m_msgParam, 8, was);
    static std::string s_words;                                 /* the game keeps only where it stands */
    s_words = words;
    g_gamMan.setMsgParam(where);
    g_gamMan.openMsg(s_words.c_str(), 0, 0xb4);
    g_gamMan.setMsgParam(was);
    s_textTask = g_gamMan.m_msgTaskId, s_text = lasts, s_textSpoken = false;
}

std::string heardAs(const float *at, const ears::How &how)
{
    std::map<std::string, std::string> f;
    ears::facts(&f);
    char out[120];
    std::snprintf(out, sizeof(out), "%.0f cm from her, left %s, right %s of %.0f", (double)std::hypot(at[0] - her()->m_trans[0], at[2] - her()->m_trans[2]), f["ears.left"].c_str(), f["ears.right"].c_str(), (double)how.loud);
    return out;
}

int sounds(const Line &l, bool tell)
{
    float at[3];
    if (!place(*s_now, l.spot, at, l.spot.is == Spot::SOMEBODY ? 130.0f : 100.0f))
        return -1;
    ears::How how;
    how.loud = l.loud, how.near = l.near, how.far = l.far, how.pitch = l.pitch;
    const int id = l.does == Line::VOICE ? ears::says(l.what, at, how) : ears::plays(l.text, at, how);
    if (id >= 0)
        s_heard.push_back({ l.name, id, l.spot, false, l.does == Line::VOICE });
    if (tell && (id >= 0 || l.does != Line::VOICE))
        tells(l.number, l.does == Line::VOICE ? "voice " + std::to_string(l.what) + ": " + heardAs(at, how) + (l.text.empty() ? "" : ", words: " + l.text)
                                              : "sound " + l.text + (id < 0 ? ": NOTHING IS HEARD, the disc has nothing in it" : ": " + heardAs(at, how)));
    return id;
}

void turnsLight(float to, float seconds)
{
    s_lightFrom = s_light, s_lightTo = to, s_lightBegan = s_steps, s_lightLasts = steps(seconds);
    if (s_lightLasts == 0)
        s_light = to;
}

float turnedOr(const Line &l, float otherwise) { return l.turned > -999.0f ? l.turned / 180.0f * PI : otherwise; }

void puts(Prop &p, const float *at, float turned)
{
    std::copy_n(at, 3, p.at);
    p.turned = turned, p.shown = true, p.lasts = 0;
}

/* false: not yet, once more in the next step. unseen: skipped, so only what stays counts. */
bool happens(const Line &l, bool unseen, Track *t)
{
    Scene &s = *s_now;
    float  at[3];
    Somebody *who = l.does >= Line::COMES && l.does <= Line::GOES && (std::size_t)l.who < s.people.size() ? s.people[(std::size_t)l.who].get() : nullptr;
    switch (l.does)
    {
    case Line::SOUND:
        if (unseen)
            return true;
        if (l.again > 0.0f)
            hush(l.name);
        sounds(l, true);
        if (l.again > 0.0f)
        {
            s_again.push_back({ &l, -1, s_steps + std::max(steps(l.again), 1) });
            s_heard.push_back({ l.name, -1, l.spot, true, false });
        }
        return true;
    case Line::VOICE:
        if (unseen)
            return true;
        if (t->tries == 0)
            hush(l.name);
        if (sounds(l, true) >= 0)
            writes(l.text, 0), s_textSpoken = true;
        else if (++t->tries < TRIES)
            return false;
        else
            tells(l.number, "voice " + std::to_string(l.what) + ": the story speaks just now, so only its words are there"), writes(l.text, steps(4.0f));
        t->tries = 0;
        return true;
    case Line::TEXT:
        if (!unseen)
            writes(l.text, steps(l.seconds)), tells(l.number, "text: " + l.text);
        return true;
    case Line::STOPS:
        hush(l.name);
        break;
    case Line::COMES:
        if (unseen || who == nullptr || !place(s, l.spot, at, 0.0f))
            break;
        {
            float to[3] = { her()->m_trans[0], 0.0f, her()->m_trans[2] };
            if (!l.way.empty())
                place(s, l.way.front(), to, 0.0f);
            who->body.stand(at, std::atan2(to[0] - at[0], to[2] - at[2]));
            who->body.hides(false);
            who->shown = true, who->treads = who->body.treads();
        }
        break;
    case Line::WALKS:
    case Line::RUNS:
    {
        if (unseen || who == nullptr)
            break;
        std::vector<std::array<float, 3>> all;
        float                             from[3];
        std::copy_n(who->body.at(), 3, from);
        for (const Spot &spot : l.way)
            if (place(s, spot, at, 0.0f))
            {
                const auto way = ways::over(from, at);          /* round what stands in between; behind a wall there is no way, and it goes straight */
                all.insert(all.end(), way.begin(), way.end());
                if (way.empty())
                    all.push_back({ at[0], at[1], at[2] });
                std::copy_n(at, 3, from);
            }
        who->body.way(std::move(all), l.does == Line::RUNS);
        break;
    }
    case Line::TURNS:
        if (!unseen && who != nullptr && place(s, l.spot, at, 0.0f))
            who->body.turns(std::atan2(at[0] - who->body.at()[0], at[2] - who->body.at()[2]));
        break;
    case Line::LOOKS:
        if (who != nullptr)
            who->looks = l.spot;
        break;
    case Line::ACTS:
        if (!unseen && who != nullptr && !who->body.acts(l.name, l.loops))
            tells(l.number, "there is no such move: " + s.tale.people[(std::size_t)l.who].second + "_" + l.name);
        break;
    case Line::STANDS:
        if (!unseen && who != nullptr)
            who->body.stands();
        break;
    case Line::GOES:
        if (who != nullptr)
            who->body.hides(true), who->body.stands(), who->shown = false;
        break;
    case Line::APPEARS:
    case Line::MOVES:
    {
        Prop &p = s.props[(std::size_t)l.who];
        if (!place(s, l.spot, at, 0.0f))
            break;
        const float turned = turnedOr(l, p.turned);
        if (l.does == Line::APPEARS || l.seconds <= 0.0f || unseen || !p.shown)
            puts(p, at, turned);
        else
        {
            std::copy_n(p.at, 3, p.from), std::copy_n(at, 3, p.to);
            p.turnFrom = p.turned, p.turnTo = turned, p.began = s_steps, p.lasts = steps(l.seconds);
        }
        break;
    }
    case Line::VANISHES:
        s.props[(std::size_t)l.who].shown = false;
        break;
    case Line::LIGHT:
        if (!unseen)
            turnsLight(l.part, l.seconds);
        break;
    case Line::HANDS:
        if (unseen)
            break;
        if (l.seconds > 0.0f && foeNear())
        {
            tells(l.number, "her hands stay hers: an enemy is near");
            return true;
        }
        s_hands = steps(l.seconds);
        break;
    case Line::LEAVES:
        has(l.what, true);
        break;
    case Line::LEAVES_THING:
        s.props[(std::size_t)l.who].left = true;
        break;
    case Line::ENDS:
        s_over = true;
        break;
    case Line::WAIT:
    case Line::IF:
    case Line::OTHERWISE:
    case Line::WHEN:
        break;
    }
    if (!unseen)
        tells(l.number, l.words);
    return true;
}

/* As far as it goes in this step. true: it is at its end. */
bool goes(std::vector<Track> &stack, bool unseen)
{
    while (!stack.empty() && !s_over)
    {
        Track &t = stack.back();
        if (t.next >= t.lines->size())
        {
            stack.pop_back();
            continue;
        }
        const Line &l = (*t.lines)[t.next];
        if (!unseen && l.at >= 0.0f && s_steps < t.began + steps(l.at))
            return false;
        if (l.does == Line::WAIT)
        {
            if (!t.waits)
                t.waits = true, t.watch = fromNow(), t.tries = s_steps;
            const int  waited = s_steps - t.tries;
            const bool late = l.most > 0.0f && waited >= steps(l.most);
            if (!unseen && (l.asks.empty() ? waited < steps(l.seconds) : !so(*s_now, l.asks, t.watch) && !late))
                return false;
            if (!unseen)
                tells(l.number, l.words + (late ? ": she didn't, and it goes on" : ""));
            t.waits = false, t.tries = 0, t.began = s_steps;
        }
        else if (l.does == Line::IF || l.does == Line::OTHERWISE)
        {
            const bool now = l.does == Line::IF ? so(*s_now, l.asks, fromNow()) != l.loops : !t.was;
            if (l.does == Line::IF)
                t.was = now;
            if (!unseen && l.does == Line::IF)
                tells(l.number, l.words + (now ? " yes" : " no"));
            if (now)
            {
                t.next++;
                stack.push_back({ &l.inside, 0, s_steps });
                continue;
            }
        }
        else if (l.does == Line::WHEN)
        {
            if (!unseen)
                s_when.push_back({ &l, fromNow() });
        }
        else if (!happens(l, unseen, &t))
            return false;
        t.next++;
    }
    return true;
}

/* ---- beginning and ending ---- */
void lets(Scene &s)                                             /* its figures go back to the disc */
{
    for (const auto &one : s.people)
        one->body.goes();
    s.people.clear();
    s.ready = false;
}

void clears(bool over)                                          /* nothing of the running one is left in the room but what it leaves behind. over: it came to its end, and its last sound may ring out */
{
    for (const Heard &h : s_heard)
        if (!over || h.voice)
            ears::ends(h.id);
    s_heard.clear(), s_again.clear(), s_when.clear(), s_tracks.clear();
    folds();
    s_light = s_lightFrom = s_lightTo = 1.0f, s_lightLasts = 0;
    s_hands = 0;
    s_waitsFor.clear();
    for (const auto &one : s_now->people)
        one->body.hides(true), one->body.stands(), one->shown = false, one->looks = {};
    for (Prop &p : s_now->props)
        if (!over || !p.left)                                   /* what stays is drawn as it is until furnish.cpp has set it down for good (things) */
            p = Prop();
}

void ends(const char *why, bool over)
{
    if (s_now == nullptr)
        return;
    tells(0, std::string("it ends: ") + why);
    s_ended = why;
    clears(over);
    s_now->armed = false;
    s_now = nullptr, s_over = s_stands = false, s_rest = REST, s_storyHas = 0;
    s_state++;
}

void begins(Scene &s)
{
    s_now = &s;
    s_steps = 0, s_over = s_stands = false, s_storyHas = 0;
    s_told.clear();
    s_toldOf = s.tale.name, s_ended = "no";
    for (Prop &p : s.props)
        p = Prop();
    s_tracks.assign(1, { Track{ &s.tale.lines, 0, 0 } });
    s_startUsed = s_start = false;
    tells(0, "it begins");
    s_anyStep = s_play == s.tale.name;
    if (s_anyStep)
        s_play.clear();
}

void done()                                                     /* to its end, by itself or skipped */
{
    for (std::size_t i = 0; i < s_now->people.size(); i++)
        if (s_now->people[i]->shown)
            tells(0, s_now->tale.people[i].first + " still stands there and vanishes: a line \"" + s_now->tale.people[i].first + " goes\" where nobody sees it is better");
    has(s_now->tale.mark, true);
    ends("it is over", true);
}

/* She is in its room and nothing but what she does is missing. */
bool could(const Scene &s)
{
    const Tale &t = s.tale;
    if (!t.wrong.empty() || !s.refused.empty() || t.chapter != g_gamMan.m_chapter || t.room != g_gamMan.getWrdNo())
        return false;
    if (s_play == t.name)
        return true;
    if (const int step = g_sequence.m_global[STORY]; step < t.from || step > t.until || (t.asked && s_asked != t.name) || (t.once && has(t.mark)))
        return false;
    return std::all_of(t.marks.begin(), t.marks.end(), [](const auto &m) { return has(m.first) == m.second; });
}

bool someoneElse(const std::string &figure)                     /* 2006 has put the same one into this room itself */
{
    MagScene &scene = g_magSystem.m_scene;
    const int entry = scene.m_chara_loader.m_index.find(figure.c_str());
    const int id = entry >= 0 ? scene.m_chara_loader.getId(entry) : -1;
    const auto ours = [](const DogActor *a) {
        return std::any_of(s_all.begin(), s_all.end(), [&](const auto &one) { return std::any_of(one.second->people.begin(), one.second->people.end(), [&](const auto &p) { return p->body.actor() == a; }); });
    };
    return std::any_of(std::begin(scene.m_actors), std::end(scene.m_actors), [&](const DogActor &a) { return a.isAlive() && (int)const_cast<DogActor &>(a).getId() == id && a.m_hide == 0 && !ours(&a); });
}

void fetches(Scene &s)
{
    s.ready = true, s.armed = true;
    s.watch = fromNow();
    s_state++;
    for (const auto &[name, figure] : s.tale.people)
    {
        s.people.push_back(std::make_unique<Somebody>());
        child::Body &b = s.people.back()->body;
        if (!b.comes(figure, her()->m_trans, 0.0f))
        {
            s.refused = "the figure " + figure + " can't be brought into this room now";
            std::fprintf(stderr, "ror15tale %s: %s\n", s.tale.name.c_str(), s.refused.c_str());
            return lets(s);
        }
        b.hides(true);
    }
    /* a move that isn't there is a mistake of the file, and it is said before anybody plays it */
    const auto looks = [&](const auto &self, const std::vector<Line> &lines) -> void {
        for (const Line &l : lines)
        {
            if (l.does == Line::ACTS && !s.people[(std::size_t)l.who]->body.can(l.name))
                s.tale.wrong.push_back("line " + std::to_string(l.number) + ": " + s.tale.people[(std::size_t)l.who].second + " has no move called " + l.name + ". tools/motions.py shows them");
            self(self, l.inside);
        }
    };
    looks(looks, s.tale.lines);
    for (const std::string &w : s.tale.wrong)
        std::fprintf(stderr, "ror15tale %s.txt, %s\n", s.tale.name.c_str(), w.c_str()), debug::tell("The scene " + s.tale.name + ".txt isn't played. " + w);
    if (!s.tale.wrong.empty())
        lets(s);
}

bool listens()                                                  /* she can move, and no door has her */
{
    return !standing() && !sceneRuns() && gameStep() - controlFrame() < 4 && !atDoor() && !crossing();
}

/* ---- every step ---- */
void watches()                                                  /* how she goes and stands */
{
    const float *at = her()->m_trans;
    s_pace = std::hypot(at[0] - s_was[0], at[2] - s_was[1]);
    s_was[0] = at[0], s_was[1] = at[2];
    s_still = s_pace < 0.3f ? s_still + 1 : 0;
}

/* A door or whatever else she could knock at now: some line waits for it. */
void knocks()
{
    s_canKnock = false;
    std::erase_if(s_knocks, [](const Knock &k) { return gameStep() - k.step > 90; });
    if (!listens() || g_magSystem.m_scene.m_pc.m_stance != 0)
        return;
    const auto look = [](const Scene &s, const Asks &asks) {
        for (const Ask &a : asks)
        {
            float at[3];
            if (a.is != Ask::KNOCKS || a.isnt || !place(s, a.at, at, 120.0f))
                continue;
            const float x = at[0] - her()->m_trans[0], z = at[2] - her()->m_trans[2];
            if (std::hypot(x, z) <= a.much && std::fabs(wrapped(std::atan2(x, z) - her()->m_rotate[1])) < FACES)
                s_canKnock = true, std::copy_n(at, 3, s_door);
        }
    };
    if (s_now != nullptr)
    {
        for (const auto &stack : s_tracks)
            if (!stack.empty() && stack.back().waits)
                look(*s_now, (*stack.back().lines)[stack.back().next].asks);
        for (const Waits &w : s_when)
            look(*s_now, w.line->asks);
    }
    else
        for (const auto &[name, s] : s_all)
            if (s->ready && s->armed)
                look(*s, s->tale.when);
}

void plays()                                                    /* one step of the scene */
{
    s_steps++;
    Scene &s = *s_now;
    for (Again &a : s_again)
        if (s_steps >= a.next)
        {
            std::erase_if(s_heard, [&](const Heard &h) { return !h.loops && !ears::sounds(h.id); });
            sounds(*a.line, false);
            a.next = s_steps + std::max(steps(a.line->again), 1);
        }
    for (const Heard &h : s_heard)
        if (float at[3]; h.id >= 0 && follows(h.at) && place(s, h.at, at, h.at.is == Spot::SOMEBODY ? 130.0f : 100.0f))
            ears::goes(h.id, at);
    for (std::size_t i = 0; i < s_when.size() && !s_over; i++)
        if (so(s, s_when[i].line->asks, s_when[i].watch))
        {
            const Line &l = *s_when[i].line;
            s_when.erase(s_when.begin() + (long)i--);
            tells(l.number, l.words);
            s_tracks.push_back({ Track{ &l.inside, 0, s_steps } });
        }
    bool all = true;
    for (std::size_t i = 0; i < s_tracks.size() && !s_over; i++)
        all = goes(s_tracks[i], false) && all;
    s_waitsFor.clear();
    if (!s_tracks.empty() && !s_tracks[0].empty() && s_tracks[0].back().waits)
        s_waitsFor = (*s_tracks[0].back().lines)[s_tracks[0].back().next].words;
    for (const auto &one : s.people)
    {
        float at[3];
        one->body.looksAt(one->looks.is != Spot::NOWHERE && place(s, one->looks, at, 140.0f) ? at : nullptr);
        one->body.step();
        if (one->shown && one->body.treads() != one->treads)
        {
            ears::How how;
            const bool runs = one->body.does() == child::RUNS;
            how.loud = runs ? 60.0f : 42.0f, how.pitch = 1.15f, how.far = 1200.0f;
            at[0] = one->body.at()[0], at[1] = one->body.at()[1] - 5.0f, at[2] = one->body.at()[2];
            ears::plays(runs ? "wo_footstep_run_wood" : one->body.treads() % 2 != 0 ? "wo_jfs_in_wood_floor" : "wo_jfs_in_wood_floor_2", at, how);
        }
        one->treads = one->body.treads();
    }
    for (Prop &p : s.props)
        if (p.lasts > 0)
        {
            const float t = std::clamp((float)(s_steps - p.began) / (float)p.lasts, 0.0f, 1.0f), u = t * t * (3.0f - 2.0f * t);
            for (int i = 0; i < 3; i++)
                p.at[i] = p.from[i] + (p.to[i] - p.from[i]) * u;
            p.turned = p.turnFrom + (p.turnTo - p.turnFrom) * u;
            if (t >= 1.0f)
                p.lasts = 0;
        }
    if (s_lightLasts > 0)
    {
        const float t = std::clamp((float)(s_steps - s_lightBegan) / (float)s_lightLasts, 0.0f, 1.0f);
        s_light = s_lightFrom + (s_lightTo - s_lightFrom) * t;
        if (t >= 1.0f)
            s_lightLasts = 0;
    }
    if (s_hands > 0 && (--s_hands == 0 || foeNear()))
    {
        tells(0, s_hands > 0 ? "her hands are free again: an enemy is near" : "her hands are free again");
        s_hands = 0;
    }
    const bool speaks = std::any_of(s_heard.begin(), s_heard.end(), [](const Heard &h) { return h.voice && ears::sounds(h.id); });
    if (s_textTask != -1 && (s_textSpoken ? !speaks : --s_text <= 0))
        folds();
    const bool moving = s_lightLasts > 0 || std::any_of(s.props.begin(), s.props.end(), [](const Prop &p) { return p.lasts > 0; });
    if (s_over || (all && !speaks && !moving && s_textTask == -1 && s_hands == 0))
    {
        if (s_light == 1.0f || s_over)
            return done();
        turnsLight(1.0f, 0.5f);
        tells(0, "the light comes back by itself: nothing in the file says so");
    }
}

bool storyWants()
{
    if (s_storyComes || (g_gamMan.m_flags2 & 3) != 0)
        return true;
    if (!sceneRuns() || atDoor())                               /* a door that is locked has her for a moment as well */
        s_storyHas = 0;
    else if (g_magSystem.m_scene.m_sub_mode.m_mode != 5)        /* a thing she picks up has her for a moment, and then its text */
        s_storyHas++;
    return sceneOfStory() || s_storyHas > TAKEN;
}

void playsOn()
{
    const Tale &t = s_now->tale;
    if (g_gamMan.m_chapter != t.chapter || g_gamMan.getWrdNo() != t.room)
        return ends("she has left the room");
    if (storyWants())
        return ends("the story wants the room");
    if (const int step = g_sequence.m_global[STORY]; !s_anyStep && (step < t.from || step > t.until))
        return ends("the story has gone on");
    if (s_life <= 0)
        return ends("she has died");
    const bool stands = standing() || (sceneRuns() && !atDoor());
    if (stands != s_stands)
        ears::waits(stands);
    s_stands = stands;
    if (!stands)
        plays();
}
} // namespace

void step()
{
    static int s_last = -1;
    if (g_gamMan.m_chapter < 1 || g_gamMan.m_chapter > 12 || g_gamMan.m_pcPtr == nullptr || her() == nullptr || (g_gamMan.m_flags2 & 3) != 0)
    {
        const bool scene = (g_gamMan.m_flags2 & 3) == 0 && g_gamMan.m_pcPtr != nullptr && sceneRuns() && !atDoor() && !crossing();       /* a scene of 2006 has figures of its own, and she isn't there */
        ends(scene ? "the story wants the room" : "she has left the room");
        for (const auto &[name, s] : s_all)
            if (s->ready)
                lets(*s);
        s_room = -1;
        s_last = -1;
        return;
    }
    const bool               tests = askClock() >= 0.0;
    const unsigned long long before = tests ? storyNow() : 0;
    struct Then
    {
        bool               tests;
        unsigned long long before;
        ~Then() { s_touched += tests && storyNow() != before; }
    } then{ tests, before };
    reads(false);
    if (s_fresh)                                                /* the chapter from its beginning: what it left behind the last time is forgotten */
    {
        s_fresh = false;
        for (const auto &[name, s] : s_all)
            if (s->tale.chapter >= g_gamMan.m_chapter)
                for (const int m : s->tale.leaves)
                    has(m, false);
    }
    if (!on())
    {
        ends("the switch is off");
        for (const auto &[name, s] : s_all)
            if (s->ready)
                lets(*s), s_state++;
        return;
    }
    if (gameStep() == s_last)
        return;
    s_last = gameStep();
    u_short life = 1;
    g_gamMan.getPcParam(0x1b, &life);
    s_life = life;
    watches();
    if (s_room != g_gamMan.getWrdNo())
    {
        ends("she has left the room");
        s_room = g_gamMan.getWrdNo();
        s_knocks.clear();
        s_state++;
        for (const auto &[name, s] : s_all)
            lets(*s), s->refused.clear();
    }
    knocks();
    if (s_now != nullptr)
        return playsOn();
    if (s_rest > 0)
        s_rest--;
    for (const auto &[name, s] : s_all)
    {
        const bool now = could(*s);
        if (!now && s->ready)
            lets(*s), s_state++;
        else if (now && !s->ready)
            fetches(*s);
        if (!s->ready)
            continue;
        const bool played = s_play == name, does = !s->tale.when.empty() && so(*s, s->tale.when, s->watch);
        if (!does && !s->tale.when.empty())                     /* she has stopped doing it: the next time counts again */
            s->armed = true;
        if ((played || (s->armed && s_rest == 0 && (does || s->tale.when.empty()))) && listens() && s_life > 0 && !storyWants()
            && std::none_of(s->tale.people.begin(), s->tale.people.end(), [](const auto &p) { return someoneElse(p.second); }))
        {
            begins(*s);
            return plays();
        }
    }
}

void skips()
{
    if (s_now == nullptr)
        return;
    tells(0, "skipped: only what it leaves behind");
    if (!s_tracks.empty())
        goes(s_tracks[0], true);
    done();
}

bool  runs() { return s_now != nullptr; }
float seconds() { return (float)s_steps / SECOND; }
bool  handsTaken() { return s_now != nullptr && s_hands > 0; }
float light() { return s_light; }

/* START during an event in which she can move: pressed, it is the game's menu as always, only when she lets it go; held, the event is skipped. With her hands taken it belongs to scenes.cpp. */
void pad(unsigned char *six)
{
    constexpr unsigned char START = 0x08, CROSS = 0x40;         /* a button that is down is a bit that is 0 */
    const bool cross = (six[1] & CROSS) == 0, start = (six[0] & START) == 0, taken = handsTaken();
    if (s_now == nullptr || s_stands || taken || feel().scene_buttons == 0.0f)
        s_start = false, s_startUsed = s_startUsed && start;
    else if (start && !s_start && !s_startUsed)
        s_start = true, s_startAt = gameStep();
    else if (start && s_start && gameStep() - s_startAt >= SKIP)
        s_start = false, s_startUsed = true, skips();
    else if (!start)
    {
        if (s_start)
            s_startGives = 4;
        s_start = s_startUsed = false;
    }
    if (s_start || s_startUsed)
        six[0] |= START;
    else if (s_startGives > 0)
        s_startGives--, six[0] &= (unsigned char)~START;
    if (cross && !s_down && s_canKnock)
    {
        s_swallow = true, s_canKnock = false;
        s_knocks.push_back({ s_door[0], s_door[2], gameStep() });
    }
    s_down = cross;
    s_swallow = s_swallow && cross;
    if (s_swallow)
        six[1] |= CROSS;
    if (taken)
    {
        six[0] = start ? (unsigned char)~START : 0xff, six[1] = 0xff;
        for (int i = 2; i < 6; i++)
            six[i] = 0x7f;
    }
}

bool sees(float *at)
{
    if (s_canKnock)
        std::copy_n(s_door, 3, at);
    return s_canKnock;
}

void stageComes()
{
    s_fresh = !s_saved;
    s_saved = false;
}

void saveComes()
{
    s_saved = true;
    ends("a save is loaded");
    for (std::size_t i = 0; i < s_before.size() && s_kept; i++)         /* what was reached stays */
        g_sequence.m_bits[MARKS / 32 + i] |= s_before[i];
    s_kept = false;
    soothes::trusts();
    s_state++;
}

void dies()
{
    ends("she has died");
    for (std::size_t i = 0; i < s_before.size(); i++)
        s_before[i] = g_sequence.m_bits[MARKS / 32 + i];
    s_kept = true;
}

/* ---- its things, for furnish.cpp ---- */
std::vector<furnish::Thing> things(int chapter, int room, bool beyond)
{
    std::vector<furnish::Thing> all;
    if (!on() || her() == nullptr)
        return all;
    for (const auto &[name, s] : s_all)
    {
        const Tale &t = s->tale;
        if (t.chapter != chapter || t.room != room || !t.wrong.empty())
            continue;
        const auto comes = [&](int no) -> furnish::Thing & {
            furnish::Thing thing;
            thing.id = FIRST_THING + s->id * 2 * EACH + no;
            thing.what = t.things[(std::size_t)(no % EACH)].second;
            thing.free = true;
            thing.blocks = furnish::PASSES;
            all.push_back(thing);
            return all.back();
        };
        if (!beyond && (s->ready || s.get() == s_now))
            for (int i = 0; i < (int)t.things.size(); i++)
                comes(i);
        if (s.get() == s_now)
            continue;
        for (Prop &p : s->props)
            p = Prop();
        if (t.once && has(t.mark))
            for (const Left &l : t.left)
            {
                furnish::Thing &thing = comes(EACH + l.thing);
                thing.at[0] = l.at.x, thing.at[1] = (beyond ? 0.0f : floorAt(l.at.x, l.at.z)) - std::max(l.at.high, 0.0f), thing.at[2] = l.at.z;
                thing.turn[0] = l.turned;
            }
    }
    return all;
}

void moves(int id, float *m)
{
    const int of = (id - FIRST_THING) / (2 * EACH), no = (id - FIRST_THING) % (2 * EACH);
    if (no >= EACH)                                             /* left behind: it stands where it stands */
        return;
    for (const auto &[name, s] : s_all)
        if (s->id == of && (std::size_t)no < s->props.size())
        {
            const Prop &p = s->props[(std::size_t)no];
            if (!p.shown)
                break;
            const float c = std::cos(p.turned), n = std::sin(p.turned);
            for (int row = 0; row < 4; row++)
            {
                const float x = m[row * 4], z = m[row * 4 + 2];
                m[row * 4] = x * c + z * n, m[row * 4 + 2] = z * c - x * n;
            }
            for (int i = 0; i < 3; i++)
                m[12 + i] += p.at[i];
            return;
        }
    m[13] += 9000.0f;                                           /* out of sight (furnish.cpp) */
}

unsigned state() { return on() ? s_state : 0; }

/* ---- tests, and tools/scene.py ---- */
namespace
{
/* What somebody who plays would do so that this comes true: orders of ask.cpp, one a line, and little enough at a time that it can be asked again soon. */
std::string would(const Scene &s, const Ask &a, const Watch &w)
{
    char        out[160];
    float       at[3] = {};
    const float *me = her()->m_trans;
    const auto  toward = [&](float x, float z, bool quick) {
        const float to[3] = { x, me[1], z };
        const auto  way = ways::over(me, to);
        std::size_t next = 0;
        while (next + 1 < way.size() && std::hypot(way[next][0] - me[0], way[next][2] - me[2]) < 30.0f)
            next++;
        std::snprintf(out, sizeof(out), "  hold toward %.0f %.0f %s\n  wait 0.2\n", (double)(way.empty() ? x : way[next][0]), (double)(way.empty() ? z : way[next][2]), quick ? "run" : "walk");
        return std::string(out);
    };
    const auto faces = [&](float way) { return toward(me[0] + std::sin(way) * 200.0f, me[2] + std::cos(way) * 200.0f, false); };
    const auto away = [&](const float *from, float much) {      /* the roomiest place that is far enough */
        for (const Place &p : places())
            if (std::hypot(p.at[0] - from[0], p.at[2] - from[2]) > much + 60.0f && std::hypot(p.at[0] - me[0], p.at[2] - me[2]) > 100.0f)
                return toward(p.at[0], p.at[2], true);
        return faces(her()->m_rotate[1]);
    };
    place(s, a.at, at, 0.0f);
    const std::string rests = "  let go\n  wait 0.2\n";
    switch (a.is)
    {
    case Ask::NEAR: return a.isnt ? away(at, a.much) : toward(at[0], at[2], std::hypot(at[0] - me[0], at[2] - me[2]) > a.much + 400.0f);
    case Ask::AWAY: return a.isnt ? toward(at[0], at[2], false) : away(at, a.much);
    case Ask::LOOKS: return faces(std::atan2(at[0] - me[0], at[2] - me[2]) + (a.isnt ? PI : 0.0f));
    case Ask::TURNS: return faces(w.heading + PI);
    case Ask::STILL: return rests;
    case Ask::WALKS:
    case Ask::RUNS: return a.isnt ? rests : away(me, 0.0f);
    case Ask::KNOCKS:
        if (std::hypot(at[0] - me[0], at[2] - me[2]) > a.much - 5.0f)
            return toward(at[0], at[2], false);
        if (std::fabs(wrapped(std::atan2(at[0] - me[0], at[2] - me[2]) - her()->m_rotate[1])) > 0.8f)
            return faces(std::atan2(at[0] - me[0], at[2] - me[2]));
        return "  let go\n  wait 0.2\n  press CROSS\n  wait 0.2\n";
    case Ask::HOLDS: return a.isnt ? rests : "  her holds " + itemName(a.what) + "\n  wait 0.2\n";
    case Ask::HAS: return "  her " + std::string(a.isnt ? "lacks " : "has ") + itemName(a.what) + "\n  wait 0.2\n";
    case Ask::CLOSE:
        if (place(s, { Spot::SOMEBODY, 0, 0, -1, 0, a.what, "" }, at, 0.0f) && !a.isnt)
            return toward(at[0], at[2], false);
        return rests;
    case Ask::MARK: return "  tale mark " + s_marks[(std::size_t)a.what] + (a.isnt ? " off" : " on") + "\n  wait 0.2\n";
    case Ask::READY:
    case Ask::OVER: return rests;
    }
    return rests;
}

std::string would(const Scene &s, const Asks &all, const Watch &w)
{
    for (const Ask &a : all)
        if (so(s, a, w) == a.isnt)
            return would(s, a, w);
    return "  let go\n  wait 0.2\n";
}

const Line *lineCalled(const std::vector<Line> &lines, int number)
{
    for (const Line &l : lines)
        if (const Line *in = l.number == number ? &l : lineCalled(l.inside, number); in != nullptr)
            return in;
    return nullptr;
}

std::string leftOver()                                          /* what of a scene is still there though none is played */
{
    std::string all;
    const auto  add = [&](const std::string &what) { all += (all.empty() ? "" : ", ") + what; };
    if (s_now != nullptr)
        add("the scene " + s_now->tale.name);
    for (const auto &[name, s] : s_all)
    {
        for (std::size_t i = 0; i < s->people.size(); i++)
            if (const DogActor *a = s->people[i]->body.actor(); a != nullptr && a->m_hide == 0)
                add(s->tale.people[i].first);
        for (std::size_t i = 0; i < s->props.size(); i++)
            if (s->props[i].shown && !s->props[i].left)
                add(s->tale.things[i].first);
    }
    if (s_light != 1.0f)
        add("the dark");
    if (s_hands > 0)
        add("her hands");
    if (s_textTask != -1)
        add("the text");
    if (!s_heard.empty() || !s_again.empty())
        add("a sound");
    return all.empty() ? "nothing" : all;
}

const Forgets s_forgets([] {                                    /* a test begins */
    ends("a test begins");
    s_asked.clear(), s_play.clear();
    if (!s_folder.empty())
        s_folder.clear(), reads(true);
    s_storyComes = false;
    s_touched = 0, s_rest = 0;
    s_ended = "none";
    s_knocks.clear();
    for (const auto &[name, s] : s_all)
        s->armed = true;
});
} // namespace

bool order(std::istringstream &in, std::string *more)
{
    std::string verb, name;
    in >> verb;
    if (verb == "folder")                                       /* of other scenes, from the project's folder; without a name: ours again */
    {
        s_folder.clear();
        in >> s_folder;
        reads(true);
        return true;
    }
    if (verb == "read")                                         /* now, and not within the next second */
        return reads(true), true;
    if (verb == "list" || verb == "wrong")
    {
        reads(true);
        for (const std::string &w : s_wrong)
            *more += "  " + w + "\n";
        for (const auto &[is, s] : s_all)
        {
            const Tale &t = s->tale;
            if (verb == "list")
                *more += "  " + is + ": chapter " + std::to_string(t.chapter) + ", room " + std::to_string(t.room) + ", step " + std::to_string(t.from) + " to " + (t.until == 1 << 30 ? "the end" : std::to_string(t.until)) +
                         (t.once ? ", once" : "") + (t.asked ? ", only when asked" : "") + (t.wrong.empty() ? "" : ", WRONG") + "\n";
            for (const std::string &w : t.wrong)
                *more += "  " + is + ".txt, " + w + "\n";
        }
        return true;
    }
    if (verb == "ask" || verb == "play" || verb == "lines")     /* it may begin as its file says; it begins now; all its lines: number, when | if | line, words */
    {
        in >> name;
        reads(true);
        const auto it = s_all.find(name);
        if (it == s_all.end())
            return *more = "there is no scene " + name, false;
        if (!it->second->tale.wrong.empty())
            return *more = name + ".txt, " + it->second->tale.wrong.front(), false;
        if (verb == "lines")
        {
            const auto all = [&](const auto &self, const std::vector<Line> &lines) -> void {
                for (const Line &l : lines)
                {
                    *more += "  " + std::to_string(l.number) + (l.does == Line::WHEN ? " when " : l.does == Line::IF ? " if " : " line ") + l.words + "\n";
                    self(self, l.inside);
                }
            };
            all(all, it->second->tale.lines);
            return true;
        }
        s_asked = name;
        if (verb == "play")
        {
            if (it->second->tale.chapter != g_gamMan.m_chapter || it->second->tale.room != g_gamMan.getWrdNo())
                return *more = name + " is played in " + std::to_string(it->second->tale.chapter) + ":" + std::to_string(it->second->tale.room), false;
            ends("another one is played");
            s_play = name;
        }
        return true;
    }
    if (verb == "told")                                         /* the line of time of the last one: its second, the test's second, the line of the file, what happened */
    {
        for (const Told &t : s_told)
        {
            char at[32];
            std::snprintf(at, sizeof(at), "  %.2f %.2f %d ", (double)t.step / (double)SECOND, t.clock, t.line);
            std::string words = t.words;
            std::replace(words.begin(), words.end(), '\n', '|');
            *more += at + words + "\n";
        }
        return true;
    }
    if (verb == "how")                                          /* what she would do now so that it begins, or goes on; "how 12": so that the "when" of line 12 comes true */
    {
        int line = 0;
        if (in >> line)
        {
            const auto w = std::find_if(s_when.begin(), s_when.end(), [&](const Waits &one) { return one.line->number == line; });
            if (s_now == nullptr || w == s_when.end())
                return *more = "nobody waits for that just now", false;
            *more = would(*s_now, w->line->asks, w->watch);
            return true;
        }
        *more = "  let go\n  wait 0.2\n";
        if (s_now == nullptr)
        {
            if (const auto it = s_all.find(s_asked); it != s_all.end() && it->second->ready)
                *more = would(*it->second, it->second->tale.when, it->second->watch);
        }
        else if (!s_tracks.empty() && !s_tracks[0].empty() && s_tracks[0].back().waits)
        {
            const Track &t = s_tracks[0].back();
            *more = would(*s_now, (*t.lines)[t.next].asks, t.watch);
        }
        return true;
    }
    if (verb == "mark")
    {
        std::string how;
        in >> name >> how;
        const auto it = std::find(s_marks.begin(), s_marks.end(), name);
        if (it == s_marks.end())
            return *more = "marks.txt has no " + name, false;
        has((int)(it - s_marks.begin()), how != "off");
        return true;
    }
    if (verb == "skip")
        return skips(), true;
    if (verb == "story")                                        /* as if the story wanted the room: "tale story on|off" */
    {
        in >> name;
        s_storyComes = name != "off";
        return true;
    }
    if (verb == "sayings")                                      /* every voice of the disc: its number and its name */
    {
        for (int i = 0; i < 100000; i++)
            if (GamSndEntry *e = nullptr; g_gamMan.m_sndMan.getStrSnd(i, &e) != 0)
                *more += "  " + std::to_string(i) + " " + std::string(e->m_name, strnlen(e->m_name, sizeof(e->m_name))) + "\n";
        return true;
    }
    *more = "tale list | wrong | read | ask NAME | play NAME | lines NAME | told | how [LINE] | skip | story on|off | mark NAME on|off | folder PATH";
    return false;
}

void facts(std::map<std::string, std::string> *f)
{
    const auto number = [&](const char *name, double v) {
        char out[32];
        std::snprintf(out, sizeof(out), "%.2f", v);
        (*f)[name] = out;
    };
    (*f)["tale"] = s_now != nullptr ? s_now->tale.name : "none";
    (*f)["tale.last"] = s_toldOf;
    (*f)["tale.ended"] = s_ended;
    (*f)["tale.waits"] = s_waitsFor.empty() ? "nothing" : s_waitsFor;
    (*f)["tale.said"] = s_told.empty() ? "nothing" : s_told.back().words;
    number("tale.seconds", (double)s_steps / (double)SECOND);
    number("tale.clock", askClock());
    (*f)["tale.stands"] = s_now != nullptr && s_stands ? "yes" : "no";
    (*f)["tale.hands"] = s_hands > 0 ? "taken" : "free";
    number("tale.light", (double)s_light);
    (*f)["tale.left"] = leftOver();
    (*f)["tale.touched"] = std::to_string(s_touched);
    (*f)["tale.knock"] = s_canKnock ? "yes" : "no";
    std::string marks_, wrong, people, things_;
    for (std::size_t i = 0; i < s_marks.size(); i++)
        if (has((int)i))
            marks_ += (marks_.empty() ? "" : ", ") + s_marks[i];
    for (const auto &[name, s] : s_all)
    {
        for (const std::string &w : s->tale.wrong)
            wrong += (wrong.empty() ? "" : "; ") + name + ".txt, " + w;
        for (std::size_t i = 0; s.get() == s_now && i < s->people.size(); i++)
            if (s->people[i]->shown)
                people += (people.empty() ? "" : ", ") + s->tale.people[i].first;
        for (std::size_t i = 0; s.get() == s_now && i < s->props.size(); i++)
            if (s->props[i].shown)
                things_ += (things_.empty() ? "" : ", ") + s->tale.things[i].first;
        if (s.get() != s_now && s->tale.once && has(s->tale.mark) && s->tale.chapter == g_gamMan.m_chapter && s->tale.room == g_gamMan.getWrdNo())
            for (const Left &l : s->tale.left)
                things_ += (things_.empty() ? "" : ", ") + s->tale.things[(std::size_t)l.thing].first + " left";
    }
    std::string refused;
    for (const auto &[name, s] : s_all)
        refused += s->refused.empty() ? "" : name + ": " + s->refused + ". ";
    (*f)["tale.refused"] = refused.empty() ? "nothing" : refused;
    (*f)["tale.marks"] = marks_.empty() ? "none" : marks_;
    (*f)["tale.wrong"] = wrong.empty() ? "nothing" : wrong;
    (*f)["tale.people"] = people.empty() ? "nobody" : people;
    (*f)["tale.things"] = things_.empty() ? "none" : things_;
    (*f)["tale.pace"] = std::to_string(s_pace);
}
} // namespace ror15::tale
