#include "ror15/notice.h"
#include "ror15/dens.h"

#include "ror15/ajar.h"
#include "ror15/ask.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"
#include "ror15/scare.h"
#include "ror15/sewing.h"
#include "ror15/soothes.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace ror15::dens
{
namespace
{
constexpr float REACH = 105.0f, LOW = 62.0f, DARK = 0.62f;      /* cm: so near she has to be; how high her eyes are down there; and how much light is left */
constexpr float HOLDS = 7.0f;                                  /* seconds: a whole breath */
constexpr int   IN = 20, OUT = 24;                              /* steps: down, and up again */
enum State { NOT, GOES, SITS, LEAVES };

std::vector<Den> s_all;
State    s_state = NOT;
int      s_steps, s_which = -1, s_near = -1, s_last = -1, s_sat;
bool     s_active, s_leaves, s_sees;
unsigned s_down;
float    s_from[3], s_turned, s_part, s_him[2], s_look;         /* where she stood and how; how much of the picture is hers; where he is; how far her eyes have gone after him */
float    s_lean, s_held, s_breath, s_gasp;                       /* how far she leans out; so long she holds her breath, steps, and what of it she had when she began; so far off her gasp is heard, cm */
bool     s_wantsLean, s_wantsStill, s_spent;                    /* the buttons; she has let go and has to press it anew */
float    s_eyeWas[3], s_atWas[3], s_lensWas, s_head, s_ahead = 40.0f;           /* the picture before; how far her head is before her feet, and the eye */

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }
float     ease(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
float     way(const Den &d) { return std::atan2(d.to[0] - d.at[0], d.to[1] - d.at[1]); }

bool free_()                                                    /* she stands there and has her hands free */
{
    const MagScene &scene = g_magSystem.m_scene;
    return her() != nullptr && (g_gamMan.m_flags2 & 3) == 0 && (int)scene.m_menu_id == -1 && (g_gamMan.m_flags & 0x10000) == 0 && !sceneRuns() && scene.m_pc.m_state >= 1 && scene.m_pc.m_state <= 3;
}

void turnTo(State state)
{
    s_state = state;
    s_steps = 0;
}

/* Where her head is when she leans out: as the file has it, or to the side from which more of the room is seen. */
void head(const Den &d, float *eye)
{
    const float to = way(d), floor = s_from[1];
    eye[0] = d.leans[0], eye[1] = floor - LOW - 26.0f, eye[2] = d.leans[1];
    if (d.leans[0] != 0.0f || d.leans[1] != 0.0f)
        return;
    for (const float side : { 1.0f, -1.0f })
    {
        const float her_[4] = { d.at[0], floor - LOW, d.at[1], 1.0f }, out[4] = { d.at[0] + std::sin(to) * 40.0f + std::cos(to) * side * 48.0f, eye[1], d.at[1] + std::cos(to) * 40.0f - std::sin(to) * side * 48.0f, 1.0f };
        const float there[4] = { d.to[0], floor - 100.0f, d.to[1], 1.0f };
        eye[0] = out[0], eye[2] = out[2];
        if (!wallBetween(her_, out) && !wallBetween(out, there))
            return;
    }
}

/* It comes out of the same bar as sprinting, seven seconds of a full one. Whoever lets go early breathes out softly; whoever waits until there is little left gasps. */
void breathes()
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (!s_wantsStill)
        s_spent = false;
    const float has = (float)(FULL - TIRED), least = 0.35f * has;
    if (s_held <= 0.0f)
    {
        if (!s_wantsStill || s_spent || feel().holds_breath == 0.0f || (float)pc.m_stamina < TIRED + least)
            return;
        s_breath = (float)pc.m_stamina;
    }
    s_held += 1.0f;
    const float left = s_breath - s_held * has / (HOLDS * 30.0f * std::max(sewing::breath(), 1.0f));
    pc.m_stamina = std::max((int)left, TIRED);
    const bool out = left <= (float)TIRED + 1.0f;
    if (s_wantsStill && !out)
        return;
    const bool loud = left < (float)TIRED + 0.25f * has;
    ears::How  how;
    how.loud = loud ? 100.0f : 40.0f, how.pitch = loud ? 1.0f : 0.85f;
    const float at[3] = { her()->m_trans[0], her()->m_trans[1] - LOW, her()->m_trans[2] };
    if (loud || s_held > 45.0f)
        ears::plays("SE_PC_SHOCK", at, how);
    s_gasp = loud ? 300.0f : 0.0f;
    std::fprintf(stderr, "ror15den %d she breathes again after %d steps%s\n", gameStep(), (int)s_held, loud ? ", and it is heard" : "");
    s_held = 0.0f, s_spent = true;
}

void goesIn(int which)
{
    s_which = which;
    std::copy_n(her()->m_trans, 3, s_from);
    s_turned = her()->m_rotate[1];
    viewLast(s_eyeWas, s_atWas, &s_lensWas);
    s_leaves = false, s_look = 0.0f, s_sat = 0, s_head = 0.0f, s_ahead = 40.0f;
    if (const int no = her()->findMotionByName("pc_item_in"); no >= 0)
        her()->changeMotion(1.0f / 60.0f, no, 0, -1, 8);
    turnTo(GOES);
    std::fprintf(stderr, "ror15den %d she hides: %s%s\n", gameStep(), s_all[(std::size_t)which].name.c_str(), used(which) ? ", which has worked before" : "");
}
} // namespace

void clears()
{
    ends();
    s_all.clear();
}

bool reads(std::istringstream &in)
{
    Den d;
    if (!(in >> d.name >> d.room >> d.at[0] >> d.at[1] >> d.to[0] >> d.to[1]) || s_all.size() >= (std::size_t)MOST)
        return false;
    in >> d.leans[0] >> d.leans[1];                             /* it may be left out */
    in.clear();
    s_all.push_back(d);
    return true;
}

const std::vector<Den> &all() { return s_all; }
bool used(int which) { return which >= 0 && ajar::flag(USED + which); }

void worked(int which)
{
    ajar::flag(USED + which, true);
    if ((soothes::word() >> soothes::HID_FIRST & 7u) == 0)
        soothes::word(soothes::word() | (unsigned)(which + 1) << soothes::HID_FIRST);
}

int first()
{
    if (const int kept = (int)(soothes::word() >> soothes::HID_FIRST & 7u) - 1; used(kept))
        return kept;
    for (int i = 0; i < (int)s_all.size(); i++)                 /* a save from before it was written down */
        if (used(i))
            return i;
    return -1;
}

bool busy() { return s_state != NOT; }
int  hidden() { return s_state == SITS || (s_state == GOES && s_steps > IN / 2) ? s_which : -1; }

bool still() { return s_state == SITS && s_held > 8.0f; }

bool leans(float *eye)
{
    if (s_state != SITS || s_lean < 0.5f)
        return false;
    const Den &d = s_all[(std::size_t)s_which];
    head(d, eye);
    return true;
}

float gasps() { return std::exchange(s_gasp, 0.0f); }

void works()
{
    if (hidden() < 0 || used(s_which))
        return;
    worked(s_which);
    std::fprintf(stderr, "ror15den %d %s has worked: the next time it is looked at first\n", gameStep(), s_all[(std::size_t)s_which].name.c_str());
}

void rises()
{
    if (s_state == GOES || s_state == SITS)
        s_leaves = true;
}

void watches(const float *who)
{
    s_sees = who != nullptr;
    if (s_sees)
        s_him[0] = who[0], s_him[1] = who[2];
}

void step(bool active)
{
    s_active = active;
    if (gameStep() == s_last)
        return;
    s_last = gameStep();
    s_near = -1;
    if (s_state == NOT)
    {
        s_part = 0.0f;
        if (!active || !free_())
            return;
        float least = REACH;
        for (std::size_t i = 0; i < s_all.size(); i++)
            if (const Den &d = s_all[i]; d.room == g_gamMan.getWrdNo())
                if (const float far = std::hypot(d.at[0] - her()->m_trans[0], d.at[1] - her()->m_trans[2]); far < least)
                    least = far, s_near = (int)i;
        return;
    }
    DogActor *she = her();
    if (she == nullptr || s_which >= (int)s_all.size() || s_all[(std::size_t)s_which].room != g_gamMan.getWrdNo() || sceneRuns())
        return ends();
    const Den &d = s_all[(std::size_t)s_which];
    s_steps++;
    const float to = way(d);
    switch (s_state)
    {
    case GOES:
    {
        const float part = ease((float)s_steps / 14.0f), turn = s_turned + std::remainder(to - s_turned, 6.2831853f) * part;
        const float at[4] = { s_from[0] + (d.at[0] - s_from[0]) * part, s_from[1], s_from[2] + (d.at[1] - s_from[2]) * part, 1.0f };
        she->setTransRotY(at, she->m_trans_ofs[1], turn);
        s_part = ease((float)s_steps / IN);
        if (s_steps >= IN)
            turnTo(SITS);
        break;
    }
    case SITS:
    {
        s_sat++;
        s_part = 1.0f;
        if (const int no = she->getMotionNo(); no >= 0 && no == she->findMotionByName("pc_item_in"))
            she->setMotionTime(she->getMotionLength(no) - 0.02f);               /* she stays down */
        const float most = 0.75f + 0.55f * s_lean;
        const float goal = s_sees ? std::clamp(std::remainder(std::atan2(s_him[0] - d.at[0], s_him[1] - d.at[1]) - to, 6.2831853f), -most, most) : 0.0f;
        s_lean += ((s_wantsLean && feel().holds_breath != 0.0f ? 1.0f : 0.0f) - s_lean) * 0.12f;
        breathes();
        s_look += (goal - s_look) * 0.06f;
        if (s_leaves || !s_active)
        {
            if (const int no = she->findMotionByName("pc_item_out"); no >= 0)
                she->changeMotion(1.0f / 60.0f, no, 0, she->findMotionByName("pc_wait"), 6);
            turnTo(LEAVES);
        }
        break;
    }
    case LEAVES:
        s_part = 1.0f - ease((float)s_steps / OUT);
        if (s_steps >= OUT)
            return ends();
        break;
    case NOT:
        break;
    }
    scare::dims(1.0f - (1.0f - DARK) * s_part);
}

bool sees(float *at)
{
    if (!s_active || s_state != NOT || !free_())
        return false;
    float least = 1e9f;
    for (const Den &d : s_all)
        if (const float far = notice::counts(d.at[0], d.at[1]); d.room == g_gamMan.getWrdNo() && far < least)
            least = far, at[0] = d.at[0], at[1] = her()->m_trans[1] - 45.0f, at[2] = d.at[1];
    return least < 1e9f;
}

bool pad(unsigned char *six)
{
    constexpr unsigned CROSS = 0x40, CIRCLE = 0x20;             /* a button that is down is a bit that is 0 */
    const unsigned now = ~(unsigned)six[1] & (CROSS | CIRCLE), fresh = now & ~s_down;
    s_down = now;
    s_wantsStill = (six[1] & 0x04) == 0, s_wantsLean = (six[1] & 0x08) == 0;         /* L1, R1 */
    if (s_state == NOT)
    {
        if (s_near < 0 || (fresh & CROSS) == 0 || !s_active || !free_())
            return false;
        goesIn(s_near);
        six[1] |= CROSS;
        return true;
    }
    if (s_state == SITS && s_sat > 12 && (fresh != 0 || std::hypot((float)six[4] - 127.0f, (float)six[5] - 127.0f) > 90.0f))      /* any of the two, or she just walks off */
        s_leaves = true;
    six[0] = six[1] = 0xff;
    for (int i = 2; i < 6; i++)
        six[i] = 0x7f;
    return true;
}

bool view(float *eye, float *at, float *lens)
{
    if (s_state == NOT || s_part <= 0.0f || her() == nullptr || (feel().view == VIEW_ORIGINAL && s_state != SITS))           /* the cameras of 2006 cut, they don't fly */
        return false;
    const Den  &d = s_all[(std::size_t)s_which];
    const float to = way(d) + s_look, floor = s_from[1], breath = std::sin((float)gameStep() * 0.09f) * 0.6f;
    if (s_state == SITS && s_sat == 6)                          /* where her head is down there, once: it doesn't move any more */
    {
        float head[4] = {};
        emyGetNodePos(g_magSystem.m_scene.m_pc_no, "Bip01 Head", head);
        s_head = std::clamp((head[0] - d.at[0]) * std::sin(way(d)) + (head[2] - d.at[1]) * std::cos(way(d)), 0.0f, 60.0f);
    }
    const float ahead = s_ahead += ((s_head > 0.0f ? s_head + 20.0f : 40.0f) - s_ahead) * 0.1f;               /* before her face, so that nothing of it is in the picture */
    float mine[3] = { d.at[0] + std::sin(way(d)) * ahead, floor - LOW + (s_held > 0.0f ? 0.0f : breath), d.at[1] + std::cos(way(d)) * ahead };
    if (s_lean > 0.001f)
    {
        float out[3];
        head(d, out);
        for (int i = 0; i < 3; i++)
            mine[i] += (out[i] - mine[i]) * s_lean;
    }
    const float there[3] = { mine[0] + std::sin(to) * 300.0f, floor - LOW - 12.0f, mine[2] + std::cos(to) * 300.0f };
    for (int i = 0; i < 3; i++)                                 /* back to where the picture will be behind her now */
    {
        const float gone = s_state == LEAVES && feel().view != VIEW_ORIGINAL ? her()->m_trans[i] - s_from[i] : 0.0f;
        eye[i] = s_eyeWas[i] + gone + (mine[i] - s_eyeWas[i] - gone) * s_part, at[i] = s_atWas[i] + gone + (there[i] - s_atWas[i] - gone) * s_part;
    }
    *lens = s_lensWas + (0.62f - s_lensWas) * s_part;
    return true;
}

void ends()
{
    if (s_state == NOT)
        return;
    if (DogActor *she = her(); she != nullptr && s_state != LEAVES)
        if (const int no = she->findMotionByName("pc_wait"); no >= 0)
            she->changeMotion(1.0f / 60.0f, no, 1, -1, 12);
    scare::dims(1.0f);
    s_lean = s_held = s_gasp = 0.0f, s_spent = false;
    s_state = NOT, s_which = s_near = -1, s_part = 0.0f, s_leaves = false;
}

void facts(std::map<std::string, std::string> *f)
{
    static const char *const NAMES[] = { "no", "goes in", "yes", "comes out" };
    (*f)["den.hides"] = NAMES[s_state];
    (*f)["den.name"] = s_which >= 0 ? s_all[(std::size_t)s_which].name : s_near >= 0 ? s_all[(std::size_t)s_near].name : "none";
    std::string worked;
    for (int i = 0; i < (int)s_all.size(); i++)
        if (used(i))
            worked += (worked.empty() ? "" : " ") + s_all[(std::size_t)i].name;
    (*f)["den.leans"] = s_lean > 0.5f ? "yes" : "no";
    (*f)["den.still"] = still() ? "yes" : "no";
    (*f)["den.used"] = worked.empty() ? "none" : worked;
}
} // namespace ror15::dens
