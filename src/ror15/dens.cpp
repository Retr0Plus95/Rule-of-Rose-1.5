#include "ror15/notice.h"
#include "ror15/dens.h"

#include "ror15/ajar.h"
#include "ror15/ask.h"
#include "ror15/feel.h"
#include "ror15/ror15.h"
#include "ror15/scare.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ror15::dens
{
namespace
{
constexpr float REACH = 105.0f, LOW = 62.0f, DARK = 0.62f;      /* cm: so near she has to be; how high her eyes are down there; and how much light is left */
constexpr int   IN = 20, OUT = 24;                              /* steps: down, and up again */
enum State { NOT, GOES, SITS, LEAVES };

std::vector<Den> s_all;
State    s_state = NOT;
int      s_steps, s_which = -1, s_near = -1, s_last = -1, s_sat;
bool     s_active, s_leaves, s_sees;
unsigned s_down;
float    s_from[3], s_turned, s_part, s_him[2], s_look;         /* where she stood and how; how much of the picture is hers; where he is; how far her eyes have gone after him */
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
    s_all.push_back(d);
    return true;
}

const std::vector<Den> &all() { return s_all; }
bool used(int which) { return which >= 0 && ajar::flag(USED + which); }
bool busy() { return s_state != NOT; }
int  hidden() { return s_state == SITS || (s_state == GOES && s_steps > IN / 2) ? s_which : -1; }

void works()
{
    if (hidden() < 0 || used(s_which))
        return;
    ajar::flag(USED + s_which, true);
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
        const float goal = s_sees ? std::clamp(std::remainder(std::atan2(s_him[0] - d.at[0], s_him[1] - d.at[1]) - to, 6.2831853f), -0.75f, 0.75f) : 0.0f;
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
    const float mine[3] = { d.at[0] + std::sin(way(d)) * ahead, floor - LOW + breath, d.at[1] + std::cos(way(d)) * ahead };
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
    (*f)["den.used"] = worked.empty() ? "none" : worked;
}
} // namespace ror15::dens
