#include "ror15/timed.h"
#include "ror15/tuned.h"
#include "ror15/ror15.h"

#include "mag/magsystem.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace ror15
{
namespace
{
struct Sum
{
    const char        *what;
    unsigned long long time;
    int                times;
};
std::vector<Sum>   s_sums;
unsigned long long s_last;
const bool         s_log = std::getenv("ROR15_LOG") != nullptr;
TUNED double   LONG = 12.0;                 /* ms: most of a picture */
} // namespace

Timed::Timed(const char *what) : m_what(what), m_since(s_log ? SDL_GetTicksNS() : 0)
{
}

Timed::~Timed()
{
    if (!s_log)
        return;
    const unsigned long long took = SDL_GetTicksNS() - m_since;
    for (Sum &s : s_sums)
        if (std::strcmp(s.what, m_what) == 0)
        {
            s.time += took;
            s.times++;
            return;
        }
    s_sums.push_back({ m_what, took, 1 });
}

void timedStep()
{
    if (!s_log)
        return;
    const unsigned long long now = SDL_GetTicksNS();
    const double             whole = (double)(now - s_last) * 1e-6;
    s_last = now;
    if (whole >= LONG && !s_sums.empty())
    {
        std::sort(s_sums.begin(), s_sums.end(), [](const Sum &a, const Sum &b) { return a.time > b.time; });
        std::string line;
        char        part[96];
        for (const Sum &s : s_sums)
            if (s.time > 500000)
            {
                std::snprintf(part, sizeof(part), ", %s %.1f (%d)", s.what, (double)s.time * 1e-6, s.times);
                line += part;
            }
        if (!line.empty())
            std::fprintf(stderr, "ror15long step %d took %.0f ms%s\n", gameStep(), whole, line.c_str());
    }
    s_sums.clear();
}
} // namespace ror15
