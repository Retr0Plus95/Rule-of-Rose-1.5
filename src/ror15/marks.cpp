/* The buttons of the last seconds, with a save for every second of them (no ROM counterpart).
 *
 * A piece is a stretch of reads without a hole in it. When nothing is pressed for five seconds it waits: standing around isn't kept, however long it
 * lasts, so nothing grows meanwhile. When something is pressed again it goes on, if she still stands there and nobody is near; otherwise a new piece
 * begins, with the last save before that. The old one stays until then: what was wrong is mostly right before somebody stopped to write.
 *
 * A piece is cut at its front to what a mark would keep, so it is never longer than some minutes. */
#include "ror15/marks.h"
#include "ror15/feel.h"
#include "ror15/ror15.h"
#include "ror15/session.h"
#include "ror15/truth.h"

#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <sstream>

namespace ror15::marks
{
namespace
{
constexpr int SECOND = 30;                              /* reads */
constexpr int KEEPS = 30 * SECOND, AFTER = 2 * SECOND;  /* AFTER: what came of the last press */
constexpr int WAITS = 5 * SECOND, WAITS_FOR_THEM = 20 * SECOND;         /* somebody is near: they go on meanwhile */
constexpr int FURTHER = 25 * SECOND;                    /* so much more, when she stood still then: from standing it goes the same way again */
constexpr int MOST = 300 * SECOND;                      /* a scene of five minutes, and nothing was pressed */
constexpr int WAY = SECOND / 2;                         /* her place is written down so often */
constexpr int CALM = 8;                                 /* she stands, and nothing is pressed */
constexpr int LEADS = 20;                                /* a save out of a run: so long she is led along the way of then, until she runs again */
constexpr int BLENDS = 3 * SECOND;                      /* one motion still goes over into the next: known for so long from the beginning on */
constexpr float ANOTHER = 40.0f;                        /* cm: that is another way */

struct Read
{
    long          ever;                                 /* its number since the game was started: a piece can have holes in it */
    unsigned char pad[6], view;
    bool          listens, here, blends;                /* here: she is in the room, not between two; blends: her last motion still goes over into this one */
    short         chapter, room;
    float         mouse[2], at[2], turn, look[2];
};
struct Point
{
    long                        at;                     /* the read that comes after it */
    bool                        calm;                   /* she stood still, and nothing was pressed */
    std::shared_ptr<const void> save;
};
struct Piece
{
    std::deque<Read>  reads;
    std::deque<Point> points;
    long              first = 0, did = -1;              /* did: the last read with something in it */
    long              end() const { return first + (long)reads.size(); }
    const Read       &of(long at) const { return reads[(std::size_t)(at - first)]; }
};
Piece  s_piece, s_next;                                 /* s_next: only the last save and what came after it, while s_piece waits */
bool   s_waits = true, s_broken = true, s_else;         /* s_broken: nothing goes on from s_piece; s_else: something happened by itself meanwhile */
int    s_idle, s_still, s_lost, s_seen = -1;            /* reads: nothing pressed; nor moved; pressed where no save leads to */
Read   s_last;
double s_spent;                                         /* seconds, in here */
long   s_reads;

struct Clock
{
    std::chrono::steady_clock::time_point began = std::chrono::steady_clock::now();
    ~Clock() { s_spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(); }
};

bool pressed(const unsigned char *pad)                  /* a stick at rest trembles a little */
{
    return pad[0] != 0xff || pad[1] != 0xff || std::any_of(pad + 2, pad + 6, [](unsigned char c) { return c <= 0x67 || c >= 0x97; });
}

bool somebodyNear()
{
    for (const EmyMain *emy : g_emyManager.m_emy)
        if (u_short life = 0; emy != nullptr && g_gamMan.getAchr(emy->m_oid) != nullptr)
        {
            g_gamMan.getObjParam(emy->m_oid, 0x1b, &life);
            if (life > 0)
                return true;
        }
    return false;
}

bool changesRoom()
{
    return (g_gamMan.m_flags2 & 3) != 0 || g_gamMan.m_wrdNo < 0;
}

Read now(const unsigned char *pad)
{
    Read r = {};
    std::copy_n(pad, 6, r.pad);
    r.view = (unsigned char)feel().view;
    r.listens = controlFrame() != s_seen;
    s_seen = controlFrame();
    r.chapter = (short)g_gamMan.m_chapter;
    r.room = (short)g_gamMan.m_wrdNo;
    if (const DogActor *her = g_gamMan.m_pcPtr != NULL ? g_magSystem.m_scene.m_pc.m_actor : nullptr; her != nullptr)
    {
        r.here = true;
        r.at[0] = her->m_trans[0];
        r.at[1] = her->m_trans[2];
        r.turn = her->m_rotate[1];
        r.blends = g_magSystem.m_scene.m_pc.isBlendIn();
    }
    viewLooks(&r.look[0], &r.look[1]);
    return r;
}

/* Something is pressed again. True: the same piece goes on. */
bool wakes(const Read &r)
{
    const bool on = !s_broken && !s_else && !s_piece.reads.empty() && s_piece.reads.back().room == r.room && s_piece.reads.back().chapter == r.chapter &&
                    std::hypot(s_piece.reads.back().at[0] - r.at[0], s_piece.reads.back().at[1] - r.at[1]) < 1.0f && !somebodyNear();
    if (!on)
    {
        if (s_next.points.empty())
            return false;                               /* a scene, a menu: there is no save to begin with yet */
        s_piece = std::move(s_next);
        s_lost = 0;
    }
    s_next = Piece();
    s_waits = s_broken = false;
    return on;
}

void waits(bool broken)
{
    s_waits = true;
    s_broken = s_broken || broken;
    s_else = false;
    s_next = Piece();
}

const Point &begin(const Piece &p)
{
    const long   want = p.did + 1 - KEEPS;
    const Point *last = &p.points.front(), *calm = nullptr;
    for (const Point &one : p.points)
        if (one.at <= want)
        {
            last = &one;
            calm = one.calm ? &one : calm;
        }
    return calm != nullptr && last->at - calm->at <= FURTHER ? *calm : *last;
}

void cut(Piece &p, long from)                           /* what no mark would keep any more */
{
    while (p.points.size() > 1 && p.points.front().at < from)
        p.points.pop_front();
    while (p.first < p.points.front().at && !p.reads.empty())
    {
        p.reads.pop_front();
        p.first++;
    }
}

/* Would a mark of now take this one along? What was drawn then is kept so long. */
bool needs(long ever)
{
    for (const Piece *p : { &s_piece, &s_next })
        if (!p->reads.empty() && ever >= p->reads.front().ever && ever <= p->reads.back().ever)
        {
            const auto at = std::lower_bound(p->reads.begin(), p->reads.end(), ever, [](const Read &r, long one) { return r.ever < one; });
            if (at != p->reads.end() && at->ever == ever)
                return true;
        }
    return false;
}

std::string number(float v)                             /* to the last bit: at a wall that decides on which side she slides off */
{
    char words[24];
    std::snprintf(words, sizeof(words), "%.9g", (double)v);
    return words;
}
} // namespace

void read(const unsigned char *pad)
{
    const Clock clock;
    Read        r = now(pad);
    const bool  does = pressed(pad);
    r.ever = s_reads + 1;
    truth::reads(r.ever);
    if (s_reads % SECOND == 0)
        truth::lets(needs);
    s_still = !does && std::hypot(s_last.at[0] - r.at[0], s_last.at[1] - r.at[1]) < 0.1f && std::fabs(s_last.look[0] - r.look[0]) + std::fabs(s_last.turn - r.turn) < 0.001f ? s_still + 1 : 0;
    s_idle = does ? 0 : s_idle + 1;
    s_last = r;
    s_reads++;
    s_else = s_else || (s_waits && (sceneRuns() || changesRoom()));
    if (s_waits && does)
        wakes(r);
    Piece &into = s_waits ? s_next : s_piece;
    if (into.points.empty())
    {
        s_lost += does;
        return;
    }
    into.reads.push_back(r);
    if (does)
        into.did = into.end() - 1;
    if (into.reads.size() > MOST)
    {
        if (into.points.size() > 1)
            cut(into, into.points[1].at);
        else if (s_waits)
            s_next = Piece();
        else
            waits(true);
    }
    if (!s_waits && s_idle >= WAITS && !sceneRuns() && !changesRoom() && (r.listens || g_magSystem.m_scene.m_menu_id != -1) && (s_idle >= WAITS_FOR_THEM || !somebodyNear()))
        waits(false);
}

void turned(float right, float down)
{
    if (std::fabs(right) + std::fabs(down) < 0.0002f)
        return;
    const Clock clock;
    s_idle = s_still = 0;
    if (s_waits && wakes(s_last))
        s_piece.reads.push_back(s_last);                /* the read that was just there: nobody had pressed anything yet */
    if (s_waits || s_piece.reads.empty())
        return;
    s_piece.reads.back().mouse[0] += right;
    s_piece.reads.back().mouse[1] += down;
    s_piece.did = s_piece.end() - 1;
}

bool wants()
{
    return s_still == CALM;
}

void stands(std::shared_ptr<const void> save)
{
    const Clock clock;
    if (s_waits)
        s_next = Piece();
    Piece &into = s_waits ? s_next : s_piece;
    into.points.push_back({ into.end(), s_still >= CALM, std::move(save) });
    if (!s_waits)
        cut(into, begin(into).at);
}

void breaks()
{
    waits(true);
}

int lasts()
{
    if (s_piece.points.empty() || s_piece.did < 0)
        return 0;
    return std::max((int)((s_piece.did + 1 - begin(s_piece).at) / SECOND), 1);
}

bool kept(Kept *out, bool toNow)
{
    if (s_piece.points.empty() || s_piece.did < 0)
        return false;
    const Piece &p = s_piece;
    const Point &from = begin(p);
    const long   a = from.at, b = toNow ? p.end() : std::min(p.end(), p.did + 1 + AFTER);
    if (b <= a)
        return false;
    std::string pad, mouse, views, doors, way, runs, blends;
    char        words[96];
    long        turnedAt = -2;
    for (long i = a, same = a; i < b; i++)
    {
        const Read &r = p.of(i);
        const int   n = (int)(i - a);
        if (i + 1 == b || std::memcmp(r.pad, p.of(i + 1).pad, 6) != 0)
        {
            std::snprintf(words, sizeof(words), "%s%02x%02x%02x%02x%02x%02x*%ld", pad.empty() ? "" : ",", r.pad[0], r.pad[1], r.pad[2], r.pad[3], r.pad[4], r.pad[5], i + 1 - same);
            pad += words;
            same = i + 1;
        }
        if (r.mouse[0] != 0.0f || r.mouse[1] != 0.0f)   /* 12:0.01 0.002 0.013 0.001,40:... */
        {
            mouse += turnedAt == i - 1 ? " " : (mouse.empty() ? "" : ",") + std::to_string(n) + ":";
            mouse += number(r.mouse[0]) + " " + number(r.mouse[1]);
            turnedAt = i;
        }
        if (i == a || r.view != p.of(i - 1).view)
            views += (views.empty() ? "" : ",") + std::to_string(n) + " " + std::to_string((int)r.view);
        if (i > a && (r.room != p.of(i - 1).room || r.chapter != p.of(i - 1).chapter))
        {
            long there = i;
            while (there < b && !(p.of(there).listens && p.of(there).room == r.room))
                there++;
            if (r.room >= 0 && there < b)
                doors += (doors.empty() ? "" : ",") + std::to_string(n) + " " + std::to_string(there - a) + " " + std::to_string(r.chapter) + " " + std::to_string(r.room);
        }
        if (n < BLENDS && r.here && r.blends)
            blends += (blends.empty() ? "" : ",") + std::to_string(n);
        if (!from.calm && n < LEADS && r.here)
            runs += (runs.empty() ? "" : ",") + std::to_string(n) + " " + number(r.at[0]) + " " + number(r.at[1]) + " " + number(r.turn) + " " + number(r.look[0]);
        if (r.here && (n % WAY == 0 || i + 1 == b))
        {
            std::snprintf(words, sizeof(words), "%s%d %d %d %.1f %.1f %.2f %.3f", way.empty() ? "" : ",", n, r.chapter, r.room, (double)r.at[0], (double)r.at[1], (double)r.turn, (double)r.look[0]);
            way += words;
        }
    }
    out->save = from.save;
    out->pad = pad;
    out->reads.clear();
    for (long i = a; i < b; i++)
        out->reads.push_back(p.of(i).ever);
    out->more = { { "views", views }, { "way", way }, { "feel", feelNumbers() }, { "stood", std::to_string(std::max(0L, (long)s_idle - (b - p.did - 1)) / SECOND) } };
    out->more.emplace_back("blends", blends);
    if (!mouse.empty())
        out->more.emplace_back("mouse", mouse);
    if (!doors.empty())
        out->more.emplace_back("doors", doors);
    if (!runs.empty())
        out->more.emplace_back("runs", runs);
    if (s_lost > 0)
        out->more.emplace_back("lost", std::to_string((s_lost + SECOND - 1) / SECOND));
    if (const std::string its = session::here(s_idle); !its.empty())
        out->more.emplace_back("session", its);
    return true;
}

float cost()
{
    return s_reads > 0 ? (float)(s_spent / (double)s_reads * 1e6) : 0.0f;
}

int size()
{
    constexpr std::size_t SAVE = 0x3000 + 600;
    return (int)(((s_piece.reads.size() + s_next.reads.size()) * sizeof(Read) + (s_piece.points.size() + s_next.points.size()) * SAVE) / 1024);
}

/* ---- the same again ---- */

namespace
{
struct Turn { int at; float right, down; };
struct Look { int at, view; };
struct Door { int from, to, chapter, room; };
struct Place { int at, chapter, room; float x, z; };
struct Run { int at; float x, z, turn, look; };
struct Playing
{
    std::vector<Turn>  mouse;
    std::vector<Look>  views;
    std::vector<Door>  doors;
    std::vector<Place> way;
    std::vector<Run>   runs;
    std::vector<int>   blends;
    bool               knowsBlends = false;             /* older marks don't */
    float              look[2] = {}, turn[2] = {};
    bool               looks = false;
    int                at = -1, waited = 0, seen = -1;
    std::string        breath, eases, missed;
};
std::unique_ptr<Playing> s_playing;
Again                    s_again;

template <class What> void each(const std::string &line, What &&what)    /* what stands between two commas */
{
    std::istringstream in(line);
    for (std::string one; std::getline(in, one, ',');)
        what(one);
}
} // namespace

bool belongs(const std::string &name)
{
    static const char *const NAMES[] = { "looks", "breath", "views", "way", "feel", "stood", "mouse", "doors", "runs", "lost", "session", "blends", "eases", "truth" };
    return std::find(std::begin(NAMES), std::end(NAMES), name) != std::end(NAMES);
}

void plays(const Lines &lines)
{
    s_playing.reset();
    s_again = Again();
    auto its = std::make_unique<Playing>();
    bool any = false;
    for (const auto &[name, line] : lines)
    {
        any = any || name == "looks" || name == "way" || name == "mouse";
        if (name == "looks")
            its->looks = std::sscanf(line.c_str(), "%f %f", &its->look[0], &its->look[1]) == 2;
        else if (name == "breath")
            its->breath = line;
        else if (name == "eases")
            its->eases = line;
        else if (name == "views")
            each(line, [&](const std::string &one) { if (Look v; std::sscanf(one.c_str(), "%d %d", &v.at, &v.view) == 2) its->views.push_back(v); });
        else if (name == "doors")
            each(line, [&](const std::string &one) { if (Door d; std::sscanf(one.c_str(), "%d %d %d %d", &d.from, &d.to, &d.chapter, &d.room) == 4) its->doors.push_back(d); });
        else if (name == "runs")
            each(line, [&](const std::string &one) { if (Run r; std::sscanf(one.c_str(), "%d %f %f %f %f", &r.at, &r.x, &r.z, &r.turn, &r.look) == 5) its->runs.push_back(r); });
        else if (name == "blends")
        {
            its->knowsBlends = true;
            each(line, [&](const std::string &one) { its->blends.push_back(std::atoi(one.c_str())); });
        }
        else if (name == "way")
            each(line, [&](const std::string &one) { if (Place p; std::sscanf(one.c_str(), "%d %d %d %f %f", &p.at, &p.chapter, &p.room, &p.x, &p.z) == 5) its->way.push_back(p); });
        else if (name == "mouse")
            each(line, [&](const std::string &one) {
                const std::size_t  colon = one.find(':');
                int                at = std::atoi(one.c_str());
                std::istringstream in(colon == one.npos ? "" : one.substr(colon + 1));
                for (Turn t = { at, 0.0f, 0.0f }; in >> t.right >> t.down; t.at++)
                    its->mouse.push_back(t);
            });
    }
    if (any)
        s_playing = std::move(its);
}

/* Standing she turns round on the spot when the stick is pulled back, but not while she still comes to rest. The save knows nothing of that. */
bool blends(bool now)
{
    if (s_playing == nullptr || !s_playing->knowsBlends || s_playing->at < 0 || s_playing->at >= BLENDS)
        return now;
    return std::binary_search(s_playing->blends.begin(), s_playing->blends.end(), s_playing->at);
}

bool playing()
{
    return s_playing != nullptr;
}

int next()
{
    if (s_playing == nullptr)
        return 1;
    Playing   &p = *s_playing;
    const bool listens = controlFrame() != p.seen;
    p.seen = controlFrame();
    int by = 1;
    for (Door &d : p.doors)
    {
        const bool there = g_gamMan.m_chapter == d.chapter && g_gamMan.m_wrdNo == d.room && listens;
        if (there && p.at + 1 >= d.from && p.at + 1 < d.to)             /* the room was there sooner this time */
            by = d.to - p.at;
        else if (!there && p.at + 1 == d.to && p.missed.empty())        /* and here it takes longer */
        {
            if (++p.waited < 20 * SECOND)
                return 0;
            p.missed = std::to_string(d.chapter) + ":" + std::to_string(d.room);
        }
    }
    if (p.at < 0)
    {
        if (p.looks)
            lookFrom(p.look[0], p.look[1]);
        viewGive(p.eases);
        breathGive(p.breath);
    }
    const int was = p.at;
    p.at += by;
    p.waited = 0;
    p.turn[0] = p.turn[1] = 0.0f;
    for (const Turn &t : p.mouse)
        if (t.at > was && t.at <= p.at)
        {
            p.turn[0] += t.right;
            p.turn[1] += t.down;
        }
    for (const Look &v : p.views)
        if (v.at > was && v.at <= p.at)
            editFeel().view = v.view;
    DogActor *her = g_gamMan.m_pcPtr != NULL ? g_magSystem.m_scene.m_pc.m_actor : nullptr;
    for (const Run &r : p.runs)
        if (r.at == p.at && her != nullptr && p.way.front().room == g_gamMan.m_wrdNo)
        {
            const float at[4] = { r.x, her->m_trans[1], r.z, 1.0f };
            g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, at);
            her->m_rotate[1] = r.turn;
            lookFrom(r.look, p.look[1]);
        }
    truth::to(p.at);
    const bool atDoor = std::any_of(p.doors.begin(), p.doors.end(), [&](const Door &d) { return p.at >= d.from - SECOND && p.at < d.to + SECOND; });
    for (const Place &one : p.way)
        if (one.at == p.at && her != nullptr)
        {
            const bool  room = one.chapter == g_gamMan.m_chapter && one.room == g_gamMan.m_wrdNo;
            if (!room && atDoor)
                continue;                               /* a step sooner or later */
            const float off = room ? std::hypot(her->m_trans[0] - one.x, her->m_trans[2] - one.z) : 9999.0f;
            static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
            if (s_log && off >= 1.0f)
                std::fprintf(stderr, "ror15beside %.1f s: %.0f cm, %.0f %.0f instead of %.0f %.0f\n", (double)p.at / SECOND, (double)off, (double)her->m_trans[0], (double)her->m_trans[2], (double)one.x, (double)one.z);
            s_again.known = true;
            s_again.last = off;
            s_again.most = std::max(s_again.most, off);
            if (off > ANOTHER && s_again.parts < 0.0f)
            {
                s_again.parts = (float)p.at / SECOND;
                std::fprintf(stderr, "ror15parts %.1f %.0f\n", (double)s_again.parts, (double)std::min(off, 9999.0f));      /* a film says it from here on */
            }
        }
    return by;
}

void turns(float *right, float *down)
{
    *right = *down = 0.0f;
    if (s_playing != nullptr)
    {
        *right = std::exchange(s_playing->turn[0], 0.0f);
        *down = std::exchange(s_playing->turn[1], 0.0f);
    }
}

void ends(const std::string &id)
{
    if (s_playing != nullptr && s_again.known)
        std::fprintf(stderr, "ror15again %s most %.0f last %.0f parts %.1f%s%s\n", id.c_str(), (double)s_again.most, (double)s_again.last, (double)s_again.parts,
                     s_playing->missed.empty() ? "" : " missed ", s_playing->missed.c_str());
    s_playing.reset();
    truth::ends();
}

Again again()
{
    return s_again;
}
} // namespace ror15::marks
