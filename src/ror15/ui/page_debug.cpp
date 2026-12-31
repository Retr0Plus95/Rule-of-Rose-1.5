/* The Debug page: a fight at the press of a button, the clock, what happened in it and why, and what is in the room. */
#include "ror15/feel.h"
#include "ror15/controls.h"
#include "ror15/debug.h"
#include "ror15/markkey.h"
#include "ror15/furnish.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/ui.h"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ror15::ui
{
namespace
{

/* Buttons beside each other, as many as fit. */
void beside(const char *next)
{
    ImGui::SameLine();
    if (ImGui::GetContentRegionAvail().x < ImGui::CalcTextSize(next, ImGui::FindRenderedTextEnd(next)).x + 24.0f)
        ImGui::NewLine();
}

template <typename T, std::size_t N>
void choice(const std::pair<const char *, T> (&all)[N], T *value)
{
    bool first = true;
    for (const auto &[label, means] : all)
    {
        if (!first)
            beside(label);
        first = false;
        if (crayon::button(label, *value == means))
            *value = means;
    }
}

ImU32 colorOf(debug::What what)
{
    switch (what)
    {
    case debug::SHE_HITS: return crayon::tone(crayon::GREEN);
    case debug::SHE_IS_HIT: return crayon::tone(crayon::RED);
    case debug::SENSES: return crayon::tone(crayon::YELLOW);
    case debug::OTHER: return crayon::tone(crayon::CHALK);
    default: return crayon::tone(crayon::SOFT);
    }
}
} // namespace

void drawClock()
{
    using namespace debug;
    if (crayon::button(paused() ? "Go on (F5)##clock" : "Pause (F5)##clock", paused()))
        pause(!paused());
    beside("One step (F6)");
    if (crayon::button("One step (F6)"))
        step(1);
    beside("Ten steps");
    if (crayon::button("Ten steps"))
        step(10);
    static constexpr std::pair<const char *, int> SPEEDS[] = { { "Full speed", 1 }, { "Half", 2 }, { "Quarter", 4 }, { "Eighth", 8 } };
    for (const auto &[label, times] : SPEEDS)
    {
        beside(label);
        if (crayon::button(label, slowness() == times))
            slow(times);
    }
}

namespace
{
/* One blow as a line: from its first frame to its last, red where it can hit, a mark where it did. */
void drawBlow(const debug::Blow &b)
{
    const float  high = ImGui::GetTextLineHeight() + 6.0f, names = 150.0f, wide = ImGui::GetContentRegionAvail().x;
    const ImVec2 a = ImGui::GetCursorScreenPos();
    ImDrawList  *draw = ImGui::GetWindowDrawList();
    ImGui::Dummy(ImVec2(wide, high));
    const bool hot = ImGui::IsItemHovered();
    draw->AddText(ImVec2(a.x, a.y + 3.0f), b.hers ? crayon::tone(crayon::CHALK) : crayon::tone(crayon::YELLOW), b.who.c_str());
    const float x = a.x + names, w = std::max(40.0f, wide - names - 170.0f), top = a.y + 5.0f, low = a.y + high - 5.0f, all = std::max({ b.length, b.now, 1.0f });
    const auto  at = [&](float frame) { return x + w * std::clamp(frame / all, 0.0f, 1.0f); };
    draw->AddRectFilled(ImVec2(x, top), ImVec2(x + w, low), IM_COL32(70, 56, 48, 255), 2.0f);
    if (b.to >= 0.0f)
        draw->AddRectFilled(ImVec2(at(b.from), top), ImVec2(std::max(at(b.to + 1.0f), at(b.from) + 3.0f), low), crayon::tone(crayon::RED), 2.0f);
    if (b.hit >= 0.0f)
        draw->AddRectFilled(ImVec2(at(b.hit) - 1.5f, top - 4.0f), ImVec2(at(b.hit) + 1.5f, low + 4.0f), crayon::tone(crayon::CHALK));
    if (!b.over)
        draw->AddLine(ImVec2(at(b.now), top - 3.0f), ImVec2(at(b.now), low + 3.0f), crayon::tone(crayon::YELLOW), 1.5f);
    char end[80];
    if (b.hit >= 0.0f)
        std::snprintf(end, sizeof(end), "hit in frame %.0f", b.hit);
    else if (b.to < 0.0f)
        std::snprintf(end, sizeof(end), "%s", b.over ? "broken off" : "");
    else if (b.gap > 9000.0f)
        std::snprintf(end, sizeof(end), "nobody there");
    else
        std::snprintf(end, sizeof(end), b.gap > 0.0f ? "%.0f cm short" : "touched, no hit", b.gap);
    draw->AddText(ImVec2(x + w + 10.0f, a.y + 3.0f), b.hit >= 0.0f ? (b.hers ? crayon::tone(crayon::GREEN) : crayon::tone(crayon::RED)) : crayon::tone(crayon::SOFT), end);
    if (hot && b.to >= 0.0f)
        ImGui::SetTooltip("%s: %.0f frames. Warning until %.0f, can hit from %.0f to %.0f, then %.0f frames of opening.", b.move.c_str(), b.length, b.from, b.from, b.to, std::max(0.0f, b.length - b.to));
    else if (hot)
        ImGui::SetTooltip("%s: %.0f frames", b.move.c_str(), b.length);
}

} // namespace

void drawFight()
{
    debug::Fight &f = debug::fight();
    crayon::title("Where");
    int  chapter = 0, room = 0;
    char label[60];
    if (crayon::button("The room she is in", f.room == 0))
        f.room = 0;
    if (pickedRoom(&chapter, &room))
    {
        std::snprintf(label, sizeof(label), "Room %d, picked on the map", room);
        if (crayon::button(label, f.room != 0))
        {
            f.chapter = chapter;
            f.room = room;
        }
    }
    crayon::title("Who");
    static constexpr std::pair<const char *, const char *> WHO[] = { { "Imps", "imp" }, { "Pigs", "pig" }, { "Goats", "goat" }, { "Any", "any" } };
    bool first = true;
    for (const auto &[words, who] : WHO)
    {
        if (!first)
            beside(words);
        first = false;
        if (crayon::button(words, f.who == who))
            f.who = who;
    }
    static constexpr std::pair<const char *, int> COUNT[] = { { "1", 1 }, { "2", 2 }, { "3", 3 }, { "4", 4 }, { "6", 6 }, { "8", 8 } };
    choice(COUNT, &f.count);
    crayon::tick("With their backs to her", &f.guard);
    crayon::title("Her weapon");
    const auto &weapons = debug::weapons();
    const auto  held = std::find_if(weapons.begin(), weapons.end(), [&](const auto &w) { return w.first == f.weapon; });
    ImGui::SetNextItemWidth(-1.0f);
    const bool open = ImGui::BeginCombo("##weapon", held != weapons.end() ? held->second.c_str() : "", ImGuiComboFlags_HeightLargest);
    crayon::spot("##weapon");
    if (open)
    {
        for (const auto &[id, name] : weapons)
        {
            if (ImGui::Selectable(name.c_str(), id == f.weapon))
                f.weapon = id;
            crayon::spot(name.c_str());
        }
        ImGui::EndCombo();
    }
    crayon::title("Her life");
    static constexpr std::pair<const char *, int> LIFE[] = { { "Full", 100 }, { "Half life", 50 }, { "Nearly dead", 12 } };
    choice(LIFE, &f.life);
    crayon::tick("She can't be hurt", &debug::unhurt);
    ImGui::Dummy(ImVec2(0.0f, 4.0f));
    ImGui::BeginDisabled(debug::starting());
    if (crayon::button(debug::fights() == 0 ? "Start the fight (F8)##fight" : "Once more (F8)##fight", true, -1.0f))
        debug::start();
    ImGui::EndDisabled();
    if (debug::starting())
        ImGui::TextDisabled("She is on her way...");
    else
        ImGui::TextWrapped("The room begins anew each time. F8 works with the tools away too.");
}

void drawInside()
{
    debug::Look &l = debug::looks();
    crayon::title("Draw over the game");
    crayon::tick("Hits: bodies and blows", &l.hits);
    crayon::tick("Walls she runs into", &l.walls);
    crayon::tick("Doors and story places", &l.areas);
    crayon::tick("What they see", &l.sight);
    if (l.sight && feel().stealth == 0.0f)
        ImGui::TextWrapped("Stealth is off in Feel: they see as in 2006, that can't be drawn.");
    crayon::tick("Names and life", &l.names);
    crayon::title("In this room");
    const std::vector<debug::Thing> all = debug::things();
    if (all.empty())
        ImGui::TextWrapped("She isn't in the game yet.");
    const debug::Thing *picked = nullptr;
    for (const debug::Thing &t : all)
        if (t.oid == debug::chosen)
            picked = &t;
    if (picked == nullptr)
        debug::chosen = 0;                                      /* gone with its room */
    const float facts = picked != nullptr ? (float)(picked->facts.size() + 2) * ImGui::GetTextLineHeightWithSpacing() + ImGui::GetFrameHeight() + 8.0f : 0.0f;
    if (ImGui::BeginChild("##things", ImVec2(0.0f, std::max(80.0f, ImGui::GetContentRegionAvail().y - facts)), ImGuiChildFlags_None, ImGuiWindowFlags_NoNav))
        for (const debug::Thing &t : all)
        {
            const std::string right = t.kind == debug::Thing::SHE || t.kind == debug::Thing::ENEMY ? t.facts[0].second : "";
            if (crayon::row(("thing " + std::to_string(&t - all.data())).c_str(), t.kind == debug::Thing::ENEMY ? crayon::BROKEN : crayon::OPEN, t.name, "", right, t.oid == debug::chosen))
                debug::chosen = t.oid == debug::chosen ? 0 : t.oid;
        }
    ImGui::EndChild();
    if (picked == nullptr)
        return;
    crayon::title(picked->name.c_str());
    for (const auto &[what, value] : picked->facts)
    {
        ImGui::TextDisabled("%s", what.c_str());
        ImGui::SameLine(82.0f);
        ImGui::TextUnformatted(value.c_str());
    }
    if (picked->kind != debug::Thing::SHE && crayon::button("Put her beside it"))
    {
        bool done = false;
        for (const float away : { 90.0f, 140.0f, 200.0f })
            for (int i = 0; i < 8 && !done; i++)
                done = debug::putHer(picked->at[0] + std::sin((float)i * 0.785f) * away, picked->at[2] + std::cos((float)i * 0.785f) * away);
        if (!done)
            tell("There is no floor beside it", true);
    }
}

void drawHappened()
{
    const auto &blows = debug::blows();
    const auto &all = debug::happened();
    if (blows.empty() && all.empty())
    {
        ImGui::TextWrapped("Every blow shows here with the reason why it hit or missed. Start a fight on the left, or go to one.");
        return;
    }
    const ImVec2 room = ImGui::GetContentRegionAvail();
    const bool   wide = room.x > 700.0f;
    if (ImGui::BeginChild("##log", ImVec2(wide ? room.x * 0.42f : 0.0f, wide ? 0.0f : room.y * 0.5f), ImGuiChildFlags_None, ImGuiWindowFlags_NoNav))
    {
        for (auto h = all.rbegin(); h != all.rend(); ++h)
        {
            ImGui::TextDisabled("%6.1f", (double)h->frame / 30.0);
            ImGui::SameLine(58.0f);
            ImGui::PushStyleColor(ImGuiCol_Text, colorOf(h->what));
            if (h->times > 1)
                ImGui::TextWrapped("%s (%d times)", h->text.c_str(), h->times);
            else
                ImGui::TextWrapped("%s", h->text.c_str());
            ImGui::PopStyleColor();
        }
    }
    ImGui::EndChild();
    if (wide)
        ImGui::SameLine();
    if (ImGui::BeginChild("##blows", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoNav))
    {
        ImGui::TextDisabled("Each blow: red is when it can hit, the white mark is the hit");
        if (ImGui::GetContentRegionAvail().x > 160.0f)
        {
            ImGui::SameLine();
            if (crayon::button("Clear"))
                debug::forget();
        }
        for (auto b = blows.rbegin(); b != blows.rend(); ++b)
            drawBlow(*b);
    }
    ImGui::EndChild();
}

/* Everywhere, with the tools open or away. */
void debugKeys()
{
    using namespace debug;
    if (!ImGui::GetIO().WantTextInput && !markkey::frozen())        /* it stands for a mark: how it stood before is so again afterwards */
    {
        if (ImGui::IsKeyPressed(ImGuiKey_F5, false))
            pause(!paused());
        if (ImGui::IsKeyPressed(ImGuiKey_F6, true))
            step(1);
        if (ImGui::IsKeyPressed(ImGuiKey_F7, false))
            slow(slowness() > 1 ? 1 : 2);       /* a quarter and an eighth are on the Debug page */
        if (ImGui::IsKeyPressed(ImGuiKey_F8, false) && !starting())
            start();
        if (ImGui::IsKeyPressed(ImGuiKey_F9, false))
            controls::shows();
        if (controls::size() != 0 && ImGui::IsKeyPressed(ImGuiKey_H, false))
            controls::helps();
        if (ImGui::IsKeyPressed(ImGuiKey_F10, false))
        {
            counterShown() = !counterShown();
            ImGui::MarkIniSettingsDirty();
        }
    }
    drawLook();
    drawCounter();
    if ((!paused() && slowness() == 1) || ui::poses() || furnish::building())          /* the Build tab says it itself */
        return;
    ImVec2 a, b;
    picture(&a, &b);
    char words[90];
    if (paused())
        std::snprintf(words, sizeof(words), "Stands still. F5: go on, F6: one step");
    else
        std::snprintf(words, sizeof(words), "Slow motion. F7: full speed");
    /* big enough to be seen while one plays: it once stayed on for seven minutes unseen */
    const float  high = std::clamp((b.y - a.y) * 0.045f, ImGui::GetFontSize() * 1.6f, ImGui::GetFontSize() * 2.6f);
    const ImVec2 size = ImGui::GetFont()->CalcTextSizeA(high, 9999.0f, 0.0f, words), at((a.x + b.x - size.x) * 0.5f, a.y + 16.0f);
    ImDrawList  *draw = ImGui::GetBackgroundDrawList();
    draw->AddRectFilled(ImVec2(at.x - 18.0f, at.y - 8.0f), ImVec2(at.x + size.x + 18.0f, at.y + size.y + 8.0f), IM_COL32(20, 14, 12, 225), 4.0f);
    draw->AddText(ImGui::GetFont(), high, at, crayon::tone(crayon::YELLOW), words);
    crayon::spotAt("##clock words", at, ImVec2(at.x + size.x, at.y + size.y));
}

} // namespace ror15::ui
