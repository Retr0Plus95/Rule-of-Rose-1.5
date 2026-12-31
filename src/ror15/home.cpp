#include "ror15/home.h"
#include "ror15/image.h"

#include "rosepan/io/rosepan_paths.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace ror15::home
{
namespace
{
namespace fs = std::filesystem;

std::string beside()                                            /* the folder of the program, with / at its end */
{
    const char *base = SDL_GetBasePath();
    std::string out = base != nullptr ? base : "./";
    std::replace(out.begin(), out.end(), '\\', '/');
    return out;
}

/* The numbers and switches: a copy of those that came with the download, once. Theirs are never written, and a newer download doesn't take the player's away. */
void copyOnce(const fs::path &from, const fs::path &to)
{
    std::error_code ec;
    if (fs::is_regular_file(to, ec) && fs::file_size(to, ec) > 0)
        return;
    const fs::path fresh = to.string() + ".new";
    fs::copy_file(from, fresh, fs::copy_options::overwrite_existing, ec);
    if (!ec)
        fs::permissions(fresh, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::add, ec);      /* the download may lie where nobody writes */
    if (!ec)
        fs::rename(fresh, to, ec);
    if (ec)
        std::fprintf(stderr, "ror15: %s can't be written, so nothing that is changed stays: %s\n", to.string().c_str(), ec.message().c_str());
}

const std::map<std::string, std::string> &places()
{
    static const std::map<std::string, std::string> s_places = [] {
        const std::string ours = beside(), own = RosePan_PathUserDir();
        std::error_code   ec;
        fs::create_directories(own + "play", ec);
        copyOnce(ours + "mods/ror15/feel.txt", own + "feel.txt");
        return std::map<std::string, std::string>{
            { "ROR15_PROJECT", ours.substr(0, ours.size() - 1) },
            { "ROR15_THINGS", ours + "mods/ror15/things" },
            { "ROR15_FEEL", own + "feel.txt" },
            { "ROR15_ROOMS", own + "rooms" },
            { "ROR15_LAST", own + "play/last-room.txt" },
        };
    }();
    return s_places;
}

/* ---- the disc ---- */

std::string inCapitals(std::string words)
{
    std::transform(words.begin(), words.end(), words.begin(), [](unsigned char c) { return (char)(c >= 'a' && c <= 'z' ? c - 32 : c); });
    return words;
}

/* The program of a disc in this folder, SLUS_214.48 or that of another country; "" without one. */
std::string programOf(const std::string &folder)
{
    std::string     other;
    std::error_code ec;
    for (fs::directory_iterator it(folder, ec), none; !ec && it != none; it.increment(ec))
    {
        std::string name = inCapitals(it->path().filename().string());
        name = name.substr(0, name.find(';'));
        if (name == "SLUS_214.48")
            return name;
        if (name.size() == 11 && name[0] == 'S' && name[4] == '_' && name[8] == '.')
            other = name;
    }
    return other;
}

bool hidden()                                                   /* a test, whatever folder it runs from */
{
    for (const char *name : { "ROR15_ASK", "ROR15_TESTER", "ROSEPAN_SHOT_DIR", "ROSEPAN_EVENT_TEST_LOG" })
        if (std::getenv(name) != nullptr)
            return true;
    const char *driver = std::getenv("SDL_VIDEODRIVER");
    return driver != nullptr && (std::string(driver) == "dummy" || std::string(driver) == "offscreen");
}
} // namespace

bool player()
{
    static const bool s_player = [] {
        std::error_code ec;
        return std::getenv("ROR15_PROJECT") == nullptr && std::getenv("ROR15_FEEL") == nullptr && fs::is_directory(beside() + "mods/ror15", ec);
    }();
    return s_player;
}

const char *setting(const char *name)
{
    if (const char *given = std::getenv(name))
        return given;
    if (!player())
        return nullptr;
    const auto place = places().find(name);
    return place != places().end() ? place->second.c_str() : nullptr;
}

/* What is wrong with what the player has chosen; "" when it is right. */
std::string discWrong(const std::string &chosen)
{
    static const std::string OURS = "This game needs the American one, SLUS-21448.";
    switch (image::looks(chosen))
    {
    case image::Is::RAW:
        return "This image has 2352 bytes in each sector (often a .bin with a .cue). Make an .iso of the disc, or copy its files into a folder.";
    case image::Is::PACKED:
        return "This file is packed. Unpack it, so that there is an .iso, and choose that.";
    case image::Is::DISC:
        if (const std::string is = image::program(chosen); is != "SLUS_214.48")
            return is.empty() ? "This is the image of another disc, not of Rule of Rose." : "This is the image of the disc " + is + ". " + OURS;
        break;
    case image::Is::NOTHING:
        std::error_code ec;
        if (!fs::is_directory(chosen, ec))
            return "This is no image of a disc.";
        if (const std::string is = programOf(chosen); !is.empty() && is != "SLUS_214.48")
            return "The files are those of the disc " + is + ". " + OURS;
        break;
    }
    if (RosePan_PathLooksLikeDataDir(chosen.c_str()) == 0)
        return "The files of the game aren't all there: DATA/CMNTEX is missing.";
    return {};
}

namespace
{
struct Choice
{
    std::mutex  lock;
    bool        done = false;
    std::string path, failed;
};

void SDLCALL chosen(void *data, const char *const *files, int)
{
    Choice                           *c = static_cast<Choice *>(data);       /* another thread, on some systems */
    const std::lock_guard<std::mutex> guard(c->lock);
    if (files == nullptr)
        c->failed = SDL_GetError();
    else if (files[0] != nullptr)
        c->path = files[0];
    c->done = true;
}

/* The system's own window for a file or a folder. "": nothing was chosen. */
std::string asks(bool folder, std::string *failed)
{
    static Choice                     s_choice;             /* it may answer late: never on the stack */
    static const SDL_DialogFileFilter KINDS[] = { { "Image of the disc (.iso)", "iso;ISO" }, { "All files", "*" } };
    {
        const std::lock_guard<std::mutex> guard(s_choice.lock);
        s_choice.done = false;
        s_choice.path = s_choice.failed = "";
    }
    if (folder)
        SDL_ShowOpenFolderDialog(chosen, &s_choice, nullptr, nullptr, false);
    else
        SDL_ShowOpenFileDialog(chosen, &s_choice, nullptr, KINDS, 2, nullptr, false);
    for (;;)
    {
        SDL_PumpEvents();
        {
            const std::lock_guard<std::mutex> guard(s_choice.lock);
            if (s_choice.done)
            {
                *failed = s_choice.failed;
                return s_choice.path;
            }
        }
        SDL_Delay(20);
    }
}
} // namespace

bool discThere()
{
    if (!player())
        return true;                                            /* started by the tools: they have looked already */
    const std::string where = beside() + "disc";
    std::string       now = RosePan_PathDataDir();
    std::string       wrong = RosePan_PathLooksLikeDataDir(now.c_str()) != 0 ? discWrong(now) : "";
    if (wrong.empty() && RosePan_PathLooksLikeDataDir(now.c_str()) != 0)
        return true;
    if (const std::string there = programOf(where); wrong.empty() && !there.empty())
        wrong = discWrong(where);
    std::fprintf(stderr, "ror15: the disc isn't there. %s\n", wrong.c_str());
    if (hidden())
        return false;
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))                     /* the window for a file needs it */
        std::fprintf(stderr, "ror15: no window: %s\n", SDL_GetError());
    for (;;)
    {
        const std::string words = (wrong.empty() ? std::string() : wrong + "\n\n") +
                                  "Rule of Rose 1.5 needs your own disc of Rule of Rose, the American one (SLUS-21448): an image of it (.iso), or a folder with everything that is on it.\n\n"
                                  "It stays where it is. Nothing in it is changed or copied, and you are only asked once.";
        static const SDL_MessageBoxButtonData BUTTONS[] = {
            { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Close" },
            { 0, 2, "Choose a folder" },
            { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Choose the .iso" },
        };
        const SDL_MessageBoxData box = { SDL_MESSAGEBOX_INFORMATION, nullptr, wrong.empty() ? "Where is your disc?" : "That isn't it yet", words.c_str(), 3, BUTTONS, nullptr };
        int                      pressed = 0;
        if (!SDL_ShowMessageBox(&box, &pressed) || pressed <= 0)
            return false;
        std::string       failed;
        const std::string path = asks(pressed == 2, &failed);
        if (!failed.empty())
        {
            wrong = "The window to choose a file didn't open (" + failed + "). Put the .iso, or everything on the disc, into this folder and start the game again:\n" + where;
            continue;
        }
        if (path.empty())
        {
            wrong.clear();
            continue;
        }
        wrong = discWrong(path);
        if (wrong.empty())
        {
            RosePan_PathChooseDataDir(path.c_str());
            return true;
        }
    }
}
} // namespace ror15::home
