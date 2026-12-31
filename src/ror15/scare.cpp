/* Viewers of the stream may scare her, when whoever plays allows it (tools/onair.py writes the file ROR15_SCARE anew): the light flickers and goes out, somebody
 * walks up behind her in the dark, she gasps, and the light is back. Nothing is changed in the game itself: no enemy, no wound, nothing in the save. */
#include "ror15/ror15.h"
#include "ror15/scare.h"
#include "ror15/tale.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <system_error>

#include "game/gamman.h"
#include "dog/dogactor.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

namespace ror15::scare
{
namespace
{
using Clock = std::chrono::steady_clock;
constexpr float DARK = 0.12f, FLICKERS = 0.8f, BACK = 3.6f, OVER = 4.4f;       /* how dark; seconds */
constexpr struct { float at, away; } STEPS[] = { { 1.1f, 320.0f }, { 1.6f, 250.0f }, { 2.1f, 180.0f }, { 2.5f, 120.0f }, { 2.8f, 70.0f } };
constexpr u_int WALKS = 167838098, GASPS = 47;              /* SE_WO_JFS_IN_WOOD_FLOOR, SE_PC_SHOCK */

Clock::time_point s_began;
bool              s_on;
float             s_dims = 1.0f;
std::size_t       s_step;

float since()
{
    return std::chrono::duration<float>(Clock::now() - s_began).count();
}

/* Somebody wrote the file since the last look, and it wasn't there like that when the game began. */
bool wanted()
{
    static const char *const               path = std::getenv("ROR15_SCARE");
    static Clock::time_point               s_next;
    static std::filesystem::file_time_type s_time;
    static bool                            s_known;
    if (path == nullptr || path[0] == '\0' || Clock::now() < s_next)
        return false;
    s_next = Clock::now() + std::chrono::milliseconds(500);
    std::error_code ec;
    const auto      time = std::filesystem::last_write_time(path, ec);
    const bool      anew = !ec && s_known && time != s_time;
    s_time = ec ? std::filesystem::file_time_type{} : time;
    s_known = true;
    return anew;
}

void sound(const DogActor *she, float t)
{
    if (s_step < std::size(STEPS) && t >= STEPS[s_step].at)
    {
        const float away = STEPS[s_step++].away;
        float       at[4] = { she->m_trans[0] + away * 0.8f, she->m_trans[1], she->m_trans[2] + away * 0.6f, 1.0f };
        g_gamMan.m_sndMan.playSE(WALKS, true, at, 0);
    }
    else if (s_step == std::size(STEPS) && t >= 3.1f)
    {
        s_step++;
        float at[4] = { she->m_trans[0], she->m_trans[1], she->m_trans[2], 1.0f };
        g_gamMan.m_sndMan.playSE(GASPS, true, at, 0);
    }
}

float part()
{
    if (!s_on && wanted())
    {
        s_on = true;
        s_step = 0;
        s_began = Clock::now();
        std::fprintf(stderr, "ror15scare %d the light goes\n", gameStep());
    }
    if (!s_on)
        return 1.0f;
    const float t = since();
    if (t > OVER)
        s_on = false;
    if (const DogActor *she = g_magSystem.m_scene.m_pc.m_actor)
        sound(she, t);
    return t < FLICKERS ? ((int)(t * 11.0f) % 3 == 0 ? 0.3f : 1.0f) : t < BACK ? DARK : std::clamp(DARK + (t - BACK) / (OVER - BACK) * (1.0f - DARK), DARK, 1.0f);
}
} // namespace

void dims(float part) { s_dims = part; }

Light::Light()
{
    const float u = part() * s_dims * tale::light();                            /* more than 1: more light falls on the people */
    if (u == 1.0f)
        return;
    m_on = true;
    DogLightPool &pool = g_magSystem.m_scene.m_light_pool;
    const auto    dims = [&](float *color) {
        m_was.push_back({ color, { color[0], color[1], color[2] } });
        for (int k = 0; k < 3; k++)
            color[k] *= u;
    };
    for (int set = 0; set < 2; set++)
        for (int i = 0; i < 8; i++)
        {
            if (i == 0 && pool.m_num[DOG_LIGHT_AMBIENT] > set && pool.m_light[DOG_LIGHT_AMBIENT] != nullptr && pool.m_set_mask[set][DOG_LIGHT_AMBIENT] != 0)
                if (DogAmbientLight *all = pool.getAmbientLight(set, 0); all != nullptr && (m_was.empty() || m_was[0].at != all->m_color))
                    dims(all->m_color);
            if (set == 0 && (pool.m_used[DOG_LIGHT_DIRECT] >> i & 1u) != 0)
                dims(pool.getDirectLight(i)->m_color);
        }
    for (int i = 0; i < 16; i++)
        if ((pool.m_used[DOG_LIGHT_POINT] >> i & 1u) != 0)
            dims(pool.getPointLight(i)->m_color);
}

Light::~Light()
{
    for (auto it = m_was.rbegin(); it != m_was.rend(); ++it)
        std::copy_n(it->color, 3, it->at);
}
} // namespace ror15::scare
