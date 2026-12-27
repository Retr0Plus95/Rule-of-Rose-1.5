/* He holds out his hand (begs.h).
 *
 * Nothing says what he wants: the hand is empty, and she has sweets. His move is a piece of what he does while he talks in the scenes of 2006: there his hand comes out like that for a
 * moment, and then he bends over it and scratches his head. The moment is held as long as he waits; with a sweet in his hand the rest of it follows, and he looks at the sweet.
 *
 * She doesn't walk meanwhile: he has her. And the picture is hers, in every view: from behind her he would stand hidden by her own back. */
#include "ror15/begs.h"

#include "ror15/child.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/hide.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ror15::begs
{
namespace
{
constexpr float SECOND = 30.0f, NEAR = 260.0f;                  /* cm */
constexpr short SWEET = 2636;
constexpr int   LIES = 9;                                      /* steps: until he looks at it */
struct All { float asks = 4.0f, shrugs = 1.9f, takes = 2.3f, leaves = 45.0f; } s_all;     /* seconds: he waits for it; the same when she has none; he looks at it; he leaves her alone */
enum State { NOT, ASKS, TAKES };

State    s_state = NOT;
int      s_steps, s_times;
bool     s_can;
unsigned s_down;
float    s_hand[4], s_head[4], s_eye[3], s_at[3];
bool     s_there;                                               /* and he can be seen */

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }
bool      has() { return g_gamMan.hasItem(SWEET, 0) != 0; }

void looks(const child::Body &him, bool now)                    /* over the last step towards him she looks down at him: at his face and his hand */
{
    him.hand(s_hand);
    him.head(s_head);
    const float dx = her()->m_trans[0] - s_head[0], dz = her()->m_trans[2] - s_head[2], far = std::max(std::hypot(dx, dz), 1.0f), away = std::clamp(far, 62.0f, 96.0f);
    const float eye[3] = { s_head[0] + dx / far * away, her()->m_trans[1] - 143.0f, s_head[2] + dz / far * away };
    const float at[3] = { s_head[0] * 0.55f + s_hand[0] * 0.45f, s_head[1] * 0.55f + s_hand[1] * 0.45f, s_head[2] * 0.55f + s_hand[2] * 0.45f };
    for (int i = 0; i < 3; i++)
        s_eye[i] = now ? eye[i] : s_eye[i] + (eye[i] - s_eye[i]) * 0.2f, s_at[i] = now ? at[i] : s_at[i] + (at[i] - s_at[i]) * 0.14f;
}
} // namespace

bool on() { return feel().sweet_buys != 0.0f; }
void clears() { s_all = {}; }
bool reads(const std::string &kind, std::istringstream &in) { return kind == "begs" && in >> s_all.asks >> s_all.shrugs >> s_all.takes >> s_all.leaves; }

void begins(child::Body &him)
{
    s_state = ASKS, s_steps = 0;
    if (him.there())
        him.plays(child::ASKS);
    std::fprintf(stderr, "ror15hide %d he holds out his hand%s\n", gameStep(), has() ? "" : ", and she has nothing");
}

Answer step(child::Body &him)
{
    s_steps++;
    s_can = false;
    s_there = him.there() && her() != nullptr && (int)g_magSystem.m_scene.m_menu_id == -1 && !sceneRuns() && std::hypot(him.at()[0] - her()->m_trans[0], him.at()[2] - her()->m_trans[2]) < NEAR;
    if (s_there)
        looks(him, s_steps < 2);
    if (s_state == ASKS)
    {
        s_can = s_there && has() && s_steps > 6;
        if ((float)s_steps <= (has() ? s_all.asks : s_all.shrugs) * SECOND)
            return WAITS;
        ends();
        return NOTHING;
    }
    if (s_steps == LIES && him.there())
        him.plays(child::TAKES);
    if ((float)s_steps <= s_all.takes * SECOND)
        return WAITS;
    ends();
    him.stands();
    return BOUGHT;
}

float bought() { return s_all.leaves; }

bool sees(float *at)
{
    if (!s_can)
        return false;
    std::copy_n(s_hand, 3, at);
    return true;
}

bool pad(unsigned char *six)
{
    constexpr unsigned CROSS = 0x40;                            /* a button that is down is a bit that is 0 */
    const unsigned now = ~(unsigned)six[1] & CROSS, fresh = now & ~s_down;
    s_down = now;
    if (!busy())
        return false;
    six[0] = six[1] = 0xff;
    for (int i = 2; i < 6; i++)
        six[i] = 0x7f;
    if (!s_can || fresh == 0)
        return true;
    s_can = false;
    g_gamMan.delItem(SWEET, 1);
    s_state = TAKES, s_steps = 0, s_times++;
    ears::How how;
    how.loud = 84.0f, how.pitch = 1.1f;
    ears::plays("SE_EV2_CLOTH_S|ev3_paper", s_hand, how);
    std::fprintf(stderr, "ror15hide %d she gives him a sweet\n", gameStep());
    return true;
}

bool busy() { return s_state != NOT && s_there; }

bool view(float *eye, float *at, float *lens)
{
    if (!busy())
        return false;
    std::copy_n(s_eye, 3, eye);
    std::copy_n(s_at, 3, at);
    *lens = 0.80f;
    return true;
}

void ends()
{
    s_state = NOT, s_steps = 0, s_can = s_there = false;
}

std::vector<furnish::Thing> things(int room)
{
    std::vector<furnish::Thing> all;
    if (!on() || !hide::on() || room < 194 || room > 197)
        return all;
    furnish::Thing t;
    t.id = FIRST_THING, t.what = "own/yard-sweet", t.free = true, t.blocks = furnish::PASSES, t.light = 1.3f;
    if (her() != nullptr)
        std::copy_n(her()->m_trans, 3, t.at);
    all.push_back(t);
    return all;
}

void moves(int, float *m)                                       /* it is loaded beforehand and out of sight, so nothing has to wait for it */
{
    if (s_state != TAKES)
    {
        m[13] += 9000.0f;
        return;
    }
    for (int i = 0; i < 3; i++)
        m[12 + i] = s_hand[i];
    m[13] -= 1.0f;
}

unsigned state() { return on() && hide::on() ? 1 : 0; }

void facts(std::map<std::string, std::string> *f)
{
    (*f)["begs"] = s_state == ASKS ? "asks" : s_state == TAKES ? "takes" : "no";
    (*f)["begs.near"] = s_can ? "yes" : "no";
    (*f)["begs.times"] = std::to_string(s_times);
    int sweets = 0;                                             /* each lies in a square of its own */
    for (const GamItemSlot *slot = g_gamMan.m_itemHave.m_begin; slot != g_gamMan.m_itemHave.m_end; slot++)
        sweets += slot->m_id == SWEET ? slot->m_num : 0;
    (*f)["begs.sweets"] = std::to_string(sweets);
}
} // namespace ror15::begs
