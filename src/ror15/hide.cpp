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
 * At the end it is the other way round: he hides and she seeks him (lastly.h). Then only his giggle is his mind.
 *
 * What is open is kept in the flags of the game, as in yard.cpp: 6656 to 6687 are ours. */
#include "ror15/home.h"
#include "ror15/hide.h"

#include "ror15/aid.h"
#include "ror15/ajar.h"
#include "ror15/begs.h"
#include "ror15/child.h"
#include "ror15/cuts.h"
#include "ror15/dens.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/kept.h"
#include "ror15/lamp.h"
#include "ror15/lost.h"
#include "ror15/luck.h"
#include "ror15/fights.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/sick.h"
#include "ror15/soothes.h"
#include "ror15/tricks.h"
#include "ror15/lastly.h"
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
bool on() { return feel().hide_and_seek != 0.0f && feel().own_rooms != 0.0f; }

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
/* Who plays (design/chapter-one.md): one seeks her. One walks about as well once she has been caught or lost: it never touches her, but it laughs, and that calls the first one. And before
 * all that one sits with her face to the wall and cries: whoever creeps past isn't heard, and whoever is heard has lost nothing. */
enum Role { SEEKS, TELLS, CRIES, ROLES };
const char *const ROLE[ROLES] = { "seeks", "tells", "cries" };
struct Who
{
    std::string       name;                                     /* its figure on the disc; empty: there is none */
    std::vector<Stop> stops;                                    /* its round */
};
struct All : ajar::Numbers                                      /* and those of the door she gets in by */
{
    Who                who[ROLES];
    int                from = 1014, until = 1018;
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
    float guard_lured = 14.0f, peeks[3] = { -394.0f, 308.0f, -106.0f };         /* so long he stays away when something has rolled past him; where he stands in the gap when he looks in, and which way he faces, degrees */
    float stop_knock = 44.0f;                                   /* 0 to 127: he knocks once at each of his stops */
    float cry_loud = 66.0f, cry_every = 5.6f, cry_stares = 3.4f;       /* she cries so loud, and again after so many seconds; heard, she turns round and looks for so long */
    float breath_loud = 46.0f, breath_every = 2.6f, laugh_loud = 104.0f, tells_again = 16.0f;       /* the other one breathes; laughs at her; and leaves her alone then for so many seconds */
    float pocket_loud = 16.0f;                                  /* what he has picked up rattles with every second step, a little louder with each thing */
    float eased = 0.7f;                                         /* caught twice (or once, or never: aid.h): they see and hear so much of it, and look for so much of the time */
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
    { "stop_knock", &All::stop_knock }, { "cry_loud", &All::cry_loud }, { "cry_every", &All::cry_every }, { "cry_stares", &All::cry_stares }, { "breath_loud", &All::breath_loud },
    { "breath_every", &All::breath_every }, { "laugh_loud", &All::laugh_loud }, { "tells_again", &All::tells_again }, { "eased", &All::eased }, { "pocket_loud", &All::pocket_loud },
    { "step_high", &All::step_high }, { "door_loud", &All::door_loud }, { "muffled", &All::muffled },
};
std::string                     s_wrong;                        /* what couldn't be read in the file */
std::filesystem::file_time_type s_time;
Uint64                          s_looked;
bool                            s_read;

/* ---- the child ---- */
enum Moods { CALM, CURIOUS, HUNTING, SEARCHING, FOUND, TELLING };
const char *const NAMES[] = { "calm", "curious", "hunting", "searching", "found", "telling" };
enum Phase { WALKS, ATDOOR, OPENING, THROUGH, INTO };
struct Leaf { unsigned oid = 0; int shuts = 0; };               /* a door it has opened: it falls shut in so many steps */
struct Ear                                                      /* what one hears of it (sounds): counted since its last foot fell; the door that opens now, and in so many steps falls to */
{
    int   treads = 0, room = -1, shuts = 0;
    float walked = 0.0f, x = 0.0f, z = 0.0f, trail = 0.0f;      /* trail: since his last wet print */
    bool  opens = false, left = false;
    int   steps = 0, doors = 0, rattles = 0, creaks = 0, board = -1;     /* for tests: how many she could hear by now */
};
struct Mind
{
    bool    on = false;                                         /* there is one */
    Place   is;                                                 /* where it is now */
    float   heading = 0.0f;
    Moods   mood = CALM;
    float   alert = 0.0f, heard = 0.0f;
    bool    seen = false, lured = false;                        /* lured: something clinked over there, and it hasn't gone to look yet. It sounds for one step only */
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
    Role        role = SEEKS;
    child::Body body;
    Place       wayTo;                                          /* what its body is on the way to */
    bool        wayRuns = false;
    Leaf        leaf;
    Ear         ear;
    bool        knows = false;                                  /* it has seen her go behind there, or has found her */
    int         den = -1;                                       /* where she hides, as of the last step */
    int         since = 0, times = 0, met = 0;                  /* so many steps in this room with her; how often it has reached her (or laughed at her, or turned round), and seen her */
    int         voice = -1, breath = 0;                         /* what it says just now (ears.h); steps until it breathes or sobs again */
    int         aside = 0;                                      /* it has stepped aside for the other one, for so many steps already */
    void        anew() { static_cast<Mind &>(*this) = {}; }
};
Kid         s_kids[ROLES];
Place       s_heard;                                             /* where she last heard the one who seeks; room 0: nowhere yet */
bool        s_bought;                                            /* he has had a sweet for it */
child::Body s_teacher;                                          /* unseen: the one whose move it is when he goes down on his heels to hide */
Kid        *k = s_kids;                                         /* the one whose turn it is; between two turns the one who seeks */

template <class What> void each(What what)
{
    for (int i = 0; i < ROLES; i++)
    {
        k = &s_kids[i];
        k->role = (Role)i;
        what();
    }
    k = s_kids;
}
const std::vector<Stop> &stops() { return s_all.who[k->role].stops; }

int         s_room = -1, s_last = -1;                           /* where she is; the last step */
bool        s_fresh, s_saved, s_still, s_blind;                 /* for tests: it stands where it is and only looks at her; it notices nothing */
unsigned    s_before, s_more;                                   /* our flags when she died: both words (soothes.h) */
bool        s_moreToo;
float       s_closest = 9999.0f;                                /* cm: so near the two boys have come to each other */
double      s_cost;                                             /* ms a step, smoothed */

bool playing() { return g_gamMan.m_chapter == CHAPTER && g_gamMan.m_pcPtr != nullptr; }
bool among(int room) { return std::find(std::begin(ROOMS), std::end(ROOMS), room) != std::end(ROOMS); }


/* ---- the file ---- */
std::string file()
{
    const char *project = home::setting("ROR15_PROJECT");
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
    begs::clears();
    kept::clears();
    sick::clears();
    lamp::clears();
    tricks::clears();
    lastly::clears();
    s_wrong.clear();
    std::ifstream in(file());
    int           number = 0, at = SEEKS;
    for (std::string line; std::getline(in, line);)
    {
        number++;
        std::istringstream words(line.substr(0, line.find('#')));
        std::string        kind, more;
        if (!(words >> kind))
            continue;
        bool good = true;
        if (kind == "child")                                    /* its stops are the lines that follow */
        {
            std::string name;
            good = (bool)(words >> name >> more);
            const auto role = std::find(std::begin(ROLE), std::end(ROLE), more);
            good = good && role != std::end(ROLE);
            if (good)
                s_all.who[at = (int)(role - std::begin(ROLE))].name = name;
        }
        else if (kind == "steps")
            good = (bool)(words >> s_all.from >> s_all.until);
        else if (kind == "stop")
        {
            Stop s;
            good = (bool)(words >> s.room >> s.x >> s.z >> s.toX >> s.toZ >> s.waits) && among(s.room);
            while (good && words >> more)
                good = more == "looks" && (s.looks = true);
            if (good)
                s_all.who[at].stops.push_back(s);
        }
        else if (kind == "begs")
            good = begs::reads(kind, words);
        else if (kind == "wakes" || kind == "wakes_seen" || kind == "kept_for" || kind == "looks_in" || kind == "under_door")
            good = kept::reads(kind, words);
        else if (kind == "guard_lured")
            good = (bool)(words >> s_all.guard_lured);
        else if (kind == "guard_peeks")
            good = (bool)(words >> s_all.peeks[0] >> s_all.peeks[1] >> s_all.peeks[2]);
        else if (kind.compare(0, 7, "bottles") == 0 || kind.compare(0, 7, "cabinet") == 0 || kind.compare(0, 7, "drawing") == 0 || kind == "bed" || kind == "bed_seen")
            good = sick::reads(kind, words);
        else if (kind == "guard")
            good = (bool)(words >> s_all.guard[0] >> s_all.guard[1] >> s_all.guard[2] >> s_all.guard[3] >> s_all.guard_stays >> s_all.guard_away);
        else if (kind.compare(0, 5, "creak") == 0)
            good = tricks::reads(kind, words);
        else if (kind.compare(0, 3, "he_") == 0 || kind == "stare" || kind == "gives_key")
            good = lastly::reads(kind, words);
        else if (kind.compare(0, 4, "lamp") == 0)
            good = lamp::reads(kind, words);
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
    if (s_all.who[SEEKS].stops.empty())
        s_wrong += s_wrong.empty() ? "it has no stop" : ", it has no stop";
    each([] { k->body.pace(s_all.walk, s_all.run, s_all.turn); });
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
            const bool ours = now || inside, free = (d.ours ? open() || inside : ours) && !kept::shuts(d.door) && !(d.door == kept::SIDE_DOOR && tricks::bolted());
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
    const auto leads = [](const Passage &p, int a) { return p.door == kept::SIDE_DOOR && tricks::bolted() ? -1 : p.rooms[0] == a ? p.rooms[1] : p.rooms[1] == a ? p.rooms[0] : -1; };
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

/* One of the others is in that very door just now: whoever comes later waits some way off it. */
bool doorTaken(const Passage *by)
{
    return std::any_of(std::begin(s_kids), std::end(s_kids), [&](const Kid &one) { return &one != k && one.on && one.by == by && one.phase != WALKS; });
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
        if (doorTaken(by) && k->mood != HUNTING && flat(k->is.x, k->is.z, by->in[side][0], by->in[side][1]) < 170.0f)
        {
            if (here())
                k->body.stands();
            return false;
        }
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

/* Caught twice, it is made a little easier for her, and nobody says a word about it. */
float eased() { return kept::times() >= aid::after(1, 2) ? s_all.eased : 1.0f; }

float comesThrough(float at[4]);

/* What it says, from where it is, or from the door behind which it is. It ends what it has said before. */
void says(const char *name, float loud, float pitch = 1.0f)
{
    float       at[4];
    const float left = comesThrough(at) * loud * (dens::hidden() >= 0 ? 1.25f : 1.0f);
    if (k->voice >= 0)
        ears::ends(k->voice);
    k->voice = -1;
    if (left < 1.0f)
        return;
    ears::How how;
    how.loud = std::min(left, 127.0f), how.near = 160.0f, how.far = s_all.step_far, how.pitch = pitch;
    k->voice = ears::plays(name, at, how);
}

void silent()
{
    if (k->voice >= 0)
        ears::ends(k->voice);
    k->voice = -1;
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
        const float  sees = s_all.sees * eased() * lamp::sight(k->is.room), close = std::clamp(1.0f - dist / sees, 0.0f, 1.0f);
        float        rate = k->role == CRIES ? 0.0f : angle < s_all.front ? 0.4f + 2.6f * close * close : angle < s_all.corner && dist < sees * 0.4f ? 0.5f : 0.0f;
        if (k->mood == HUNTING && dist < 250.0f)
            rate = std::max(rate, 1.0f);
        if (dens::hidden() >= 0 && !k->knows)                   /* she is down behind something, and it doesn't know */
            rate = 0.0f;
        else if (dens::hidden() >= 0)
            rate = 3.0f;
        float      out[4] = {};
        const bool leans = !k->knows && k->role == SEEKS && dens::leans(out) && dist < sees && angle < s_all.front && !wallBetween(me, out);      /* her head is out: that he can see */
        if (leans)
            rate = 0.35f + 1.6f * close * close;
        k->seen = dist < sees && rate > 0.0f && (k->knows || leans || !wallBetween(me, she));
        if (leans && k->alert > 0.9f)
            k->knows = true;
        if (k->seen)
            k->alert += rate / SECOND * (k->mood == SEARCHING ? 2.0f : 1.0f);
        if (dist < 60.0f && rate > 0.0f && !wallBetween(me, she))
            k->alert = 1.0f, k->seen = true;              /* she walked into it */
        k->heard = loudest(me, noise, &hers, s_all.hears * eased(), s_all.wall);
    }
    else                                                        /* next door: as loud as it is at the door between, and the way from there to it */
        for (const Passage &p : PASSAGES)
            if ((p.rooms[0] == s_room && p.rooms[1] == k->is.room) || (p.rooms[1] == s_room && p.rooms[0] == k->is.room))
            {
                const int   side = p.rooms[1] == s_room;
                const float door[4] = { p.at[side][0] * 0.7f + p.in[side][0] * 0.3f, she[1], p.at[side][1] * 0.7f + p.in[side][1] * 0.3f, 1.0f }, far = flat(k->is.x, k->is.z, p.at[1 - side][0], p.at[1 - side][1]);
                float       at[4] = {};
                bool        mine = false;
                const float loud = loudest(door, at, &mine, s_all.hears * eased(), s_all.wall) * 0.75f - far / 900.0f;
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
        k->lured = true, k->alert = std::max(k->alert, std::min(0.9f, s_all.goes + 0.05f));      /* something that clinks over there: that it wants to see */
    k->alert = std::min(k->alert, 1.0f);
    k->unsensed = k->seen || k->heard > 0.0f ? 0 : k->unsensed + 1;
}

void turnsTo(float x, float z)
{
    if (here())
        k->body.turns(std::atan2(x - k->body.at()[0], z - k->body.at()[2]));
}

bool ready() { return !here() || k->body.done(); }

/* What she threw is his now, and that can be heard: from then on it rattles in his pocket (sounds). true: there was something. */
bool picksUp()
{
    const float there[3] = { k->is.x, 0.0f, k->is.z };
    if (k->role != SEEKS || !lost::pockets(k->is.room, there, 110.0f))
        return false;
    says("wo_broke_dish", s_all.pocket_loud * 3.0f, 1.5f);
    return true;
}

void calm()
{
    if (stops().empty())
        return;
    const Stop &stop = stops()[k->stop % stops().size()];
    if (k->role == SEEKS && k->part < 10 && k->phase == WALKS && k->is.room == lamp::ROOM && lamp::out())
        k->part = 20;                                           /* somebody has put out the lamp: there he goes first */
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
        if (k->role == SEEKS && k->is.room == 197)              /* he waters the pots there */
            tricks::wets();
        if (k->wait == 8 && k->role == SEEKS && s_room >= 0)    /* so one knows where he is */
            says("ev11_knock_wall", s_all.stop_knock, 1.08f);
        if ((float)k->wait < stop.waits * SECOND)
            break;
        k->stop = (k->stop + (k->role == SEEKS && tricks::half() ? stops().size() - 1 : 1)) % stops().size();      /* the other way round from then on */
        k->part = 0;
        if (k->role == SEEKS && k->is.room == kept::ROOM && tricks::half() && !tricks::bolted() && (s_room == HALLWAY || s_room == 195))
            k->part = 10;                                       /* he shuts the door between the two sickrooms, and she can hear it */
        break;
    case 10:
        goesTo({ kept::ROOM, -800.0f, 325.0f }, false);
        k->part = 11;
        break;
    case 11:
        if (!travels())
            break;
        k->wait = 0;
        k->part = 12;
        break;
    case 12:
        if (++k->wait < 15)
            break;
        if (s_room == HALLWAY || s_room == 195)
        {
            says("wo_lock_the_door", 115.0f, 0.95f);
            tricks::bolts(true);
        }
        k->part = 0;
        break;
    case 20:
        goesTo({ lamp::ROOM, lamp::from()[0], lamp::from()[1] }, false);
        k->part = 21;
        break;
    case 21:
        if (!travels())
            break;
        turnsTo(lamp::at()[0], lamp::at()[2]);
        k->wait = 0;
        k->part = 22;
        break;
    case 22:
        if (k->wait == 0 && !ready())
            break;
        if (++k->wait == 8 && here())
            k->body.plays(child::ASKS);                         /* his hand comes out: a piece of what he does while he talks in the scenes of 2006 */
        if (k->wait == 20 && lamp::out())
        {
            lamp::puts(false, "he");
            if (k->is.room != s_room)
                says("elevator_switch", 90.0f, 1.12f);          /* and next door it is heard */
        }
        if (k->wait < 34)
            break;
        if (here())
            k->body.stands();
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
        k->lured = false;
        k->part = 3;
        break;
    case 3:
        if (k->lured || (k->unsensed == 0 && k->steps % 10 == 0))       /* a new sign: there instead */
            goesTo(k->spot, false), k->lured = false;
        if (!travels())
            break;
        if (picksUp())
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
        if ((k->lured || k->unsensed == 0) && k->alert >= s_all.goes)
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
    if ((k->lured || (k->unsensed == 0 && k->steps % 10 == 0)) && !k->looksAt.empty() && (k->spot.room != k->looksAt.front().room || flat(k->spot.x, k->spot.z, k->looksAt.front().x, k->looksAt.front().z) > 150.0f))
        return k->part = 0, k->lured = false;                /* a new sign from another place */
    if (k->part == 1)
    {
        if (k->looksAt.empty() || (float)k->steps > s_all.searches_for * eased() * SECOND)
            return ready();
        goesTo(k->looksAt.front(), k->steps < 45);
        k->part = 2;
    }
    if (k->part == 2 && travels())
    {
        if (const int den = dens::hidden(); den >= 0 && dens::used(den) && !dens::still() && here() && flat(k->is.x, k->is.z, her()[0], her()[2]) < 140.0f)
        {
            k->knows = true;                                    /* and there she is again */
            k->times++;
            turnTo(FOUND);
            return false;
        }
        picksUp();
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
        if (ready() && begs::on() && ++k->wait > 9)
        {
            begs::begins(k->body);
            k->part = 2;
            break;
        }
        if (begs::on() || !ready() || (float)++k->wait < s_all.looks_at_her * SECOND)
            break;
        return true;
    case 2:                                                     /* his hand is out: a sweet buys her free */
        s_bought = false;
        if (const begs::Answer is = begs::step(k->body); is != begs::WAITS)
            return s_bought = is == begs::BOUGHT, true;
        break;
    }
    return false;
}

/* The next of its stops that is furthest from her: it doesn't walk on at her side. */
void onwards()
{
    float best = -1.0f;
    for (std::size_t i = 0; i < stops().size(); i++)
    {
        const Stop &s = stops()[i];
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
    static bool s_lured;                                        /* he has picked something up: he takes longer */
    if (kept::called())                                         /* he has heard something: back to the door, and he looks in */
    {
        if (k->part != 10)
            goesTo(there, gone > 150.0f), k->part = 10;
        if (gone < 250.0f)
            kept::away(false);
        if (travels())
            kept::stands();
        return;
    }
    if (k->part == 10)
        k->part = 2, k->wait = 0;
    if (kept::puzzle() && k->part < 20)
        if (const auto lies = lost::lying(HALLWAY); !lies.empty())
        {
            goesTo({ HALLWAY, lies.front().at[0], lies.front().at[2] }, false);
            k->part = 20;
        }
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
        if (++k->wait > (s_lured ? s_all.guard_lured : s_all.guard_away) * SECOND)
            k->part = 0, s_lured = false;
        break;
    case 20:                                                    /* something came out under the door: that he wants to have */
        if (gone > 330.0f)
            kept::away(true);
        if (!travels())
            break;
        if (picksUp())
            s_lured = true;
        goesTo(off, false);
        k->part = 3;
        break;
    }
}

/* He stands in the gap of the door and looks for her. */
void looksIn()
{
    static bool s_was;
    const bool  now = kept::peeks() && s_room == kept::ROOM && k->is.room != s_room && k->body.there();
    if (now)
    {
        const float at[3] = { s_all.peeks[0], k->body.at()[1], s_all.peeks[1] };
        if (!s_was)
        {
            k->body.stand(at, s_all.peeks[2] * PI / 180.0f);
            k->body.hides(false);
            k->body.plays(child::PEEKS);
        }
        float head[4] = {};
        emyGetNodePos(g_magSystem.m_scene.m_pc_no, "Bip01 Head", head);
        k->body.looksAt(head);
        k->body.step();
    }
    else if (s_was)
    {
        k->body.looksAt(nullptr);
        k->body.hides(true);
    }
    s_was = now;
}

/* The hallway is as wide as two children. The one who tells steps to the wall and lets the other one by. true: it stands there still. */
bool givesWay()
{
    const Kid &he = s_kids[SEEKS];
    if (!here() || !he.on || he.is.room != k->is.room || !he.body.there() || atDoors() || k->mood == TELLING)
        return k->aside = 0, false;
    const float *me = k->body.at(), *his = he.body.at(), far = flat(me[0], me[2], his[0], his[2]);
    if (k->aside > 0)
    {
        if (far > 125.0f || ++k->aside > 4 * SECOND)
            return k->aside = 0, false;
        if (k->body.done() && far < 90.0f)
            turnsTo(his[0], his[2]);
        return true;
    }
    if (far > 150.0f || far < 1.0f)
        return k->aside = 0, false;
    if (he.body.does() != child::WALKS && he.body.does() != child::RUNS)       /* he stands in the way: it waits until he goes on */
    {
        if (far > 110.0f || (k->body.does() != child::WALKS && k->aside == 0) || std::sin(k->body.heading()) * (his[0] - me[0]) + std::cos(k->body.heading()) * (his[2] - me[2]) < 0.6f * far)
            return k->aside = 0, false;
        halts();
        k->aside = -1;
        return true;
    }
    k->aside = 0;
    const float dx = (me[0] - his[0]) / far, dz = (me[2] - his[2]) / far, ahead = std::sin(he.body.heading()) * dx + std::cos(he.body.heading()) * dz;
    if (ahead < 0.6f)                                           /* he goes another way */
        return false;
    std::array<float, 3> best{};
    float                most = -1.0f;
    for (const float side : { -48.0f, 48.0f })                  /* to where he isn't coming along */
        for (const float back : { 0.0f, 30.0f })
        {
            const std::array<float, 3> to = { me[0] - std::cos(he.body.heading()) * side + dx * back, me[1], me[2] + std::sin(he.body.heading()) * side + dz * back };
            const float off = std::fabs((to[0] - his[0]) * std::cos(he.body.heading()) - (to[2] - his[2]) * std::sin(he.body.heading()));         /* so far beside his way */
            if (off > most && ways::open(me, to.data()))
                most = off, best = to;
        }
    if (most < 30.0f)
        return false;
    halts();
    k->body.way({ best }, false);
    k->aside = 1;
    return true;
}

/* It sees her: it stands there, points its face at her and laughs, and he comes to see what there is. It never touches her itself. */
void tells()
{
    k->steps++;
    if (const int den = dens::hidden(); den != k->den)
    {
        k->knows = den >= 0 && k->seen && k->is.room == s_room;
        k->den = den;
    }
    senses();
    if (k->mood != TELLING && k->alert >= 1.0f && k->seen)
    {
        k->met++;
        k->aside = 0;
        turnTo(TELLING);
    }
    if (givesWay())
        return;
    switch (k->mood)
    {
    case CURIOUS:
        if (curious())
        {
            k->alert = std::min(k->alert, s_all.curious - 0.1f);
            turnTo(CALM);
        }
        break;
    case TELLING:
        if (k->part == 0)
        {
            if (!travels() && atDoors())
                break;
            halts();
            turnsTo(her()[0], her()[2]);
            k->part = 1;
        }
        else if (k->part == 1 && ready())
        {
            says("ev1_xavier_laught", s_all.laugh_loud);
            if (here())
                k->body.plays(child::LAUGHS);
            k->times++;
            if (Kid &he = s_kids[SEEKS]; he.on && kept::way() == 0 && he.mood != FOUND && he.mood != HUNTING)
            {
                he.spot = { s_room, her()[0], her()[2] };
                he.alert = std::max(he.alert, 0.9f);
                he.unsensed = 0, he.calm = 0;
                if (he.mood == CALM)
                {
                    Kid *me = std::exchange(k, &he);
                    turnTo(CURIOUS);
                    k = me;
                }
            }
            k->part = 2;
        }
        else if (k->part == 2 && ++k->wait > (int)(3.2f * SECOND))
        {
            k->alert = 0.0f;
            k->calm = (int)(s_all.tells_again * SECOND);
            onwards();
            turnTo(CALM);
        }
        break;
    default:
        if (k->alert >= s_all.curious)
            turnTo(CURIOUS);
        else
            calm();
        break;
    }
    if (k->mood != TELLING && --k->breath <= 0)
    {
        k->breath = (int)(s_all.breath_every * SECOND * (k->ear.steps % 3 == 0 ? 1.25f : 1.0f));
        if (k->steps > 60)
            says("ev4_xav_breath1", s_all.breath_loud);
    }
}

/* Where the boy is, as somebody in this room can see it: himself, or the door he is behind. */
bool whereHe(float *at)
{
    const Kid &he = s_kids[SEEKS];
    if (!he.on || !among(he.is.room) || !among(s_room))
        return false;
    at[0] = he.is.x, at[1] = her()[1] - 118.0f, at[2] = he.is.z;
    int side = 0;
    if (he.is.room != s_room)
        if (const Passage *p = next(s_room, he.is.room, &side); p != nullptr)
            at[0] = p->at[side][0], at[2] = p->at[side][1];
    return true;
}

/* She has been comforted: up on her feet, one look at Jennifer, and from then on she stands there and looks to where he is. */
void comforted()
{
    if (k->part < 10)
    {
        silent();
        k->mood = CALM, k->alert = 0.0f, k->wait = 0;
        const bool down = here() && (k->body.does() == child::CRIES || k->body.does() == child::SITS);
        if (down)
            k->body.plays(child::RISES);
        k->part = down ? 10 : 13;
    }
    else if (k->part == 10 && ready())
        turnsTo(her()[0], her()[2]), k->part = 12;
    else if (k->part == 12 && ready() && ++k->wait > (int)(1.6f * SECOND))
        k->part = 13;
    else if (float to[3]; k->part == 13 && here() && ready() && whereHe(to) && std::fabs(std::remainder(std::atan2(to[0] - k->is.x, to[2] - k->is.z) - k->body.heading(), 2.0f * PI)) > 0.8f)
        turnsTo(to[0], to[2]);
}

/* With her face to the wall. Only a noise turns her round, and nothing else comes of it. */
void cries()
{
    k->steps++;
    if (stops().empty())
        return;
    const Stop &wall = stops().front();
    if (soothes::done())
        return comforted();
    senses();
    switch (k->mood)
    {
    default:
        if (k->part == 0)                                       /* she has been down there all along */
        {
            if (here())
                k->body.plays(child::CRIES);
            k->part = 2, k->breath = 12;
        }
        else if (k->part == 1 && ready())                       /* and down again, after she has looked */
        {
            if (here())
                k->body.plays(child::SITS);
            k->part = 2, k->breath = (int)(1.6f * SECOND);
        }
        else if (k->part == 2 && --k->breath <= 0)
        {
            says("ev3_olivia_cry", s_all.cry_loud);
            k->breath = (int)(s_all.cry_every * SECOND);
        }
        if (k->alert >= s_all.goes && k->unsensed == 0)
        {
            silent();                                           /* in the middle of a sob */
            k->times++;
            turnTo(FOUND);
        }
        k->alert = std::max(0.0f, k->alert - s_all.forgets / SECOND);
        break;
    case FOUND:
        if (k->part == 0 && ++k->wait > 16)
        {
            if (here())
                k->body.plays(child::RISES);
            k->part = 1;
        }
        else if (k->part == 1 && ready())
        {
            turnsTo(her()[0], her()[2]);
            k->part = 2, k->wait = 0;
        }
        else if (k->part == 2 && ready() && (float)++k->wait > s_all.cry_stares * SECOND)
        {
            k->alert = 0.0f;
            turnTo(CALM);
            turnsTo(wall.toX, wall.toZ);
            k->part = 1;
        }
        break;
    }
}

/* He hides, and she seeks him. He giggles, from where he is or through the door that leads there, also from two rooms off: she never has to guess. */
void hidden()
{
    k->steps++;
    lastly::step(here() ? &k->body : nullptr);
    if (lastly::busy() || lastly::found())
        return silent();
    if (k->breath > (int)(lastly::giggle().later * SECOND) && here())
        k->breath = (int)(lastly::giggle().later * SECOND);
    if (--k->breath > 0)
        return;
    k->breath = (int)((here() ? lastly::giggle().later : lastly::giggle().first) * SECOND);
    k->times++;
    float at[4], left = comesThrough(at);
    if (int side = 0; left <= 0.0f)
        if (const Passage *p = next(s_room, k->is.room, &side); p != nullptr)
            at[0] = p->at[side][0], at[2] = p->at[side][1], left = s_all.muffled * 0.5f;
    ears::How how;
    how.loud = std::min(lastly::giggle().loud * std::max(left, 0.3f * (float)(left > 0.0f)), 127.0f), how.near = 200.0f, how.far = 1.6f * s_all.step_far, how.pitch = lastly::giggle().pitch;
    silent();
    if (how.loud >= 1.0f)
        k->voice = ears::plays(lastly::giggle().name, at, how);
}

void thinks()
{
    if (lastly::now())
        return k->role == SEEKS ? hidden() : void();
    if (k->role != SEEKS)
        return k->role == TELLS ? tells() : cries();
    if (kept::way() == 1 || kept::puzzle())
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
    if (const float far = dens::gasps(); far > 0.0f && here() && flat(k->is.x, k->is.z, her()[0], her()[2]) < far)      /* she couldn't hold it any longer */
        k->knows = k->seen = true, k->alert = 1.0f, k->spot = { s_room, her()[0], her()[2] };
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
            tricks::loses();
            onwards();
            turnTo(CALM);
        }
        break;
    case FOUND:
        if (found())
        {
            k->alert = 0.0f;
            k->calm = (int)((s_bought ? begs::bought() : s_all.lets_go) * SECOND);
            onwards();
            turnTo(CALM);
            if (!std::exchange(s_bought, false))
                kept::begins();
            else
                k->knows = false;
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
    if (lastly::now())
    {
        emyGetNodePos(g_magSystem.m_scene.m_pc_no, "Bip01 Head", at);
        return k->body.looksAt(k->role != SEEKS || lastly::ups() ? at : nullptr);
    }
    if (float to[3]; k->role == CRIES && soothes::done())
        return k->body.looksAt(k->part == 12 ? her() : whereHe(to) ? to : nullptr);
    if (k->role == CRIES && k->mood == CALM)
        return k->body.looksAt(nullptr);
    const bool lingers = k->role == SEEKS && k->mood == CALM && k->calm > 0 && (float)k->steps < 2.5f * SECOND;
    if (s_still || k->seen || k->mood == FOUND || k->mood == TELLING || lingers)
        emyGetNodePos(g_magSystem.m_scene.m_pc_no, "Bip01 Head", at);
    else if (k->mood == CURIOUS && k->spot.room == k->is.room)
        at[0] = k->spot.x, at[1] = her()[1] - 110.0f, at[2] = k->spot.z;
    else
        return k->body.looksAt(nullptr);
    k->body.looksAt(s_still || k->mood != CALM || lingers || k->alert > 0.12f ? at : nullptr);
}

/* ---- she comes and goes ---- */
int s_knocks;                                                   /* somebody knocks three times, and something begins: steps since then */
bool wants()                                                    /* is it its time? */
{
    if (stops().empty() || s_all.who[k->role].name.empty())
        return false;
    if (float at[2]; lastly::now())
        return k->role == SEEKS ? !lastly::gone() && !dens::all().empty() : !lastly::gone() && tricks::on() && lastly::stares(s_room, k->role - 1, at);
    return k->role == SEEKS ? tricks::rehearsed() : k->role == CRIES ? !tricks::rehearsed() || soothes::done() : tricks::half() && kept::way() == 0 && !kept::busy();
}

void begins(bool meanwhile)                                     /* meanwhile: she is up here already */
{
    k->anew();
    k->on = true;
    k->stop = 0;
    k->aside = 0;
    if (lastly::now())
    {
        k->breath = (int)((s_knocks > 0 ? 6.0f : 2.0f) * SECOND);         /* first the three knocks */
        if (const dens::Den &d = dens::all()[(std::size_t)lastly::den()]; k->role == SEEKS)
            k->is = { d.room, d.at[0], d.at[1] }, k->heading = std::atan2(d.to[0] - d.at[0], d.to[1] - d.at[1]);
        else if (float at[2]; lastly::stares(s_room, k->role - 1, at))
            k->is = { s_room, at[0], at[1] }, k->heading = std::atan2(her()[0] - at[0], her()[2] - at[1]);
        return;
    }
    if (meanwhile)
        onwards();                                              /* as far from her as it can be */
    const Stop &first = stops()[k->stop];
    k->is = { first.room, first.x, first.z };
    k->heading = std::atan2(first.toX - first.x, first.toZ - first.z);
    k->breath = k->aside = 0;
}

/* She comes into the hallway or into the room where he hides: his wet shoes have gone along there. */
void trail()
{
    const dens::Den &d = dens::all()[(std::size_t)lastly::den()];
    for (const Passage &p : PASSAGES)
        if (p.rooms[0] == HALLWAY && p.rooms[1] == d.room && (s_room == HALLWAY || s_room == d.room))
        {
            const bool  hall = s_room == HALLWAY;
            const float from[3] = { hall ? -310.0f : p.in[1][0], her()[1], hall ? -400.0f : p.in[1][1] }, to[3] = { hall ? p.in[0][0] : d.at[0], her()[1], hall ? p.in[0][1] : d.at[1] };
            auto        way = ways::over(from, to);
            way.insert(way.begin(), { from[0], from[1], from[2] });
            tricks::trail(s_room, way, hall ? 1 : 0);
        }
}

void figure()
{
    const float at[3] = { k->is.x, her()[1], k->is.z };
    if (!k->body.comes(s_all.who[k->role].name, at, k->heading))
        std::fprintf(stderr, "ror15hide the figure %s can't be made\n", s_all.who[k->role].name.c_str());
    k->body.hides(k->is.room != s_room);
    if (!lastly::now() || k->role != SEEKS || lastly::found())
        return;
    trail();
    if (k->is.room != s_room)
        return;
    s_teacher.comes(s_all.who[CRIES].name.empty() ? "olv" : s_all.who[CRIES].name, at, 0.0f);
    s_teacher.hides(true);
    k->body.learns(&s_teacher);
    k->body.plays(child::CRIES);
}

/* She is in another room now. */
void entered(int from)
{
    k->leaf = {};
    k->since = 0;
    k->voice = -1;
    k->body.goes();
    if (k->role == SEEKS)
        s_teacher.goes();
    if (!among(s_room))
        return;
    if (!k->on && wants())
        begins(k->role == TELLS);
    if (!k->on)
        return;
    if (lastly::now())
        return figure();
    if (k->mood == HUNTING)
        k->spot = { s_room, her()[0], her()[2] };            /* it saw which door she took */
    if (k->role != CRIES && k->is.room == s_room && k->mood == CALM)          /* never right before her when the door opens: then it has gone on a bit further already */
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
    if (k->role == CRIES)                                       /* she cries again, or still */
        k->mood = CALM, k->part = 0, k->alert = 0.0f, k->heading = std::atan2(stops().front().toX - k->is.x, stops().front().toZ - k->is.z);
    if (float to[3]; k->role == CRIES && soothes::done() && whereHe(to))
        k->heading = std::atan2(to[0] - k->is.x, to[2] - k->is.z);
    figure();
    if (s_log)
        std::fprintf(stderr, "ror15hide %d she comes from %d to %d, it is %s in %d at %.0f %.0f\n", gameStep(), from, s_room, NAMES[k->mood], k->is.room, (double)k->is.x, (double)k->is.z);
}

/* The one who cries is past: Jennifer has gone through one of the doors. The crying goes on behind it for a moment, then it stops, and somebody knocks. Now it counts. */
int s_past;
void rehearses()
{
    if (s_knocks > 0 && s_knocks++ % 34 == 0)
    {
        const float at[3] = { s_kids[SEEKS].is.x, her()[1] - 90.0f, s_kids[SEEKS].is.z };
        ears::How   how;
        how.loud = 58.0f, how.near = 400.0f, how.far = 2600.0f, how.pitch = 0.96f;
        ears::plays("ev11_knock_wall", at, how);
        if (s_knocks > 34 * 3)
            s_knocks = 0;
    }
    if (tricks::rehearsed() || !s_kids[CRIES].on || !among(s_room) || s_room == HALLWAY)
    {
        s_past = 0;
        return;
    }
    if (++s_past < 4 * SECOND)
        return;
    s_past = 0;
    k = &s_kids[CRIES];
    silent();
    k = s_kids;
    tricks::rehearsed(true);
    s_knocks = 1;
    std::fprintf(stderr, "ror15hide %d the rehearsal is over: she was heard %d times\n", gameStep(), s_kids[CRIES].times);
}

/* It is over with his seeking (lastly::due): none of them is before her eyes any more, there are the three knocks again, and now he hides. */
void turnsRound()
{
    static int s_wait;
    const Kid &he = s_kids[SEEKS];
    if (!lastly::on() || lastly::now() || !he.on || !among(s_room) || kept::way() != 0 || kept::busy())
    {
        s_wait = 0;
        return;
    }
    lastly::rooms(s_room, he.mood == HUNTING || he.mood == FOUND);
    if (!lastly::due() || he.mood != CALM || std::any_of(std::begin(s_kids), std::end(s_kids), [](const Kid &one) { return one.on && one.is.room == s_room; }))
        s_wait = 0;
    else if (++s_wait > 3 * SECOND)
    {
        s_wait = 0;
        each([] {
            silent();
            k->body.goes();
            k->anew();
        });
        tricks::bolts(false);
        lastly::turns();
        s_knocks = 1;
    }
}

void ends()
{
    each([] {
        silent();
        k->body.goes();
        k->anew();
    });
    s_teacher.goes();
    begs::ends();
    lastly::ends();
    s_heard = {};
    tricks::dries();
    s_past = s_knocks = 0;
    s_room = -1;
}
} // namespace

namespace
{
bool anybody() { return std::any_of(std::begin(s_kids), std::end(s_kids), [](const Kid &one) { return one.on; }); }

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

/* She has heard him: there, or behind that door. The map shows it (hunt.cpp). */
void hears()
{
    if (k->role != SEEKS)
        return;
    s_heard = k->is;
    int side = 0;
    if (k->is.room != s_room)
        if (const Passage *p = next(s_room, k->is.room, &side); p != nullptr)
            s_heard = { p->rooms[1 - side], p->at[1 - side][0], p->at[1 - side][1] };
}

void sound(const char *name, float loud, float pitch)
{
    float       at[4];
    const float left_ = comesThrough(at) * loud * (kept::puzzle() ? 1.2f + 2.0f * std::clamp(1.0f - flat(k->is.x, k->is.z, s_all.guard[0], s_all.guard[1]) / 600.0f, 0.0f, 1.0f) : dens::hidden() >= 0 ? 1.6f : 1.0f);      /* she holds her breath and listens; locked in she has to hear whether he is near or far off */
    GamSndMan  &all = g_gamMan.m_sndMan;
    const int   id = left_ >= 1.0f ? all.getSeID(name) : 0;
    if (id == 0)
        return;
    GamSndEntry how = {};
    how.m_near = 150, how.m_far = (u_short)s_all.step_far, how.m_nearVol = (u_short)std::clamp(left_, 0.0f, 127.0f), how.m_farVol = 0;
    int left = 0, right = 0;
    gamSnd3dVolume(all.m_mode, at, &how, &left, &right, 100.0f);
    if (left + right > 0)
        all.playSE((u_int)id, left, right, pitch, 0, 0, 0), hears();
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
    if (same && k->role == SEEKS && tricks::wet() && (k->ear.trail += gone) > (k->runs ? 88.0f : 48.0f))        /* evenly by the way he goes: his feet come down in pairs */
    {
        const float side = (k->ear.left = !k->ear.left) ? 8.0f : -8.0f;
        tricks::treads(k->is.room, k->is.x + std::cos(k->heading) * side, k->is.z - std::sin(k->heading) * side, k->heading, k->ear.left);
        k->ear.trail = 0.0f;
    }
    if (foot)
    {
        k->ear.steps++;
        if (k->role == SEEKS && tricks::wet())
            sound("wo_jfs_out_water", s_all.step_loud * 0.8f, s_all.step_high);
        if (k->role == SEEKS && k->ear.steps % 2 == 0 && lost::hisLoud() > 0)       /* everything she has thrown lies in his pocket */
            sound("wo_broke_dish", s_all.pocket_loud * (0.75f + 0.25f * (float)lost::hisLoud()), 1.75f + 0.1f * (float)(k->ear.steps % 3)), k->ear.rattles++;
        sound(k->runs ? "wo_footstep_run_wood" : k->ear.steps % 2 != 0 ? "wo_jfs_in_wood_floor" : "wo_jfs_in_wood_floor_2", s_all.step_loud * (k->runs ? 1.5f : 1.0f), s_all.step_high);
    }
    if (const int board = tricks::board(k->is.room, k->is.x, k->is.z); board != std::exchange(k->ear.board, board) && board >= 0)      /* under his feet as well: so she knows how far he is */
    {
        tricks::trod(board);
        float       at[4];
        const float left = comesThrough(at) * tricks::creaks()[0] * (dens::hidden() >= 0 || kept::puzzle() ? 1.4f : 1.0f);
        ears::How   how;
        how.loud = std::min(left, 127.0f), how.far = s_all.step_far, how.pitch = 1.05f + 0.05f * (float)(board % 3);
        if (left >= 1.0f)
            ears::plays("ev5_creak_floor", at, how);
        k->ear.creaks++;
    }
    if (std::exchange(k->ear.opens, false))
        k->ear.doors++, sound("wo_open_door_o", s_all.door_loud * 0.8f, 1.05f);
    if (k->ear.shuts > 0 && --k->ear.shuts == 0)
        sound("wo_wood_door_close", s_all.door_loud, 1.05f);
}

} // namespace

void step()
{
    cuts::step();
    soothes::watch();
    if (lost::withGirl() && g_gamMan.m_pcPtr != nullptr && !(playing() && girlStays() && soothes::done()))      /* she isn't there any more: the ribbon is Jennifer's again, the rabbit wants it */
        lost::toGirl(false);
    if (!playing())
    {
        lamp::step(false);
        if (anybody())
            ends();
        ajar::ends();
        dens::ends();
        kept::ends();
        sick::ends();
        return;
    }
    if (s_fresh)                                                /* the chapter from its beginning, not out of a save */
    {
        s_fresh = s_still = s_blind = false;
        each([] { k->times = k->met = 0; });
        g_sequence.m_bits[FLAGS >> 5] = 0;
        soothes::word(0);
        luck::begins();
        sick::ends();
        ends();
    }
    reads();
    lamp::step(on());
    doors();
    const int now = g_sequence.m_global[STEP];
    ajar::step(s_all, s_all.who[SEEKS].name, on() && now >= s_all.from && now < s_all.until, s_still);
    const bool stands = (g_gamMan.m_flags2 & 3) == 0 && g_magSystem.m_scene.m_pc.m_actor != nullptr;            /* else the rooms change now, and there are no walls to ask */
    dens::watches(stands && dens::busy() && here() && !wallBetween(k->body.at(), her()) ? k->body.at() : nullptr);
    const int  held = kept::way();
    const bool dark = kept::busy();
    kept::step(open());
    if (kept::way() != 0 && dark && k->on && s_room != kept::ROOM && g_gamMan.getWrdNo() == kept::ROOM)      /* and it is out there now */
    {
        k->anew();
        k->on = true, k->is = kept::way() == 1 || kept::puzzle() ? Place{ HALLWAY, s_all.guard[0], s_all.guard[1] } : Place{ 197, 100.0f, -20.0f };
    }
    if (kept::wakesHere() && k->on && k->is.room == kept::ROOM)             /* he had her in this very room: he has gone out meanwhile */
    {
        k->anew();
        k->on = true, k->is = kept::way() == 1 || kept::puzzle() ? Place{ HALLWAY, s_all.guard[0], s_all.guard[1] } : Place{ 197, 100.0f, -20.0f };
        k->body.hides(true);
    }
    if (held != 0 && kept::way() == 0)                          /* she is out: a moment for her */
        k->calm = 5 * SECOND, k->part = 0, k->mood = CALM, halts(), onwards();
    leafOfKept();
    sick::step(playing() && on() && g_gamMan.getWrdNo() == sick::ROOM && (!kept::busy() || kept::puzzle()), kept::puzzle());
    dens::step(open() && !lastly::now() && k->on && !kept::busy() && !kept::puzzle() && !sick::busy() && among(g_gamMan.getWrdNo()));
    if ((g_gamMan.m_flags2 & 3) != 0 || g_magSystem.m_scene.m_pc.m_actor == nullptr)           /* the rooms change now */
    {
        s_teacher.goes();
        return each([] { k->body.goes(); });
    }
    if (!on() || (!open() && !among(g_gamMan.getWrdNo())))
    {
        if (anybody())
            ends();
        return;
    }
    if (g_gamMan.getWrdNo() != s_room)
    {
        const int from = s_room;
        s_room = g_gamMan.getWrdNo();
        if (lastly::found())                                    /* one door later */
        {
            each([] { k->body.goes(), k->anew(); });
            lastly::leaves();
        }
        each([&] { entered(from); });
    }
    if (gameStep() == s_last)
        return;
    s_last = gameStep();
    if (among(s_room))
        each([] {
            if (k->on && !wants() && (k->role != SEEKS || !among(k->is.room)))
            {
                silent();
                k->body.goes();
                k->anew();
            }
            else if (!k->on && wants())
            {
                begins(true);
                figure();
            }
        });
    const Kid &girl = s_kids[CRIES];
    const bool seen = girl.on && girl.is.room == s_room && girl.body.there() && !lastly::now();
    soothes::step(seen ? &girl.body : nullptr);
    soothes::holds(seen && soothes::done() ? &girl.body : nullptr);
    if (!anybody())
        return;
    if ((int)g_magSystem.m_scene.m_menu_id != -1 || (g_gamMan.m_flags & 0x10000) != 0 || sceneRuns())       /* her bag, a text, a scene: it waits */
        return;
    const auto began = std::chrono::steady_clock::now();
    each([] {
        if (!k->on)
            return;
        falls();
        if (!s_still && !kept::busy())
            thinks();
        if (k->role == SEEKS)
            looksIn();
        if (here())
        {
            eyes();
            k->body.step();
            place(k->body.at()[0], k->body.at()[2]);
            k->heading = k->body.heading();
        }
        sounds();
    });
    tricks::step();
    if (!s_still)
        rehearses(), turnsRound();
    if (const Kid &he = s_kids[SEEKS], &she = s_kids[TELLS]; he.on && she.on && he.is.room == s_room && she.is.room == s_room)
        s_closest = std::min(s_closest, flat(he.is.x, he.is.z, she.is.x, she.is.z));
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
    if (begs::pad(six) || soothes::pad(six) || lamp::pad(six) || lastly::pad(six) || kept::pad(six) || dens::pad(six) || tricks::pad(six))
        return;
    constexpr unsigned char R1 = 0x08;                          /* a button that is down is a bit that is 0 */
    if (playing() && std::any_of(std::begin(s_kids), std::end(s_kids), [](const Kid &one) { return one.on && one.is.room == s_room && one.body.there(); }))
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
    if (s_moreToo)                                              /* the lamp can go both ways: it is as she left it */
        soothes::word(s_more);
    s_moreToo = false;
    soothes::trusts();
    s_before = 0;
    sick::ends();
    ends();
    ajar::ends();
}

void dies()
{
    if (playing())
        s_before = g_sequence.m_bits[FLAGS >> 5], s_more = soothes::word(), s_moreToo = true;
}

bool nears(float *at)
{
    int side = 0;
    if (!playing() || !on() || !whereHe(at))
        return false;
    const int       to = s_kids[SEEKS].is.room;
    const Passage *p = to != s_room ? next(s_room, to, &side) : nullptr;
    return to == s_room || (p != nullptr && (p->rooms[0] == to || p->rooms[1] == to));
}

bool heard(int *room, float *at)
{
    if (!open() || s_heard.room == 0)
        return false;
    *room = s_heard.room, at[0] = s_heard.x, at[1] = s_heard.z;
    return true;
}

bool girlStays() { return open() && !lastly::found() && !lastly::gone(); }

DogActor *doorLeafOf(unsigned oid) { return leafActor(oid); }

bool letIn() { return playing() && on() && flag(OPEN); }

/* ---- tests ---- */
bool order(const std::string &line, std::string *more)
{
    std::istringstream in(line);
    std::string        verb, word;
    in >> verb;
    if (verb == "open" || verb == "shut")                       /* and the rehearsal is behind her */
        flag(OPEN, verb == "open"), tricks::rehearsed(true);
    else if (verb == "rehearsal")                               /* not yet: she comes in for the first time */
        ends(), tricks::rehearsed(false);
    else if (verb == "tells" || verb == "cries")      /* tells at ROOM X Z [facing X Z] and so on: the same for another child */
    {
        std::string rest;
        std::getline(in, rest);
        k = &s_kids[verb == "tells" ? TELLS : CRIES];
        const bool good = order(rest, more);
        k = s_kids;
        return good;
    }
    else if (verb == "lost")                                    /* lost N: she has got away from him so often */
    {
        int n = 1;
        in >> n;
        tricks::lost(n);
    }
    else if (verb == "caught")                                  /* caught N: it has had her so often, and she is free */
    {
        int n = 1;
        in >> n;
        kept::times(n);
    }
    else if (verb == "used")                                    /* used DEN: this place has worked before */
    {
        in >> word;
        for (std::size_t i = 0; i < dens::all().size(); i++)
            if (dens::all()[i].name == word)
                dens::worked((int)i);
    }
    else if (verb == "comforted")                               /* the crying girl has got something of hers */
        soothes::flag(soothes::COMFORTED, true);
    else if (verb == "over")                                    /* she has found him, and one door later: they are gone for good */
        for (const int i : { lastly::TURNED, lastly::FOUND, lastly::GONE })
            flag(i, true);
    else if (verb == "turns")                                   /* turns [DEN]: he hides now, there where she has hidden */
    {
        if (in >> word)
            for (std::size_t i = 0; i < dens::all().size(); i++)
                flag(dens::USED + (int)i, dens::all()[i].name == word);
        ends();
        lastly::turns();
        s_knocks = 1;
    }
    else if (verb == "lamp")                                    /* lamp out | lit | read | unread */
        return lamp::order(in, more);
    else if (verb == "bolt")                                    /* bolt shut | drawn */
        in >> word, tricks::bolts(word == "shut");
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
        sick::forgets();
        tricks::forgets();
        for (int i = lastly::TURNED; i < lastly::SEEN + 4; i++)
            flag(i, false);
        soothes::word(0);
        each([] { k->times = k->met = k->ear.rattles = k->ear.creaks = 0; });
        s_closest = 9999.0f;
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
    else if (verb == "sick")                                    /* sick new | key | right | bed | up: the puzzle in the Sickroom */
        return sick::order(in, more);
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
        k->body.comes(s_all.who[k->role].name, at, heading);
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
        return *more = "hide open | shut | new | rehearsal | lost N | caught N | turns [DEN] | over | comforted | lamp out|lit|read|unread | used DEN | bolt shut|drawn | tells ORDER | cries ORDER | still on|off | blind on|off | at ROOM X Z [facing X Z] | seeks ROOM X Z | stop N | sick ...", false;
    return true;
}

/* In the Sick Bay a lamp burns over a paper, in chapter 1 only, and there the room was always shut: its two lines were left in Japanese. */
const char *words(const char *text)
{
    const char *lamps = lamp::reads(text);
    return lamps != nullptr ? lamps : text;
}

void facts(std::map<std::string, std::string> *f)
{
    const auto number = [&](const char *name, double v) {
        char out[32];
        std::snprintf(out, sizeof(out), "%.2f", v);
        (*f)[std::string("hide.") + name] = out;
    };
    const bool she = g_magSystem.m_scene.m_pc.m_actor != nullptr;       /* between two rooms there is nobody to measure from */
    static const char *const DOES[] = { "stands", "walks", "runs", "turns", "looks", "startled", "peeks", "closes", "laughs", "cries", "sits", "rises", "asks", "takes" };
    begs::facts(f);
    soothes::facts(f);
    lamp::facts(f);
    luck::facts(f);
    ajar::facts(f);
    dens::facts(f);
    kept::facts(f);
    sick::facts(f);
    tricks::facts(f);
    lastly::facts(f);
    for (const Kid &one : { std::cref(s_kids[TELLS]), std::cref(s_kids[CRIES]) })
    {
        const std::string who = &one == &s_kids[TELLS] ? "tells" : "cries";
        (*f)[who] = one.on ? NAMES[one.mood] : "nobody";
        (*f)[who + ".room"] = std::to_string(one.on ? one.is.room : -1);
        (*f)[who + ".x"] = std::to_string((int)one.is.x);
        (*f)[who + ".z"] = std::to_string((int)one.is.z);
        (*f)[who + ".times"] = std::to_string(one.times);
        (*f)[who + ".alert"] = std::to_string(one.alert).substr(0, 4);
        (*f)[who + ".far"] = she && one.on && one.is.room == s_room ? std::to_string((int)flat(one.is.x, one.is.z, her()[0], her()[2])) : "-1";
        (*f)[who + ".stop"] = std::to_string(one.stop);
        (*f)[who + ".aside"] = one.aside > 0 ? "yes" : one.aside < 0 ? "waits" : "no";
        (*f)[who + ".does"] = one.on && one.is.room == s_room && one.body.there() ? DOES[one.body.does()] : "unseen";
    }
    (*f)["hide.apart"] = s_kids[SEEKS].on && s_kids[TELLS].on && s_kids[SEEKS].is.room == s_kids[TELLS].is.room ? std::to_string((int)flat(s_kids[SEEKS].is.x, s_kids[SEEKS].is.z, s_kids[TELLS].is.x, s_kids[TELLS].is.z)) : "9999";
    (*f)["hide.closest"] = std::to_string((int)s_closest);
    (*f)["hide.knows"] = k->knows ? "yes" : "no";
    (*f)["hide.file"] = s_wrong.empty() ? "good" : "wrong in line " + s_wrong;
    (*f)["hide.mood"] = k->on ? NAMES[k->mood] : "nobody";
    (*f)["hide.does"] = here() ? DOES[k->body.does()] : "unseen";
    number("stop", (double)k->stop);
    number("sees", (double)(s_all.sees * eased() * lamp::sight(k->is.room)));        /* cm, where he is now */
    if (she && here())                                          /* how far its face points past her, in degrees */
        number("gaze", std::fabs(std::remainder((double)(k->body.faces() - std::atan2(her()[0] - k->is.x, her()[2] - k->is.z)), 6.2831853)) * 57.29578);
    number("room", k->on ? k->is.room : -1);
    number("steps", k->ear.steps);
    number("doors", k->ear.doors);
    number("rattles", k->ear.rattles);
    number("creaked", k->ear.creaks);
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
    number("clear", she && here() && !wallBetween(k->body.at(), her()));             /* nothing stands between */
    number("far", she && here() ? flat(k->is.x, k->is.z, her()[0], her()[2]) : -1.0);
    if (const GamObjRec *rec = playing() ? entry(3009) : nullptr; rec != nullptr)
        (*f)["hide.door"] = (rec->m_flags & LOCKED) != 0 ? "locked" : "open";
    if (const GamObjRec *rec = playing() ? entry(3037) : nullptr; rec != nullptr)
        (*f)["hide.behind"] = rec->m_2c < 0 ? "nowhere" : "rooms";
}
} // namespace ror15::hide
