/* Different the second time (luck.h). */
#include "ror15/home.h"
#include "ror15/luck.h"

#include "ror15/feel.h"
#include "ror15/ror15.h"
#include "ror15/soothes.h"

#include "game/gamman.h"
#include "rosepan/io/rosepan_paths.h"
#include "sequence/sequence.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <utility>

namespace ror15::luck
{
namespace
{
constexpr unsigned BITS = 15u << soothes::LUCK;
constexpr int      STEP = 0x27, FROM = 1010, HUNT = 1014;       /* where the step of the story stands; here the hunt and the hide and seek begin */

void is(int n) { soothes::word((soothes::word() & ~BITS) | (unsigned)n << soothes::LUCK); }

bool played()                                                   /* somebody plays it, and it isn't a test */
{
    static const bool s_played = std::getenv("ROR15_LUCK") != nullptr ||         /* a test that wants to be taken for somebody */
                                 (home::setting("ROR15_LAST") != nullptr && std::getenv("ROR15_TESTER") == nullptr && std::getenv("ROR15_ASK") == nullptr);
    return s_played;
}

/* The luck of the next new game stands beside the saves. It is written when a game has got as far as the hunt, so whoever begins anew three times in the barn still gets the first one. */
std::filesystem::path file()
{
    static const char *const s_folder = std::getenv("ROR15_SAVES");         /* for tests, as in saves.cpp */
    return (s_folder != nullptr ? std::filesystem::path(s_folder) : std::filesystem::path(RosePan_PathUserDir()) / "autosave") / "luck.txt";
}

int coming()
{
    std::error_code ec;
    if (std::filesystem::exists(file(), ec))
    {
        int n = -1;
        if (std::ifstream in(file()); in >> n && n >= 0 && n <= MOST)
            return n;
        return 1 + (int)(std::time(nullptr) % MOST);            /* it can't be read: any but the first */
    }
    for (const auto &f : std::filesystem::directory_iterator(file().parent_path(), ec))
        if (f.path().extension() == ".sav")                     /* played before there was any luck: that was the first game */
            return 1;
    return 0;
}

void counts()
{
    const int       next = (int)((soothes::word() & BITS) >> soothes::LUCK) % MOST + 1;
    std::error_code ec;
    std::filesystem::create_directories(file().parent_path(), ec);
    std::ofstream(file()) << next << "\n";
    std::fprintf(stderr, "ror15luck %d this game has the luck %d, the next new one gets %d\n", gameStep(), number(), next);
}
} // namespace

int number() { return feel().second_time != 0.0f ? (int)((soothes::word() & BITS) >> soothes::LUCK) : 0; }

int of(int places, int which)
{
    const int n = number();
    if (n == 0 || places < 2)
        return 0;
    if (places != 3)
        return places % 2 == 0 && places > 2 ? n * 3 % places : n % places;
    static constexpr int STEPS[4][2] = { { 1, 0 }, { 2, 0 }, { 1, 1 }, { 2, 2 } };         /* every step, and every third step besides: none of the sums is a whole round, so none stays where it was */
    const int (&s)[2] = STEPS[which & 3];
    return (n * s[0] + n / 3 * s[1]) % 3;
}

bool swaps(int which) { return (number() >> (which & 3) & 1) != 0; }

void begins()
{
    if (g_gamMan.m_chapter != 1 || !played())
        return;
    is(coming());
    std::fprintf(stderr, "ror15luck %d a new game: its luck is %d\n", gameStep(), number());
}

void step()
{
    static int s_was;
    const int  now = g_gamMan.m_chapter == 1 ? g_sequence.m_global[STEP] : 0, was = std::exchange(s_was, now);
    if (was >= FROM && was < HUNT && now >= HUNT && played())
        counts();
}

bool order(std::istringstream &in, std::string *more)
{
    std::string word;
    in >> word;
    if (word == "begins")
        is(coming());
    else if (word == "counts")
        counts();
    else if (!word.empty() && word.find_first_not_of("0123456789") == word.npos && std::atoi(word.c_str()) <= MOST)
        is(std::atoi(word.c_str()));
    else
        return *more = "yard luck 0 to 15 | begins | counts", false;
    return true;
}

void facts(std::map<std::string, std::string> *f) { (*f)["luck"] = std::to_string(number()); }
} // namespace ror15::luck
