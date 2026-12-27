/* The crying girl upstairs can be comforted (soothes.h). */
#include "ror15/soothes.h"

#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/hide.h"
#include "ror15/lost.h"
#include "ror15/ror15.h"
#include "ror15/tricks.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"
#include "sequence/sequence.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ror15::soothes
{
namespace
{
constexpr float REACH = 125.0f, LAID = 120.0f;                  /* cm: so near she has to be, or the ribbon */
constexpr short SWEET = 2636;
constexpr int   SPARE[] = { 202, 203, 204, 205, 206, 207, WORD / 32 };       /* words of the save that nobody has a use for, and the one we have taken */

unsigned s_known[std::size(SPARE)];
bool     s_trusts = true;
float    s_girl[3], s_hand[4];
bool     s_there, s_holds;                                      /* she sits there and cries; she stands there with the ribbon */
unsigned s_down;
int      s_bends;                                               /* steps until she gets up again */

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }

bool free_()
{
    const MagScene &scene = g_magSystem.m_scene;
    return her() != nullptr && (g_gamMan.m_flags2 & 3) == 0 && (int)scene.m_menu_id == -1 && (g_gamMan.m_flags & 0x10000) == 0 && !sceneRuns() && scene.m_pc.m_state >= 1 && scene.m_pc.m_state <= 3 && lost::hand() < 0 && !lost::busy();
}

bool ribbon() { return lost::holds(lost::HERS - lost::RIBBON); }
bool can()
{
    return s_there && free_() && (ribbon() || g_gamMan.hasItem(SWEET, 0) != 0) && std::hypot(s_girl[0] - her()->m_trans[0], s_girl[2] - her()->m_trans[2]) < REACH;
}

void comforts(const char *with)
{
    flag(COMFORTED, true);
    s_there = false;
    ears::How how;
    how.loud = 70.0f;
    const float at[3] = { s_girl[0], s_girl[1] - 50.0f, s_girl[2] };
    ears::plays("SE_EV2_CLOTH_S", at, how);
    std::fprintf(stderr, "ror15hide %d she comforts the girl with %s\n", gameStep(), with);
}
} // namespace

bool     flag(int n) { return (word() >> n & 1u) != 0; }
void     flag(int n, bool so) { word(so ? word() | 1u << n : word() & ~(1u << n)); }
unsigned word() { return g_sequence.m_bits[WORD / 32]; }

void word(unsigned all)
{
    g_sequence.m_bits[WORD / 32] = all;
    s_known[std::size(SPARE) - 1] = all;
}

void trusts() { s_trusts = true; }

void watch()
{
    for (std::size_t i = 0; i < std::size(SPARE); i++)
        if (const unsigned now = g_sequence.m_bits[SPARE[i]]; now != s_known[i])
        {
            if (!s_trusts && now != 0)                          /* a new game empties all of them */
                std::fprintf(stderr, "ror15pack somebody else writes word %d of the save: %08x, and it was %08x\n", SPARE[i], now, s_known[i]);
            s_known[i] = now;
        }
    s_trusts = false;
}

bool on() { return feel().comforts != 0.0f && tricks::on(); }
bool done() { return on() && flag(COMFORTED); }

void step(const child::Body *girl)
{
    if (s_bends > 0 && --s_bends == 0 && her() != nullptr)
        if (const int in = her()->findMotionByName("pc_item_in"), up = her()->findMotionByName("pc_item_out"); up >= 0 && her()->getMotionNo() == in)
            her()->changeMotion(1.0f / 60.0f, up, 0, her()->findMotionByName("pc_wait"), 6);
    s_there = girl != nullptr && on() && !flag(COMFORTED);
    if (s_there)
        std::copy_n(girl->at(), 3, s_girl);
}

bool sees(float *at)
{
    if (!can())
        return false;
    at[0] = s_girl[0], at[1] = s_girl[1] - 55.0f, at[2] = s_girl[2];
    return true;
}

bool pad(unsigned char *six)
{
    constexpr unsigned CROSS = 0x40;                            /* a button that is down is a bit that is 0 */
    const unsigned now = ~(unsigned)six[1] & CROSS, fresh = now & ~s_down;
    s_down = now;
    if (fresh == 0 || !can())
        return false;
    if (DogActor *she = her(); she->findMotionByName("pc_item_in") >= 0)
        she->changeMotion(1.0f / 60.0f, she->findMotionByName("pc_item_in"), 0, she->findMotionByName("pc_wait"), 4), s_bends = 24;
    if (ribbon())
        lost::toGirl(true), comforts("the ribbon");
    else
        g_gamMan.delItem(SWEET, 1), comforts("a sweet");
    six[1] |= CROSS;
    return true;
}

bool lands(const float *at)
{
    if (!s_there || std::hypot(at[0] - s_girl[0], at[2] - s_girl[2]) > LAID)
        return false;
    lost::toGirl(true);
    comforts("the ribbon, laid before her");
    return true;
}

void holds(const child::Body *girl)
{
    s_holds = girl != nullptr && lost::withGirl() && girl->hand(s_hand);
}

std::vector<furnish::Thing> things(int room)
{
    std::vector<furnish::Thing> all;
    if (room != 194 || !done() || !lost::withGirl())
        return all;
    furnish::Thing t;
    t.id = FIRST_THING, t.what = lost::picture(lost::RIBBON), t.free = true, t.blocks = furnish::PASSES, t.light = 1.3f;
    if (her() != nullptr)
        std::copy_n(her()->m_trans, 3, t.at);
    all.push_back(t);
    return all;
}

void moves(int, float *m)
{
    if (!s_holds)
        m[13] += 9000.0f;
    else
        for (int i = 0; i < 3; i++)
            m[12 + i] = s_hand[i];
}

unsigned state() { return done() && lost::withGirl() ? 1 : 0; }

void facts(std::map<std::string, std::string> *f)
{
    (*f)["soothes"] = done() ? "comforted" : can() ? "near" : s_there ? "cries" : "no";
    (*f)["soothes.word"] = std::to_string(word());
}
} // namespace ror15::soothes
