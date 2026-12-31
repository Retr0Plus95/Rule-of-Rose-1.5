/* A full bag. She wants something and has no room: handwriting says what she would leave for it. The same button again swaps,
 * L2 thinks of something else to leave, walking away forgets it. What she leaves lies there from then on, also after a save;
 * only the next chapter clears it away. Things the story needs are never offered. */
#include "ror15/ror15.h"
#include "ror15/carry.h"
#include "ror15/tuned.h"
#include "ror15/feel.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "task/tsk_chr.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <istream>
#include <ostream>
#include <string>
#include <vector>

namespace ror15
{
namespace
{
constexpr int   NOTHING = 0xa00, SLOTS = 12, ASKS = 180, MOST = 40;
TUNED float ARM = 90.0f;

struct Thing
{
    int   id = NOTHING, number = 0, chapter = -1, room = -1;
    float at[3] = {};
    u_int object = 0;           /* what lies there now, in this room */
    int   since = 0;            /* the frame it was laid down: not taken up again at once */
};
std::vector<Thing> s_left;

struct Asking
{
    int   wanted = NOTHING, until = 0, which = 0;
    float at[3] = {};
};
Asking s_asks;
int    s_tells;                 /* steps she has to stand there and listen until she is told what went to the chest */

float healing(int id)
{
    const GamItemSlot *bag = g_gamMan.getItemHavePtr()->m_begin;
    for (int i = 0; i < SLOTS; i++)
        if (bag[i].m_id == id && bag[i].m_rec != nullptr && ((const GamSysRec5 *)bag[i].m_rec)->m_b8 == 1)
        {
            u_short much = 0;
            g_gamMan.m_sysData.getField((short)id, 0x2d, &much);
            return (float)std::max<int>(much, 1);
        }
    return 0.0f;
}

float blow(int id)
{
    u_short strength = 0;
    int     bonus = 0;
    float   times = 0.0f;
    g_gamMan.getPcParam(0x1d, &strength);
    g_gamMan.m_sysData.getField((short)id, 0x2a, &bonus);
    g_gamMan.m_sysData.getField((short)id, 0x2b, &times);
    return ((float)strength * times + (float)bonus) * costWear(id);
}

/* The slots she could empty, what she would miss least first. */
std::vector<int> offers(int wanted)
{
    const GamItemSlot *bag = g_gamMan.getItemHavePtr()->m_begin;
    const bool         weapon = costDroppable(wanted);
    std::vector<std::pair<float, int>> all;
    for (int i = 0; i < SLOTS; i++)
    {
        const int id = bag[i].m_id;
        if (id == NOTHING)
            continue;
        const float heals = healing(id);
        if (costDroppable(id))
            all.push_back({ (weapon ? 0.0f : 10000.0f) + (id == g_gamMan.m_equipItem ? 5000.0f : 0.0f) + blow(id), i });
        else if (heals > 0.0f)
            all.push_back({ (weapon ? 10000.0f : 0.0f) + heals, i });
    }
    std::sort(all.begin(), all.end());
    std::vector<int> slots;
    for (const auto &[worth, slot] : all)
        slots.push_back(slot);
    return slots;
}

/* The last chapter whose doors, people or scents ask for a thing of the story (tools/story.py 0 needs). Then she has finished with it. */
struct Needed
{
    int id, last;
};
constexpr Needed NEEDED[] = {
    { 0xa17, 1 },  { 0xa18, 2 },  { 0xa19, 3 }, { 0xa1b, 4 }, { 0xa1c, 4 }, { 0xa1d, 4 }, { 0xa1e, 4 }, { 0xa5d, 2 }, { 0xa62, 2 }, { 0xa63, 2 },
    { 0xa64, 2 },  { 0xa65, 2 },  { 0xa66, 10 }, { 0xa67, 10 }, { 0xa68, 2 }, { 0xa69, 2 }, { 0xa6a, 2 }, { 0xa6b, 2 }, { 0xa6d, 2 }, { 0xa6f, 2 },
    { 0xa72, 4 },  { 0xa73, 3 },  { 0xa74, 3 }, { 0xa75, 3 }, { 0xa7d, 4 }, { 0xa7e, 4 }, { 0xa7f, 4 }, { 0xa82, 4 }, { 0xa88, 5 }, { 0xaa7, 8 },
};
constexpr int UNKNOWN = 50;         /* nobody asks for it: a map, a book */

int lastNeeded(int id)
{
    for (const Needed &n : NEEDED)
        if (n.id == id)
            return n.last;
    return UNKNOWN;
}

bool ofTheStory(int id)             /* no food, no weapon she could do without, nothing that comes by the handful */
{
    const auto *rec = (const GamSysRec5 *)g_gamMan.m_sysData.getRec((short)id);
    return id != NOTHING && rec != nullptr && rec->m_b8 != 1 && !costDroppable(id) && g_gamMan.m_sysData.testFlags((short)id, 0x20000) != 1;
}

/* What can go to the chest, by the rules of the bag's own "put away"; what she has finished with longest first. */
int finished(bool all)
{
    const GamItemSlot *bag = g_gamMan.getItemHavePtr()->m_begin;
    int                best = -1, least = 0;
    for (int i = 0; i < SLOTS; i++)
    {
        const int id = bag[i].m_id, last = lastNeeded(id);
        if (id == NOTHING || id == g_gamMan.m_equipItem || id == g_gamMan.m_findTargetItem || (!all && (!ofTheStory(id) || last >= g_gamMan.m_chapter)) ||
            g_gamMan.m_sysData.testFlags((short)id, 0x1000000) == 1 || g_gamMan.m_sysData.testFlags((short)id, 0x2000000) == 1)
            continue;
        const int worth = (ofTheStory(id) && last >= g_gamMan.m_chapter ? 0x100000 : 0) + last * 0x1000 + (id & 0xfff);     /* food and weapons before what is still asked for */
        if (best < 0 || worth < least)
        {
            best = i;
            least = worth;
        }
    }
    return best;
}

bool near(const float *a, const float *b, float reach)
{
    return std::hypot(a[0] - b[0], a[2] - b[2]) < reach && std::fabs(a[1] - b[1]) < 80.0f;
}

void lay(Thing &t)
{
    if (t.object != 0 || t.chapter != g_gamMan.m_chapter || t.room != g_gamMan.m_wrdNo)
        return;
    const float at[4] = { t.at[0], t.at[1] - 3.0f, t.at[2], 1.0f }, turn[4] = { 0.0f, (float)(t.id % 7) * 0.9f, 0.0f, 0.0f };
    t.object = chrCreateItemObj((short)t.id, at, turn);
    if (const float size = carry::fits(t.id); size != 1.0f)
        g_gamMan.setObjScale(t.object, size);           /* as large as it was in her hand */
}

void put(int id, int number, const float *at)
{
    Thing t;
    t.id = id;
    t.number = number;
    t.chapter = g_gamMan.m_chapter;
    t.room = g_gamMan.m_wrdNo;
    std::copy_n(at, 3, t.at);
    t.since = gameStep();
    lay(t);
    s_left.push_back(t);
    if (s_left.size() > (size_t)MOST)
    {
        if (s_left.front().object != 0)
            g_gamMan.releaseChr(s_left.front().object);
        s_left.erase(s_left.begin());
    }
    std::fprintf(stderr, "ror15left %d %x at %.0f %.0f, object %x, %d in all\n", gameStep(), (unsigned)id, at[0], at[2], t.object, (int)s_left.size());
}

void ask()
{
    const std::vector<int> can = offers(s_asks.wanted);
    if (can.empty())
    {
        s_asks = Asking();
        costSay("Her bag is full", 90);
        return;
    }
    const int id = g_gamMan.getItemHavePtr()->m_begin[can[(size_t)s_asks.which % can.size()]].m_id;
    s_asks.until = gameStep() + ASKS;
    costSay("No room for " + (ofTheStory(s_asks.wanted) ? std::string("it") : "the " + costName(s_asks.wanted)) + ". Again: she leaves her " + costName(id) + (can.size() > 1 ? ".  L2: something else" : ""), ASKS);
}

bool asking(const MagLifePC *pc)
{
    if (s_asks.wanted == NOTHING)
        return false;
    if (gameStep() < s_asks.until && pc->m_actor != nullptr && near(pc->m_actor->m_trans, s_asks.at, 60.0f))
        return true;
    s_asks = Asking();
    return false;
}
} // namespace

int leftRoom(int item, bool make)
{
    if (feel().story_room == 0.0f || !ofTheStory(item))
        return -1;
    int slot = finished(false);
    if (slot < 0 && (make || feel().bag_swap == 0.0f || offers(item).empty()))      /* else she is asked what to leave here */
        slot = finished(true);
    if (slot < 0 || !make)
        return slot;
    const GamItemSlot out = g_gamMan.getItemHavePtr()->m_begin[slot];
    if (g_gamMan.addStockItem(out) != 0)
        return -1;
    g_gamMan.clearItemSlot(slot);
    s_tells = 15;
    std::fprintf(stderr, "ror15left %d %x goes to the chest, for %x\n", gameStep(), (unsigned)out.m_id, (unsigned)item);
    return slot;
}

/* Once a step. She reads it when the thing's own page and its scene are over. */
void leftTells()
{
    if (s_tells > 0 && controlFrame() + 2 >= gameStep() && --s_tells == 0)
        costSay("Her bag was full: something she has finished with is in the storage chest now", 150);
}

bool leftWants(MagLifePC *pc, int item)
{
    if (feel().bag_swap == 0.0f || pc->m_actor == nullptr || g_gamMan.canAddItem(0, (short)item) != 0)
        return false;
    s_asks = Asking();
    s_asks.wanted = item;
    std::copy_n(pc->m_actor->m_trans, 3, s_asks.at);
    ask();
    return true;
}

void leftSwap(MagLifePC *pc)
{
    if (!asking(pc))
        return;
    const std::vector<int> can = offers(s_asks.wanted);
    if (can.empty())
        return;
    const int          slot = can[(size_t)s_asks.which % can.size()];
    const GamItemSlot  out = g_gamMan.getItemHavePtr()->m_begin[slot];
    s_asks = Asking();
    costSay("She leaves her " + costName(out.m_id), 60);
    g_gamMan.clearItemSlot(slot);
    put(out.m_id, out.m_num, pc->m_actor->m_trans);
}

bool leftOther(MagLifePC *pc)
{
    if (!asking(pc))
        return false;
    s_asks.which++;
    ask();
    return true;
}

bool leftTakeUp(MagLifePC *pc)
{
    if (pc->m_actor == nullptr)
        return false;
    for (size_t i = 0; i < s_left.size(); i++)
    {
        const Thing t = s_left[i];
        if (t.object == 0 || gameStep() - t.since < 90 || !near(pc->m_actor->m_trans, t.at, ARM))
            continue;
        if (leftWants(pc, t.id))
            return true;
        if (g_gamMan.addItem((short)t.id, t.number) != 0)
            return true;
        g_gamMan.releaseChr(t.object);
        s_left.erase(s_left.begin() + (long)i);
        pc->playSe(1);
        costSay("She takes the " + costName(t.id), 60);
        std::fprintf(stderr, "ror15left %d %x taken, %d left\n", gameStep(), (unsigned)t.id, (int)s_left.size());
        return true;
    }
    return false;
}

/* One she could take up from where she stands, and where it lies. */
bool leftLies(const float *her, float *at)
{
    for (const Thing &t : s_left)
        if (t.object != 0 && gameStep() - t.since >= 90 && near(her, t.at, ARM))
        {
            std::copy_n(t.at, 3, at);
            return true;
        }
    return false;
}

std::vector<std::array<float, 3>> leftLying()
{
    std::vector<std::array<float, 3>> all;
    for (const Thing &t : s_left)
        if (t.object != 0)
            all.push_back({ t.at[0], t.at[1], t.at[2] });
    return all;
}

float leftLong()
{
    for (const Thing &t : s_left)
        if (t.object != 0)
            return carry::longest(g_gamMan.getActorNo(t.object));
    return 0.0f;
}

void leftPut(int item, const float *at)
{
    put(item, 0, at);
}

void leftInTheRoom()
{
    for (Thing &t : s_left)
        lay(t);
}

void leftLeaves()
{
    for (Thing &t : s_left)
    {
        if (t.object != 0)
            g_gamMan.releaseChr(t.object);
        t.object = 0;
    }
    s_asks = Asking();
}

bool leftNone()
{
    return std::none_of(s_left.begin(), s_left.end(), [](const Thing &t) { return t.chapter == g_gamMan.m_chapter; });
}

void leftForget()
{
    s_left.clear();
    s_asks = Asking();
}

void leftWrite(std::ostream &out)
{
    for (const Thing &t : s_left)
        if (t.chapter == g_gamMan.m_chapter)
            out << " left " << t.id << ' ' << t.number << ' ' << t.chapter << ' ' << t.room << ' ' << t.at[0] << ' ' << t.at[1] << ' ' << t.at[2];
}

void leftRead(std::istream &in)
{
    s_left.clear();
    in.clear();
    for (std::string word; in >> word;)
    {
        Thing t;
        if (word == "left" && in >> t.id >> t.number >> t.chapter >> t.room >> t.at[0] >> t.at[1] >> t.at[2])
            s_left.push_back(t);
        in.clear(in.rdstate() & ~std::ios::failbit);
    }
}
} // namespace ror15
