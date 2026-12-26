/* Scenes that wait and scenes that are skipped. START in a scene or a film: it stands still, its sound too. START held: the
 * pages turn. A film ends as it did in 2006; everything else is really played to its end, unseen, silent and as fast as the
 * PC can, so nothing the scene does for the story is lost. It stops where she can move again or where something is asked. */
#include "ror15/ask.h"
#include "ror15/controls.h"
#include "ror15/ror15.h"
#include "ror15/eyes.h"
#include "ror15/feel.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/ui.h"

#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_renderer.h"
#include "rosepan/rosepan_eventtest.h"
#include "sdk/iop_voice.h"
#include "sequence/sequence.h"
#include "task/tsk_man.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ror15
{
namespace
{
enum Kind { NONE, SCENE, FILM };

constexpr unsigned short START = 8;
constexpr double         HOLD = 0.9, LONGEST = 30.0, LOOK = 1.0 / 30.0;     /* seconds: to hold it, to turn pages at most, between two pictures meanwhile */

bool   s_waits, s_hurries, s_held, s_used, s_down, s_unseen;
double s_heldAt, s_tipUntil, s_since, s_shownAt, s_over = -10.0;
int    s_from, s_steps, s_quiet;

double real()
{
    return (double)SDL_GetTicksNS() * 1.0e-9;
}

double now()                /* in a test, however fast it runs, holding a button for a second is thirty steps */
{
    const double t = askClock();
    return t >= 0.0 ? t : real();
}

int s_list = -1;                                /* a list to choose from (the gift door): it stands where scenes stand, not where questions do */

bool chooses()
{
    return g_taskMan.getTask(g_gamMan.m_selectTaskId) != 0 || sceneListTask() != -1;
}

int s_fileAt = -1000;                           /* the step in which a scene file last played */

/* Has the script taken her over? The bit 0x10000 alone doesn't say it: after the scene of the switch in 2:7 it stays until she leaves the
 * room, although she walks and may open her bag. But some scenes (1:8) play while the bag isn't forbidden: there the scene file says it. */
bool taken()
{
    return (g_gamMan.m_flags & 0x10000) != 0 && (g_gamMan.canOpenItemMenu() == 0 || s_waits || std::abs(g_magSystem.m_frame - s_fileAt) <= 10);      /* it stands: the file stands too */
}

/* What runs. In a scene the game itself pauses her (the bit 0x10000), even while its script walks her about. */
Kind kind()
{
    const GamMan    &gam = g_gamMan;
    const MagScene  &scene = g_magSystem.m_scene;
    if (!sceneOurs() || (int)scene.m_menu_id != -1)
        return NONE;
    if (g_taskMan.getTask(gam.m_movieTaskId) != 0)
        return FILM;
    if (chooses())                                          /* something is asked: that waits by itself */
        return NONE;
    if (!taken() || (gam.m_flags2 & 3) != 0)                          /* the script hasn't taken her over; a room loads */
        return NONE;
    return SCENE;
}

int  s_turnAt = -1000;                          /* the step in which a script last looked for left, right, up or down: it is the player's turn */
double s_turnSince;                             /* since when nothing is pressed in it */

bool herTurn()
{
    return g_magSystem.m_frame - s_turnAt <= 15 && g_magSystem.m_frame >= s_turnAt;
}

bool asked()
{
    return chooses() || (int)g_magSystem.m_scene.m_menu_id != -1;
}

void stand(bool on)
{
    s_waits = on;
    RosePan_VoiceStand(on);
    std::fprintf(stderr, "ror15scene %d %s\n", g_magSystem.m_frame, on ? "stands" : "goes on");
}

void hurry(bool on, const char *why)
{
    s_hurries = on;
    s_quiet = 0;
    RosePan_VoiceQuiet(on);
    const double t = now();
    if (on)
    {
        s_since = t;
        s_from = g_magSystem.m_frame;
        s_steps = 0;
    }
    else
        s_over = t;
    std::fprintf(stderr, "ror15scene %d %s, room %d", g_magSystem.m_frame, why, g_gamMan.m_wrdNo);
    if (!on)
        std::fprintf(stderr, ", %d steps in %.1f s", s_steps, t - s_since);
    std::fprintf(stderr, "\n");
}

const char *startName()
{
    static std::string s_name;
    return (s_name = controls::buttonName(controls::START)).c_str();
}
} // namespace

void sceneLists(int task)
{
    s_list = task;
}

int sceneListTask()
{
    return s_list != -1 && g_gamMan.m_frameTaskId == s_list && g_taskMan.getTask(s_list) != 0 ? s_list : -1;
}

/* The white frame round a story text is opened before the text and closed by a code at the text's end. A text that takes its place before
 * that (in 2:8 the child's reading voice, when the narrator's scene is skipped) left the frame on the screen until the next story text. */
bool s_frame, s_framed;                         /* opened for the text to come; round the one that is there */

void sceneFrame()
{
    s_frame = true;
}

void sceneText(bool instead)
{
    if (instead && s_framed && !s_frame && feel().scene_buttons != 0.0f)
        g_magSystem.m_scene.m_mes.setSpriteFadeOut(3, 10);
    s_framed = s_frame;
    s_frame = false;
}

bool sceneAsks()
{
    return chooses();
}

/* From the script's own question for a direction: chapter 2 begins with her tied up, and she comes free when she is shaken ten times. */
void sceneListens(bool pressed)
{
    if (!herTurn() || pressed)
        s_turnSince = now();
    s_turnAt = g_magSystem.m_frame;
}

/* In the chapters only: at the title Start stays what it was in 2006. */
bool sceneOurs()
{
    return feel().scene_buttons != 0.0f && g_gamMan.m_chapter > 0 && g_gamMan.m_chapter < 90;
}

bool sceneHerTurn()
{
    return herTurn();
}

bool sceneRuns()
{
    return kind() != NONE;
}

/* A scene of the story: a film, a scene file, or the script leads her about for a while. A thing she picks up takes her over as well, for
 * a second and then for its text, and that is no scene. */
void sceneFilePlays()
{
    s_fileAt = g_magSystem.m_frame;
}

bool sceneOfStory()
{
    static int s_at = -1, s_long;
    const Kind now = kind();
    if (g_magSystem.m_frame != s_at)
    {
        s_long = now != SCENE ? 0 : g_magSystem.m_scene.m_sub_mode.m_mode == 5 ? s_long : s_long + 1;       /* 5: a text stands there */
        s_at = g_magSystem.m_frame;
    }
    return now == FILM || std::abs(g_magSystem.m_frame - s_fileAt) <= 3 || s_long > 120;
}

static bool s_frozen;

void sceneFreezes(bool on)
{
    if (on ? !sceneRuns() : !s_frozen)              /* only a scene goes with the sound; else the music goes on, as with F5 */
        return;
    s_frozen = on;
    if (!s_waits)
        RosePan_VoiceStand(on);
}

bool sceneStands()
{
    return s_waits || s_frozen;
}

bool sceneHurries()
{
    return s_hurries;
}

/* A film is 336 lines of the frame's 448: exactly 16:9, made for a 4:3 set with bars above and below. In a wide picture bars at the
 * sides came on top of that. Now it grows until it meets an edge; at 4:3 nothing changes. The words over it stay where they are. */
void filmFits(float wide, float high, float *x0, float *y0, float *x1, float *y1)
{
    float extendX = 1.0f, extendY = 1.0f;
    RosePan_RendererGetViewExtend(&extendX, &extendY);
    if (feel().film_wide == 0.0f || *x1 <= *x0 || *y1 <= *y0)
        return;
    const float halfX = (*x1 - *x0) / 2.0f, halfY = (*y1 - *y0) / 2.0f, grows = std::min(wide / 2.0f * extendX / halfX, high / 2.0f * extendY / halfY);
    if (grows < 1.01f)
        return;
    *x0 = wide / 2.0f - halfX * grows;
    *x1 = wide / 2.0f + halfX * grows;
    *y0 = high / 2.0f - halfY * grows;
    *y1 = high / 2.0f + halfY * grows;
}

bool hurries()
{
    return sceneHurries() || askHurries() || doorHurries();
}

/* While the pages turn, or a test runs as fast as it can, only a few pictures are seen. The others needn't be drawn: that was
 * three quarters of the work. Said once a frame, before anything of it is drawn. */
void unseenTick()
{
    s_unseen = hurries();
    const double t = real();
    if (!s_unseen || doorHurries() || t - s_shownAt < (sceneHurries() ? LOOK : 0.1))
        return;
    s_shownAt = t;
    s_unseen = false;
}

bool unseen()
{
    return s_unseen;
}

/* Right after the pad is read, before the game looks at it: a press of START that began in a scene is the scene's, until it is
 * let go. The game would open its menu with it. */
void scenePad(BedPad *pad)
{
    static bool s_mine;
    s_down = (pad->m_hold & START) != 0;
    s_mine = s_down && feel().scene_buttons != 0.0f && (s_mine || s_waits || s_hurries || kind() != NONE);
    if (!s_mine)
        return;
    pad->m_hold &= (unsigned short)~START;
    pad->m_trig &= (unsigned short)~START;
    pad->m_repeat &= (unsigned short)~START;
}

void sceneCutOff()
{
    if (s_waits)
        stand(false);
    if (s_hurries)
        hurry(false, "cut off");
    s_held = false;
    s_used = true;                                  /* START may still be down: letting it go means nothing now */
}

bool sceneTick()
{
    if (feel().scene_buttons == 0.0f)
    {
        if (s_waits)
            stand(false);
        if (s_hurries)
            hurry(false, "switched off");
        return false;
    }
    if (s_waits || s_hurries)                       /* a room is clicked on in ROR: that comes first */
    {
        RosePanEventStatus status;
        RosePanEventTest_GetStatus(&status);
        if (status.busy)
            sceneCutOff();
    }
    const double t = now();
    if (s_hurries)
    {
        s_steps++;
        const bool listens = controlFrame() > s_from && g_magSystem.m_frame - controlFrame() <= 1 && !taken() && (g_gamMan.m_flags2 & 3) == 0;
        s_quiet = listens && kind() == NONE ? s_quiet + 1 : 0;
        if (s_quiet >= 3)
            hurry(false, "she can move");
        else if (asked())
            hurry(false, "something is asked");
        else if (g_gamMan.m_chapter <= 0)
            hurry(false, "the title");
        else if (herTurn())
            hurry(false, "it is her turn");
        else if (t - s_since > LONGEST)
            hurry(false, "too long");
        return false;
    }
    if (s_waits)                                    /* the game doesn't look at the pad now */
    {
        g_magSystem.m_pad[0].update();
        scenePad(&g_magSystem.m_pad[0]);
    }
    const bool down = s_down;
    const Kind runs = kind();
    static int s_runs;                              /* steps: a door is no scene to explain the buttons in */
    s_runs = runs != NONE ? s_runs + 1 : 0;
    if (!s_waits && s_runs == 0)
    {
        s_held = false;
        s_used = down;                              /* held since before the scene: that was meant for something else */
        return false;
    }
    if ((g_magSystem.m_pad[0].m_trig & ~START) != 0 && !s_waits && s_runs > 60 && g_gamMan.isMsgBusy() == 0)        /* a text she reads isn't a scene to skip */
        s_tipUntil = t + 2.5;
    if (!down)
    {
        if (s_held && !s_used)
            stand(!s_waits);
        s_held = s_used = false;
    }
    else if (!s_used)
    {
        if (!s_held)
        {
            s_held = true;
            s_heldAt = t;
        }
        else if (t - s_heldAt > HOLD && !herTurn())
        {
            s_held = false;
            s_used = true;
            if (s_waits)
                stand(false);
            hurry(true, "the pages turn");
        }
    }
    return s_waits;
}

void sceneButtons(unsigned *buttons)                /* a text in a scene waits for "go on" */
{
    static int s_read;                              /* never an answer: only a text that has stood there for a while, and no choice */
    s_read = s_hurries && g_gamMan.isMsgBusy() != 0 && !asked() ? s_read + 1 : 0;
    if (s_read % 20 >= 17)
        *buttons |= 1u << 5;
}

void drawScene()
{
    const double t = now();
    const float  gone = std::clamp((float)(t - s_over) / 0.5f, 0.0f, 1.0f), hold = s_held && !s_used ? std::clamp((float)((t - s_heldAt) / HOLD), 0.0f, 1.0f) : 0.0f;
    static float s_dim, s_tip;
    const float  dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
    s_dim = std::clamp(s_dim + (s_waits ? 5.0f : -5.0f) * dt, 0.0f, 1.0f);
    static float s_turn;
    s_turn = std::clamp(s_turn + (feel().hints != 0.0f && g_gamMan.m_chapter == 2 && g_gamMan.m_wrdNo == 0 && herTurn() && !s_waits && t - s_turnSince > 2.5 ? 2.0f : -4.0f) * dt, 0.0f, 1.0f);
    s_tip = std::clamp(s_tip + (t < s_tipUntil && !s_waits && !s_hurries ? 4.0f : -3.0f) * dt, 0.0f, 1.0f);
    if (!s_hurries && gone >= 1.0f && s_dim <= 0.0f && s_tip <= 0.0f && hold <= 0.0f && s_turn <= 0.0f)
        return;
    ImVec2 a, b;
    ui::picture(&a, &b);
    const float  u = (b.y - a.y) / 720.0f, mid = (a.x + b.x) * 0.5f;
    ImDrawList  *draw = ImGui::GetBackgroundDrawList();
    const auto   text = [&](const std::string &words, float size, float x, float y, float alpha, float side) {
        crayon::pushHand(size * u);
        const ImVec2 s = ImGui::CalcTextSize(words.c_str());
        const ImVec2 at(x - s.x * side, y);
        draw->AddText(ImVec2(at.x + 2.0f, at.y + 2.0f), IM_COL32(0, 0, 0, (int)(200.0f * alpha)), words.c_str());
        draw->AddText(at, crayon::faded(crayon::CHALK, alpha), words.c_str());
        crayon::popHand();
    };
    draw->PushClipRect(a, b, true);
    if (s_hurries || gone < 1.0f)
    {
        /* a page of her picture book, turned again and again, with her running across it */
        const float alpha = s_hurries ? 1.0f : 1.0f - gone;
        draw->AddRectFilled(a, b, IM_COL32(12, 9, 8, (int)(255.0f * alpha)));
        if (s_hurries)
        {
            const float  w = 300.0f * u, h = 340.0f * u, turn = (float)std::fmod(t - s_since, 0.8) / 0.8f, top = (a.y + b.y) * 0.5f - h * 0.55f;
            const ImVec2 left(mid - w, top), right(mid + w, top + h);
            draw->AddRectFilled(left, right, crayon::PAPER);
            crayon::sheet(draw, left, right, left, right);
            crayon::line(draw, ImVec2(mid, top + 4.0f * u), ImVec2(mid, top + h - 4.0f * u), crayon::FADED, 2.0f * u, 3);
            ui::running(draw, ImVec2(mid + w * 0.5f - 105.0f * u, top + 60.0f * u), 210.0f * u, t);
            const float x = std::cos(turn * 3.14159f) * w, lift = std::sin(turn * 3.14159f) * 26.0f * u;       /* the page in the air */
            const ImVec2 leaf[4] = { ImVec2(mid, top), ImVec2(mid + x, top - lift), ImVec2(mid + x, top + h - lift), ImVec2(mid, top + h) };
            draw->AddQuadFilled(leaf[0], leaf[1], leaf[2], leaf[3], IM_COL32(205, 191, 162, 255));
            crayon::line(draw, leaf[1], leaf[2], crayon::FADED, 2.0f * u, 7);
            text("The pages turn...", 30.0f, mid, top + h + 22.0f * u, 1.0f, 0.5f);
        }
    }
    if (s_dim > 0.0f)
    {
        draw->AddRectFilled(a, b, IM_COL32(12, 9, 8, (int)(150.0f * s_dim)));
        const float y = (a.y + b.y) * 0.5f;
        text("The story waits", 46.0f, mid, y - 60.0f * u, s_dim, 0.5f);
        text(std::string(startName()) + ": go on.   Hold " + startName() + ": turn the pages, to where she can move again", 24.0f, mid, y + 10.0f * u, s_dim, 0.5f);
    }
    else if (s_tip > 0.0f || hold > 0.15f)
        text(std::string(startName()) + ": wait.   Hold " + startName() + ": turn the pages", 22.0f, b.x - 30.0f * u, a.y + 24.0f * u, std::max(s_tip, hold), 1.0f);
    if (s_turn > 0.0f)
        text(look::withPad() ? "The stick, left and right, again and again" : "A and D, again and again", 30.0f, mid, b.y - 120.0f * u, s_turn, 0.5f);
    if (hold > 0.15f)                               /* a crayon ring that closes */
    {
        const ImVec2 at(mid, b.y - 96.0f * u);
        const int    parts = (int)(18.0f * hold);
        for (int i = 0; i < parts; i++)
        {
            const float p = (float)i / 18.0f * 6.28318f - 1.5708f, q = p + 0.38f, r = 26.0f * u;
            crayon::line(draw, ImVec2(at.x + std::cos(p) * r, at.y + std::sin(p) * r), ImVec2(at.x + std::cos(q) * r, at.y + std::sin(q) * r), crayon::RED, 5.0f * u, 40 + i);
        }
    }
    draw->PopClipRect();
}
} // namespace ror15
