/* Killed stays dead. The room's scripts bring everybody again whenever she comes in; who she killed there is taken away at once,
 * the way the game itself ends an enemy, so a script that waits for its death gets it.
 *
 * Someone is known by the chapter, the room, the kind and the place the script puts it. That goes with a save beside what dying
 * cost (cost.cpp), so after dying she is back at the door with the ones alive that were alive then. Enemies that come in waves
 * (groups) belong to an event and aren't remembered. */
#include "ror15/balance.h"
#include "ror15/dead.h"
#include "ror15/ror15.h"
#include "ror15/strays.h"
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
#include <iterator>
#include <map>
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

std::map<u_int, int>  s_killed;                 /* killed in this step, and the story doesn't know it yet */
std::map<u_int, int>  s_nowhere;                /* for tests: so many steps in a row no floor has been under him */
int                   s_fell = -1000;           /* the step in which it did */
int                   s_late;                   /* so many steps the last one took until it did */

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
    s_killed.erase(oid);
    s_nowhere.erase(oid);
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

/* What the scripts wait for is the state of an enemy, not its life: 4, or 7 and 6 for the big ones (EmyMain::exec of each kind). */
bool storyKnows(const EmyMain *emy)
{
    const int type = const_cast<EmyMain *>(emy)->GetType();
    return emy->m_state == (type == 6 ? 7 : type == 4 || type == 5 ? 6 : 4);
}

namespace
{
void counts(Here *h)
{
    if (h == nullptr || h->counted)
        return;
    h->counted = true;
    if (feel().stay_dead == 0.0f)
        return;
    s_dead.insert(h->key);
    if (s_log)
        std::fprintf(stderr, "ror15dead %x %s\n", h->oid, h->key.c_str());
}
} // namespace

/* He is counted with the blow, not when he lies there: that is two to six seconds later, and whoever went out of the door before that found him alive again, with his full life. */
void killed(u_int oid)
{
    s_killed[oid] = gameStep();
    balance::dies(oid);
    counts(find(oid));
}

int deadLate()
{
    return s_late;
}

int sinceDead()
{
    const int steps = gameStep() - s_fell;
    return steps < 0 ? 1000 : steps;
}

int nowhere()
{
    int most = 0;
    for (const auto &[oid, steps] : s_nowhere)
        most = std::max(most, enemy(oid) != nullptr ? steps : 0);
    return most;
}

int dying()
{
    return (int)std::count_if(std::begin(g_emyManager.m_emy), std::end(g_emyManager.m_emy), [](const EmyMain *emy) {
        u_short life = 1;
        if (emy == nullptr || g_gamMan.getAchr(emy->m_oid) == nullptr)
            return false;
        g_gamMan.getObjParam(emy->m_oid, 0x1b, &life);
        return life == 0 && !storyKnows(emy);
    });
}

void deadTick(int slot)
{
    EmyMain *emy = g_emyManager.m_emy[slot];
    if (const auto it = s_killed.find(emy->m_oid); it != s_killed.end() && storyKnows(emy))
    {
        s_late = gameStep() - it->second;
        s_fell = gameStep();
        s_killed.erase(it);
        if (s_log)
            std::fprintf(stderr, "ror15dead %x the story knows it after %d steps\n", emy->m_oid, s_late);
    }
    strays::tick(emy);
    static const bool s_test = std::getenv("ROR15_ASK") != nullptr;
    if (const ACHRstat *chr = s_test ? g_gamMan.getAchr(emy->m_oid) : nullptr; chr != nullptr)
    {
        const float at[4] = { chr->m_pos[0], chr->m_pos[1], chr->m_pos[2], 1.0f };
        int        &steps = s_nowhere[emy->m_oid];
        steps = emy->m_state >= 3 && !storyKnows(emy) && emy->m_state2 == 0 && g_gamMan.pickSectaCell(at, 0) == nullptr ? steps + 1 : 0;
    }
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
    if (emy->m_state == 4 && emy->m_emy_out != nullptr && emy->m_emy_out->m_step >= 3)       /* it lies there for good */
        counts(h);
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
