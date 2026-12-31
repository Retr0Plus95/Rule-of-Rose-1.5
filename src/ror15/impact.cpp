/* What a hit feels like, hers and theirs: the moment stands still for a blink, the camera and the pad feel it. Whether a blow hits
 * is decided elsewhere; here it only gets its weight. */
#include "ror15/fights.h"
#include "ror15/ror15.h"
#include "ror15/eyes.h"
#include "ror15/feel.h"
#include "ror15/fists.h"
#include "ror15/balance.h"
#include "ror15/blows.h"
#include "ror15/heavy.h"

#include "bed/bedpad.h"
#include "dog/dogcamera.h"
#include "game/gamman.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ror15
{
namespace
{
bool  s_stands;                 /* this step */
int   s_stop, s_stops;          /* steps the world still stands; how many it has stood in all */
float s_shake;                  /* 0..1, sinks with every step */
int   s_side = 1;
const Forgets s_forgets([] { s_shake = 0.0f, s_side = 1; });
const bool s_log = std::getenv("ROR15_LOG") != nullptr;

void feels(float hard, bool hers, int stands, float jolts, int buzzes)
{
    const float weight = feel().hit_weight;
    const int   stop = weight <= 0.0f ? 0 : (int)std::lround((float)stands * weight);
    s_stop = std::max(s_stop, stop);
    s_shake = std::max(s_shake, std::min((hers ? 0.45f + 0.55f * hard : 0.15f + 0.45f * hard) * jolts * feel().hit_shake, 2.0f));
    s_side = -s_side;
    if (const int buzz = (int)std::lround((float)buzzes * feel().hit_buzz); buzz > 0)
        g_magSystem.startVibration(buzz);       /* hers has one in 2006 already */
    if (s_log)
        std::fprintf(stderr, "ror15impact %d %s hard %.2f stands %d shakes %.2f\n", gameStep(), hers ? "her" : "enemy", hard, stop, s_shake);
}
} // namespace

void blowLands(int damage, int left, int full)
{
    if (damage <= 0 || left <= 0)
        return;
    const bool kills = damage >= left;
    heavy::sounds(kills, blows::charge());
    feels(kills ? 1.0f : std::clamp((float)damage / (float)std::max(full, 1), 0.0f, 1.0f), false, heavy::stands(kills, blows::charge()) + balance::finishStands(), heavy::jolts(), heavy::buzzes());
}

void blowHurts(int damage, int full)
{
    const float hard = std::clamp((float)damage / (float)std::max(full, 1) * 4.0f, 0.0f, 1.0f);
    feels(hard, true, (int)std::lround(1.0f + 2.0f * hard), 1.0f, 0);       /* one step less than hers, so she can answer */
}

/* Her shoulder against a door. */
void doorBangs()
{
    feels(0.6f, false, 0, 1.0f, 8);
}

/* Her weapon against a wall. */
void wallJolts(float jolts, int buzzes)
{
    feels(1.0f, false, 0, jolts, buzzes);
}

/* The game doesn't read the pad while the world stands still. A quick tap would be over before it goes on, and nothing would come of it. */
void impactPad(BedPad *pad, bool still)
{
    static unsigned short s_missed;
    if (still && s_stands)
    {
        pad->update();
        s_missed = (unsigned short)(s_missed | pad->m_trig);
    }
    else if (!still)
    {
        pad->m_trig = (unsigned short)(pad->m_trig | s_missed);
        pad->m_hold = (unsigned short)(pad->m_hold | s_missed);
        s_missed = 0;
    }
}

void standsStill(int steps)
{
    s_stop += feel().hit_weight > 0.0f ? steps : 0;
}

void jolts(float strength)
{
    s_shake = std::max(s_shake, std::min(strength * feel().hit_shake, 2.0f));
}

bool impactStands()
{
    s_stands = s_stop > 0;
    if (s_stop <= 0)
    {
        s_shake = s_shake > 0.03f ? s_shake * 0.74f : 0.0f;
        return false;
    }
    s_stop--;
    s_stops++;
    return true;
}

int impactStops()
{
    return s_stops;
}

ShakeGuard::ShakeGuard(MagScene *scene)
{
    float with[3] = {};                         /* through her own eyes the picture goes along with a blow */
    if (eyes::on())
        fists::view(&with[0], &with[1], &with[2]);
    const bool goes = with[0] != 0.0f || with[1] != 0.0f || with[2] != 0.0f, shakes = s_shake > 0.0f && s_stop <= 0;        /* first it stands, then it shakes */
    if ((!shakes && !goes) || (scene->getDrawFlags() & 1) == 0 || sceneRuns())
        return;
    DogCamera &cam = scene->m_camera_entity;
    m_scene = scene;
    std::copy_n(cam.m_rotate, 4, m_rotate);
    const float side = (gameStep() & 1) != 0 ? (float)s_side : (float)-s_side;
    for (int i = 0; i < 3; i++)
        cam.m_rotate[i] += with[i];
    if (shakes)
    {
        cam.m_rotate[0] += side * s_shake * 0.011f;             /* 0.6 degrees at most */
        cam.m_rotate[2] += side * s_shake * 0.007f;
    }
    cam.m_dirty = 1;
    cam.transform();
}

ShakeGuard::~ShakeGuard()
{
    if (m_scene == nullptr)
        return;
    DogCamera &cam = m_scene->m_camera_entity;
    std::copy_n(m_rotate, 4, cam.m_rotate);
    cam.m_dirty = 1;
    cam.transform();
}
} // namespace ror15
