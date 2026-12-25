/* The Workshop: what she holds, and our own models in its place. A model saved in Blender changes in her hand while the game runs
 * (tools/models.py turns it into the game's format, src/ror15/models.cpp loads it). */
#include "ror15/debug.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/ui.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>

namespace ror15::ui
{
namespace
{
namespace fs = std::filesystem;

struct Thing
{
    int         id;
    const char *model;                          // its name on the disc
};
constexpr Thing THINGS[] = { { 0xa36, "knife" }, { 0xa39, "ironpipe" }, { 0xa3d, "itaburistick" }, { 0xa40, "icepick" }, { 0xa3a, "scoop" },
                             { 0xa29, "enemax" }, { 0xa28, "enmhammer" }, { 0xa2f, "sickle" }, { 0xa2a, "enemsaw" }, { 0xa2e, "scissors" },
                             { 0xa25, "mop" }, { 0xa26, "houki" }, { 0xa27, "brush" }, { 0xa37, "frknife" } };
constexpr const char *FOLDERS[] = { "art/weapons", "mods/ror15/models" };      // ours, and what lies only on this PC

int                                                 s_chosen = 0xa39, s_job;
std::map<std::string, std::string>                  s_placed;           // the thing, and our file in its place
std::vector<std::string>                            s_files;            // every .glb there is, from the project's folder on
std::map<std::string, fs::file_time_type>           s_asked, s_seen;    // the .glb that was turned last, the .mdl that was looked at last

std::string labelOf(int id)
{
    for (const auto &[each, label] : debug::weapons())
        if (each == id)
            return label;
    return "";
}

fs::path whole(const std::string &file)
{
    return fs::path(project.folder) / file;     // a whole path stays one
}

fs::file_time_type timeOf(const fs::path &file)
{
    std::error_code ec;
    const auto      time = fs::last_write_time(file, ec);
    return ec ? fs::file_time_type::min() : time;
}

void take(const std::string &file, const std::string &model)
{
    s_asked[model] = timeOf(whole(file));
    s_job = ask({ "model", "make", file, model });
}
} // namespace

/* Twice a second, on every page: was a model saved in Blender, and is a new one ready for her hand? */
void settleModels()
{
    using Clock = std::chrono::steady_clock;
    static Clock::time_point s_next;
    if (project.folder.empty() || Clock::now() < s_next)
        return;
    s_next = Clock::now() + std::chrono::milliseconds(500);

    const fs::path ours = whole(FOLDERS[1]);
    s_placed.clear();
    std::ifstream in(ours / "placed.tsv");
    for (std::string line; std::getline(in, line);)
        if (const size_t tab = line.find('\t'); tab != std::string::npos)
            s_placed[line.substr(0, tab)] = line.substr(tab + 1);
    s_files.clear();
    for (const char *folder : FOLDERS)
    {
        std::error_code ec;
        for (const auto &entry : fs::directory_iterator(whole(folder), ec))
            if (entry.path().extension() == ".glb")
                s_files.push_back(std::string(folder) + "/" + entry.path().filename().string());
    }
    std::sort(s_files.begin(), s_files.end());

    for (const Thing &t : THINGS)
    {
        const auto ready = timeOf(ours / (std::string(t.model) + ".mdl"));
        if (const auto at = s_seen.find(t.model); at == s_seen.end())
            s_seen[t.model] = ready;
        else if (at->second != ready)
        {
            at->second = ready;
            if (debug::inHand() == t.id)
                debug::give(t.id);
        }
        const auto placed = s_placed.find(t.model);
        if (placed == s_placed.end())
            continue;
        const auto saved = timeOf(whole(placed->second));
        if (saved > ready && saved != s_asked[t.model])
            take(placed->second, t.model);
    }
}

void drawWeapons()
{
    for (const Thing &t : THINGS)
    {
        const auto placed = s_placed.find(t.model);
        const bool own = placed != s_placed.end();
        const std::string label = labelOf(t.id);
        if (crayon::row((label + "##thing").c_str(), own ? crayon::GOOD : crayon::NO_MARK, label,
                        own ? "ours: " + fs::path(placed->second).stem().string() : "", debug::inHand() == t.id ? "in her hand" : "", s_chosen == t.id))
            s_chosen = t.id;
    }
}

void drawModel()
{
    const Thing      &t = *std::find_if(std::begin(THINGS), std::end(THINGS), [](const Thing &each) { return each.id == s_chosen; });
    const auto        placed = s_placed.find(t.model);
    const std::string file = placed != s_placed.end() ? placed->second : "";
    const bool        busy = fate(s_job) == WAITING;
    crayon::title(labelOf(t.id).c_str());
    if (crayon::button("Into her hand##thing", debug::inHand() == t.id))
        debug::give(t.id);

    crayon::title("Its model");
    ImGui::BeginDisabled(busy);
    if (crayon::row("The game's own##model", crayon::NO_MARK, "The game's own", "", "", file.empty()) && !file.empty())
        s_job = ask({ "model", "undo", t.model });
    for (const std::string &each : s_files)
        if (crayon::row((each + "##model").c_str(), crayon::NO_MARK, fs::path(each).stem().string(), fs::path(each).parent_path().string(), "", each == file))
            take(each, t.model);
    ImGui::EndDisabled();
    ImGui::Spacing();
    if (crayon::button("Folder for your models"))
        ask({ "model", "folder" });
    ImGui::PushStyleColor(ImGuiCol_Text, crayon::tone(crayon::SOFT));
    ImGui::TextWrapped("Every .glb from Blender in this folder shows up here. Save it again, and it changes in her hand.");
    ImGui::PopStyleColor();

    crayon::title("In Blender");
    ImGui::TextWrapped("Her right palm is the middle of the world. The tip points along the green line, the edge up. A metre is a metre. One picture for all of it, 256 x 256 at most.");
    if (crayon::button("Look at the game's own in Blender"))
        ask({ "model", "export", t.model });
    ImGui::PushStyleColor(ImGuiCol_Text, crayon::tone(crayon::SOFT));
    ImGui::TextWrapped("For its size only: it is the game's art, it stays on this PC.");
    ImGui::PopStyleColor();
}

} // namespace ror15::ui
