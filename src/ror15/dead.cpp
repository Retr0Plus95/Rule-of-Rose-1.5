/* Killed stays dead. The room's scripts bring everybody again whenever she comes in; who she killed there is taken away at once,
 * the way the game itself ends an enemy, so a script that waits for its death gets it.
 *
 * Someone is known by the chapter, the room, the kind and the place the script puts it. That goes with a save beside what dying
 * cost (cost.cpp), so after dying she is back at the door with the ones alive that were alive then. Enemies that come in waves
 * (groups) belong to an event and aren't remembered. */
#include "ror15/ror15.h"
#include "ror15/feel.h"

#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <istream>
#include <ostream>
#include <set>
#include <string>
#include <vector>

namespace ror15
{
namespace
{
struct Here
{
    u_int       oid;
    std::string key;
    bool        gone;       /* killed before: it only comes to be taken away */
    bool        counted;
};
std::vector<Here>     s_here;
std::set<std::string> s_dead;

const bool s_log = std::getenv("ROR15_LOG") != nullptr;

EmyMain *enemy(u_int oid)
{
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && emy->m_oid == oid)
            return emy;
    return nullptr;
}

Here *find(u_int oid)
{
    for (Here &h : s_here)
        if (h.oid == oid)
            return &h;
    return nullptr;
}
} // namespace

void born(u_int oid, int type, int kind, int group, const float *at)
{
    std::erase_if(s_here, [&](const Here &h) { return h.oid == oid || enemy(h.oid) == nullptr; });
    if (type > 2 || group != 0 || at == nullptr)
        return;
    const std::string place = std::to_string(g_gamMan.m_chapter) + "." + std::to_string(g_gamMan.m_wrdNo) + "." + std::to_string(kind) + "." +
                              std::to_string((int)std::lround(at[0] / 10.0f)) + "." + std::to_string((int)std::lround(at[2] / 10.0f)) + ".";
    const auto        twins = std::count_if(s_here.begin(), s_here.end(), [&](const Here &h) { return h.key.compare(0, place.size(), place) == 0; });
    const std::string key = place + std::to_string(twins);
    const bool        gone = feel().stay_dead != 0.0f && s_dead.count(key) != 0;
    s_here.push_back({ oid, key, gone, gone });
    if (s_log)
        std::fprintf(stderr, "ror15born %x %s%s\n", oid, key.c_str(), gone ? " was killed before" : "");
}

std::string keyOfDead(unsigned oid)
{
    const Here *h = find(oid);
    return h != nullptr ? h->key : "";
}

void isTheOne(unsigned oid, const std::string &key)
{
    std::erase_if(s_here, [&](const Here &h) { return h.oid == oid; });
    if (!key.empty())
        s_here.push_back({ oid, key, false, false });
}

bool isDead(const std::string &key)
{
    return s_dead.count(key) != 0;
}

bool wasKilled(u_int oid)
{
    const Here *h = find(oid);
    return h != nullptr && h->gone;
}

void deadTick(int slot)
{
    EmyMain *emy = g_emyManager.m_emy[slot];
    Here    *h = find(emy->m_oid);
    if (h == nullptr)
        return;
    if (h->gone && emy->m_state != 4)
    {
        const u_short none = 0;
        g_gamMan.hideObj(emy->m_oid, 1);
        emy->m_param->setParam(0x1b, &none);
        emy->m_notify |= 2;                             /* killed, says the game */
        return;
    }
    if (!h->counted && emy->m_state == 4 && emy->m_emy_out != nullptr && emy->m_emy_out->m_step >= 3)       /* it lies there for good */
    {
        h->counted = true;
        if (feel().stay_dead == 0.0f)
            return;
        s_dead.insert(h->key);
        if (s_log)
            std::fprintf(stderr, "ror15dead %x %s\n", emy->m_oid, h->key.c_str());
    }
}

bool deadNone()
{
    return s_dead.empty();
}

void deadForget()
{
    s_dead.clear();
}

void deadWrite(std::ostream &out)
{
    if (!s_dead.empty())
        out << " dead";
    for (const std::string &key : s_dead)
        out << ' ' << key;
}

void deadRead(std::istream &in)
{
    s_dead.clear();
    in.clear();
    for (std::string word; in >> word;)
        if (std::count(word.begin(), word.end(), '.') == 5)
            s_dead.insert(word);
}
} // namespace ror15
