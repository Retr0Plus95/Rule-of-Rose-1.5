/* What ROR draws over the game itself: her breath, and in a test window what is tested. The tools around the picture (F3) are
 * in ui/: a new one is a new line in WINDOWS there (ui/frame.cpp), with its work in tools/ror.py's do(). */
#include "ror15/home.h"
#include "ror15/fights.h"
#include "ror15/controls.h"
#include "ror15/launcher.h"
#include "ror15/lockon.h"
#include "ror15/markkey.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/yard.h"

#include <SDL3/SDL_events.h>
#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "ror15/ui/crayon.h"
#include "ror15/ui/slate.h"
#include "ror15/ui/ui.h"
#include "rosepan/rosepan_eventtest.h"

namespace ror15
{
namespace
{

bool s_open;

/* Space is a button of the game: without this it would also press what was clicked last in here. */
constexpr ImGuiWindowFlags NO_KEYS = ImGuiWindowFlags_NoNav;

/* ---- crayon: drawn by us, line by line, as a child would ---- */

/* -1..1, always the same for the same numbers. */
float wobble(int seed, int i)
{
    unsigned h = (unsigned)seed * 374761393u + (unsigned)i * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffff) / 32767.5f - 1.0f;
}

struct Crayon
{
    ImDrawList *draw;
    int         seed;       // a new one a few times a second: the lines "boil", like drawings filmed one by one
    int         red, green, blue, alpha;

    /* Three rough strokes over each other and some crumbs of wax. */
    void line(const std::vector<ImVec2> &p, float width) const
    {
        if (slate::marks())                     /* the chalk of her bag, and its one red */
        {
            std::vector<ImVec2> q = p;
            for (int i = 0; i < (int)q.size(); i++)
                q[i] = ImVec2(q[i].x + wobble(seed, i * 2) * width * 0.25f, q[i].y + wobble(seed, i * 2 + 1) * width * 0.25f);
            slate::stroke(draw, q, std::max(width / 1.7f, 0.5f), slate::faded(red > 170 && green < 70 ? slate::RED : slate::CHALK, (float)alpha / 235.0f), seed);
            return;
        }
        for (int pass = 0; pass < 3; pass++)
        {
            std::vector<ImVec2> q = p;
            for (int i = 0; i < (int)q.size(); i++)
            {
                q[i].x += wobble(seed + pass * 7, i * 2) * width * 0.45f;
                q[i].y += wobble(seed + pass * 7, i * 2 + 1) * width * 0.45f;
            }
            draw->AddPolyline(q.data(), (int)q.size(), IM_COL32(red, green, blue, alpha * (pass == 0 ? 60 : 38) / 100), 0,
                              width * (pass == 0 ? 0.75f : 0.45f));
        }
        for (int i = 0; i < (int)p.size(); i++)
            if (wobble(seed / 3, i) > 0.45f)
                draw->AddCircleFilled(ImVec2(p[i].x + wobble(seed, i + 90) * width * 1.3f, p[i].y + wobble(seed, i + 50) * width * 1.3f),
                                      width * 0.2f, IM_COL32(red, green, blue, alpha / 3), 5);
    }
};

std::vector<ImVec2> petal(ImVec2 at, float angle, float size)
{
    std::vector<ImVec2> p;
    for (int i = 0; i <= 8; i++)
    {
        const float t = (float)i / 8.0f * 3.14159f, r = size * std::sin(t), along = size * (1.0f - std::cos(t)) * 0.5f;
        const float side = (i < 4 ? -1.0f : 1.0f) * r * 0.1f + (t - 1.5708f) * size * 0.42f;
        p.push_back(ImVec2(at.x + std::cos(angle) * (r * 0.95f) - std::sin(angle) * side,
                           at.y + std::sin(angle) * (r * 0.95f) + std::cos(angle) * side + along * 0.0f));
    }
    return p;
}

/* Her breath: a rose and its stem, scribbled in crayon. The scribble is rubbed out as she tires and the petals fall one by
 * one; nearly out, it trembles. Rested, it is gone. */
void drawBreath()
{
    constexpr int PETALS = 6;
    static float  s_shown, s_fall[PETALS];
    const float   left = breathLeft(), dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
    const double  now = ImGui::GetTime();
    s_shown = std::clamp(s_shown + (left >= 0.0f && (left < 1.0f - (float)costPetals() / 6.0f - 0.01f || costWords() != nullptr || safeLeft() > 0) ? 5.0f : -1.5f) * dt, 0.0f, 1.0f);
    if (s_shown <= 0.0f || left < 0.0f)
        return;

    ImVec2 from_, to_;                                          /* the game's picture */
    ui::picture(&from_, &to_);
    const float          u = (to_.y - from_.y) / 720.0f;        /* one unit: a pixel in a picture 720 high */
    const bool           low = afraid() || left < 0.25f;
    const int            beat = (int)(now * (low ? 11.0 : 6.0));
    ImVec2               at(from_.x + 74.0f * u, to_.y - 66.0f * u);
    if (low)
    {
        at.x += wobble(beat, 1) * 1.8f * u;
        at.y += wobble(beat, 2) * 1.8f * u;
    }
    ImDrawList  *draw = ImGui::GetBackgroundDrawList();
    /* nothing hits her for a moment: the rose breathes, about twice a second, never quite gone */
    const float  safe = safeLeft() > 0 ? 0.72f + 0.28f * (float)std::sin(now * 12.0) : 1.0f;
    const int    a = (int)(235.0f * s_shown * safe);
    const Crayon chalk = { draw, beat, 214, 204, 182, a * 45 / 100 }, green = { draw, beat + 11, 112, 134, 92, a },
                 rose = { draw, beat + 23, low ? 196 : 178, low ? 38 : 62, low ? 44 : 74, a };

    /* the stem: a wavy line that is always there, and the scribble that is her breath */
    const float         length = 190.0f * u, from = at.x + 26.0f * u;
    std::vector<ImVec2> stem, scribble;
    for (int i = 0; i <= 16; i++)
        stem.push_back(ImVec2(from + length * (float)i / 16.0f, at.y + std::sin((float)i * 0.75f) * 2.5f * u + 3.0f * u));
    chalk.line(stem, 2.0f * u);
    const int strokes = (int)(38.0f * left);
    for (int i = 0; i <= strokes; i++)
        scribble.push_back(ImVec2(from + length * (float)i / 38.0f + wobble(5, i) * 1.2f * u,
                                  at.y + 3.0f * u + (i % 2 == 0 ? -1.0f : 1.0f) * (6.5f + wobble(9, i) * 2.2f) * u));
    if (scribble.size() > 1)
        green.line(scribble, 2.6f * u);
    for (const int i : { 5, 11 })       /* two leaves, while the breath reaches them */
        if (left > (float)i / 16.0f)
            green.line(petal(ImVec2(stem[i].x, stem[i].y), i == 5 ? -0.9f : 0.9f, 15.0f * u), 2.0f * u);

    /* the rose: petals around a spiral */
    for (int i = 0; i < PETALS; i++)
    {
        const float angle = (float)i / (float)PETALS * 6.28318f - 1.3f;
        const bool  on = left * (float)PETALS > (float)(PETALS - 1 - i) + 0.02f;
        s_fall[i] = on ? 0.0f : std::min(s_fall[i] + dt / 1.4f, 1.0f);
        if (s_fall[i] >= 1.0f)
            continue;
        const float t = s_fall[i];
        Crayon      c = rose;
        c.seed += i * 5;
        c.alpha = (int)((float)a * (1.0f - t));
        c.line(petal(ImVec2(at.x + std::cos(angle) * 6.0f * u + std::sin(t * 9.0f) * 9.0f * u * t, at.y + std::sin(angle) * 6.0f * u + t * 46.0f * u),
                     angle + t * 2.5f, 17.0f * u), 2.4f * u);
    }
    std::vector<ImVec2> spiral;
    for (int i = 0; i <= 26; i++)
    {
        const float t = (float)i / 26.0f, r = (1.5f + 9.0f * t) * u;
        spiral.push_back(ImVec2(at.x + std::cos(t * 14.0f) * r, at.y + std::sin(t * 14.0f) * r));
    }
    rose.line(spiral, 2.2f * u);
}

/* What dying cost her and what she has back, written by hand under the picture's middle. */
void drawWords()
{
    static float       s_shown;
    static std::string s_last;
    const char        *words = costWords();
    if (words != nullptr)
        s_last = words;
    s_shown = std::clamp(s_shown + (words != nullptr ? 2.5f : -1.5f) * std::min(ImGui::GetIO().DeltaTime, 0.1f), 0.0f, 1.0f);
    if (s_shown <= 0.0f)
        return;
    ImVec2 from, to;
    ui::picture(&from, &to);
    if (slate::marks() && slate::knows(s_last))         /* as the game writes what she thinks */
    {
        const float  v = slate::unit(from, to), wide = slate::textSize(s_last, v).x;
        const ImVec2 at((from.x + to.x - wide) * 0.5f, to.y - (to.y - from.y) * 0.17f);
        slate::text(ImGui::GetBackgroundDrawList(), ImVec2(at.x + v, at.y + v), v, s_last, IM_COL32(0, 0, 0, (int)(230.0f * s_shown)));
        slate::text(ImGui::GetBackgroundDrawList(), at, v, s_last, slate::faded(slate::PLAIN, s_shown));
        return;
    }
    crayon::pushHand((to.y - from.y) / 720.0f * 30.0f);
    const ImVec2 size = ImGui::CalcTextSize(s_last.c_str());
    const ImVec2 at((from.x + to.x - size.x) * 0.5f, to.y - (to.y - from.y) * 0.17f);
    ImDrawList  *draw = ImGui::GetBackgroundDrawList();
    draw->AddText(ImVec2(at.x + 2.0f, at.y + 2.0f), IM_COL32(0, 0, 0, (int)(190.0f * s_shown)), s_last.c_str());
    draw->AddText(at, IM_COL32(214, 204, 182, (int)(240.0f * s_shown)), s_last.c_str());
    crayon::popHand();
}

/* In a test window: what is tested and what happened last. */
void drawTest()
{
    static const char *const s_title = std::getenv("ROR15_TITLE");
    const std::string        words = pace();
    if (s_title == nullptr)
        return;
    ImVec2 from, to;
    ui::picture(&from, &to);
    ImGui::SetNextWindowPos(ImVec2(from.x + 8.0f, from.y + 8.0f));
    ImGui::SetNextWindowBgAlpha(0.55f);
    if (ImGui::Begin("##test", nullptr, NO_KEYS | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                            ImGuiWindowFlags_NoFocusOnAppearing))
    {
        RosePanEventStatus status;
        RosePanEventTest_GetStatus(&status);
        const std::string doing = playStatus();
        ImGui::TextUnformatted(!doing.empty() ? doing.c_str() : wandering() ? "Walking through the rooms" : s_title);
        ImGui::TextDisabled("chapter %d, room %d.  F3: the menu", status.stage, status.room);
        ImGui::TextDisabled("%s", words.c_str());
        for (const std::string &line : lastNotes())
            ImGui::TextUnformatted(line.c_str());
    }
    ImGui::End();
}

/* The program on disk is newer than this one: Linux then calls the running one "deleted". */
bool newVersion()
{
    using Clock = std::chrono::steady_clock;
    static Clock::time_point s_next;
    static bool              s_new;
    if (s_new || Clock::now() < s_next || home::player())       /* only the tools can open the new one */
        return s_new;
    s_next = Clock::now() + std::chrono::seconds(2);
    std::error_code   ec;
    std::string       path = std::filesystem::read_symlink("/proc/self/exe", ec).string();
    const std::string gone = " (deleted)";
    if (ec || path.size() < gone.size() || path.compare(path.size() - gone.size(), gone.size(), gone) != 0)
        return false;
    path.resize(path.size() - gone.size());
    const auto age = std::filesystem::file_time_type::clock::now() - std::filesystem::last_write_time(path, ec);
    s_new = !ec && age > std::chrono::seconds(5);          /* not while it is still being written */
    return s_new;
}

/* ror.py sees the file and opens the game again, in this room. */
void restart()
{
    if (const char *last = home::setting("ROR15_LAST"))
    {
        std::ofstream(std::filesystem::path(last).replace_filename("restart")) << (atTitle() ? "title\n" : "restart\n");
        SDL_Event quit = {};
        quit.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit);
    }
}

/* "chapter room" in a small file, so ROR opens where you stopped. */
void rememberRoom()
{
    static const char *const s_file = home::setting("ROR15_LAST");
    static int               s_stage = -1, s_room = -1;
    if (s_file == nullptr)
        return;
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    if (status.busy || (status.stage == s_stage && status.room == s_room) || RosePanEventTest_ChapterOfStage(status.stage) < 0)
        return;
    s_stage = status.stage;
    s_room = status.room;
    std::ofstream(s_file) << s_stage << ' ' << s_room << '\n';
}

} // namespace

void toggleStation()
{
    if (launcher::on())
        return launcher::key();
    s_open = !s_open;
}

bool stationOpen()
{
    return s_open;
}

void openStation(bool open)
{
    s_open = open;
}

void drawStation()
{
    static const bool s_ready = [] {
        const char *project = home::setting("ROR15_PROJECT");
        ui::project.folder = project != nullptr ? project : "";
        const char *open = home::setting("ROR15_STATION");
        s_open = open != nullptr && *open == '1' && !launcher::on();
        return !ui::project.folder.empty();
    }();
    drawMelt();
    look::tick();
    ui::hand();
    rememberRoom();
    mapTick();
    if ((s_open || launcher::slides() > 0.0f) && s_ready)
        ui::drawFrame(newVersion(), restart);
    else
        ui::putAway();
    launcher::draw();
    drawBreath();
    drawWords();
    drawSigns();
    lockon::draw();
    slate::sample();
    controls::draw();
    yard::draw();
    markkey::draw();
    drawScene();
    drawWhere();
    ui::debugKeys();
    drawTest();
    if (!s_open || s_ready)
        return;
    if (ImGui::Begin("ROR (F3)", &s_open, NO_KEYS | ImGuiWindowFlags_AlwaysAutoResize))
        ImGui::TextUnformatted("Start the game with ROR, so its tools find the project.");
    ImGui::End();
}

} // namespace ror15
