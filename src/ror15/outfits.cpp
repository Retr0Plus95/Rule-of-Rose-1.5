/* Her outfits (outfits.h). */
#include "ror15/outfits.h"

#include "ror15/feel.h"
#include "ror15/ror15.h"

#include "game/gamman.h"
#include "mag/magsystem.h"
#include "sequence/sequence.h"

#include <algorithm>
#include <iterator>

namespace ror15::outfits
{
const std::vector<int> *only, *without;
bool                    left;

namespace
{
constexpr unsigned SHE = 0x50000001, DOG = 0x50800002;
constexpr int      HER_KEPT = 0x51, HIS_KEPT = 0x52;    /* where the game's own saves have it; what is mixed stands above the number of her body, four bits for each piece */

struct Body
{
    const char      *name;
    int              body;                      /* its number in the game */
    std::vector<int> part[SHOES + 1];           /* the materials of each piece; none: this one stays whole */
};
const Body HERS[] = {
    { "Her own", 0x2000, { { 1 }, { 4 }, { 3 }, { 5 } } },
    { "The black one", 0x2006, { { 2, 3 }, { 9, 10 }, { 5 }, { 6 } } },
    { "The school uniform", 0x2007, { { 2 }, { 5 }, { 4 }, { 6, 7 } } },
    { "The nurse", 0x2008, { { 1 }, { 4 }, { 3 }, { 5 } } },
    { "The doll", 0x2005, {} },
    { "The sea creature", 0x2009, {} },
};
constexpr int MIXED = 4;                        /* so many of them can be mixed */
constexpr struct { const char *name; int body; } HIS[] = { { "Just Brown", 0x2400 }, { "A black coat", 0x2404 }, { "A chair", 0x2403 }, { "A doll", 0x2402 }, { "A crab", 0x2401 } };
constexpr const char *HAIRS[] = { "Pinned up", "Long" };
constexpr const char *PIECE[][MIXED] = { { "Grey", "Black", "Red", "White" }, { "Her own", "Black", "Of the uniform", "Of the nurse" } };

struct Set                                      /* one of each */
{
    int her = 0, piece[SHOES + 1] = {}, brown = 0;
};
Set  s_chosen;                                  /* for a game that begins */
bool s_waits;
int  s_actor[MIXED] = { -1, -1, -1, -1 };       /* the bodies the pieces come from */
Mix  s_mix;

DogActor *actor(unsigned who)
{
    const ACHRstat *chr = g_gamMan.getAchr(who);
    return chr != nullptr && chr->m_actor >= 0 ? &g_magSystem.m_scene.m_actors[chr->m_actor] : nullptr;
}

int herOf(int body)
{
    for (int i = 0; i < (int)std::size(HERS); i++)
        if (HERS[i].body == body)
            return i;
    return -1;
}

int hisOf(int body)
{
    for (int i = 0; i < (int)std::size(HIS); i++)
        if (HIS[i].body == body)
            return i;
    return -1;
}

int hairOf(int her)                             /* two kinds of hair in four bodies */
{
    return her == 1 ? 1 : 0;
}

/* A dress as it belongs together. */
Set whole(int her, int brown)
{
    Set s;
    s.her = her, s.brown = brown;
    for (int p = HAIR; p <= SHOES; p++)
        s.piece[p] = her < MIXED ? (p == HAIR ? hairOf(her) : her) : 0;
    return s;
}

int packed(const Set &s)
{
    return HERS[s.her].body | (s.her < MIXED ? 0x1000000 | s.piece[HAIR] << 16 | s.piece[SLEEVES] << 18 | s.piece[SHOES] << 20 : 0);
}

/* What the save says. A body that isn't one of these: the usual one. */
Set kept()
{
    const int one = g_sequence.m_global[HER_KEPT];
    Set       s = whole(std::max(herOf(one & 0xffff), 0), std::max(hisOf(g_sequence.m_global[HIS_KEPT]), 0));
    if ((one & 0x1000000) != 0 && s.her < MIXED)
        s.piece[HAIR] = one >> 16 & 1, s.piece[SLEEVES] = one >> 18 & 3, s.piece[SHOES] = one >> 20 & 3;
    return s;
}

/* The bodies the pieces come from are loaded as the game loads anybody, and never shown. A new room throws them out: then they come again. */
void fetch(const Set &s)
{
    DogActor *she = actor(SHE);
    s_mix.on = nullptr;
    Mix now;
    if (she != nullptr && s.her < MIXED && she->m_id == HERS[s.her].body && feel().outfits != 0.0f)
        for (int p = HAIR; p <= SHOES; p++)
        {
            const int from = s.piece[p];        /* of the hair: 0 her own, 1 the long one */
            if (from == (p == HAIR ? hairOf(s.her) : s.her))
                continue;
            int &no = s_actor[from];
            if (no < 0 || g_magSystem.m_scene.m_actors[no].m_id != HERS[from].body)
            {
                no = g_magSystem.loadModel(HERS[from].body, -1);
                if (no < 0)
                    continue;
                g_magSystem.m_scene.m_actors[no].setHide(1);
            }
            now.on = she->m_i3r_root;
            now.off.insert(now.off.end(), HERS[s.her].part[p].begin(), HERS[s.her].part[p].end());
            now.parts.push_back({ g_magSystem.m_scene.m_actors[no].m_i3r_root, HERS[from].part[p] });
        }
    static int s_key, s_turn;
    if (packed(s) != s_key)
        s_key = packed(s), s_turn++;
    now.turn = s_turn;
    s_mix = std::move(now);
}

/* Another body for the same one: where it stands and how it is turned stay. */
void body(unsigned who, int model)
{
    const DogActor *old = actor(who);
    float           at[4], turned[4];
    std::copy(old->m_trans, old->m_trans + 4, at);
    std::copy(old->m_rotate, old->m_rotate + 4, turned);
    g_gamMan.reloadAchrModel((unsigned short)model, who);
    std::copy(turned, turned + 4, actor(who)->m_rotate);
    g_gamMan.setObjPos(who, at);
}

bool wears(const Set &s)
{
    const DogActor *she = actor(SHE), *dog = actor(DOG);
    if (she == nullptr || dog == nullptr || g_gamMan.m_pcPtr == nullptr || g_gamMan.m_dogPtr == nullptr || sceneRuns() || herOf(she->m_id) < 0 || hisOf(dog->m_id) < 0)
        return false;                           /* a body of the story, the child's for one: that stays */
    const bool her = she->m_id != HERS[s.her].body, his = dog->m_id != HIS[s.brown].body;
    const int  no = g_magSystem.m_pc_no;
    if (her)
    {
        constexpr int MOVES[] = { 0, 4, 5, 6, 7, 8, 9, 6, 10, 0, 11, 12, 13 };          /* GamMan::setupPcDogStage2: what she can do in this chapter */
        body(SHE, HERS[s.her].body);
        g_gamMan.setPc((int)SHE);
        if (const int c = g_gamMan.m_chapter; c >= 0 && c < (int)std::size(MOVES) && MOVES[c] != 0)
            g_gamMan.setPcAnim(MOVES[c]);
        if (no >= 0)
            g_gamMan.setPcJnfc(g_gamMan.m_pcJnfc);
    }
    if (his)
    {
        body(DOG, HIS[s.brown].body);
        g_gamMan.setDog((int)DOG);
    }
    g_sequence.m_global[HER_KEPT] = packed(s);
    g_sequence.m_global[HIS_KEPT] = HIS[s.brown].body;
    fetch(s);
    return true;
}
} // namespace

int count(Piece p)
{
    return p == DRESS ? (int)std::size(HERS) : p == HAIR ? (int)std::size(HAIRS) : p == BROWN ? (int)std::size(HIS) : MIXED;
}

const char *name(Piece p)
{
    constexpr const char *NAMES[PIECES] = { "Dress", "Hair", "Sleeves", "Shoes", "Brown" };
    return NAMES[p];
}

const char *worn(Piece p)
{
    const Set s = kept();
    if (p == DRESS)
        return HERS[s.her].name;
    if (p == BROWN)
        return HIS[s.brown].name;
    return s.her >= MIXED ? "Belongs to it" : p == HAIR ? HAIRS[s.piece[HAIR]] : PIECE[p - SLEEVES][s.piece[p]];
}

bool change(Piece p, int by)
{
    Set       s = kept();
    const int many = count(p);
    if (p == DRESS)
        s = whole((s.her + by + many) % many, s.brown);
    else if (p == BROWN)
        s.brown = (s.brown + by + many) % many;
    else if (s.her < MIXED)
        s.piece[p] = (s.piece[p] + by + many) % many;
    else
        return false;
    return wears(s);
}

void begins()
{
    s_chosen = kept();
    s_waits = true;
}

const Mix *mix()
{
    return s_mix.on != nullptr ? &s_mix : nullptr;
}

void step()
{
    const DogActor *she = actor(SHE), *dog = actor(DOG);
    if (she == nullptr || dog == nullptr || g_gamMan.m_pcPtr == nullptr)
    {
        s_mix.on = nullptr;
        return;
    }
    if (!sceneRuns() && feel().outfits != 0.0f)
    {
        if (s_waits)
            s_waits = !wears(s_chosen);
        else if (const Set s = kept(); (she->m_id == HERS[0].body && s.her != 0) || (dog->m_id == HIS[0].body && s.brown != 0))
            wears(s);                           /* a chapter has brought the usual body back */
    }
    fetch(kept());
}

void facts(std::map<std::string, std::string> *f)
{
    (*f)["outfit"] = worn(DRESS);
    (*f)["outfit.hair"] = worn(HAIR);
    (*f)["outfit.sleeves"] = worn(SLEEVES);
    (*f)["outfit.shoes"] = worn(SHOES);
    (*f)["outfit.brown"] = worn(BROWN);
    (*f)["outfit.pieces"] = std::to_string(s_mix.on != nullptr ? s_mix.parts.size() : 0);
    (*f)["outfit.body"] = actor(SHE) != nullptr ? HERS[std::max(herOf(actor(SHE)->m_id), 0)].name : "none";
}
} // namespace ror15::outfits
