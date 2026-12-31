/* Watching the game while it runs: how smoothly, and whether what is seen can be right (no ROM counterpart).
 *
 * Speed. For every picture: how long it took, and how long the game itself worked on it. A late picture with much work is the
 * game's own fault; one with little work waited for something else: the graphics card, a file, or a PC that is busy with other
 * things. The numbers are kept for each stretch: a room, a scene in it, or a test. "ror15speed" in the log ends a stretch.
 *
 * What is wrong. She stands where there is no floor, the camera doesn't show her, it jumps to and fro, or the picture is empty.
 * tools/tester.py notes them with the presses that led there. While it walks by itself she is put back on the floor, so the
 * rest of the room is tested as well. */
#include "ror15/goodpicture.h"
#include "ror15/home.h"
#include "ror15/ask.h"
#include "ror15/tuned.h"
#include "ror15/ror15.h"
#include "ror15/feel.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "ror15/debug.h"
#include "rosepan/rosepan_eventtest.h"
#include "task/tsk_man.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <string>

namespace ror15
{
namespace
{
TUNED double BEAT = 1000.0 / 60.0, LATE = BEAT * 1.5, LONG = 50.0;      /* ms: 60 a second; one was missed; everybody sees it */
/* faults on purpose, for tools/watcher.py planted; -1: none. HOLE: no floor anywhere. BLIND: she is never in the picture. SHAKES: the camera cuts in every step */
TUNED float  HOLE = -1.0f, BLIND = -1.0f, SHAKES = -1.0f;
TUNED float  OFF = 45.0f;                                   /* cm over or under the floor, and she has sunk into it or hangs in the air */
constexpr int    BINS = 400, SETTLES = 60, SECOND = 30;                     /* half a ms each; pictures after a door; steps */

/* ---- speed ---- */

struct Stretch
{
    int                   chapter = -1, room = -1;
    std::string           kind, id;                     /* room, scene, test; a test's number */
    int                   pictures = 0, late = 0, own = 0, longs = 0;
    double                time = 0.0, work = 0.0, worst = 0.0, worstWork = 0.0;
    float                 at[2] = {};
    std::string           why;                          /* of the worst one */
    std::array<int, BINS> gaps = {};
};
Stretch     s_now;
Smooth      s_smooth;
std::string s_test, s_file;                             /* the test that plays; the last file read for this picture */
int         s_settle;                                   /* pictures that don't count yet: the room only just opened */
double      s_worked;                                   /* the game's own time so far, ms */

double worked()
{
#if defined(__linux__)
    timespec t{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return (double)t.tv_sec * 1000.0 + (double)t.tv_nsec * 1.0e-6;
#else
    return 0.0;
#endif
}

/* The script has her, or a film plays; not a question that waits for an answer, and not a door. */
bool scene()
{
    GamMan &gam = g_gamMan;
    if (g_taskMan.getTask(gam.m_movieTaskId) != 0)
        return true;
    return g_taskMan.getTask(gam.m_selectTaskId) == 0 && (gam.m_flags & 0x10000) != 0 && gam.canOpenItemMenu() == 0 && (gam.m_flags2 & 3) == 0;
}

/* As a player feels it: one picture in a hundred is slower than this. */
float low(const Stretch &s)
{
    int left = s.pictures / 100;
    for (int i = BINS - 1; i >= 0; i--)
        if ((left -= s.gaps[(std::size_t)i]) < 0)
            return (float)std::min(60.0, 1000.0 / ((i + 1) * 0.5));
    return 60.0f;
}

float average(const Stretch &s)
{
    return s.time > 0.0 ? (float)std::min(60.0, 1000.0 * s.pictures / s.time) : 0.0f;
}

void endStretch()
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    const Stretch    &s = s_now;
    if (s_log && s.pictures >= 120 && s.chapter >= 0)   /* two seconds: less says nothing */
        std::fprintf(stderr, "ror15speed %d %d %s %s average %.1f low %.1f late %d own %d long %d of %d worst %.0f work %.0f at %.0f %.0f usual %.1f why %s\n", s.chapter, s.room,
                     s.kind.c_str(), s.id.empty() ? "-" : s.id.c_str(), average(s), low(s), s.late, s.own, s.longs, s.pictures, s.worst, s.worstWork, s.at[0], s.at[1],
                     s.work / std::max(1, s.pictures), s.why.empty() ? "nothing" : s.why.c_str());
    s_now = Stretch();
}

const float *her()
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    return she != nullptr && she->isAlive() && g_gamMan.m_pcPtr != nullptr ? she->m_trans : nullptr;
}

/* ---- what is wrong ---- */

bool  s_tester = std::getenv("ROR15_TESTER") != nullptr;
float s_good[3];                                        /* where she last stood right */
int   s_goodRoom = -1, s_goodChapter = -1;
Watched s_watched;
int   s_out, s_sunk, s_unseen, s_cuts, s_cutsSince, s_told[8];
std::atomic<int> s_empty;                               /* looks in a row at a picture with nothing on it */

enum Wrong { OUTSIDE, SUNK, UNSEEN, FLICKER, EMPTY };

/* Is there floor under this point, or so near that she only leans over its edge? */
bool floorNear(const float *at)
{
    if (g_gamMan.pickSectaCell(at, 0) != nullptr)
        return true;
    for (int i = 0; i < 8; i++)
    {
        const float a = (float)i * 0.785398f, near[4] = { at[0] + std::sin(a) * 40.0f, at[1], at[2] + std::cos(a) * 40.0f, 1.0f };
        if (g_gamMan.pickSectaCell(near, 0) != nullptr)
            return true;
    }
    return false;
}

/* Each kind once in a room: the next one is most likely the same. */
void wrong(Wrong which, const std::string &words)
{
    if (s_told[which] != 0)
        return;
    s_told[which] = 1;
    if (s_tester)
        reportProblem(words.c_str());
    else
        note(words.c_str());
}
} // namespace

/* A text that waits for Cross: the scripts wait for it, and a jump for the scripts. "She found ..." even halts them all, and stays
 * halted when a jump takes its window away: everything black, for good. */
bool closeTexts()
{
    MagScene &scene = g_magSystem.m_scene;
    if (scene.m_sub_mode.m_mode == 5 && scene.m_sys_msg_window >= 0)
    {
        scene.closeSysMsgWindow(scene.m_sys_msg_window);
        return true;
    }
    if (g_gamMan.isMsgBusy() == 0)
        return false;
    g_gamMan.killMsgTask();
    scene.m_mes.setSpriteFadeOut(3, 10);                /* the white frame of a story text */
    if (g_gamMan.getSysMsgHND() != -1)
        g_gamMan.closeSysMsg();
    return true;
}

bool leavesMenu()
{
    MagScene &scene = g_magSystem.m_scene;
    if (RosePanEventTest_ChapterOfStage(g_gamMan.m_chapter) < 0)            /* the title is a menu, and starts games from it */
        return false;
    if (closeTexts())
        return true;
    if (scene.m_sub_mode.m_mode == 7 && (int)scene.m_menu_id != -1 && (int)scene.m_menu_id != 0x10007)      /* not a film */
    {
        scene.closeMenu();
        MagFadeParam fade = { 0, 1, 0, 0, 0, 7 };                           /* as when the player closes it */
        scene.setFade(&fade);
        return true;
    }
    return scene.m_sub_mode.m_mode == 3 || scene.m_sub_mode.m_mode == 4;    /* one opens or closes */
}

const Smooth &smooth()
{
    return s_smooth;
}

void watchFile(const char *name)
{
    if (name != nullptr)
        s_file = name;
}

void watchTest(const char *id)
{
    endStretch();
    s_test = id != nullptr ? id : "";
}

void watchCut()
{
    s_cuts++;
}

/* The game in the window says every five seconds how it ran, in one line: tools/beats.py reads it, so nobody has to ask the player. */
void tellOutside(double gap, double work)
{
    static const char *const last = home::setting("ROR15_LAST");
    static double            s_time, s_work, s_worst;
    static int               s_pictures, s_late;
    s_time += gap;
    s_work += work;
    s_worst = std::max(s_worst, gap);
    s_pictures++;
    s_late += gap > LATE;
    if (last == nullptr || s_time < 5000.0)
        return;
    if (std::FILE *out = std::fopen(std::filesystem::path(last).replace_filename("runs.txt").string().c_str(), "w"); out != nullptr)
    {
        std::fprintf(out, "%.1f pictures a second, %d of %d late, longest wait %.0f ms, own work %.1f ms a picture, room %d:%d\n", s_pictures * 1000.0 / s_time, s_late, s_pictures, s_worst,
                     s_work / s_pictures, g_gamMan.m_chapter, g_gamMan.m_wrdNo);
        std::fclose(out);
    }
    s_time = s_work = s_worst = 0.0;
    s_pictures = s_late = 0;
}

void watchPicture(double gap)
{
    const double all = worked(), work = all - s_worked;
    s_worked = all;
    tellOutside(gap, work);
    feedBeat((float)gap, (float)work);
    s_smooth.now += ((float)std::min(1000.0 / std::max(gap, 1.0), 99.0) - s_smooth.now) * 0.06f;

    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    const bool        opens = status.busy || RosePanEventTest_ChapterOfStage(status.stage) < 0 || (g_gamMan.m_flags2 & 3) != 0;
    const std::string kind = scene() ? "scene" : !s_test.empty() ? "test" : "room";
    if (status.stage != s_now.chapter || status.room != s_now.room || kind != s_now.kind)
    {
        const bool door = status.stage != s_now.chapter || status.room != s_now.room;
        endStretch();
        s_now.chapter = status.stage;
        s_now.room = status.room;
        s_now.kind = kind;
        s_now.id = s_test;
        s_settle = door ? SETTLES : 0;
    }
    if (opens)
        s_settle = SETTLES;
    const bool counts = !opens && !debug::stands() && debug::slowness() <= 1 && s_settle <= 0;
    goodpicture::takes(gap, counts);
    if (!counts)
    {
        s_settle = std::max(0, s_settle - 1);
        s_file.clear();
        return;
    }
    Stretch &s = s_now;
    s.pictures++;
    s.time += gap;
    s.work += work;
    s.gaps[(std::size_t)std::clamp((int)(gap * 2.0), 0, BINS - 1)]++;
    s.late += gap > LATE;
    s.own += gap > LATE && work > BEAT;
    s.longs += gap > LONG;
    if (gap > s.worst)
    {
        s.worst = gap;
        s.worstWork = work;
        if (const float *p = her())
        {
            s.at[0] = p[0];
            s.at[1] = p[2];
        }
        s.why = !s_file.empty() ? "read " + s_file : work > BEAT ? "the game's own work" : gap > LATE ? "waited for the card or the PC" : "nothing";
    }
    s_file.clear();
    s_smooth.average = average(s);
    s_smooth.low = low(s);
    s_smooth.late = s.late;
    s_smooth.own = s.own;
    s_smooth.worst = (float)s.worst;
}

void watchStep()
{
    static int s_chapter = -1, s_room = -1, s_since;
    const int  frame = gameStep();
    if (s_chapter != g_gamMan.m_chapter || s_room != g_gamMan.m_wrdNo || frame < s_since)
    {
        s_chapter = g_gamMan.m_chapter;
        s_room = g_gamMan.m_wrdNo;
        s_since = s_cutsSince = frame;
        s_out = s_sunk = s_unseen = s_cuts = 0;
        s_empty = 0;
        std::fill(std::begin(s_told), std::end(s_told), 0);
    }
    const float *p = her();
    /* only while she listens to the buttons: in a scene the script puts her and the camera wherever it likes */
    if (p == nullptr || frame - s_since < SECOND || frame - controlFrame() > 2 || (g_gamMan.m_flags2 & 3) != 0 || scene())
    {
        s_out = s_sunk = s_unseen = s_cuts = 0;
        s_watched = Watched();
        s_cutsSince = frame;
        return;
    }
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]))
        return;                                         /* "she is nowhere" has its own check */

    const float at[4] = { p[0], p[1], p[2], 1.0f };
    const bool  floor = g_gamMan.pickSectaCell(at, 0) != nullptr && HOLE < 0.0f;
    s_cuts += SHAKES > 0.0f;
    if (!floor && (HOLE > 0.0f || !floorNear(at)) && !places().empty())      /* a room without a floor map: only scenes play there */
    {
        s_sunk = 0;
        if (++s_out == SECOND / 2)
        {
            wrong(OUTSIDE, "she is outside the room, where there is no floor");
            if (s_tester && s_goodRoom == s_room && s_goodChapter == s_chapter)
            {
                const float back[4] = { s_good[0], s_good[1], s_good[2], 1.0f };
                g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, back);
                std::fprintf(stderr, "ror15watch put her back from %.0f %.0f to %.0f %.0f\n", p[0], p[2], back[0], back[2]);
                s_out = 0;
            }
        }
    }
    else
    {
        s_out = 0;
        const float off = floor ? p[1] - g_gamMan.getFloorY(at) : 0.0f;
        s_sunk = std::fabs(off) > OFF ? s_sunk + 1 : 0;
        if (s_sunk == SECOND * 2)
            wrong(SUNK, off > 0.0f ? "she has sunk into the floor" : "she stands in the air");
        if (floor && s_sunk == 0)
        {
            std::copy_n(p, 3, s_good);
            s_goodRoom = s_room;
            s_goodChapter = s_chapter;
        }
    }

    if (feel().view != VIEW_EYES)
    {
        const float chest[3] = { p[0], p[1] - 100.0f, p[2] };
        float       c[4];
        toClip(chest, c);
        const bool known = c[0] != 0.0f || c[1] != 0.0f || c[3] != 0.0f;
        const bool gone = known && (BLIND > 0.0f || c[3] <= 1.0f || std::fabs(c[0]) > c[3] * 1.1f || std::fabs(c[1]) > c[3] * 1.25f);
        s_unseen = gone ? s_unseen + 1 : 0;
        if (s_unseen == SECOND * 3)
            wrong(UNSEEN, "the camera doesn't show her");
    }

    if (frame - s_cutsSince >= SECOND)
    {
        s_watched.cuts = s_cuts;
        if (s_cuts >= 6)
            wrong(FLICKER, "the camera jumps to and fro");
        s_cuts = 0;
        s_cutsSince = frame;
    }
    s_watched.out = s_out, s_watched.sunk = s_sunk, s_watched.unseen = s_unseen;
    if (s_empty >= 10)
        wrong(EMPTY, "the picture is empty");
}

const Watched &watched()
{
    s_watched.sure = HOLE > 0.0f || BLIND > 0.0f;
    return s_watched;
}

/* Now and then a look at the picture itself, 1280 x 720, four bytes a dot: is there anything on it? */
void watchSeen(const void *pixels)
{
    static int s_turn;
    if (++s_turn % 15 != 0)
        return;
    const auto *from = static_cast<const unsigned char *>(pixels);
    int         least = 255, most = 0;
    for (int y = 40; y < FEED_HEIGHT; y += 32)
        for (int x = 20; x < FEED_WIDTH; x += 40)
        {
            const unsigned char *dot = from + ((std::size_t)y * FEED_WIDTH + (std::size_t)x) * 4;
            const int            light = std::max({ dot[0], dot[1], dot[2] });
            least = std::min(least, light);
            most = std::max(most, light);
        }
    s_empty = most - least < 5 ? s_empty + 1 : 0;
}

} // namespace ror15
