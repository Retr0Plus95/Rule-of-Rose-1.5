/* The world as it is now (world.h). Only read: a test asks for it in the middle of play, and nothing may go another way by it. */
#include "ror15/world.h"
#include "ror15/feel.h"
#include "ror15/ror15.h"
#include "ror15/tuned.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "sequence/sequence.h"

#include <cstdio>

namespace ror15::world
{
namespace
{
constexpr int BITS = 0x800 * 8, GLOBALS = 0x544 / 4, HANDS = 12, LISTED = 0x169, FIRST = 0xa00, KINDS = 0x100;
constexpr u_int LOADED = 0x10000000;            /* of a thing that lies somewhere: only says that it came out of a save */
TUNED float FORGETS = -1.0f;                   /* a fault on purpose, for tools/watcher.py planted: this flag is lost when a save is loaded; -1: none */

template <typename... A>
std::string text(const char *format, A... a)
{
    char words[200];
    std::snprintf(words, sizeof(words), format, a...);
    return words;
}

int param(unsigned oid, int which)
{
    u_short v = 0;
    g_gamMan.getObjParam(oid, which, &v);
    return v;
}
} // namespace

void saveComes()
{
    if (const int bit = (int)FORGETS; bit >= 0 && bit < BITS)
        g_sequence.m_bits[bit >> 5] &= ~(1u << (bit & 31));
}

void facts(std::map<std::string, std::string> *f)
{
    GamMan &gam = g_gamMan;
    auto   &all = *f;
    for (int bit = 0; bit < BITS; bit++)
        if ((g_sequence.m_bits[bit >> 5] >> (bit & 31)) & 1)
            all[text("story.flag.%d", bit)] = "on";
    for (int i = 0; i < GLOBALS; i++)
        if (g_sequence.m_global[i] != 0)
            all[text("story.number.%02x", i)] = text("%d", g_sequence.m_global[i]);
    for (int i = 0; i < HANDS; i++)
        if (const GamItemSlot &slot = gam.m_itemHave.m_begin[i]; slot.m_id != FIRST)
            all[text("bag.%02d", i)] = text("%x, %d of it", (unsigned)(u_short)slot.m_id, (int)slot.m_num);
    int n = 0;
    for (SeqNode<GamItemSlot> *node = gam.m_itemStock.m_used.begin(); node != gam.m_itemStock.m_used.end(); node = node->m_next)
        all[text("away.%03d", n++)] = text("%x, %d of it", (unsigned)(u_short)node->m_data.m_id, (int)node->m_data.m_num);
    const auto *listed = reinterpret_cast<const u_int *>(gam.m_1f240);
    for (int i = 0; i < LISTED; i++)
        if (listed[i] != 0)
            all[text("done.%x", listed[i])] = "yes";
    for (int i = 0; i < gam.m_objTable->m_num; i++)
    {
        const u_int flags = gam.m_objRec[i].m_flags;                /* every door of the chapter: locked, and has she been through it */
        all[text("doorlock.%u", gam.m_objRec[i].m_oid)] = text("%s%s, %x %d", (flags & 1) != 0 ? "locked" : "open", (flags & 0x8000) != 0 ? ", used" : "", flags & ~0x8001u, gam.m_objRec[i].m_0c);
    }
    const auto *item = reinterpret_cast<const GamSysRec5 *>(gam.m_sysData.getRec((short)FIRST));
    for (int i = 0; item != nullptr && i < KINDS; i++)
        if ((item[i].m_flags & 0xd5) != 0)
            all[text("known.%x", FIRST + i)] = text("%x", (unsigned)item[i].m_flags & 0xd5);
    for (SeqNode<FCHRstat *> *node = gam.m_vfchrList.m_used.begin(); node != gam.m_vfchrList.m_used.end(); node = node->m_next)
    {
        FCHRstat *one = node->m_data;           /* everything that lies in the chapter, in any room */
        float     at[4] = {};
        int       room = -1;
        one->getPos(at);
        one->getParam(8, &room);
        all[text("lies.%x", one->m_oid)] = text("%x in %d, %x", (unsigned)(u_short)one->m_kind, room, (unsigned)(one->m_flags & ~LOADED));
        all[text("lies.%x.at", one->m_oid)] = text("%.0f %.0f %.0f", (double)at[0], (double)at[1], (double)at[2]);
    }
    for (SeqNode<FCHRstat *> *node = gam.m_fchrList.m_used.begin(); node != gam.m_fchrList.m_used.end(); node = node->m_next)
    {
        FCHRstat *one = node->m_data;           /* what stands in this room: doors and things */
        float     at[4] = {}, turned[4] = {};
        one->getPos(at), one->getRot(turned);
        const std::string name = text("%s.%x", gamOidType(one->m_oid) == 9 ? "door" : "stands", one->m_oid);
        const DogActor   *leaf = one->m_actor >= 0 ? &g_magSystem.m_scene.m_actors[one->m_actor] : nullptr;
        all[name] = text("%x, flags %x, %s", (unsigned)(u_short)one->m_kind, (unsigned)one->m_flags, leaf == nullptr ? "no figure" : leaf->isHide() ? "hidden" : "seen");
        all[name + ".at"] = text("%.0f %.0f %.0f %.0f", (double)at[0], (double)at[1], (double)at[2], (double)turned[1] * 57.29578);
    }
    std::map<int, int> same;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        const ACHRstat *chr = emy != nullptr ? gam.getAchr(emy->GetOid()) : nullptr;
        if (chr == nullptr || gam.getActorNo(emy->GetOid()) < 0)
            continue;
        const unsigned    oid = emy->GetOid();  /* by their kind: one that is brought again has another number */
        if (param(oid, 0x1b) == 0)
        {
            all[text("fallen.%x.%d", (unsigned)(u_short)chr->m_kind, same[-1 - chr->m_kind]++)] = "lies here";
            continue;
        }
        const std::string name = text("foe.%x.%d", (unsigned)(u_short)chr->m_kind, same[chr->m_kind]++);
        float             at[4] = {};
        u_int             its = 0;
        emy->getBasePos(at);
        gam.getObjParam(oid, 0x67, &its);
        all[name + ".life"] = text("%d", param(oid, 0x1b));
        all[name + ".strong"] = text("%d of it, %d, armour %d", param(oid, 0x1c), param(oid, 0x1d), param(oid, 0x1e));
        all[name + ".at"] = text("%.0f %.0f %.0f", (double)at[0], (double)at[1], (double)at[2]);
        all[name + ".holds"] = text("%x", its != 0 ? (unsigned)(u_short)gam.getObjKind(its) : 0u);
    }
    all["her.most"] = text("%d", gam.m_pcPtr != nullptr ? param(gam.m_pcPtr->m_oid, 0x1c) : 0);
    if (gam.m_dogPtr != nullptr)
        all["brown.life"] = text("%d of %d", param(gam.m_dogPtr->m_oid, 0x1b), param(gam.m_dogPtr->m_oid, 0x1c));
    all["brown.with"] = text("%d", (int)gam.m_inuMode);
    all["brown.seeks"] = text("%x", (unsigned)(u_short)gam.m_findTargetItem);
    const std::string numbers = feelNumbers();
    for (std::size_t from = 0; from < numbers.size();)
    {
        const std::size_t end = numbers.find("; ", from);
        const std::string one = numbers.substr(from, end == numbers.npos ? end : end - from);
        if (const std::size_t is = one.find(" = "); is != one.npos)
            all["switch." + one.substr(0, is)] = one.substr(is + 3);
        from = end == numbers.npos ? numbers.size() : end + 2;
    }
}
} // namespace ror15::world
