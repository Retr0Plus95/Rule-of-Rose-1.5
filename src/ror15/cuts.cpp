/* One sound out of a pack that isn't loaded (cuts.h).
 *
 * A pack: "XVAB", its number, the length of the tables; a HEAD with the length of the samples and where the tables begin; the tables; the samples. The table of
 * sounds leads to groups, a group to a sound, a sound to a note, and the note's key to a tone, which knows where its sample begins. A sample ends with a block that
 * says so. The small pack has the same tables, the one tone at the beginning, and behind it nothing but that sample. */
#include "ror15/cuts.h"

#include "game/gamfile.h"
#include "game/gamman.h"
#include "game/gamsnd.h"
#include "rx/rxsnd.h"
#include "snd/sndman.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace ror15::cuts
{
namespace
{
constexpr int FIRST = 40, LAST = 47;                            /* packs the game has no use for: its own are 0, 10 to 12, 31, 32 and 64 */
constexpr int LARGEST = 0x80000, TONE = 36, BLOCK = 16;
constexpr Uint64 RINGS = 3000;                                  /* ms */

struct Cut
{
    std::vector<unsigned char> pack;                            /* empty: it can't be had */
    int                        prog = 0, note = 0, slot = -1;
    Uint64                     played = 0;                      /* when, in ms */
};
std::map<std::string, Cut> s_cuts;
bool                       s_over;                              /* nobody needs them any more */

unsigned word(const std::vector<unsigned char> &from, std::size_t at)
{
    unsigned value = 0;
    if (at + 4 <= from.size())
        std::memcpy(&value, from.data() + at, 4);
    return value;
}

std::vector<unsigned char> read(int bank, int number)
{
    char path[64];
    std::snprintf(path, sizeof(path), "data/snd/xv/%02d%02d.se", bank, number);
    std::vector<unsigned char> all((std::size_t)LARGEST);
    FileReader  reader;
    FileReadReq asks;
    asks.m_name = path;
    asks.m_08 = 1;
    asks.m_buf = all.data();
    asks.m_size = LARGEST;
    asks.m_close = 1;
    reader.read(&asks, 0);
    return all;
}

std::vector<unsigned char> cut(const std::vector<unsigned char> &all, int prog, int note)
{
    const std::size_t tables = word(all, 8), samples = word(all, 0x18), sounds = word(all, 0x20), begin = (tables + 15) / 16 * 16;
    if (word(all, 0) != 0x42415658u || word(all, 4) >= 0x200 || begin + samples > all.size() || sounds >= tables)
        return {};
    const std::size_t group = word(all, sounds + 4 + 4 * (std::size_t)prog), sound = word(all, group + 4 + 4 * (std::size_t)note), plays = word(all, sound + 4);
    if (group == 0 || sound == 0 || plays == 0 || plays + 1 >= tables)
        return {};
    const unsigned char key = all[plays + 1];
    static constexpr char TONES[] = "TGSP";
    const auto            head = std::search(all.begin(), all.begin() + (long)tables, TONES, TONES + 4);
    const std::size_t     first = (std::size_t)(head - all.begin()) + 8;
    if (first >= tables)
        return {};
    for (std::size_t t = first; t + TONE <= first + word(all, first - 4) && t + TONE <= tables; t += TONE)
    {
        if (key < all[t + 4] || key > all[t + 5])
            continue;
        const std::size_t from = begin + word(all, t + 0x14);
        std::size_t       to = from;
        while (to + BLOCK <= begin + samples && (all[to + 1] & 1) == 0)
            to += BLOCK;
        to += BLOCK;
        if (to > begin + samples || to - from < 8 * BLOCK)     /* a name with silence behind it: the disc has many */
            return {};
        std::vector<unsigned char> small(all.begin(), all.begin() + (long)begin);
        small.insert(small.end(), all.begin() + (long)from, all.begin() + (long)to);
        small.resize(begin + (to - from + 63) / 64 * 64);
        const unsigned size = (unsigned)(small.size() - begin), start = 0;
        std::memcpy(small.data() + 0x18, &size, 4);
        std::memcpy(small.data() + t + 0x14, &start, 4);
        return small;
    }
    return {};
}

/* A pack is given back when none of its voices sounds any more, and never right after it was played: the sound's own thread doesn't know of a new voice at once, and would read from what is gone. SndMan::freeBank waits for that, and it never comes true while the game stands and waits. */
bool gives(Cut *c)
{
    if (c->slot < 0)
        return true;
    int &bank = g_sndMan.m_bank[c->slot];
    if (bank >= 0 && (SDL_GetTicks() < c->played + RINGS || rxSndXvabFree(bank, 0) != 0))
        return false;
    bank = -1;
    c->slot = -1;
    return true;
}
} // namespace

int plays(const char *name, int left, int right, float pitch)
{
    s_over = false;
    auto it = s_cuts.find(name);
    if (it == s_cuts.end())
    {
        Cut          c;
        GamSndEntry *entry = nullptr;
        const int    id = g_gamMan.m_sndMan.getSeID(name);
        if (id != 0 && g_gamMan.m_sndMan.findSnd(id, &entry, 1) != 0)
        {
            c.prog = entry->m_prog, c.note = entry->m_note;
            c.pack = cut(read(entry->m_bank, id >> 16 & 0xff), c.prog, c.note);
        }
        if (c.pack.empty())
            std::fprintf(stderr, "ror15cuts there is no sound %s\n", name);
        it = s_cuts.emplace(name, std::move(c)).first;
    }
    Cut &c = it->second;
    if (c.pack.empty())
        return -1;
    if (c.slot < 0)
    {
        if (std::count_if(s_cuts.begin(), s_cuts.end(), [](const auto &one) { return one.second.slot >= 0; }) > LAST - FIRST)
            for (auto &[other, one] : s_cuts)              /* all places taken: the ones that have faded make room */
                gives(&one);
        for (int slot = FIRST; slot <= LAST && c.slot < 0; slot++)
            if (std::none_of(s_cuts.begin(), s_cuts.end(), [&](const auto &other) { return other.second.slot == slot; }))
                c.slot = slot;
        if (c.slot < 0)
            return -1;
    }
    if (g_sndMan.m_bank[c.slot] < 0 && g_sndMan.loadBank(c.slot, c.pack.data(), 0) < 0)
        return -1;
    c.played = SDL_GetTicks();
    const int plays = g_sndMan.playSeBank(c.slot, c.prog, c.note);
    if (plays >= 0)
        g_sndMan.setSe(plays, std::clamp(left, 0, 127), std::clamp(right, 0, 127), pitch, 0);
    return plays;
}

void forgets()
{
    s_over = true;
}

void step()
{
    if (!s_over)
        return;
    bool all = true;
    for (auto &[name, c] : s_cuts)
        all = gives(&c) && all;
    s_over = !all;
}
} // namespace ror15::cuts
