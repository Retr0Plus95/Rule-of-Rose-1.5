/* The sign for a newer version (newer.h). */
#include "ror15/newer.h"

#include "ror15/feel.h"
#include "ror15/home.h"
#include "ror15/ror15.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <future>
#include <vector>

namespace ror15::newer
{
namespace
{
constexpr char ASKED[] = "https://api.github.com/repos/Retr0Plus95/Rule-of-Rose-1.5/releases/latest", PAGE[] = "https://github.com/Retr0Plus95/Rule-of-Rose-1.5/releases/latest";

/* curl comes with Windows, the Deck and nearly every Linux; without it there is no sign. */
std::string asks()
{
    const char  *words[] = { "curl", "-sfL", "-m", "10", "-A", "ror", ASKED, nullptr };
    SDL_Process *process = SDL_CreateProcess(words, true);
    if (process == nullptr)
        return "";
    std::size_t size = 0;
    int         code = -1;
    char       *all = (char *)SDL_ReadProcess(process, &size, &code);
    std::string out = all != nullptr && code == 0 ? std::string(all, size) : "";
    SDL_free(all);
    SDL_DestroyProcess(process);
    const std::size_t key = out.find("\"tag_name\"");
    if (key == std::string::npos)
        return "";
    const std::size_t a = out.find('"', out.find(':', key)), b = a == std::string::npos ? a : out.find('"', a + 1);
    if (b == std::string::npos || b - a > 24)
        return "";
    out = out.substr(a + 1, b - a - 1);
    return out.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") == std::string::npos ? out : "";
}

std::vector<int> numbers(const std::string &words)
{
    std::vector<int> all;
    for (std::size_t i = 0; i < words.size();)
        if (words[i] >= '0' && words[i] <= '9')
        {
            int n = 0;
            for (; i < words.size() && words[i] >= '0' && words[i] <= '9'; i++)
                n = n < 100000 ? n * 10 + words[i] - '0' : n;
            all.push_back(n);
        }
        else
            i++;
    return all;
}
} // namespace

bool later(const std::string &a, const std::string &b)
{
    std::vector<int> x = numbers(a), y = numbers(b);
    x.resize(std::max(x.size(), y.size())), y.resize(x.size());
    return x > y;
}

const std::string &mine()
{
    static const std::string s_mine = [] {
        const char   *folder = home::setting("ROR15_PROJECT");
        std::ifstream in(std::string(folder != nullptr ? folder : ".") + "/mods/ror15/release.txt");
        std::string   words;
        in >> words;
        return words;
    }();
    return s_mine;
}

const std::string &there()
{
    static std::string              s_there;
    static std::future<std::string> s_asks;
    static bool                     s_asked;
    if (!s_asked)
    {
        s_asked = true;
        if (const char *test = std::getenv("ROR15_NEWEST"))     /* a test: nobody is asked */
            s_there = later(test, mine()) ? test : "";
        else if (home::player() && !mine().empty() && feel().ask_newer != 0.0f)
            s_asks = std::async(std::launch::async, asks);
    }
    if (s_asks.valid() && s_asks.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        if (const std::string one = s_asks.get(); later(one, mine()))
            s_there = one;
    return s_there;
}

void opens()
{
    SDL_OpenURL(PAGE);
}
} // namespace ror15::newer
