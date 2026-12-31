/* What goes by the clock of the PC goes by steps in a test, or not at all (holds.h). */
#include "ror15/holds.h"
#include "ror15/ror15.h"

#include "snd/sndman.h"

#include <cstdint>
#include <cstdlib>
#include <map>

namespace ror15
{
static bool     s_stand;
static uint32_t s_lose;         /* dice of its own, so that nobody else gets other ones; 0: no sound is lost */

bool enemiesStand()
{
    return s_stand;
}

void standEnemies(bool on)
{
    s_stand = on;
}

void loseSounds(int seed)
{
    s_lose = seed == 0 ? 0 : (uint32_t)seed * 2654435761u | 1u;
}

bool soundLost()
{
    if (s_lose == 0)
        return false;
    s_lose = s_lose * 1664525u + 1013904222u;   /* odd stays odd: never 0 */
    return (s_lose >> 16 & 1) != 0;
}

/* An enemy waits until its voice is over, then throws dice for the next one. A test plays ten times as fast as its sound: the voice was over in another step each time, or it found
 * no free place because the ones before it still went on, and then it was over at once. The same dice fell for somebody else, and the whole fight went another way (599: the first
 * boss, 41.9 or 58.9 seconds). So in a test each voice lasts as many steps as any other, and it is known by whose it is, not by its number, which somebody else has a moment later. */
static bool testing()
{
    static const bool s_test = std::getenv("ROR15_ASK") != nullptr;
    return s_test;
}

int voiceCame(int se)
{
    constexpr int UNHEARD = 1000;               /* no sound has it: whoever stops it stops nothing */
    return se < 0 && testing() ? UNHEARD : se;
}

bool voiceGoes(const int &se)
{
    if (!testing())
        return g_sndMan.getSeState(se) != -1;
    constexpr int LASTS = 40;
    struct Voice
    {
        int began, asked;
    };
    static std::map<const int *, Voice> s_voices;
    const int now = gameStep();
    const auto [at, fresh] = s_voices.try_emplace(&se, Voice{ now, now });
    Voice &v = at->second;
    if (!fresh && (now - v.asked > 2 || now < v.asked))
        v.began = now;                          /* his next one, or somebody else's in the same place */
    v.asked = now;
    if (now - v.began < LASTS)
        return true;
    s_voices.erase(at);
    return false;
}
} // namespace ror15
