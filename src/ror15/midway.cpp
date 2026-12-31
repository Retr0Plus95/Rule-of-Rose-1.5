/* A script of a room shuts the doors, brings somebody or a scene, waits, and opens them again. A save has the story's step, its flags and the marks of the
 * doors, but no script that is under way. In 2006 nobody could save there; we can, everywhere. Loaded, the doors stayed shut and nobody came to open them (877). */
#include "ror15/midway.h"
#include "ror15/fightagain.h"
#include "ror15/moments.h"
#include "ror15/ror15.h"

#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/magsystem.h"
#include "rosepan/rosepan_eventtest.h"
#include "sequence/sequence.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <vector>

namespace ror15::midway
{
namespace
{
constexpr unsigned FIRST = 0x8160, MAIN = 0x04000000;       /* where the scripts of an image begin; the number of its main one */
constexpr int      WORDS = 0x200, OURS = 8, SHUT = 7;       /* of the flags; the first ones belong to the machinery; the marks that hold a door shut */

struct Script
{
    unsigned                    id = 0, entry = 0;
    int                         arg = 0, wrote = 0;
    char                        name[9] = {};
    bool                        byRoom = false;             /* the room's or the chapter's main script began it: it does so again whenever she comes in, or is loaded */
    bool                        queued = false;
    std::set<unsigned>          shut, opens;                /* doors: it has shut these, and would open those before it is over */
    std::shared_ptr<const void> before;                     /* the last save from before it, or from before the one that began it */
    long                        since = 0;
};
std::vector<Script>         s_all;
std::vector<int>            s_running;                      /* one can run another at once */
std::shared_ptr<const void> s_calm;
long                        s_clock;
int                         s_step;
u_int                       s_flags[WORDS];

int find(unsigned id, int arg)
{
    for (int i = 0; i < (int)s_all.size(); i++)
        if (s_all[i].id == id && s_all[i].arg == arg)
            return i;
    return -1;
}

Script *running()
{
    return s_running.empty() || s_running.back() < 0 || s_running.back() >= (int)s_all.size() ? nullptr : &s_all[s_running.back()];
}

/* What has changed since the last look was done by whoever ran meanwhile; between two scripts it is the game itself. */
void looks(Script *who)
{
    if (g_sequence.m_bits == nullptr || g_sequence.m_global == nullptr)
        return;
    constexpr int WAY = 6401 / 32;                          /* 6401 to 6404: how she comes into a room, a door, the dark, a ladder. No story */
    u_int         now[WORDS];
    std::memcpy(now, g_sequence.m_bits, sizeof(now));
    now[WAY] &= ~0x1eu;
    if (g_sequence.m_global[0x27] == s_step && std::memcmp(now + OURS, s_flags + OURS, sizeof(now) - OURS * sizeof(u_int)) == 0)
        return;
    s_step = g_sequence.m_global[0x27];
    std::memcpy(s_flags, now, sizeof(now));
    if (who != nullptr)
        who->wrote++;
}

GamObjRec *record(unsigned oid)
{
    for (int i = 0; g_gamMan.m_objTable != nullptr && i < g_gamMan.m_objTable->m_num; i++)
        if (g_gamMan.m_objRec[i].m_oid == oid)
            return &g_gamMan.m_objRec[i];
    return nullptr;
}

bool here(const GamObjRec &r)
{
    return r.m_28 != r.m_2c && (r.m_28 == g_gamMan.m_wrdNo || r.m_2c == g_gamMan.m_wrdNo);
}

/* Which doors a script opens when it goes on: its calls 38, 2, DOOR, read as the scripts' machine reads them. */
std::set<unsigned> opensLater(intptr_t pc)
{
    constexpr u_int       DOORS = 0x400144 + 38 * 0x40, LONGEST = 0x1000;
    std::set<unsigned>    all;
    const u_int          *word = (const u_int *)pc;
    int                   a0 = 0, a1 = 0;
    const auto            sets = [&](u_int w) {             /* li a0 / a1: addiu or ori of zero */
        if ((w >> 26 == 9 || w >> 26 == 0xd) && (w >> 21 & 31) == 0 && ((w >> 16 & 31) == 4 || (w >> 16 & 31) == 5))
            ((w >> 16 & 31) == 4 ? a0 : a1) = (int)(w & 0xffff);
    };
    for (u_int i = 1; i < LONGEST && (word[i] & 0xffff8000) != 0x27bd8000; i++)     /* up to where the next one begins */
        if (word[i] >> 26 == 3 && (word[i] & 0x3ffffff) << 2 == DOORS)
        {
            sets(word[i + 1]);
            if (a0 == 2)
                all.insert((unsigned)a1);
        }
        else
            sets(word[i]);
    return all;
}

bool noWayOpen()
{
    for (int i = 0; i < g_gamMan.m_objTable->m_num; i++)
        if (const GamObjRec &r = g_gamMan.m_objRec[i]; r.m_oid < 0x10000 && here(r) && (r.m_flags & SHUT) == 0)
            return false;
    return true;
}

/* tools/midsave.py --without: all of this file off, the old saves' repair and the last net too, or the old faults can't be seen. */
bool asBefore()
{
    static const bool s_before = std::getenv("ROR15_NO_MIDWAY") != nullptr;
    return s_before;
}

/* Only this script opens the ways again, and a save knows nothing of it. */
bool shuts(const Script &s)
{
    if (g_gamMan.m_objTable == nullptr)
        return false;
    if (s.byRoom)                                           /* the room begins it when she comes in, and has noted that it did: it won't do so again */
    {
        if (s.wrote > 0 && noWayOpen())
            for (const unsigned oid : s.opens)
                if (const GamObjRec *r = record(oid); r != nullptr && here(*r))
                    return true;
        return false;
    }
    for (const unsigned oid : s.shut)
        if (const GamObjRec *r = record(oid); r != nullptr && here(*r) && (r->m_flags & SHUT) != 0)
            return true;
    return false;
}

/* The same, or it only holds every change of room back until it is over. A save is no worse for that: loaded, nothing holds her any more, and the room brings
 * what belongs there (tried in all places, tools/midsave.py). */
bool holds(const Script &s)
{
    return shuts(s) || std::strcmp(s.name, "evtest") == 0 || (std::strcmp(s.name, "trg") == 0 && (g_gamMan.m_flags & 0x8000) != 0);
}

/* These doors stay shut when their script is over: another room opens them later. "tools/midsave.py find" says when the disc has more of them. */
constexpr struct { int chapter; unsigned door; } LATER[] = { { 1, 3055 }, { 2, 6 }, { 2, 46 }, { 2, 58 }, { 2, 129 }, { 2, 132 }, { 4, 92 } };

/* The last net: she stands alone in a room, every door is shut for as long as something goes on, and nothing goes on. It can only be a save from before we
 * knew about that. Ten seconds, and the way opens. */
void net()
{
    constexpr int GOES_ON = 4, PATIENCE = 10 * 30;
    static int    s_alone;
    const bool    held = (g_gamMan.m_flags & 0x8000) != 0;
    bool          open = false, stale = false, alone = moments::can();
    for (const Script &s : s_all)
        alone = alone && s.shut.empty() && std::strcmp(s.name, "trg") != 0;
    for (const EmyMain *emy : g_emyManager.m_emy)
        alone = alone && (emy == nullptr || g_gamMan.getAchr(emy->m_oid) == nullptr);
    for (int i = 0; alone && g_gamMan.m_objTable != nullptr && i < g_gamMan.m_objTable->m_num; i++)
    {
        const GamObjRec &r = g_gamMan.m_objRec[i];
        if (r.m_oid >= 0x10000 || !here(r))
            continue;
        open = open || (r.m_flags & SHUT) == 0;
        for (const auto &l : LATER)
            alone = alone && !(l.chapter == g_gamMan.m_chapter && l.door == r.m_oid && (r.m_flags & GOES_ON) != 0);
        stale = stale || (r.m_flags & GOES_ON) != 0;
    }
    s_alone = alone && (held || (stale && !open)) ? s_alone + 1 : 0;
    if (s_alone < PATIENCE)
        return;
    s_alone = 0;
    std::fprintf(stderr, "ror15net %d:%d step %d nothing goes on, and every way was shut: they open%s\n", g_gamMan.m_chapter, g_gamMan.m_wrdNo, g_sequence.m_global[0x27], held ? " (held)" : "");
    if (held)
        g_gamMan.pause(0x8000);                             /* as when such a script is over */
    int its = GOES_ON;
    for (int i = 0; !open && i < g_gamMan.m_objTable->m_num; i++)
        if (g_gamMan.m_objRec[i].m_oid < 0x10000 && here(g_gamMan.m_objRec[i]))
            g_gamMan.ctlObjParam(g_gamMan.m_objRec[i].m_oid, 1, &its, 0);
}
} // namespace

/* Saves from before this: in chapter 10 four rooms note a fight the moment she comes in, and begin it no second time. The note goes away again as long as the
 * door is locked; it opens only when the fight is won. */
void loaded(int chapter, int room)
{
    if (asBefore())
        return;
    constexpr struct { int chapter, room, noted, door; } FIGHTS[] = { { 10, 79, 11532, 112 }, { 10, 80, 11533, 113 }, { 10, 85, 11534, 53 }, { 10, 90, 11535, 122 } };
    const GamObjReset *doors = (const GamObjReset *)g_gamMan.m_18bc0;        /* as the save has them: the chapter takes them over when it is there */
    for (const auto &f : FIGHTS)
        for (int i = 0; f.chapter == chapter && f.room == room && i < 0x600 / (int)sizeof(GamObjReset) && doors[i].m_oid != 0; i++)
            if (doors[i].m_oid == f.door && (doors[i].m_flags & 1) != 0 && RosePanEventTest_GetFlag(f.noted) != 0)
            {
                RosePanEventTest_SetFlag(f.noted, 0);
                std::fprintf(stderr, "ror15fight %d:%d an old save from its middle: it begins again\n", chapter, room);
            }
}

void starts(const SeqThread &script)
{
    looks(running());
    int i = find(script.m_id, script.m_arg);
    if (i < 0)
    {
        Script s;
        s.id = script.m_id;
        s.arg = script.m_arg;
        std::memcpy(s.name, script.m_name, 8);
        s.since = s_clock;
        s.byRoom = (s.id & 0x3fffffff) == MAIN;
        s.before = s_calm;
        s_all.push_back(s);
        i = (int)s_all.size() - 1;
    }
    Script &s = s_all[i];
    if (s.entry == 0 && (s.id & 0x3fffffff) != MAIN)
        s.opens = opensLater(script.m_pc);
    if (s.entry == 0)
        s.entry = (unsigned)(script.m_pc - g_seqImageState[script.m_id >> 30].m_code) + FIRST;
    s.queued = false;
    s_running.push_back(i);
}

void rests(bool over)
{
    if (s_running.empty())
        return;
    const int i = s_running.back();
    looks(running());
    s_running.pop_back();
    if (over && i >= 0 && i < (int)s_all.size())
        s_all[i].id = 0;                                    /* the numbers of the others stay while one runs inside another */
    if (s_running.empty())
        std::erase_if(s_all, [](const Script &s) { return s.id == 0; });
}

void queued(unsigned id, int arg)
{
    const Script *by = running();
    if (find(id, arg) >= 0)
        return;
    Script s;
    s.id = id;
    s.arg = arg;
    s.since = s_clock;
    s.queued = true;
    s.byRoom = by != nullptr && by->byRoom;
    s.before = by != nullptr ? by->before : s_calm;
    s.wrote = by != nullptr ? by->wrote : 0;
    if (by != nullptr)
        std::memcpy(s.name, by->name, sizeof(s.name));
    s_all.push_back(s);
}

void roomBegins(unsigned id)
{
    std::erase_if(s_all, [id](const Script &s) { return s.id == id; });
    Script s;
    s.id = id;
    s.since = s_clock;
    s.byRoom = s.queued = true;
    s.before = s_calm;
    s_all.push_back(s);
}

void doorShut(unsigned oid, int marks)
{
    if (Script *s = running(); s != nullptr && (marks & SHUT) != 0)
        s->shut.insert(oid);
}

void doorOpen(unsigned oid, int marks)
{
    if ((marks & SHUT) != 0)
        for (Script &s : s_all)
            s.shut.erase(oid);
}

void calm(std::shared_ptr<const void> save)
{
    s_calm = std::move(save);
}

std::shared_ptr<const void> before()
{
    if (asBefore())
        return nullptr;
    for (const Script &s : s_all)
        if (s.before != nullptr && shuts(s))
            return s.before;
    return nullptr;
}

bool shutIn()
{
    for (const Script &s : s_all)
        if (holds(s))
            return true;
    return false;
}

void step()
{
    s_clock++;
    s_running.clear();
    looks(nullptr);
    std::erase_if(s_all, [](const Script &s) { return s.id == 0 || (s.since < s_clock - 2 && g_sequence.hasThread(s.id, s.arg) == 0); });
    if (!asBefore())
        net();
}

std::string told()
{
    std::string all;
    char        line[200];
    for (const Script &s : s_all)
    {
        std::snprintf(line, sizeof(line), "  %d %x %s %s, %.1f s, wrote %d%s, shut", s.id >> 30, s.entry, s.name[0] != 0 ? s.name : "-", (s.id & 0x3fffffff) == MAIN ? "main" : s.byRoom ? "by the room" : "by her",
                      (double)(s_clock - s.since) / 30.0, s.wrote, holds(s) ? ", holds" : "");
        all += line;
        for (const unsigned oid : s.shut)
            all += " " + std::to_string(oid);
        all += ", opens";
        for (const unsigned oid : s.opens)
            all += " " + std::to_string(oid);
        all += "\n";
    }
    return all;
}

void leaves(unsigned oid)
{
    int marks = 4;
    g_gamMan.ctlObjParam(oid, 0, &marks, 0);
}

std::string flags()
{
    std::string all = " ";
    for (int i = OURS * 32; i < WORDS * 32; i++)
        if ((g_sequence.m_bits[i >> 5] >> (i & 31) & 1) != 0)
            all += " " + std::to_string(i);
    return all + "\n";
}

void facts(std::map<std::string, std::string> *f)
{
    std::string shut;
    int         open = 0;
    for (int i = 0; g_gamMan.m_objTable != nullptr && i < g_gamMan.m_objTable->m_num; i++)
        if (const GamObjRec &r = g_gamMan.m_objRec[i]; here(r) && r.m_oid < 0x10000)
        {
            if ((r.m_flags & SHUT) == 0)
                open++;
            else
                shut += (shut.empty() ? "" : " ") + std::to_string(r.m_oid) + ":" + std::to_string(r.m_flags & SHUT);
        }
    (*f)["doors.open"] = std::to_string(open);
    (*f)["doors.shut"] = shut.empty() ? "none" : shut;
    (*f)["doors.held"] = shutIn() ? "1" : "0";
    (*f)["doors.saves"] = shutIn() && moments::can() ? "1" : "0";
    (*f)["doors.wait"] = (g_gamMan.m_flags & 0x8000) != 0 ? "1" : "0";
}
} // namespace ror15::midway
