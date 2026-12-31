/* The weapons of the imps and what stands about for cleaning are things like all others, only that she could never put them into her bag in 2006. So nobody
 * translated them. With our list of weapons to try she has them, and the bag wrote their Japanese names. Here they get English ones, in the way the
 * game writes its own ("Paring Knife", "Ice Pick"), in the table in memory and not on the disc. */
#include "ror15/named.h"

#include "game/gamman.h"
#include "game/gamstat.h"
#include "ror15/debug.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ror15::named
{
namespace
{
struct Name
{
    short       id;
    const char *says;
    int         icon;                           /* a drawing of the disc that shows the same kind of thing; 0: there is none, it keeps the book */
};

const Name NAMES[] = {
    { 0xa25, "Dustpan", 0 },            { 0xa26, "Broom", 0 },              { 0xa27, "Deck Brush", 0 },         { 0xa28, "Imp Hammer", 116 },
    { 0xa29, "Imp Axe", 58 },           { 0xa2a, "Imp Saw", 0 },            { 0xa2b, "Brick", 0 },              { 0xa2c, "Straw Bundle", 0 },
    { 0xa2d, "Rusty Scissors", 0 },     { 0xa2e, "Large Scissors", 0 },     { 0xa2f, "Reaper's Scythe", 0 },    { 0xa30, "Hoffman's Pointer", 0 },
    { 0xa31, "Imp Pitchfork", 0 },      { 0xa32, "Imp Rake", 0 },           { 0xa33, "Imp Shovel", 56 },        { 0xa34, "Imp Sickle", 0 },
};

bool foreign(const char *text)                  /* Shift-JIS begins above 7f */
{
    return ((unsigned char)text[0] & 0x80) != 0;
}
}

void given(GamSysData &data)
{
    if (std::getenv("ROR15_NAMES") != nullptr)
        for (short id = 0xa00; id < 0xb80; id++)
            if (const auto *rec = (const GamSysRec *)data.getRec(id); rec->m_name_jpn[0] != '\0')
                std::fprintf(stderr, "ror15name %x\t%s\t%.32s\t%.32s\ticon %d\n", id, foreign(rec->m_name_jpn) ? "foreign" : "-", rec->m_name_jpn, rec->m_name_eng, rec->m_icon_no);
    for (const Name &name : NAMES)
    {
        auto *rec = (GamSysRec *)data.getRec(name.id);
        if (rec == nullptr || !foreign(rec->m_name_jpn))        /* another edition of the game may have a name for it */
            continue;
        std::strncpy(rec->m_name_jpn, name.says, sizeof rec->m_name_jpn - 1);
        rec->m_name_jpn[sizeof rec->m_name_jpn - 1] = '\0';
        if (name.icon != 0)
            rec->m_icon_no = (u_short)name.icon;
    }
}

int without()
{
    int many = 0;
    for (const auto &[id, says] : debug::weapons())
        many += id != 0xa00 && foreign(((const GamSysRec *)g_gamMan.m_sysData.getRec((short)id))->m_name_jpn);
    return many;
}
}
