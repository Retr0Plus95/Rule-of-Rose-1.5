/* How smoothly it runs: the strip under the test window, the list of the slowest places, and the counter over the own game.
 * src/ror15/watch.cpp measures, tools/speed.py keeps tests/speed.tsv. */
#include "ror15/ui/ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "ror15/ror15.h"
#include "ror15/ui/crayon.h"
#include "rosepan/rosepan_eventtest.h"

namespace ror15::ui
{
namespace
{
/* the columns of tests/speed.tsv */
enum { CHAPTER, ROOM, KIND, ID, AVERAGE, LOW, LATE, OWN, PICTURES, WORST, WORK, AT_X, AT_Z, USUAL, WHY, BUSY, BEFORE };

constexpr float BEAT = 1000.0f / 60.0f, HIGHEST = BEAT * 4.0f;
constexpr ImU32 QUIET = IM_COL32(121, 108, 94, 255);        /* on time: nothing to look at. Green is too near to yellow for many eyes */

using Row = std::vector<std::string>;

int number(const Row &r, int column)
{
    return std::atoi(r[(std::size_t)column].c_str());
}

/* Late pictures by its own work count, whatever else the PC did; the others only from a quiet PC. */
Pace paceOf(const Row &r)
{
    const int pictures = std::max(1, number(r, PICTURES));
    if (number(r, OWN) >= 3 && number(r, OWN) * 100 >= pictures)
        return SLOW;
    if (r[BUSY] == "yes")
        return number(r, OWN) > 0 ? DROPS : STEADY;
    return number(r, OWN) > 0 || std::atof(r[LOW].c_str()) < 40.0 ? DROPS : STEADY;
}

std::string whatOf(const Row &r)
{
    if (r[KIND] == "test")
    {
        for (const auto &t : project.plays)
            if (t[0] == r[ID])
                return "Test " + r[ID] + (t[1].empty() ? "" : ": " + t[1]);
        return "Test " + r[ID];
    }
    return (r[KIND] == "scene" ? "Scene in room " : "Room ") + r[ROOM];
}

std::string whyOf(const Row &r)
{
    std::string text = number(r, LATE) == 0 ? "No picture came late" : number(r, LATE) == 1 ? "1 picture late" : r[LATE] + " pictures late";
    if (number(r, OWN) > 0)
        text += ", " + r[OWN] + " by its own work";
    if (number(r, LATE) > 0)
        text += ". " + r[WORST] + " ms: " + r[WHY];
    return text;
}
} // namespace

Pace paceOf(int chapter, int room)
{
    Pace worst = UNMEASURED;
    for (const Row &r : project.speeds)
        if (number(r, CHAPTER) == chapter && number(r, ROOM) == room && r[KIND] != "test")
            worst = std::max(worst, paceOf(r));
    return worst;
}

/* The lines about one room, or about one test. */
void speedLines(int chapter, int room, const std::string &test)
{
    bool first = true;
    for (const Row &r : project.speeds)
    {
        if (test.empty() ? number(r, CHAPTER) != chapter || number(r, ROOM) != room : r[KIND] != "test" || r[ID] != test)
            continue;
        if (first)
            crayon::title("How smoothly it runs");
        first = false;
        const Pace pace = paceOf(r);
        ImGui::PushStyleColor(ImGuiCol_Text, crayon::tone(pace == SLOW ? crayon::RED : pace == DROPS ? crayon::YELLOW : crayon::CHALK));
        ImGui::TextWrapped("%s: %s pictures a second, %s at its slowest%s", whatOf(r).c_str(), r[AVERAGE].c_str(), r[LOW].c_str(),
                           r[BEFORE].empty() ? "" : (", " + r[BEFORE] + " before").c_str());
        ImGui::PopStyleColor();
        ImGui::TextDisabled("%s.%s", whyOf(r).c_str(), r[BUSY] == "yes" ? " The PC was busy." : "");
    }
}

/* One bar for each picture of the last seconds, the newest at the right: how long it was waited for. The line is 60 a second. */
void drawBeats(ImVec2 a, ImVec2 b, const std::vector<Beat> &beats)
{
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(a, b, IM_COL32(24, 18, 15, 255));
    const float high = b.y - a.y, wide = 2.0f, due = b.y - high * BEAT / HIGHEST;
    const int   fit = std::min((int)((b.x - a.x) / wide), (int)beats.size());
    const Beat *under = nullptr;
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const bool   hot = ImGui::IsMouseHoveringRect(a, b);
    for (int i = 0; i < fit; i++)
    {
        const Beat &beat = beats[beats.size() - (std::size_t)fit + (std::size_t)i];
        const float x = b.x - (float)(fit - i) * wide, tall = high * std::clamp(beat.gap, 1.0f, HIGHEST) / HIGHEST;
        const bool  late = beat.gap > BEAT * 1.5f;
        draw->AddRectFilled(ImVec2(x, b.y - tall), ImVec2(x + (late ? wide : 1.0f), b.y), !late ? QUIET : beat.work > BEAT ? crayon::RED : crayon::YELLOW);
        if (hot && mouse.x >= x && mouse.x < x + wide)
            under = &beat;
    }
    draw->AddLine(ImVec2(a.x, due), ImVec2(b.x, due), crayon::faded(crayon::CHALK, 0.35f));
    crayon::spotAt("##beats", a, b);
    if (under != nullptr)
        ImGui::SetTooltip("%.0f ms for this picture, %.0f ms of it the game's own work.\nThe line: 16.7 ms, 60 pictures a second.", under->gap, under->work);
}

void drawSpeed()
{
    static int s_kind;
    static const char *const KINDS[] = { "All", "Rooms", "Scenes", "Tests" }, *const NAMES[] = { "", "room", "scene", "test" };
    int counts[4] = {}, rooms = 0;
    for (const Row &r : project.speeds)
    {
        counts[paceOf(r)]++;
        rooms += r[KIND] == "room";
    }
    ImGui::TextWrapped("%s", project.speeds.empty() ? "Nothing is measured yet. The tester writes down every room, scene and test that it plays."
                                                    : (std::to_string(rooms) + (rooms == 1 ? " room measured. " : " rooms measured. ") + (counts[SLOW] == 0 ? "None is" : std::to_string(counts[SLOW]) + (counts[SLOW] == 1 ? " place is" : " places are")) +
                                                       " too slow by the game's own work.").c_str());
    for (int i = 0; i < 4; i++)
    {
        if (i > 0)
            ImGui::SameLine();
        if (crayon::button((std::string(KINDS[i]) + "##speed").c_str(), s_kind == i))
            s_kind = i;
    }
    std::vector<const Row *> rows;
    for (const Row &r : project.speeds)
        if (s_kind == 0 || r[KIND] == NAMES[s_kind])
            rows.push_back(&r);
    std::stable_sort(rows.begin(), rows.end(), [](const Row *x, const Row *y) {
        const Pace p = paceOf(*x), q = paceOf(*y);
        return p != q ? p > q : std::atof((*x)[LOW].c_str()) < std::atof((*y)[LOW].c_str());
    });
    if (ImGui::BeginChild("##slowest", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoNav))
        for (std::size_t i = 0; i < std::min<std::size_t>(rows.size(), 60); i++)
        {
            const Row        &r = *rows[i];
            const Pace        pace = paceOf(r);
            const std::string id = "##speed " + r[CHAPTER] + ":" + r[ROOM] + " " + r[KIND] + r[ID];
            if (crayon::row(id.c_str(), pace == SLOW ? crayon::BROKEN : pace == DROPS ? crayon::LOOK : crayon::GOOD, whatOf(r) + ", chapter " + r[CHAPTER], whyOf(r),
                            std::to_string((int)std::lround(std::atof(r[LOW].c_str()))), false))
                showRoom(number(r, CHAPTER), number(r, ROOM));
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("One picture in a hundred comes slower than %s a second; on average %s.%s%s\nClick: show it on the map.", r[LOW].c_str(), r[AVERAGE].c_str(),
                                  r[BEFORE].empty() ? "" : (" Before: " + r[BEFORE] + ".").c_str(), r[BUSY] == "yes" ? "\nThe PC was busy meanwhile: only the game's own work counts." : "");
        }
    ImGui::EndChild();
}

/* In the corner of the own game, also while the tools are away. */
bool &counterShown()
{
    static bool s_shown;
    return s_shown;
}

void drawCounter()
{
    if (!counterShown())
        return;
    ImVec2 a, b;
    picture(&a, &b);
    const Smooth &s = smooth();
    char          text[64];
    std::snprintf(text, sizeof(text), "%.0f", s.now);
    char more[64];
    std::snprintf(more, sizeof(more), "slowest %.0f, late %d", s.low, s.late);
    ImDrawList  *draw = ImGui::GetForegroundDrawList();
    const float  size = ImGui::GetFontSize();
    const ImVec2 big = ImGui::GetFont()->CalcTextSizeA(size * 1.5f, 1e6f, 0.0f, text), small = ImGui::GetFont()->CalcTextSizeA(size * 0.85f, 1e6f, 0.0f, more);
    const float  wide = std::max(big.x, small.x) + 16.0f;
    const ImVec2 at(b.x - wide - 10.0f, a.y + 10.0f), end(b.x - 10.0f, a.y + 18.0f + big.y + small.y);
    draw->AddRectFilled(at, end, IM_COL32(15, 10, 9, 170), 2.0f);
    draw->AddText(ImGui::GetFont(), size * 1.5f, ImVec2(end.x - 8.0f - big.x, at.y + 2.0f), s.now < 50.0f ? crayon::YELLOW : crayon::CHALK, text);
    draw->AddText(ImGui::GetFont(), size * 0.85f, ImVec2(end.x - 8.0f - small.x, at.y + 4.0f + big.y), crayon::SOFT, more);
    crayon::spotAt("##counter", at, end);
}

} // namespace ror15::ui
