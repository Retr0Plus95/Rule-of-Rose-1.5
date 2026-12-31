/* He hides and she seeks (lastly.h).
 *
 * It lies in the order of the game: he hid his eyes and she hid herself; now it is the other way round. He sits where she has sat, on his heels, his face in his hands, as the smaller ones
 * do who think that nobody sees them then. The move is Olivia's (child::Body::learns). What he gives back is hers at once and in the save, before anything is shown.
 *
 * The silence is the master volume of the game itself. Whatever happens meanwhile, a save, another room, the title, it is set back. */
#include "ror15/lastly.h"

#include "ror15/ajar.h"
#include "ror15/dens.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/hide.h"
#include "ror15/kept.h"
#include "ror15/lost.h"
#include "ror15/luck.h"
#include "ror15/notice.h"
#include "ror15/papers.h"
#include "ror15/ror15.h"
#include "ror15/tricks.h"
#include "ror15/yard.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "game/gamsnd.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace ror15::lastly
{
using ajar::flag;
namespace
{
constexpr float SECOND = 30.0f, HERS = 105.0f;                 /* cm: from so near she can hide there herself, whatever stands between (dens.cpp) */
constexpr int   ROOM = 194, ROOMS = 4, TURNS = 14;              /* steps: she turns to him */
enum State { NOT, SHE_TURNS, RISES, GIVES, LOOKS };

struct Stare { int room = 0; float at[2][2] = {}; };
struct All
{
    int                lost = 2, caught = 3;
    float              seconds = 10.0f;                         /* in each room */
    Giggle             giggle;
    float              reach = 130.0f, patience = 5.0f;         /* cm; seconds she stands before him until he gives up by himself */
    std::vector<Stare> stares;
    bool               key = false;                             /* the key is given: only since the Sewing Room can be opened */
} s_all;

State s_state = NOT;
int   s_steps, s_near, s_in[ROOMS], s_last = -1;
bool  s_can, s_stares, s_hushed, s_up;
float s_him[3], s_head[3], s_from, s_eye[3];                    /* where he is; his head; how she stood; from where it is seen */
unsigned s_down;
int   s_gave;

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }

bool free_()                                                    /* she stands there and has her hands free */
{
    const MagScene &scene = g_magSystem.m_scene;
    return her() != nullptr && (g_gamMan.m_flags2 & 3) == 0 && (int)scene.m_menu_id == -1 && (g_gamMan.m_flags & 0x10000) == 0 && !sceneRuns() && scene.m_pc.m_state >= 1 && scene.m_pc.m_state <= 3;
}

void turnTo(State state)
{
    s_state = state, s_steps = 0;
}

void hush(bool so)
{
    if (s_hushed == so)
        return;
    s_hushed = so;
    g_gamMan.m_sndMan.funcSnd(0xd, so ? 0 : 0x80, so ? 0 : 0x80, so ? 14 : 24, 0);
}

void begins()
{
    s_from = her()->m_rotate[1];
    s_near = 0, s_up = false;
    const float dx = her()->m_trans[0] - s_him[0], dz = her()->m_trans[2] - s_him[2], far = std::max(std::hypot(dx, dz), 1.0f), floor = her()->m_trans[1];
    for (float away = 150.0f; away > 60.0f; away -= 15.0f)      /* as she sees him, but never from so near that she would look straight down on him */
    {
        const float his[4] = { s_him[0], floor - 60.0f, s_him[2], 1.0f }, eye[4] = { s_him[0] + dx / far * away, floor - 112.0f, s_him[2] + dz / far * away, 1.0f };
        std::copy_n(eye, 3, s_eye);
        if (!wallBetween(his, eye))
            break;
    }
    turnTo(SHE_TURNS);
    std::fprintf(stderr, "ror15hide %d she has found him\n", gameStep());
}

/* All at once, and then it is shown. */
void gives()
{
    std::vector<std::string> pages;
    for (const int which : lost::givesBack())
        pages.push_back(std::string("flat-") + lost::NAMES[which]);
    s_gave = (int)pages.size();
    if (const int word = yard::wordNumber("sewkey"); s_all.key && word >= 0)
    {
        yard::has(word);
        pages.push_back("flat-key-sewing");
    }
    flag(FOUND, true);
    std::fprintf(stderr, "ror15hide %d he gives back %d things%s\n", gameStep(), s_gave, s_all.key ? ", and the key" : "");
    if (pages.empty())
        return;
    papers::shows(pages);
    g_gamMan.m_sndMan.playSE((u_int)ears::called("SE_GET_ITEM"), true, nullptr, 0);
}
} // namespace

void clears() { s_all = {}; }

bool reads(const std::string &kind, std::istringstream &in)
{
    if (kind == "he_turns")
        return (bool)(in >> s_all.lost >> s_all.caught >> s_all.seconds);
    if (kind == "he_giggles")
        return (bool)(in >> s_all.giggle.name >> s_all.giggle.pitch >> s_all.giggle.loud >> s_all.giggle.first >> s_all.giggle.later);
    if (kind == "he_waits")
        return (bool)(in >> s_all.reach >> s_all.patience);
    if (kind == "gives_key")
        return (bool)(in >> s_all.key);
    Stare s;
    if (kind != "stare" || !(in >> s.room >> s.at[0][0] >> s.at[0][1] >> s.at[1][0] >> s.at[1][1]))
        return false;
    s_all.stares.push_back(s);
    return true;
}

bool on() { return feel().hide_end != 0.0f && hide::on(); }
bool now() { return on() && flag(TURNED); }
bool found() { return now() && flag(FOUND) && !flag(GONE); }
bool leavesKey() { return s_all.key && now() && flag(FOUND) && s_state == NOT && !yard::hasWord(yard::wordNumber("sewkey")); }
bool gone() { return now() && flag(GONE); }
const Giggle &giggle() { return s_all.giggle; }

/* Four bits in the save, and only the seconds in the room she is in begin anew with a load. Hunted, she has to begin again: then one of the other two ways is near. */
void rooms(int room, bool hunted)
{
    const int which = room - ROOM;
    if (which < 0 || which >= ROOMS)
        return;
    if (hunted)
    {
        for (int i = 0; i < ROOMS; i++)
            s_in[i] = 0, flag(SEEN + i, false);
        return;
    }
    if (!flag(SEEN + which) && (float)++s_in[which] >= s_all.seconds * SECOND)
        flag(SEEN + which, true), s_in[which] = 0;
}

bool due()
{
    bool all = true;
    for (int i = 0; i < ROOMS; i++)
        all = all && flag(SEEN + i);
    return all || tricks::lost() >= s_all.lost || kept::times() >= s_all.caught;
}

void turns()
{
    flag(TURNED, true);
    std::fprintf(stderr, "ror15hide %d now he hides: %s\n", gameStep(), dens::all().empty() ? "nowhere" : dens::all()[(std::size_t)den()].name.c_str());
}

int den()
{
    std::vector<int> may;
    for (int i = 0; i < (int)dens::all().size(); i++)
        if (dens::used(i))
            may.push_back(i);
    if (may.empty())                                            /* she has never hidden: any of them, the first one in the first game */
        return luck::of((int)dens::all().size());
    return may[(std::size_t)luck::of((int)may.size())];
}

void step(child::Body *him)
{
    s_can = false;
    if (him == nullptr || her() == nullptr || !him->there())
    {
        if (s_state != NOT)
            turnTo(NOT);
        s_near = 0;
        return;
    }
    s_steps++;
    std::copy_n(him->at(), 3, s_him);
    if (float head[4]; him->head(head))
        std::copy_n(head, 3, s_head);
    switch (s_state)
    {
    case NOT:
    {
        if (flag(FOUND))
            return;
        const float far = std::hypot(s_him[0] - her()->m_trans[0], s_him[2] - her()->m_trans[2]);
        const float mine[4] = { her()->m_trans[0], her()->m_trans[1], her()->m_trans[2], 1.0f }, his[4] = { s_him[0], s_him[1], s_him[2], 1.0f };
        s_can = far < s_all.reach && free_() && !yard::looks() && (far < HERS || !wallBetween(mine, his));
        s_near = s_can ? s_near + 1 : 0;
        if ((float)s_near > s_all.patience * SECOND)
            begins();
        break;
    }
    case SHE_TURNS:
    {
        const float part = std::min((float)s_steps / TURNS, 1.0f), to = std::atan2(s_him[0] - her()->m_trans[0], s_him[2] - her()->m_trans[2]);
        const float at[4] = { her()->m_trans[0], her()->m_trans[1], her()->m_trans[2], 1.0f };
        her()->setTransRotY(at, her()->m_trans_ofs[1], s_from + std::remainder(to - s_from, 6.2831853f) * part * part * (3.0f - 2.0f * part));
        if (s_steps < TURNS + 8)
            break;
        him->plays(child::RISES);
        turnTo(RISES);
        break;
    }
    case RISES:
        if (!him->done())
            break;
        if (!s_up)                                              /* he is up: and turns round to her */
        {
            s_up = true;
            him->turns(std::atan2(her()->m_trans[0] - s_him[0], her()->m_trans[2] - s_him[2]));
            break;
        }
        if (s_steps < 50)
            break;
        gives();
        turnTo(GIVES);
        break;
    case GIVES:
        if (papers::open())
            break;
        hush(true);
        s_stares = true;
        turnTo(LOOKS);
        break;
    case LOOKS:
        if (s_steps > 1.8f * SECOND)
            turnTo(NOT);
        break;
    }
}

bool busy() { return s_state != NOT; }
bool ups() { return s_up || flag(FOUND); }

bool stares(int room, int which, float *at)
{
    if (!s_stares || !now())
        return false;
    const auto one = std::find_if(s_all.stares.begin(), s_all.stares.end(), [&](const Stare &s) { return s.room == room; });
    if (one == s_all.stares.end())
        return false;
    std::copy_n(one->at[which], 2, at);
    return true;
}

void leaves()
{
    flag(GONE, true);
    std::fprintf(stderr, "ror15hide %d they are gone\n", gameStep());
    ends();
}

bool sees(float *at)
{
    if (!s_can || s_state != NOT)
        return false;
    at[0] = s_him[0], at[1] = s_him[1] - 70.0f, at[2] = s_him[2];
    return true;
}

bool pad(unsigned char *six)
{
    constexpr unsigned CROSS = 0x40;                            /* a button that is down is a bit that is 0 */
    const unsigned now_ = ~(unsigned)six[1] & CROSS, fresh = now_ & ~s_down;
    s_down = now_;
    if (s_state == NOT)
    {
        if (!s_can || fresh == 0 || !free_())
            return false;
        begins();
        six[1] |= CROSS;
        return true;
    }
    if (papers::open())                                         /* that is what they are for now */
        return true;
    six[0] = six[1] = 0xff;
    for (int i = 2; i < 6; i++)
        six[i] = 0x7f;
    return true;
}

bool view(float *eye, float *at, float *lens)
{
    if (s_state == NOT)
        return false;
    static float s_at[3];
    if (s_state == SHE_TURNS && s_steps < 2)
        std::copy_n(s_head, 3, s_at);
    for (int i = 0; i < 3; i++)                                 /* his head comes up, and the look goes with it */
        s_at[i] += (s_head[i] - s_at[i]) * 0.25f;
    std::copy_n(s_eye, 3, eye);
    std::copy_n(s_at, 3, at);
    *lens = 0.78f;
    return true;
}

void ends()
{
    hush(false);
    s_state = NOT, s_steps = s_near = 0;
    s_can = s_stares = s_up = false;
    std::fill(std::begin(s_in), std::end(s_in), 0);
}

void facts(std::map<std::string, std::string> *f)
{
    static const char *const STATES[] = { "no", "she turns", "he rises", "he gives", "he looks" };
    (*f)["lastly"] = !now() ? "no" : gone() ? "gone" : flag(FOUND) ? "found" : "hides";
    (*f)["lastly.does"] = STATES[s_state];
    (*f)["lastly.near"] = s_can ? "yes" : "no";
    (*f)["lastly.den"] = dens::all().empty() ? "none" : dens::all()[(std::size_t)den()].name;
    (*f)["lastly.silent"] = s_hushed ? "yes" : "no";
    (*f)["lastly.volume"] = std::to_string(g_gamMan.m_sndMan.m_mstVol[0]);
    (*f)["lastly.gave"] = std::to_string(s_gave);
    int seen = 0;
    for (int i = 0; i < ROOMS; i++)
        seen += flag(SEEN + i);
    (*f)["lastly.rooms"] = std::to_string(seen);
}
} // namespace ror15::lastly
