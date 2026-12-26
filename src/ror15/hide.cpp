/* Hide and seek in chapter 1 (hide.h).
 *
 * The rooms. Hallway 194, Sick Bay 195, Sickroom 196 and Balcony 197 stand on the disc with furniture, lights and floor, but nobody gets there in this chapter:
 * the hallway's doors to the gallery and to the stairs are locked, and the others lead to room -1, as in the wing behind the backyard (yard.cpp). Chapters 5
 * and 7 have the same doors with both rooms. The door to the stairs stays locked: it leads past a place where the story goes on.
 *
 * The story. It sends the boy through the hall until step 1014, and after 1018 she can't come back up. In between nothing in here touches it.
 *
 * The child is somewhere all the time, also in a room she isn't in: then it is only a place and a time, and doors tell of it. In the room with her it has a body.
 *
 *   CALM       from stop to stop, a while at each
 *   CURIOUS    it heard or half saw something: it stands, turns there, goes to look, looks round, goes on
 *   HUNTING    it has seen her: a start, then it runs after her, through doors too
 *   SEARCHING  it lost her: to where it last knew her, then to the places near there, then it gives up
 *   FOUND      it has reached her: it stands and looks at her, then lets go and leaves her alone for a while
 *
 * What is open is kept in the flags of the game, as in yard.cpp: 6656 to 6687 are ours. */
#include "ror15/hide.h"

#include "ror15/ajar.h"
#include "ror15/child.h"
#include "ror15/cuts.h"
#include "ror15/dens.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/kept.h"
#include "ror15/lost.h"
#include "ror15/fights.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/ways.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "game/gamsnd.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"
#include "sequence/sequence.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>
#include <vector>

namespace ror15::hide
{
using ajar::flag, ajar::FLAGS, ajar::OPEN, ajar::STAMP;
namespace
{
constexpr float PI = 3.14159265f, SECOND = 30.0f;
constexpr int   CHAPTER = 1;
constexpr int   LOCKED = 1, STEP = 0x27;
constexpr int   HALL = 171, HALLWAY = 194;
const bool      s_log = std::getenv("ROR15_LOG") != nullptr;

/* A door between two of its rooms: where it is in each, and the place right before it. */
struct Passage
{
    int   door, rooms[2];
    float at[2][2], in[2][2];
};
constexpr Passage PASSAGES[] = {
    { 3037, { 194, 195 }, { { -400, 500 }, { -400, 500 } }, { { -285, 500 }, { -478, 500 } } },
    { 3038, { 194, 196 }, { { -400, 300 }, { -400, 300 } }, { { -285, 300 }, { -478, 300 } } },
    { 3110, { 195, 196 }, { { -800, 350 }, { -800, 400 } }, { { -800, 425 }, { -800, 325 } } },
    { 3040, { 194, 197 }, { { -200, -400 }, { -400, 0 } }, { { -310, -400 }, { -325, 0 } } },
};
struct Shut { int door, rooms[2], before[2]; bool ours; };      /* ours: open only when the door to the gallery is */
constexpr Shut DOORS[] = {
    { 3009, { 171, 194 }, { 171, 194 }, true },
    { 3037, { 194, 195 }, { 194, -1 }, false },
    { 3038, { 194, 196 }, { 194, -1 }, false },
    { 3110, { 195, 196 }, { -1, -1 }, false },
    { 3040, { 194, 197 }, { 194, -1 }, false },
};
constexpr int ROOMS[] = { 194, 195, 196, 197 };

/* ---- the file ---- */
struct Stop
{
    int   room = 0;
    float x = 0, z = 0, toX = 0, toZ = 0, waits = 2.0f;
    bool  looks = false;                                        /* it looks round there */
};
struct Place { int room = 0; float x = 0, z = 0; };
struct All : ajar::Numbers                                      /* and those of the door she gets in by */
{
    std::string        child = "nic";
    int                from = 1014, until = 1018;
    std::vector<Stop>  stops;
    std::vector<Place> searches;
    float walk = 1.0f, run = 1.0f, turn = 1.0f;                 /* times the pace of its moves */
    float unseen_walk = 75.0f, unseen_run = 210.0f;             /* cm a second in a room she isn't in */
    float sees = 800.0f, front = 60.0f, corner = 100.0f;        /* cm; degrees to each side: well, and only what moves near */
    float hears = 1.0f, wall = 1.6f;                            /* times what carries; and so much further off it is behind a wall */
    float curious = 0.35f, goes = 0.5f;                         /* how sure it is: it turns; it comes */
    float forgets = 0.12f;                                      /* a second */
    float stares = 1.0f, loses = 3.5f, tires = 25.0f, searches_for = 14.0f;       /* seconds */
    float reaches = 95.0f, looks_at_her = 3.0f, lets_go = 12.0f;
    float step_loud = 34.0f, step_far = 1500.0f, step_high = 1.18f, door_loud = 46.0f, muffled = 0.4f;     /* 0 to 127; cm; times the pitch of hers; next door */
    float guard[4] = { -285.0f, 262.0f, -300.0f, -480.0f }, guard_stays = 6.0f, guard_away = 8.0f;           /* where it stands before the door behind which she is kept, where it goes from there, and seconds */
    float door = 0.7f, far = 200.0f;                            /* seconds until a door is open; cm: never nearer to her than that when she comes in */
} s_all;
const struct { const char *name; float All::*what; } NUMBERS[] = {
    { "peeks_after", &All::peeks_after }, { "peek_x", &All::peek_x }, { "peek_z", &All::peek_z }, { "peek_turn", &All::peek_turn }, { "stays", &All::stays }, { "notices_from", &All::notices_from },
    { "notices_in", &All::notices_in }, { "notices_after", &All::notices_after }, { "comes_near", &All::comes_near }, { "clears", &All::clears }, { "knocks_after", &All::knocks_after }, { "knocks_near", &All::knocks_near }, { "knock_apart", &All::knock_apart },
    { "knock_again", &All::knock_again }, { "knock_rarer", &All::knock_rarer }, { "knock_loud", &All::knock_loud }, { "knock_far", &All::knock_far }, { "at_door", &All::at_door }, { "answers", &All::answers },
    { "walk", &All::walk }, { "run", &All::run }, { "turn", &All::turn }, { "unseen_walk", &All::unseen_walk }, { "unseen_run", &All::unseen_run },
    { "sees", &All::sees }, { "front", &All::front }, { "corner", &All::corner }, { "hears", &All::hears }, { "wall", &All::wall },
    { "curious", &All::curious }, { "goes", &All::goes }, { "forgets", &All::forgets }, { "stares", &All::stares }, { "loses", &All::loses },
    { "tires", &All::tires }, { "searches_for", &All::searches_for }, { "reaches", &All::reaches }, { "looks_at_her", &All::looks_at_her },
    { "lets_go", &All::lets_go }, { "door", &All::door }, { "far", &All::far }, { "step_loud", &All::step_loud }, { "step_far", &All::step_far },
    { "step_high", &All::step_high }, { "door_loud", &All::door_loud }, { "muffled", &All::muffled },
};
std::string                     s_wrong;                        /* what couldn't be read in the file */
std::filesystem::file_time_type s_time;
Uint64                          s_looked;
bool                            s_read;

/* ---- the child ---- */
enum Moods { CALM, CURIOUS, HUNTING, SEARCHING, FOUND };
const char *const NAMES[] = { "calm", "curious", "hunting", "searching", "found" };
enum Phase { WALKS, ATDOOR, OPENING, THROUGH, INTO };
struct Leaf { unsigned oid = 0; int shuts = 0; };               /* a door it has opened: it falls shut in so many steps */
struct Ear                                                      /* what one hears of it (sounds): counted since its last foot fell; the door that opens now, and in so many steps falls to */
{
    int   treads = 0, room = -1, shuts = 0;
    float walked = 0.0f, x = 0.0f, z = 0.0f;
    bool  opens = false;
    int   steps = 0, doors = 0;                                 /* for tests: how many she could hear by now */
};
struct Mind
{
    bool    on = false;                                         /* there is one */
    Place   is;                                                 /* where it is now */
    float   heading = 0.0f;
    Moods   mood = CALM;
    float   alert = 0.0f, heard = 0.0f;
    bool    seen = false;
    Place   spot;                                               /* where it last knew her */
    int     steps = 0, part = 0, wait = 0, unsensed = 0, calm = 0;       /* in this mood; what of it, and how long already; without a sign of her; it leaves her alone for so long */
    std::size_t stop = 0;
    std::vector<Place> looksAt;
    bool    goes = false, runs = false;                         /* a way it is on, and how far it is with it */
    Place   to;
    Phase   phase = WALKS;
    const Passage *by = nullptr;
    int     doorWait = 0;
};
struct Kid : Mind
{
    child::Body body;
    Place       wayTo;                                          /* what its body is on the way to */
    bool        wayRuns = false;
    Leaf        leaf;
    Ear         ear;
    bool        knows = false;                                  /* it has seen her go behind there, or has found her */
    int         den = -1;                                       /* where she hides, as of the last step */
    int         since = 0, times = 0, met = 0;                  /* so many steps in this room with her; how often it has reached her, and seen her */
    void        anew() { static_cast<Mind &>(*this) = {}; }
};
Kid         s_kids[1];
Kid        *k = s_kids;                                         /* the one whose turn it is */

int         s_room = -1, s_last = -1;                           /* where she is; the last step */
bool        s_fresh, s_saved, s_still, s_blind;                 /* for tests: it stands where it is and only looks at her; it notices nothing */
unsigned    s_before;                                           /* our flags when she died */
double      s_cost;                                             /* ms a step, smoothed */

bool playing() { return g_gamMan.m_chapter == CHAPTER && g_gamMan.m_pcPtr != nullptr; }
bool on() { return feel().hide_and_seek != 0.0f && feel().own_rooms != 0.0f; }
bool among(int room) { return std::find(std::begin(ROOMS), std::end(ROOMS), room) != std::end(ROOMS); }


/* ---- the file ---- */
std::string file()
{
    const char *project = std::getenv("ROR15_PROJECT");
    return std::string(project != nullptr ? project : ".") + "/mods/ror15/hide.txt";
}

void reads()
{
    const Uint64 now = SDL_GetTicks();
    if (s_read && now < s_looked + 1000)
        return;
    s_looked = now;
    std::error_code ec;
    const auto      time = std::filesystem::last_write_time(file(), ec);
    if (s_read && (ec || time == s_time))
        return;
    s_read = true;
    s_time = time;
    s_all = {};
    dens::clears();
    kept::clears();
    s_wrong.clear();
    std::ifstream in(file());
    int           number = 0;
    for (std::string line; std::getline(in, line);)
    {
        number++;
        std::istringstream words(line.substr(0, line.find('#')));
        std::string        kind, more;
        if (!(words >> kind))
            continue;
        bool good = true;
        if (kind == "child")
            good = (bool)(words >> s_all.child);
        else if (kind == "steps")
            good = (bool)(words >> s_all.from >> s_all.until);
        else if (kind == "stop")
        {
            Stop s;
            good = (bool)(words >> s.room >> s.x >> s.z >> s.toX >> s.toZ >> s.waits) && among(s.room);
            while (good && words >> more)
                good = more == "looks" && (s.looks = true);
            if (good)
                s_all.stops.push_back(s);
        }
        else if (kind == "wakes" || kind == "wakes_seen" || kind == "kept_for")
            good = kept::reads(kind, words);
        else if (kind == "guard")
            good = (bool)(words >> s_all.guard[0] >> s_all.guard[1] >> s_all.guard[2] >> s_all.guard[3] >> s_all.guard_stays >> s_all.guard_away);
        else if (kind == "den")
            good = dens::reads(words);
        else if (kind == "search")
        {
            Place p;
            good = (bool)(words >> p.room >> p.x >> p.z) && among(p.room);
            if (good)
                s_all.searches.push_back(p);
        }
        else
        {
            const auto n = std::find_if(std::begin(NUMBERS), std::end(NUMBERS), [&](const auto &one) { return kind == one.name; });
            good = n != std::end(NUMBERS) && words >> s_all.*(n->what);
        }
        if (!good)
        {
            s_wrong += (s_wrong.empty() ? "" : ", ") + std::to_string(number);
            std::fprintf(stderr, "ror15hide hide.txt, line %d isn't understood: %s\n", number, line.c_str());
        }
    }
    if (s_all.stops.empty())
        s_wrong += s_wrong.empty() ? "it has no stop" : ", it has no stop";
    k->body.pace(s_all.walk, s_all.run, s_all.turn);
}

/* ---- the doors ---- */
GamObjRec *entry(int door)
{
    for (int i = 0; i < g_gamMan.m_objTable->m_num; i++)
        if (g_gamMan.m_objRec[i].m_oid == (u_int)door)
            return &g_gamMan.m_objRec[i];
    return nullptr;
}

/* The game is on: the switch, a door that was opened, and the moments of the story in which nobody else is up there. */
bool open()
{
    const int now = g_sequence.m_global[STEP];
    return on() && flag(OPEN) && now >= s_all.from && now < s_all.until;
}

/* In every step: a save brings its own table, and the chapter's script writes it too. With her in there the way out stays open, whatever is switched off. */
void doors()
{
    const bool now = on(), inside = among(g_gamMan.getWrdNo());
    if (!now && !inside && !flag(STAMP))
        return;                                                 /* never switched on: nothing was changed */
    if (now)
        flag(STAMP, true);
    for (const Shut &d : DOORS)
        if (GamObjRec *rec = entry(d.door); rec != nullptr)
        {
            const bool ours = now || inside, free = (d.ours ? open() || inside : ours) && !kept::shuts(d.door);
            rec->m_flags = free ? rec->m_flags & ~(u_int)LOCKED : rec->m_flags | (u_int)LOCKED;
            rec->m_28 = ours ? d.rooms[0] : d.before[0], rec->m_2c = ours ? d.rooms[1] : d.before[1];
        }
}

DogActor *leafActor(unsigned oid)
{
    FCHRstat *stat = oid != 0 ? g_gamMan.getFchr(oid) : nullptr;
    return stat != nullptr && stat->m_actor >= 0 ? &g_magSystem.m_scene.m_actors[stat->m_actor] : nullptr;
}

constexpr int FALLS = 14;

/* The leaf of this passage in the room she is in. Every door of the disc has moves for it: opened wide, held so, and falling shut. */
constexpr int WIDE_IN = 9, WIDE_WAIT = 10, WIDE_OUT = 11;

void opens(const Passage &p, int side)
{
    unsigned oid = 0;
    if (nearestDoor(p.at[side][0], p.at[side][1], &oid) > 60.0f)
        return;
    DogActor *leaf = leafActor(oid);
    if (leaf == nullptr || leaf->getMotionName(WIDE_WAIT) == nullptr)
        return;
    const float takes = std::max(s_all.door * (k->runs ? 0.6f : 1.0f), 0.1f) * SECOND;
    leaf->changeMotion(leaf->getMotionLength(WIDE_IN) / takes, WIDE_IN, 2, WIDE_WAIT, 0);
    k->leaf = { oid, 0 };
    k->ear.opens = true;
}

/* It is through: the leaf falls shut behind it, in so many steps. */
void shuts(int steps)
{
    if (k->leaf.oid != 0)
        k->leaf.shuts = steps;
}

void falls()
{
    if (k->leaf.shuts <= 0 || --k->leaf.shuts > 0)
        return;
    if (DogActor *leaf = leafActor(k->leaf.oid); leaf != nullptr && leaf->getMotionName(WIDE_OUT) != nullptr)
        leaf->changeMotion(1.6f / 60.0f, WIDE_OUT, 2, 0, 0);
    k->ear.shuts = FALLS;
    k->leaf = {};
}

/* The door of the room in which she is kept, for her to see: ajar, wide open, or shut again. */
void leafOfKept()
{
    static int s_was;
    int        door = 0;
    const int  now = g_gamMan.getWrdNo() == kept::ROOM ? kept::leaf(&door) : 0;
    if (now == s_was || g_magSystem.m_scene.m_pc.m_actor == nullptr || (g_gamMan.m_flags2 & 3) != 0)
        return;
    const int before = std::exchange(s_was, now);
    unsigned  oid = 0;
    for (const Passage &p : PASSAGES)
        if (p.door == kept::HALL_DOOR && g_gamMan.getWrdNo() == kept::ROOM && nearestDoor(p.at[1][0], p.at[1][1], &oid) < 60.0f)
            if (DogActor *leaf = leafActor(oid); leaf != nullptr && leaf->getMotionName(WIDE_OUT) != nullptr)
            {
                constexpr int AJAR_IN = 6;
                const int     in = now == 2 || (now == 0 && before == 2) ? WIDE_IN : AJAR_IN;
                const int     move = now != 0 ? in : in + 2;
                leaf->changeMotion(now == 2 ? 100.0f : leaf->getMotionLength(move) / (1.1f * SECOND), move, 2, now != 0 ? in + 1 : 0, 0);
                if (now != 2 && s_room == kept::ROOM)
                    ears::plays(now != 0 ? "wo_open_door_o" : "wo_wood_door_close", std::array<float, 3>{ p.at[1][0], g_magSystem.m_scene.m_pc.m_actor->m_trans[1] - 100.0f, p.at[1][1] }.data(), {});
            }
}

/* ---- its way ---- */
const float *her() { return g_magSystem.m_scene.m_pc.m_actor->m_trans; }
float flat(float ax, float az, float bx, float bz) { return std::hypot(ax - bx, az - bz); }
bool  here() { return k->is.room == s_room && k->body.there(); }

/* The door it takes from one room to get to another, at most two on. */
const Passage *next(int from, int to, int *side)
{
    const auto leads = [](const Passage &p, int a) { return p.rooms[0] == a ? p.rooms[1] : p.rooms[1] == a ? p.rooms[0] : -1; };
    for (const Passage &p : PASSAGES)
        if (leads(p, from) == to)
            return *side = p.rooms[1] == from, &p;
    for (const Passage &p : PASSAGES)
        for (const Passage &q : PASSAGES)
            if (const int between = leads(p, from); between >= 0 && leads(q, between) == to)
                return *side = p.rooms[1] == from, &p;
    return nullptr;
}

void place(float x, float z)
{
    k->is.x = x, k->is.z = z;
}

/* Behind that door, seen from this side of it. */
Place behind(const Passage &p, int side)
{
    const float dx = p.at[side][0] - p.in[side][0], dz = p.at[side][1] - p.in[side][1], far = std::hypot(dx, dz);
    return { p.rooms[side], p.at[side][0] + dx / far * 75.0f, p.at[side][1] + dz / far * 75.0f };
}

/* On foot to a place of the room it is in; true: it is there. */
bool walks(float x, float z, bool run)
{
    if (!here())
    {
        const float left = flat(k->is.x, k->is.z, x, z), by = (run ? s_all.unseen_run : s_all.unseen_walk) / SECOND;
        if (left <= by)
            return place(x, z), true;
        place(k->is.x + (x - k->is.x) * by / left, k->is.z + (z - k->is.z) * by / left);
        k->heading = std::atan2(x - k->is.x, z - k->is.z);
        return false;
    }
    const float *me = k->body.at(), left = flat(me[0], me[2], x, z);
    const bool   going = k->body.does() == child::WALKS || k->body.does() == child::RUNS;
    if (left < 24.0f && !going)
        return true;
    if (!going || k->wayRuns != run || flat(k->wayTo.x, k->wayTo.z, x, z) > 25.0f)
    {
        const float to[3] = { x, me[1], z };
        auto        way = ways::over(me, to);
        if (way.empty())
            return k->body.stands(), true;                       /* nowhere to go: it stays */
        k->body.way(std::move(way), run);
        k->wayTo = { s_room, x, z };
        k->wayRuns = run;
    }
    return false;
}

void goesTo(const Place &to, bool run)
{
    k->to = to;
    k->runs = run;
    k->goes = true;
    if (k->phase == ATDOOR)
        k->phase = WALKS;
}

bool atDoors() { return k->phase != WALKS; }                 /* half through: that is finished first */

void halts()
{
    if (atDoors())
        return;
    k->goes = false;
    if (here() && (k->body.does() == child::WALKS || k->body.does() == child::RUNS))
        k->body.stands();
}

/* One step on its way; true: it is there, or has none. */
bool travels()
{
    if (!k->goes)
        return true;
    const Passage *by = k->by;
    int            side = by != nullptr && by->rooms[1] == k->is.room;
    switch (k->phase)
    {
    case WALKS:
        if (k->is.room == k->to.room)
        {
            if (!walks(k->to.x, k->to.z, k->runs))
                return false;
            k->goes = false;
            return true;
        }
        k->by = by = next(k->is.room, k->to.room, &side);
        if (by == nullptr)
            return k->goes = false, true;
        if (!walks(by->in[side][0], by->in[side][1], k->runs))
            return false;
        k->phase = ATDOOR;
        if (here())
            k->body.turns(std::atan2(by->at[side][0] - by->in[side][0], by->at[side][1] - by->in[side][1]));
        return false;
    case ATDOOR:
        if (here() && !k->body.done())
            return false;
        k->phase = OPENING;
        k->doorWait = (int)(s_all.door * SECOND * (k->runs ? 0.6f : 1.0f));
        if (k->is.room == s_room)
            opens(*by, side);
        else if (by->rooms[1 - side] == s_room)
            opens(*by, 1 - side);
        return false;
    case OPENING:
        if (--k->doorWait > 0)
            return false;
        k->phase = THROUGH;
        k->doorWait = 12;
        if (here())
            k->body.way({ { behind(*by, side).x, k->body.at()[1], behind(*by, side).z } }, k->runs);
        return false;
    case THROUGH:
        if (here() ? !k->body.done() : --k->doorWait > 0)
            return false;
        k->body.hides(true);
        if (k->is.room == s_room)
            shuts(6);
        side = 1 - side;
        k->is = behind(*by, side);
        k->heading = std::atan2(by->in[side][0] - by->at[side][0], by->in[side][1] - by->at[side][1]);
        if (k->is.room == s_room && k->body.there())
        {
            const float at[3] = { k->is.x, her()[1], k->is.z };
            k->body.stand(at, k->heading);
            k->body.hides(false);
            k->body.way({ { by->in[side][0], at[1], by->in[side][1] } }, k->runs);
        }
        k->phase = INTO;
        return false;
    case INTO:
        if (here() ? !k->body.done() : !walks(by->in[side][0], by->in[side][1], k->runs))
            return false;
        shuts(4);
        k->phase = WALKS;
        return false;
    }
    return false;
}

/* ---- its mind ---- */
void turnTo(Moods mood)
{
    if (s_log)
        std::fprintf(stderr, "ror15hide %d %s > %s alert %.2f in %d at %.0f %.0f\n", gameStep(), NAMES[k->mood], NAMES[mood], (double)k->alert, k->is.room, (double)k->is.x, (double)k->is.z);
    k->mood = mood;
    k->steps = k->part = k->wait = 0;
    halts();
}

void senses()
{
    k->seen = false;
    k->heard = 0.0f;
    if (s_blind)                                                /* it notices nothing, and that for longer and longer */
        k->unsensed++;
    if (s_blind || (k->calm > 0 && --k->calm > 0) || ++k->since < 12)         /* set down behind a door she seems to run */
        return;
    const float *she = her();
    float        noise[4] = {};
    bool         hers = false;
    if (here())
    {
        const float *me = k->body.at(), dist = flat(me[0], me[2], she[0], she[2]);
        const float  angle = std::fabs(std::remainder(std::atan2(she[0] - me[0], she[2] - me[2]) - k->body.heading(), 2.0f * PI)) * 180.0f / PI;
        const float  close = std::clamp(1.0f - dist / s_all.sees, 0.0f, 1.0f);
        float        rate = angle < s_all.front ? 0.4f + 2.6f * close * close : angle < s_all.corner && dist < s_all.sees * 0.4f ? 0.5f : 0.0f;
        if (k->mood == HUNTING && dist < 250.0f)
            rate = std::max(rate, 1.0f);
        if (dens::hidden() >= 0 && !k->knows)                   /* she is down behind something, and it doesn't know */
            rate = 0.0f;
        else if (dens::hidden() >= 0)
            rate = 3.0f;
        k->seen = dist < s_all.sees && rate > 0.0f && (k->knows || !wallBetween(me, she));
        if (k->seen)
            k->alert += rate / SECOND * (k->mood == SEARCHING ? 2.0f : 1.0f);
        if (dist < 60.0f && rate > 0.0f && !wallBetween(me, she))
            k->alert = 1.0f, k->seen = true;              /* she walked into it */
        k->heard = loudest(me, noise, &hers, s_all.hears, s_all.wall);
    }
    else                                                        /* next door: as loud as it is at the door between, and the way from there to it */
        for (const Passage &p : PASSAGES)
            if ((p.rooms[0] == s_room && p.rooms[1] == k->is.room) || (p.rooms[1] == s_room && p.rooms[0] == k->is.room))
            {
                const int   side = p.rooms[1] == s_room;
                const float door[4] = { p.at[side][0] * 0.7f + p.in[side][0] * 0.3f, she[1], p.at[side][1] * 0.7f + p.in[side][1] * 0.3f, 1.0f }, far = flat(k->is.x, k->is.z, p.at[1 - side][0], p.at[1 - side][1]);
                float       at[4] = {};
                bool        mine = false;
                const float loud = loudest(door, at, &mine, s_all.hears, s_all.wall) * 0.75f - far / 900.0f;
                if (loud > k->heard)
                    k->heard = loud, hers = mine, std::copy_n(at, 3, noise);
            }
    if (k->seen)
        k->spot = { s_room, she[0], she[2] };
    else if (k->heard > 0.0f)
        k->spot = { s_room, noise[0], noise[2] };
    if (k->heard > 0.0f)
        k->alert = std::max(k->alert, std::min(0.9f, s_all.curious + 0.05f + 0.55f * k->heard));
    if (!k->seen && k->heard > 0.0f && !hers && k->mood != HUNTING)
        k->alert = std::max(k->alert, std::min(0.9f, s_all.goes + 0.05f));      /* something that clinks over there: that it wants to see */
    k->alert = std::min(k->alert, 1.0f);
    k->unsensed = k->seen || k->heard > 0.0f ? 0 : k->unsensed + 1;
}

void turnsTo(float x, float z)
{
    if (here())
        k->body.turns(std::atan2(x - k->body.at()[0], z - k->body.at()[2]));
}

bool ready() { return !here() || k->body.done(); }

void calm()
{
    if (s_all.stops.empty())
        return;
    const Stop &stop = s_all.stops[k->stop % s_all.stops.size()];
    switch (k->part)
    {
    case 0:
        goesTo({ stop.room, stop.x, stop.z }, false);
        k->part = 1;
        break;
    case 1:
        if (!travels())
            break;
        turnsTo(stop.toX, stop.toZ);
        k->wait = 0;
        k->part = 2;
        break;
    case 2:
        if (!ready())
            break;
        if (++k->wait == 20 && stop.looks && here())
            k->body.plays(child::LOOKS);
        if ((float)k->wait < stop.waits * SECOND)
            break;
        k->stop = (k->stop + 1) % s_all.stops.size();
        k->part = 0;
        break;
    }
    if (k->unsensed > 0)
        k->alert = std::max(0.0f, k->alert - s_all.forgets / SECOND);
}

/* It stands, turns there, stares; surer of it, it goes there and looks round. true: it was nothing. */
bool curious()
{
    switch (k->part)
    {
    case 0:
        if (!travels() && atDoors())
            break;
        halts();
        if (k->spot.room == k->is.room)
            turnsTo(k->spot.x, k->spot.z);
        k->wait = 0;
        k->part = 1;
        break;
    case 1:
        if (!ready() || (float)++k->wait < s_all.stares * SECOND)
            break;
        if (k->alert < s_all.goes)
        {
            k->part = 4;
            break;
        }
        k->part = 2;
        [[fallthrough]];
    case 2:
        goesTo(k->spot, false);
        k->part = 3;
        break;
    case 3:
        if (k->unsensed == 0 && k->steps % 10 == 0)       /* a new sign: there instead */
            goesTo(k->spot, false);
        if (!travels())
            break;
        if (const float there[3] = { k->is.x, 0.0f, k->is.z }; lost::pockets(k->is.room, there, 110.0f))      /* what she threw is its now */
            k->alert = 0.0f;
        if (here())
            k->body.plays(child::LOOKS);
        k->wait = 0;
        k->part = 4;
        break;
    case 4:
        if (k->unsensed > 0)
            k->alert = std::max(0.0f, k->alert - 2.0f * s_all.forgets / SECOND);
        if (!ready() || ++k->wait < 30)
            break;
        if (k->unsensed == 0 && k->alert >= s_all.goes)
        {
            k->part = 2;
            break;
        }
        return k->unsensed > 15;
    }
    return false;
}

/* true: it is where it last saw her, and she isn't. */
bool hunts()
{
    switch (k->part)
    {
    case 0:                                                     /* a start: she has a moment */
        if (!travels() && atDoors())
            return false;
        halts();
        turnsTo(k->spot.x, k->spot.z);
        k->part = 1;
        return false;
    case 1:
        if (!ready())
            return false;
        if (here())
            k->body.plays(child::STARTLED);
        k->part = 2;
        return false;
    case 2:
        if (!ready())
            return false;
        k->part = 3;
        [[fallthrough]];
    default:
        break;
    }
    if (k->steps % 5 == 0 || !k->goes)
        goesTo(among(k->spot.room) ? k->spot : Place{ HALLWAY, -250.0f, 520.0f }, true);
    return travels() && k->unsensed > 8;
}

/* To where it last knew her, then to the places near there. true: it gives up. */
bool searches()
{
    if (k->part == 0)
    {
        if (!travels() && atDoors())
            return false;
        k->looksAt.clear();
        const Place from = among(k->spot.room) ? k->spot : Place{ HALLWAY, -250.0f, 520.0f };
        k->looksAt.push_back(from);
        for (std::size_t i = 0; i < dens::all().size(); i++)    /* where she has sat before: there it looks first */
            if (const dens::Den &d = dens::all()[i]; d.room == from.room && dens::used((int)i))
                k->looksAt.push_back({ d.room, d.at[0], d.at[1] });
        const std::size_t first = k->looksAt.size();
        for (const Place &p : s_all.searches)
            if (p.room == from.room)
                k->looksAt.push_back(p);
        std::sort(k->looksAt.begin() + (std::ptrdiff_t)first, k->looksAt.end(), [&](const Place &a, const Place &b) { return flat(a.x, a.z, from.x, from.z) < flat(b.x, b.z, from.x, from.z); });
        k->part = 1;
    }
    if (k->unsensed == 0 && k->steps % 10 == 0 && flat(k->spot.x, k->spot.z, k->looksAt.front().x, k->looksAt.front().z) > 150.0f)
        return k->part = 0, false;                           /* a new sign from another place */
    if (k->part == 1)
    {
        if (k->looksAt.empty() || (float)k->steps > s_all.searches_for * SECOND)
            return ready();
        goesTo(k->looksAt.front(), k->steps < 45);
        k->part = 2;
    }
    if (k->part == 2 && travels())
    {
        if (const int den = dens::hidden(); den >= 0 && dens::used(den) && here() && flat(k->is.x, k->is.z, her()[0], her()[2]) < 140.0f)
        {
            k->knows = true;                                    /* and there she is again */
            k->times++;
            turnTo(FOUND);
            return false;
        }
        if (here())
            k->body.plays(child::LOOKS);
        k->wait = 0;
        k->part = 3;
    }
    else if (k->part == 3 && ready() && ++k->wait > 12)
    {
        if (!among(s_room))                                     /* she is out in the hall. It doesn't go there: one look at the shut door */
            return true;
        if (k->looksAt.size() > 1)
            k->looksAt.erase(k->looksAt.begin());
        else
            return true;
        k->part = 1;
    }
    return false;
}

/* It has reached her. For now it only stands there and looks at her, then turns away and lets her go: no life, nothing lost.
 * Here "caught" goes on later: being locked in (design/chapter-one.md). */
bool found()
{
    switch (k->part)
    {
    case 0:
        halts();
        turnsTo(her()[0], her()[2]);
        k->part = 1;
        break;
    case 1:
        if (!ready() || (float)++k->wait < s_all.looks_at_her * SECOND)
            break;
        return true;
    }
    return false;
}

/* The next of its stops that is furthest from her: it doesn't walk on at her side. */
void onwards()
{
    float best = -1.0f;
    for (std::size_t i = 0; i < s_all.stops.size(); i++)
    {
        const Stop &s = s_all.stops[i];
        const float far = s.room != s_room ? 500.0f : flat(s.x, s.z, her()[0], her()[2]);
        if (far > best)
            best = far, k->stop = i;
    }
}

/* She is kept in the Sickroom, for the first time. It stands before the door, and every now and then it walks off to the end of the hallway and looks at the wall there. On purpose? */
void guards()
{
    k->steps++;
    const Place there = { HALLWAY, s_all.guard[0], s_all.guard[1] }, off = { HALLWAY, s_all.guard[2], s_all.guard[3] };
    const float gone = k->is.room == HALLWAY ? flat(k->is.x, k->is.z, there.x, there.z) : 0.0f;
    switch (k->part)
    {
    case 0:
        goesTo(there, false);
        k->part = 1;
        break;
    case 1:
        if (gone < 250.0f)
            kept::away(false);
        if (!travels())
            break;
        turnsTo(-400.0f, 300.0f);
        k->part = 2, k->wait = 0;
        break;
    case 2:
        if (++k->wait < s_all.guard_stays * SECOND)
            break;
        goesTo(off, false);
        k->part = 3;
        break;
    case 3:
        if (gone > 330.0f)
            kept::away(true);
        if (!travels())
            break;
        turnsTo(off.x, off.z - 400.0f);
        k->part = 4, k->wait = 0;
        break;
    case 4:
        if (++k->wait > s_all.guard_away * SECOND)
            k->part = 0;
        break;
    }
}

void thinks()
{
    if (kept::way() == 1)
        return guards();
    if (kept::way() != 0)                                       /* nobody comes */
        return;
    k->steps++;
    if (const int den = dens::hidden(); den != k->den)
    {
        k->knows = den >= 0 && (k->seen || (k->mood == HUNTING && k->unsensed < SECOND)) && k->is.room == s_room;
        k->den = den;
        if (k->knows)
            k->spot = { s_room, her()[0], her()[2] };
    }
    if (k->mood == FOUND)
        dens::rises();
    senses();
    if (k->mood != HUNTING && k->mood != FOUND && k->alert >= 1.0f && k->seen)
    {
        k->met++;
        turnTo(HUNTING);
    }
    switch (k->mood)
    {
    case CALM:
        if (k->alert >= s_all.curious)
            turnTo(CURIOUS);
        else
            calm();
        break;
    case CURIOUS:
        if (curious())
        {
            k->alert = std::min(k->alert, s_all.curious - 0.1f);
            turnTo(CALM);
        }
        break;
    case HUNTING:
        if (here() && !atDoors() && k->part >= 3 && flat(k->is.x, k->is.z, her()[0], her()[2]) < s_all.reaches * (k->knows ? 1.35f : 1.0f)
            && (k->knows || (dens::hidden() < 0 && !wallBetween(k->body.at(), her()))))
        {
            k->times++;
            turnTo(FOUND);
        }
        else if ((float)k->unsensed > s_all.loses * SECOND || (float)k->steps > s_all.tires * SECOND || hunts())
        {
            k->alert = 0.7f;
            turnTo(SEARCHING);
        }
        break;
    case SEARCHING:
        if (searches())
        {
            k->alert = 0.0f;
            dens::works();
            onwards();
            turnTo(CALM);
        }
        break;
    case FOUND:
        if (found())
        {
            k->alert = 0.0f;
            k->calm = (int)(s_all.lets_go * SECOND);
            onwards();
            turnTo(CALM);
            kept::begins();
        }
        break;
    }
}

/* What it thinks shows in its eyes: half sure already, its head goes round before it stops; when it has let her go it still looks back at her. */
void eyes()
{
    if (!here())
        return;
    float      at[4] = {};
    const bool lingers = k->mood == CALM && k->calm > (int)((s_all.lets_go - 2.5f) * SECOND);
    if (s_still || k->seen || k->mood == FOUND || lingers)
        emyGetNodePos(g_magSystem.m_scene.m_pc_no, "Bip01 Head", at);
    else if (k->mood == CURIOUS && k->spot.room == k->is.room)
        at[0] = k->spot.x, at[1] = her()[1] - 110.0f, at[2] = k->spot.z;
    else
        return k->body.looksAt(nullptr);
    k->body.looksAt(s_still || k->mood != CALM || lingers || k->alert > 0.12f ? at : nullptr);
}

/* ---- she comes and goes ---- */
void begins()
{
    k->anew();
    if (s_all.stops.empty())
        return;
    k->on = true;
    k->stop = 0;
    const Stop &first = s_all.stops.front();
    k->is = { first.room, first.x, first.z };
}

/* She is in another room now. */
void entered(int from)
{
    k->leaf = {};
    k->since = 0;
    k->body.goes();
    if (!among(s_room))
        return;
    if (!k->on)
        begins();
    if (!k->on)
        return;
    if (k->mood == HUNTING)
        k->spot = { s_room, her()[0], her()[2] };            /* it saw which door she took */
    if (k->is.room == s_room && k->mood == CALM)          /* never right before her when the door opens: then it has gone on a bit further already */
    {
        const int room = s_room;
        s_room = -2;                                            /* nobody watches */
        for (int i = 0; i < 30 * 30 && k->is.room == room && flat(k->is.x, k->is.z, her()[0], her()[2]) < s_all.far; i++)
            calm();
        s_room = room;
    }
    if (atDoors())                                              /* half through a door: on the side where it is */
    {
        const int side = k->by->rooms[1] == k->is.room;
        place(k->by->in[side][0], k->by->in[side][1]);
        k->phase = WALKS;
    }
    const float at[3] = { k->is.x, her()[1], k->is.z };
    if (!k->body.comes(s_all.child, at, k->heading))
        std::fprintf(stderr, "ror15hide the figure %s can't be made\n", s_all.child.c_str());
    k->body.hides(k->is.room != s_room);
    if (s_log)
        std::fprintf(stderr, "ror15hide %d she comes from %d to %d, it is %s in %d at %.0f %.0f\n", gameStep(), from, s_room, NAMES[k->mood], k->is.room, (double)k->is.x, (double)k->is.z);
}

void ends()
{
    k->body.goes();
    k->anew();
    s_room = -1;
}
} // namespace

/* Where a sound of it comes from for her, and how much of it is left: all of it here; from the room next door what comes through that door; from two rooms off nothing. */
float comesThrough(float at[4])
{
    at[1] = her()[1] - 60.0f, at[3] = 1.0f;
    if (k->is.room == s_room)
    {
        at[0] = k->is.x, at[2] = k->is.z;
        return 1.0f;
    }
    int side = 0;
    const Passage *p = next(s_room, k->is.room, &side);
    if (p == nullptr || p->rooms[1 - side] != k->is.room)
        return 0.0f;
    at[0] = p->at[side][0], at[2] = p->at[side][1];
    const float far = flat(k->is.x, k->is.z, p->at[1 - side][0], p->at[1 - side][1]);
    return s_all.muffled * std::max(1.0f - far / s_all.step_far, 0.0f);
}

void sound(const char *name, float loud, float pitch)
{
    float       at[4];
    const float left_ = comesThrough(at) * loud * (dens::hidden() >= 0 ? 1.6f : 1.0f);      /* she holds her breath and listens */
    GamSndMan  &all = g_gamMan.m_sndMan;
    const int   id = left_ >= 1.0f ? all.getSeID(name) : 0;
    if (id == 0)
        return;
    GamSndEntry how = {};
    how.m_near = 150, how.m_far = (u_short)s_all.step_far, how.m_nearVol = (u_short)std::clamp(left_, 0.0f, 127.0f), how.m_farVol = 0;
    int left = 0, right = 0;
    gamSnd3dVolume(all.m_mode, at, &how, &left, &right, 100.0f);
    if (left + right > 0)
        all.playSE((u_int)id, left, right, pitch, 0, 0, 0);
}

/* Its steps are hers, lighter and higher, and the doors it goes through. In a room she isn't in its feet aren't drawn: there a foot falls with every stride of its way. */
void sounds()
{
    const bool  same = k->ear.room == k->is.room;
    const float gone = same ? flat(k->ear.x, k->ear.z, k->is.x, k->is.z) : 0.0f;
    bool        foot = false;
    if (here())
        foot = k->body.treads() != k->ear.treads;
    else if ((k->ear.walked += gone) > (k->runs ? 95.0f : 52.0f))
        foot = true, k->ear.walked = 0.0f;
    if (!same && k->ear.room >= 0 && !here() && !k->ear.opens)    /* between two rooms she isn't in */
        k->ear.opens = true, k->ear.shuts = 2 * FALLS;
    k->ear.treads = k->body.treads();
    k->ear.room = k->is.room, k->ear.x = k->is.x, k->ear.z = k->is.z;
    if (foot)
    {
        k->ear.steps++;
        sound(k->runs ? "wo_footstep_run_wood" : k->ear.steps % 2 != 0 ? "wo_jfs_in_wood_floor" : "wo_jfs_in_wood_floor_2", s_all.step_loud * (k->runs ? 1.5f : 1.0f), s_all.step_high);
    }
    if (std::exchange(k->ear.opens, false))
        k->ear.doors++, sound("wo_open_door_o", s_all.door_loud * 0.8f, 1.05f);
    if (k->ear.shuts > 0 && --k->ear.shuts == 0)
        sound("wo_wood_door_close", s_all.door_loud, 1.05f);
}

void step()
{
    cuts::step();
    if (!playing())
    {
        if (k->on)
            ends();
        ajar::ends();
        dens::ends();
        kept::ends();
        return;
    }
    if (s_fresh)                                                /* the chapter from its beginning, not out of a save */
    {
        s_fresh = s_still = s_blind = false;
        k->times = k->met = 0;
        g_sequence.m_bits[FLAGS >> 5] = 0;
        ends();
    }
    reads();
    doors();
    const int now = g_sequence.m_global[STEP];
    ajar::step(s_all, s_all.child, on() && now >= s_all.from && now < s_all.until, s_still);
    const bool stands = (g_gamMan.m_flags2 & 3) == 0 && g_magSystem.m_scene.m_pc.m_actor != nullptr;            /* else the rooms change now, and there are no walls to ask */
    dens::watches(stands && dens::busy() && here() && !wallBetween(k->body.at(), her()) ? k->body.at() : nullptr);
    const int  held = kept::way();
    const bool dark = kept::busy();
    kept::step(open());
    if (kept::way() != 0 && dark && k->on && s_room != kept::ROOM && g_gamMan.getWrdNo() == kept::ROOM)      /* and it is out there now */
    {
        k->anew();
        k->on = true, k->is = kept::way() == 1 ? Place{ HALLWAY, s_all.guard[0], s_all.guard[1] } : Place{ 197, 100.0f, -20.0f };
    }
    if (held != 0 && kept::way() == 0)                          /* she is out: a moment for her */
        k->calm = 5 * SECOND, k->part = 0, k->mood = CALM, halts(), onwards();
    leafOfKept();
    dens::step(open() && k->on && !kept::busy() && among(g_gamMan.getWrdNo()));
    if ((g_gamMan.m_flags2 & 3) != 0 || g_magSystem.m_scene.m_pc.m_actor == nullptr)           /* the rooms change now */
        return k->body.goes();
    if (!on() || (!open() && !among(g_gamMan.getWrdNo())))
    {
        if (k->on)
            ends();
        return;
    }
    if (g_gamMan.getWrdNo() != s_room)
    {
        const int from = s_room;
        s_room = g_gamMan.getWrdNo();
        entered(from);
    }
    if (gameStep() == s_last || !k->on)
        return;
    s_last = gameStep();
    if ((int)g_magSystem.m_scene.m_menu_id != -1 || (g_gamMan.m_flags & 0x10000) != 0 || sceneRuns())       /* her bag, a text, a scene: it waits */
        return;
    const auto began = std::chrono::steady_clock::now();
    falls();
    if (!s_still && !kept::busy())
        thinks();
    if (here())
    {
        eyes();
        k->body.step();
        place(k->body.at()[0], k->body.at()[2]);
        k->heading = k->body.heading();
    }
    sounds();
    s_cost += (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() - s_cost) * 0.05;
    if (s_log && s_last % 15 == 0)
        std::fprintf(stderr, "ror15hide %d %s part %d alert %.2f seen %d heard %.2f in %d at %.0f %.0f phase %d body %d her %d %.0f %.0f\n", s_last, NAMES[k->mood], k->part, (double)k->alert,
                     k->seen, (double)k->heard, k->is.room, (double)k->is.x, (double)k->is.z, k->phase, here() ? (int)k->body.does() : -1, s_room, (double)her()[0], (double)her()[2]);
}

void leads()
{
    if (!playing() || (!on() && !among(g_gamMan.getWrdNo())))
        return;
    const intptr_t asks = seqVmLoadWord((intptr_t)&g_sequence.m_global[130]);
    if (asks == 0 || (int)seqVmLoadWord(asks) != -1)
        return;
    const int door = (int)seqVmLoadWord(asks + 4), now = g_gamMan.getWrdNo();
    for (const Shut &d : DOORS)
        if (d.door == door)
            seqVmStoreWord(asks, d.rooms[0] == now ? d.rooms[1] : d.rooms[0]);
}

/* It is a child, and a game. The figure can't be hit anyway; but she isn't even to look as if she would. No message: she just keeps her hands down. */
void pad(unsigned char *six)
{
    if (kept::pad(six) || dens::pad(six))
        return;
    constexpr unsigned char R1 = 0x08;                          /* a button that is down is a bit that is 0 */
    if (k->on && here() && playing())
        six[1] |= R1;
    if (playing())
        ajar::pad(six);
}

void stageComes()
{
    s_fresh = !s_saved;
    s_saved = false;
}

void saveComes()
{
    s_saved = true;
    g_sequence.m_bits[FLAGS >> 5] |= s_before;
    s_before = 0;
    ends();
    ajar::ends();
}

void dies()
{
    if (playing())
        s_before = g_sequence.m_bits[FLAGS >> 5];
}

/* ---- tests ---- */
bool order(const std::string &line, std::string *more)
{
    std::istringstream in(line);
    std::string        verb, word;
    in >> verb;
    if (verb == "open" || verb == "shut")
        flag(OPEN, verb == "open");
    else if (verb == "still")                                   /* still on | off: it stands where it is, and thinks nothing */
        s_still = in >> word && word == "on";
    else if (verb == "blind")                                   /* blind on | off: it walks its round and notices nothing */
        s_blind = in >> word && word == "on";
    else if (verb == "new")                                     /* from its first stop */
    {
        ends();
        dens::ends();
        kept::ends();
        kept::times(0);
        k->times = k->met = 0;
        for (int i = 0; i < dens::MOST; i++)
            flag(dens::USED + i, false);
    }
    else if (verb == "catches")                                 /* catches N: it has her, and that for the Nth time */
    {
        int n = 1;
        in >> n;
        if (!open() || !among(g_gamMan.getWrdNo()))
            return *more = "hide catches N, after \"hide open\", when she is in one of its rooms", false;
        kept::times(n - 1);
        kept::begins();
    }
    else if (verb == "seeks")                                   /* seeks ROOM X Z: it has lost her there */
    {
        Place p;
        if (!(in >> p.room >> p.x >> p.z) || !among(p.room) || !k->on)
            return *more = "hide seeks ROOM X Z, when it is there", false;
        k->spot = p, k->alert = 0.7f;
        turnTo(SEARCHING);
    }
    else if (verb == "at")                                      /* at ROOM X Z [facing X Z] */
    {
        Place p;
        float x = 0, z = 0;
        reads();
        if (!(in >> p.room >> p.x >> p.z) || !among(p.room) || !among(g_gamMan.getWrdNo()) || !open() || her() == nullptr)
            return *more = "hide at ROOM X Z [facing X Z], after \"hide open\", when she is in one of its rooms", false;
        if (in >> word >> x >> z)
            k->heading = std::atan2(x - p.x, z - p.z);
        const float heading = k->heading;
        const auto  stop = k->stop;
        s_room = g_gamMan.getWrdNo();
        k->anew();
        k->on = true, k->is = p, k->heading = heading, k->stop = stop;
        const float at[3] = { p.x, her()[1], p.z };
        k->body.comes(s_all.child, at, heading);
        k->body.hides(p.room != s_room);
    }
    else if (verb == "stop")                                    /* on the way to its stop number N */
    {
        std::size_t n = 0;
        in >> n;
        k->stop = n;
        k->part = 0;
    }
    else
        return *more = "hide open | shut | new | still on|off | blind on|off | at ROOM X Z [facing X Z] | seeks ROOM X Z | stop N", false;
    return true;
}

/* In the Sick Bay a lamp burns over a paper, in chapter 1 only, and there the room was always shut: its two lines were left in Japanese. */
const char *words(const char *text)
{
    if (g_gamMan.m_chapter != 1 || g_gamMan.getWrdNo() != 195 || text == nullptr || std::strncmp(text, "#R", 2) != 0)
        return text;
    if (std::strncmp(text + 2, "\x96\xbe\x82\xa9\x82\xe8", 6) == 0)
        return "#RThe light is on.#K003##";
    if (std::strncmp(text + 2, "\x81\x64\x81\x64", 4) == 0 || std::strncmp(text + 2, "\x81\x63\x81\x63", 4) == 0)
        return "#RIt shines on a document, but#nthe letters are too faded#nto read.#K003##";
    return text;
}

void facts(std::map<std::string, std::string> *f)
{
    const auto number = [&](const char *name, double v) {
        char out[32];
        std::snprintf(out, sizeof(out), "%.2f", v);
        (*f)[std::string("hide.") + name] = out;
    };
    static const char *const DOES[] = { "stands", "walks", "runs", "turns", "looks", "startled", "peeks", "closes" };
    ajar::facts(f);
    dens::facts(f);
    kept::facts(f);
    (*f)["hide.knows"] = k->knows ? "yes" : "no";
    (*f)["hide.file"] = s_wrong.empty() ? "good" : "wrong in line " + s_wrong;
    (*f)["hide.mood"] = k->on ? NAMES[k->mood] : "nobody";
    (*f)["hide.does"] = here() ? DOES[k->body.does()] : "unseen";
    number("stop", (double)k->stop);
    if (here())                                                 /* how far its face points past her, in degrees */
        number("gaze", std::fabs(std::remainder((double)(k->body.faces() - std::atan2(her()[0] - k->is.x, her()[2] - k->is.z)), 6.2831853)) * 57.29578);
    number("room", k->on ? k->is.room : -1);
    number("steps", k->ear.steps);
    number("doors", k->ear.doors);
    float from[4];
    number("carries", k->on && s_room >= 0 && g_magSystem.m_scene.m_pc.m_actor != nullptr ? comesThrough(from) : 0.0f);      /* how much of its sounds reaches her room */
    number("x", k->is.x);
    number("z", k->is.z);
    number("alert", k->alert);
    number("seen", k->seen);
    number("heard", k->heard);
    number("caught", k->times);
    number("met", k->met);
    number("slip", k->body.slip());
    number("speed", k->body.speed());
    number("ms", s_cost);
    number("clear", here() && !wallBetween(k->body.at(), her()));             /* nothing stands between */
    number("far", here() ? flat(k->is.x, k->is.z, her()[0], her()[2]) : -1.0);
    if (const GamObjRec *rec = playing() ? entry(3009) : nullptr; rec != nullptr)
        (*f)["hide.door"] = (rec->m_flags & LOCKED) != 0 ? "locked" : "open";
    if (const GamObjRec *rec = playing() ? entry(3037) : nullptr; rec != nullptr)
        (*f)["hide.behind"] = rec->m_2c < 0 ? "nowhere" : "rooms";
}
} // namespace ror15::hide
