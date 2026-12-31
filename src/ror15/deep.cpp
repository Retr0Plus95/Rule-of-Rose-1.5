/* Heavier sounds when she hits. For each kind of weapon the user picks by ear: as in 2006, deeper, deepest. Until then nothing of this is heard.
 *
 * The hit of 2006 stays as it is. Under it lie its own sound again, but lower, and a dull one for what is hit: a body in clothes, wood or stone. The dull ones and
 * those for the page Feel are cut out of their packs (cuts.h): the game has only the pack of the weapon in her hand, and out of that one the same number would be another sound. */
#include "ror15/deep.h"
#include "ror15/cuts.h"
#include "ror15/feel.h"
#include "ror15/ror15.h"
#include "ror15/tuned.h"

#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "utl/utlgame.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace ror15::deep
{
namespace
{
struct Kind
{
    const char   *name;
    float Feel::*chosen;
    const char   *sound;
};
struct Holds
{
    int         item;
    const char *kind;
};
struct Deep
{
    const char *kind;
    int         step;
    float       own, ownLoud;
    const char *under;
    float       pitch, loud;
};
#define KIND(name, label, example, sound)
#define HOLDS(item, name)
#define DEEP(name, step, own, ownLoud, under, pitch, loud)
#define PART(name, number, text)
constexpr Kind KINDS[] = {
#undef KIND
#define KIND(name, label, example, sound) { #name, &Feel::name, sound },
#include "ror15/deep.def"
#undef KIND
#define KIND(name, label, example, sound)
};
constexpr Holds HELD[] = {
#undef HOLDS
#define HOLDS(item, name) { item, #name },
#include "ror15/deep.def"
#undef HOLDS
#define HOLDS(item, name)
};
constexpr Deep DEEPS[] = {
#undef DEEP
#define DEEP(name, step, own, ownLoud, under, pitch, loud) { #name, step, own, ownLoud, under, pitch, loud },
#include "ror15/deep.def"
#undef DEEP
#define DEEP(name, step, own, ownLoud, under, pitch, loud)
};
#undef PART
#define PART(name, number, text) TUNED float name = number;
#include "ror15/deep.def"
#undef PART
#undef DEEP
#undef HOLDS
#undef KIND

constexpr int HAND = 0, STOMP = 4;                              /* MagLifePC: what she holds, and how high a blow goes */
const bool    s_log = std::getenv("ROR15_LOG") != nullptr;
int           s_hits, s_owns, s_unders;                         /* since the mark */
std::string   s_own = "none", s_under = "none";

/* The numbers of what is chosen for this kind, nullptr: as in 2006. */
const Deep *chosen(const char *kind)
{
    for (const Kind &k : KINDS)
        if (std::strcmp(k.name, kind) == 0)
            for (const Deep &d : DEEPS)
                if (std::strcmp(d.kind, kind) == 0 && d.step == (int)std::lround(feel().*k.chosen))
                    return &d;
    return nullptr;
}

const char *kindHeld(const MagLifePC &pc)
{
    const int item = pc.m_weapon_type == HAND || pc.m_atk_height == STOMP ? 1 : const_cast<MagLifePC &>(pc).getEquipItem();
    for (const Holds &h : HELD)
        if (h.item == item)
            return h.kind;
    return nullptr;
}

int volume(float loud) { return std::clamp((int)std::lround(loud), 0, 127); }

std::string says(const char *name, int loud, float pitch, int id)
{
    char words[96];
    std::snprintf(words, sizeof(words), "%.28s loud %d pitch %.2f", name, loud, (double)pitch);
    if (s_log)
        std::fprintf(stderr, "ror15deep %d %s as %d\n", gameStep(), words, id);
    return id < 0 ? std::string("silent: ") + words : words;
}

void dull(const Deep &d, float loud)
{
    const int left = volume(loud * d.loud);
    s_under = says(d.under, left, d.pitch, cuts::plays(d.under, left, left, d.pitch));
    s_unders++;
}

std::string nameOf(const GamSndEntry &e) { return std::string(e.m_name, strnlen(e.m_name, sizeof(e.m_name))); }
} // namespace

void hits(bool big)
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    s_hits++;
    const char *kind = kindHeld(pc);
    const Deep *d = kind != nullptr ? chosen(kind) : nullptr;
    if (d == nullptr)
        return;
    const u_int  se = utlGetSoundSE((u_int)std::max(pc.getAttackSeNo(pc.m_atk_height, 0, 1), 0));
    GamSndEntry *entry = nullptr;
    if (se == 0 || g_gamMan.m_sndMan.findSnd((int)se, &entry, 1) == 0)
        return;
    const float loud = (float)entry->m_vol * (float)entry->m_pan / 256.0f * (big ? KILLS : 1.0f);      /* as loud as the game plays it on one side */
    const int   left = volume(loud * d->ownLoud);
    s_own = says(nameOf(*entry).c_str(), left, d->own, g_gamMan.m_sndMan.playSE(se, left, left, d->own, 0, 0, 0));
    s_owns++;
    dull(*d, loud);
}

void walls(const char *name, bool wood, float loud, float pitch)
{
    s_hits++;
    const Deep *d = chosen(wood ? "hit_wood" : "hit_stone");
    if (d == nullptr)
        return;
    loud = std::min(loud, WALLS_MOST);
    const int left = volume(loud * d->ownLoud);
    s_own = says(name, left, pitch * d->own, cuts::plays(name, left, left, pitch * d->own));
    s_owns++;
    dull(*d, loud);
}

int tries(const char *kind)
{
    const Kind *k = std::find_if(std::begin(KINDS), std::end(KINDS), [&](const Kind &one) { return std::strcmp(one.name, kind) == 0; });
    GamSndEntry *entry = nullptr;
    const int    id = k != std::end(KINDS) ? g_gamMan.m_sndMan.getSeID(k->sound) : 0;
    if (id == 0 || g_gamMan.m_sndMan.findSnd(id, &entry, 1) == 0)
        return 0;
    const bool  wall = std::strcmp(kind, "hit_wood") == 0 || std::strcmp(kind, "hit_stone") == 0;
    const float loud = wall ? TRIED_WALL : (float)entry->m_vol * (float)entry->m_pan / 256.0f;
    const int   left = volume(loud);
    int         sounds = cuts::plays(k->sound, left, left, 1.0f) >= 0;
    if (const Deep *d = chosen(kind); d != nullptr)
    {
        const int own = volume(loud * d->ownLoud), under = volume(loud * d->loud);
        s_own = says(k->sound, own, d->own, cuts::plays(k->sound, own, own, d->own));
        const int second = cuts::plays(d->under, under, under, d->pitch);
        s_under = says(d->under, under, d->pitch, second);
        sounds += (s_own.rfind("silent", 0) != 0) + (second >= 0);
    }
    cuts::forgets();
    return sounds;
}

void mark()
{
    s_hits = s_owns = s_unders = 0;
    s_own = s_under = "none";
}

void facts(std::map<std::string, std::string> *f)
{
    (*f)["deep.hits"] = std::to_string(s_hits);
    (*f)["deep.owns"] = std::to_string(s_owns);
    (*f)["deep.unders"] = std::to_string(s_unders);
    (*f)["deep.own"] = s_own;
    (*f)["deep.under"] = s_under;
}
} // namespace ror15::deep
