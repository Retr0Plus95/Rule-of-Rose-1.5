/* Autosave, and dying that takes her back to the room's door.
 *
 * The first moment she listens to the buttons in a room, the game's own save image is taken: the same 0x3000 bytes a save
 * point writes. The newest one stays in memory for dying. Three go to the user folder's autosave/, beside the memory card
 * and never on it: 1 the newest, 2 and 3 older ones, so one bad moment can't trap anybody.
 *
 * Loading does what the title's load screen does: readSaveData, then the chapter from the start. Its script finds the
 * saved room by itself. */
#include "ror15/salon.h"
#include "ror15/ask.h"
#include "ror15/moments.h"
#include "ror15/nextroom.h"
#include "ror15/debug.h"
#include "ror15/session.h"
#include "ror15/controls.h"
#include "ror15/notice.h"
#include "ror15/ror15.h"
#include "ror15/fightagain.h"
#include "ror15/midway.h"
#include "ror15/feel.h"
#include "ror15/hide.h"
#include "ror15/tale.h"
#include "ror15/hunt.h"
#include "ror15/yard.h"

#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/magsystem.h"
#include "rosepan/io/rosepan_paths.h"
#include "rosepan/rosepan_eventtest.h"
#include "sequence/sequence.h"
#include "task/tsk_chr.h"
#include "task/tsk_man.h"
#include "mag/magscene.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

namespace ror15
{
namespace
{
constexpr int      IMAGE = 0x3000, KEPT = 3;
constexpr int64_t  APART = 300;                 /* seconds between the newest one and the older ones, at least */
constexpr int      SCENE_TASKS[] = { 0xf, -1 };
constexpr unsigned EVENT_THREAD = 0x04fffff0;    /* rosepan_eventtest.cpp's kThreadNumber: one event at a time runs as this */

struct File                                     /* what stands in autosave/N.sav */
{
    char     magic[8];                          /* "ROR15SV1" */
    int64_t  when;
    int32_t  chapter, room, minutes;
    uint32_t sum;
    unsigned char image[IMAGE];
};

File s_door;                                    /* this room, as she came in */
bool s_haveDoor, s_arriving = true;
int  s_chapter = -1, s_room = -1, s_calm, s_seen = -1;
std::unique_ptr<File> s_wanted;                 /* to be loaded as soon as the game can */
bool s_wantedByDeath;
bool s_byUs, s_anew;                            /* a save of ours is loaded; a game was begun or loaded on the title screen itself */
unsigned s_loads;

uint32_t sum(const unsigned char *bytes)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < IMAGE; i++)
        h = (h ^ bytes[i]) * 16777619u;
    return h;
}

std::filesystem::path place(int number)
{
    static const char *const s_folder = std::getenv("ROR15_SAVES");         /* for tests */
    return (s_folder != nullptr ? std::filesystem::path(s_folder) : std::filesystem::path(RosePan_PathUserDir()) / "autosave") /
           (std::to_string(number) + ".sav");
}

bool readFile(int number, File &out)
{
    std::ifstream in(place(number), std::ios::binary);
    return in.read((char *)&out, sizeof(out)) && in.peek() == EOF && std::memcmp(out.magic, "ROR15SV1", 8) == 0 &&
           out.sum == sum(out.image);
}

/* Beside the game. Whole or not at all, and an older one moves on only when it is old enough. */
void keep(const File &door)
{
    std::thread([door] {
        static std::mutex           s_one;
        const std::lock_guard       guard(s_one);
        std::error_code             ec;
        auto                        old = std::make_unique<File>(), older = std::make_unique<File>();
        std::filesystem::create_directories(place(1).parent_path(), ec);
        const std::filesystem::path fresh = place(1).string() + ".new";
        std::ofstream               out(fresh, std::ios::binary);
        out.write((const char *)&door, sizeof(door));
        out.close();
        if (!out)
        {
            std::fprintf(stderr, "ror15: the autosave wasn't written\n");
            return;
        }
        for (int n = KEPT; n > 1; n--)          /* 2 to 3 first, then 1 to 2 */
        {
            const bool have = readFile(n - 1, *old);
            if (have && (!readFile(n, *older) || old->when - older->when >= APART || old->when < older->when))
                std::filesystem::rename(place(n - 1), place(n), ec);
        }
        std::filesystem::rename(fresh, place(1), ec);
        if (ec)
            std::fprintf(stderr, "ror15: the autosave wasn't written: %s\n", ec.message().c_str());
    }).detach();
}

bool playing()                                  /* a chapter, not the title */
{
    return g_gamMan.m_pcPtr != NULL && RosePanEventTest_ChapterOfStage(g_gamMan.m_chapter) >= 0;
}

void take(bool write = true)
{
    if (salon::waits())                         /* nobody's game */
        return;
    static const bool s_check = std::getenv("ROR15_RELOAD") != nullptr;
    const auto before = s_check && s_haveDoor ? std::make_unique<File>(s_door) : nullptr;
    std::memset(&s_door, 0, sizeof(s_door));
    std::memcpy(s_door.magic, "ROR15SV1", 8);
    s_door.when = (int64_t)std::time(nullptr);
    s_door.chapter = g_gamMan.m_chapter;
    s_door.room = g_gamMan.m_wrdNo;
    s_door.minutes = g_gamMan.getPlayMinutes();
    g_gamMan.writeSaveData(s_door.image);
    if (int chapter = 0, room = 0; moments::beforeIt(s_door.image, &chapter, &room))
        s_door.chapter = chapter, s_door.room = room;
    s_door.sum = sum(s_door.image);
    s_haveDoor = true;
    std::fprintf(stderr, "ror15save %d %d\n", s_door.chapter, s_door.room);
    if (before != nullptr && before->room == s_door.room && before->chapter == s_door.chapter)       /* a test: is it the same game? */
    {
        int  other = 0;
        char words[160] = "";
        for (int i = 0; i < IMAGE; i++)
            if (before->image[i] != s_door.image[i] && ++other <= 12)
                std::snprintf(words + std::strlen(words), 13, " %x:%02x>%02x", (unsigned)i, before->image[i], s_door.image[i]);
        std::fprintf(stderr, "ror15same %d %d: %d bytes differ%s\n", s_door.chapter, s_door.room, other, words);
    }
    if (write)
        keep(s_door);
}

void load(const File &from, bool death)
{
    GamMan &gam = g_gamMan;
    s_byUs = true;
    costLeaves();
    g_taskMan.killKinds(SCENE_TASKS);           /* a scene and its thread would go on over the new room */
    g_sequence.endThread((1u << 30) | EVENT_THREAD, 0);
    g_sequence.endThread((2u << 30) | EVENT_THREAD, 0);
    g_magSystem.m_scene.m_eff_man.releaseAll();
    if (death)
    {
        yard::dies();                           /* what she has opened stays open */
        hide::dies();
        tale::dies();
    }
    gam.readSaveData(from.image);
    fights::setBack(from.chapter, from.room);
    midway::loaded(from.chapter, from.room);
    if (death)                                  /* at least half her health: a door is no second chance if she can't pass it */
    {
        ObjStatSave *she = (ObjStatSave *)gam.m_pcSave;
        u_short      full = 0;
        gam.getPcParam(0x33, &full);
        const u_short half = (u_short)(full / 2);
        she->m_lp = std::max(she->m_lp, half);
    }
    gam.resume(0x100000);
    stepRests();                                /* loaded in the middle of a leap, she flew on in the other room */
    gam.m_pcJnfc = 0;                           /* a child only in chapter 7, whose script says so each time: out of there into an older save she looked for the child's moves, and had none to fall or to open a door */
    if ((gam.m_flags & 0x8000) != 0)            /* a script that a place has begun still goes on, as in the fights of 4:102 and 4:103: it holds every change of room back until it is over, and here the room is left with it */
        gam.pause(0x8000);
    gam.requestStage(1, -1, -1, from.chapter, 0xccccccccu);
    std::fprintf(stderr, "ror15load %d %d%s\n", from.chapter, from.room, death ? " after dying" : "");
    if (!moments::arriving())
        midway::calm(nullptr);                  /* the last one is from another time now */
    s_arriving = true;
    s_loads++;
}

/* The title. Another game may begin there, and nothing of the one before goes along: dying at once took her back to a door of that one. */
void forgetGame()
{
    costForget();
    doorsForget();
    meltForget();
    nextroom::forgets();
    moments::elsewhere();
    s_haveDoor = false;
}
} // namespace

void saveTick()
{
    GamMan &gam = g_gamMan;
    costTick();
    leanTick();
    fairTick();
    leftTells();
    notice::tick();
    controls::step();
    session::step();
    whereTick();
    yard::step();
    hunt::step();
    hide::step();
    tale::step();
    fights::step();
    moments::tick();
    if ((gam.m_flags2 & 3) != 0 || gam.m_chapter != s_chapter || gam.m_wrdNo != s_room)
    {
        s_arriving = true;                      /* a room is being changed; the same one again counts too */
        costLeaves();
        if (gam.m_chapter == 99 && s_chapter != 99)
            forgetGame();
        if (gam.m_chapter != s_chapter && s_chapter == 99)
        {
            RosePanEventStatus jump;
            RosePanEventTest_GetStatus(&jump);
            s_anew = !s_byUs && !jump.busy;     /* New Game or Load Game */
        }
        if (gam.m_chapter != s_chapter)
            s_byUs = false;
        s_calm = 0;
        s_chapter = gam.m_chapter;
        s_room = gam.m_wrdNo;
    }
    /* ROR15_CONTINUE=1: straight on from the newest autosave, once the title stands */
    static bool s_continue = std::getenv("ROR15_CONTINUE") != nullptr;
    static int  s_title;
    if (s_continue && gam.m_chapter == 99 && (gam.m_flags2 & 3) == 0 && gam.m_pcPtr != NULL && ++s_title > 15)
    {
        s_continue = false;
        if (!loadAutosave(1))
            std::fprintf(stderr, "ror15: there is no autosave to go on from\n");
    }
    if (s_wanted != nullptr && (gam.m_flags2 & 3) == 0 && gam.m_pcPtr != NULL && gam.m_chapter != 0 &&
        ((gam.m_flags & 0x800) == 0 || g_taskMan.getTask(gam.m_bgLoadTaskId) == 0))
    {
        const std::unique_ptr<File> from = std::move(s_wanted);
        load(*from, s_wantedByDeath);
        if (s_wantedByDeath)
            whereNot();
        return;
    }
    if (!s_arriving || (feel().autosave == 0.0f && feel().death_door == 0.0f) || !playing())
        return;
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    const bool listens = controlFrame() != s_seen && controlFrame() != 0;
    s_seen = controlFrame();
    s_calm = listens && !status.busy && gam.m_wrdNo >= 0 && g_magSystem.m_scene.m_menu_id == -1 ? s_calm + 1 : 0;
    if (s_calm >= 3)
    {
        s_arriving = false;
        if (std::exchange(s_anew, false) && feel().autosave != 0.0f)
            moments::anotherGame();             /* before anything of the last one is written over */
        costAtTheDoor();
        take(!moments::arriving());
        moments::enters();
        costInTheRoom();
        fights::arrived();
        moments::arrived();
    }
}

bool backToTheDoor()
{
    if (feel().death_door == 0.0f || !s_haveDoor || !playing() || s_door.chapter != g_gamMan.m_chapter)
        return false;
    costOfDying();
    s_wanted = std::make_unique<File>(s_door);
    s_wantedByDeath = true;
    return true;
}

void saveAndLoad()
{
    take();
    loadAutosave(0);
}

bool atTitle()
{
    return g_gamMan.m_chapter == 99;
}

void toTitle()
{
    debug::pause(false);
    debug::slow(1);
    sceneCutOff();
    RosePanEventJump jump;
    jump.stage = 99;
    jump.label = "the title screen";
    RosePanEventTest_Request(jump);
}

void dieNow()
{
    u_short lp = 0;                             /* what a deadly hit does (tsk_scene.cpp) */
    g_gamMan.setPcParam(0x1b, &lp);
    const int cls = g_magSystem.getPCStateClass();
    g_magSystem.m_scene.setPCState14(3, 1);
    if (g_taskMan.getTask(g_gamMan.m_frameTaskId) == 0)
        g_taskMan.addTask(1, -1, 1, 0, new TskFrameFunc(0xe, cls, 0), 0, &g_gamMan.m_frameTaskId, 0x11);
}

bool loadAutosave(int number)
{
    auto from = std::make_unique<File>();
    if (number == 0 && s_haveDoor)
        *from = s_door;
    else if (!readFile(number, *from))
        return false;
    s_wanted = std::move(from);
    s_wantedByDeath = false;
    debug::slow(1);
    return true;
}

void loadImage(const unsigned char *image, int chapter, int room)
{
    nextroom::forgets();
    auto from = std::make_unique<File>();
    std::memcpy(from->image, image, IMAGE);
    from->chapter = chapter;
    from->room = room;
    s_wanted = std::move(from);
    s_wantedByDeath = false;
    debug::slow(1);
}

bool autosave(int number, Autosave *out)
{
    auto from = std::make_unique<File>();
    if (number == 0 ? !s_haveDoor : !readFile(number, *from))
        return false;
    const File &f = number == 0 ? s_door : *from;
    *out = { f.chapter, f.room, f.minutes, f.when };
    return true;
}

unsigned loads()
{
    return s_loads;
}
} // namespace ror15
