/* Some fights of the story are begun by a script when she comes to a place, and the same script waits for their end and opens the doors: Hoffman in
 * 3:36 and the pig in 4:10. In 11:23 it is the page she picks up that lets the goat down (872): nothing she could walk to, so his script is begun by hand. And the mermaid in 12:106.
 * In 4:44 it is no fight: the light goes out, somebody runs past, and only then the script opens both doors again. A save from these seconds shut her in for good (872). A save has the story's step and flags, but no script that is under way. Loaded in the middle, he was gone or others came,
 * and the doors stayed shut for good (830). In 2006 nobody could save there.
 *
 * So the story is set back to just before he comes, she is put where he comes for her, and his entrance is played with the pages turning. Then everything
 * runs as the first time, and moments.cpp puts him and her where they were, with the life they had. An old save without him in it begins the fight anew. */
#include "ror15/fightagain.h"
#include "ror15/ror15.h"

#include "game/gamman.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rosepan_eventtest.h"
#include "sequence/sequence.h"
#include "task/tsk_man.h"

#include <cstdio>
#include <initializer_list>

namespace ror15::fights
{
namespace
{
constexpr int LOCKED = 1, SHUT = 4, STEP = 0x27, EARLY = 20, OUTSIDE = 10, ONCE = 30, PATIENCE = 300, LONGEST = 30 * 60;     /* of a door; the story's step; game steps */

constexpr u_int ROOM = 2, FIRST = 0x8160, EVENT_THREAD = 0x04fffff0;      /* the image of the room's script, where it begins, and the thread saves.cpp ends when something is loaded */

struct Fight
{
    int                        chapter, room;
    int                        before, in;      /* the story's step; 0: the fight changes none */
    int                        flag;            /* on since he came */
    int                        locked;          /* the script unlocks this door at the end of the fight, and the flag stays; 0: the flag goes off by itself */
    unsigned                   oid;
    float                      out[4], at[4];   /* a place away from the one that brings him, and that one: it only sees who walks in */
    std::initializer_list<int> doors;
    unsigned                   entry = 0;       /* the room's script that brings him, where no place does */
    int                        over = 0;        /* on once he is beaten */
    int                        shut = 0;        /* only while this door is shut: the step stays the same when it is over */
    int                        off = 0;         /* a second flag the script sets again */
};
const Fight ALL[] = {
    { 3, 36, 3022, 3023, 6433, 0, 0x91000050, { 155.0f, 0.0f, 195.0f, 1.0f }, { -285.0f, 0.0f, -300.0f, 1.0f }, { 5, 2, 3 } },
    { 4, 10, 0, 0, 8472, 42, 0x9100006a, { -400.0f, 0.0f, -448.0f, 1.0f }, { 460.0f, 0.0f, -450.0f, 1.0f }, { 10, 40, 41, 42, 126, 127 } },
    { 4, 44, 4014, 4015, 6407, 0, 0, { -870.0f, 0.0f, 300.0f, 1.0f }, { -570.0f, 0.0f, -198.0f, 1.0f }, { 2, 3 }, 0, 0, 2, 8465 },
    { 12, 106, 12005, 12006, 0, 0, 0x91000029, { 350.0f, 0.0f, 0.0f, 1.0f }, { -150.0f, 0.0f, 0.0f, 1.0f }, { 69 } },
    { 11, 23, 0, 11004, 0, 0, 0x91000048, {}, {}, { 21 }, 0x8b70, 12043 },
};

enum Phase { NOT, LOADS, WALKS, PLAYS };
const Fight *s_fight;
Phase        s_phase;
int          s_steps, s_early;

GamObjReset *door(int oid)                      /* as the save has it: the chapter takes them over when it is there */
{
    GamObjReset *all = (GamObjReset *)g_gamMan.m_18bc0;
    for (int i = 0; i < 0x600 / (int)sizeof(GamObjReset) && all[i].m_oid != 0; i++)
        if (all[i].m_oid == oid)
            return &all[i];
    return nullptr;
}

/* It is his own entrance: a room can have another scene of its own when she comes in (4:10 in the dark, 872). Only a flag tells at once; the step
 * comes at the very end of some entrances (12:106), so there every scene is his. */
bool begun()
{
    return s_fight->entry != 0 || s_fight->before != 0 || RosePanEventTest_GetFlag(s_fight->flag) != 0;
}

void plays()
{
    std::fprintf(stderr, "ror15fight %d:%d he comes\n", s_fight->chapter, s_fight->room);
    sceneTurnPages();
    s_phase = PLAYS;
    s_steps = 0;
}

void ends(const char *why)
{
    std::fprintf(stderr, "ror15fight %d:%d %s after %d steps\n", s_fight->chapter, s_fight->room, why, s_steps);
    s_phase = NOT;
}
} // namespace

void setBack(int chapter, int room)
{
    s_phase = NOT;
    s_fight = nullptr;
    s_early = 0;
    for (const Fight &f : ALL)
    {
        if (f.chapter != chapter || f.room != room || (f.flag != 0 && RosePanEventTest_GetFlag(f.flag) == 0) || (f.over != 0 && RosePanEventTest_GetFlag(f.over) != 0) || (f.in != 0 && g_sequence.m_global[STEP] != f.in))
            continue;
        if (const GamObjReset *its = f.locked != 0 ? door(f.locked) : nullptr; f.locked != 0 && (its == nullptr || (its->m_flags & LOCKED) == 0))
            continue;                           /* it is over */
        if (const GamObjReset *its = f.shut != 0 ? door(f.shut) : nullptr; f.shut != 0 && (its == nullptr || (its->m_flags & SHUT) == 0))
            continue;
        for (const int flag : { f.flag, f.off })
            if (flag != 0)
                RosePanEventTest_SetFlag(flag, 0);
        if (f.before != 0)
            g_sequence.m_global[STEP] = f.before;
        for (const int oid : f.doors)
            if (GamObjReset *its = door(oid))
                its->m_flags &= ~SHUT;
        s_fight = &f;
        s_phase = LOADS;
        std::fprintf(stderr, "ror15fight %d:%d loaded in the middle: he comes again\n", chapter, room);
    }
}

void arrived()
{
    if (s_phase != LOADS)
        return;
    s_steps = 0;
    s_phase = WALKS;
    if (s_fight->oid != 0 && g_gamMan.getAchr(s_fight->oid) != nullptr)
        ends("he is here already");
}

void step()
{
    GamMan &gam = g_gamMan;
    if (s_phase != NOT && g_taskMan.getTask(gam.m_movieTaskId) != 0)        /* his entrance begins with a film: she has seen it, and until it was over nobody came (877) */
        g_taskMan.killTask(gam.m_movieTaskId);
    if (s_phase == LOADS)                       /* she was saved on the very place that brings him: then he comes before she can move */
    {
        s_early = gam.m_wrdNo == s_fight->room && sceneRuns() && begun() ? s_early + 1 : 0;
        if (s_early == EARLY)
            plays();
        return;
    }
    if (s_phase == NOT)
        return;
    s_steps++;
    if (gam.m_chapter != s_fight->chapter || gam.m_wrdNo != s_fight->room || gam.m_pcPtr == NULL)
        ends("left");
    else if (s_phase == WALKS)
    {
        if (sceneRuns())
        {
            if (begun())
                plays();
        }
        else if (s_steps > PATIENCE)
            ends("he didn't come");
        else if (s_fight->entry != 0)
        {
            if (s_steps == 1)
                g_sequence.queueThread((ROOM << 30) | EVENT_THREAD, (intptr_t)((u_int)g_sequence.m_base[ROOM] + (s_fight->entry - FIRST)), 0, 0, 0, "again");
        }
        else
            gam.setObjPos(gam.m_pcPtr->m_oid, s_steps % ONCE <= OUTSIDE ? s_fight->out : s_fight->at);
    }
    else if (!sceneHurries() && !sceneRuns() && (s_fight->oid == 0 || gam.getAchr(s_fight->oid) != nullptr))
        ends("goes on");
    else if (s_steps > LONGEST)
        ends("took too long");
}

bool knows(int chapter, int room)
{
    for (const Fight &f : ALL)
        if (f.chapter == chapter && f.room == room)
            return true;
    return false;
}

bool comes()
{
    return s_phase != NOT;
}

unsigned who()
{
    return s_fight != nullptr ? s_fight->oid : 0;
}
} // namespace ror15::fights
