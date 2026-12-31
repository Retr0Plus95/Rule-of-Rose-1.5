/* The Salon of the airship, where she waits behind the start page (salon.h). */
#include "ror15/salon.h"
#include "ror15/launcher.h"
#include "ror15/ror15.h"

#include "game/gamman.h"
#include "mag/magsystem.h"
#include "rosepan/rosepan_eventtest.h"
#include "snd/sndman.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ror15::salon
{
namespace
{
constexpr int   CHAPTER = 2, ROOM = 55, STEP = 2025, PATIENCE = 30 * 20;       /* steps: whatever doesn't come, the title of 2006 takes its place */
constexpr float SHE[2] = { 470.0f, -430.0f }, FACING = -0.785f, BROWN[2] = { 415.0f, -372.0f };        /* where she stands, and beside her */
constexpr float EYE[3] = { 130.0f, 130.0f, -430.0f }, TOWARD[3] = { 470.0f, 86.0f, -368.0f }, LENS = 0.72f;     /* the camera, heights over the floor */
constexpr float ROUND = 30.0f * 46.0f, LOUD = 0.62f;                            /* steps the camera takes to come back; of the music, as loud as the title has it */
constexpr char  RECORD[] = "s100000.str";                                      /* what the title of 2006 plays */

enum { NOWHERE, ASKED, STANDS } s_is = NOWHERE;
bool  s_failed;
bool  s_busy;                                   /* the jump has begun */
int   s_since, s_record = -1;
float s_loud, s_floor;

bool busy()
{
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    return status.busy;
}

bool here()
{
    return g_gamMan.m_pcPtr != nullptr && g_gamMan.m_chapter == CHAPTER && g_gamMan.getWrdNo() == ROOM && g_magSystem.m_scene.m_pc.m_actor != nullptr;
}

void plays()
{
    if (s_record < 0 && (s_record = g_sndMan.playStreamStereo(RECORD)) >= 0)
    {
        g_sndMan.setStreamLoop(s_record, 1);
        s_loud = 0.0f;
    }
    if (s_record < 0)
        return;
    s_loud = std::min(s_loud + 1.0f / 90.0f, 1.0f);
    const int v = (int)std::lround(0x7f * LOUD * s_loud);
    g_sndMan.setStream(s_record, v, v, -1024.0f, SND_KEEP);
}

/* She and Brown go to their places. He comes a few steps after he was asked for. */
void places()
{
    DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    float     at[4] = { SHE[0], she->m_trans[1], SHE[1], 1.0f };
    if (s_since == 0)
    {
        g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, at);
        she->m_rotate[1] = FACING;
        s_floor = g_gamMan.getFloorY(at);
        g_gamMan.setInuMode(1);
    }
    static bool s_brown;
    if (s_since == 0)
        s_brown = false;
    if (MagLifeBwnCtrl &dog = g_magSystem.m_scene.m_bwn_ctrl; !s_brown && s_since >= 12 && dog.m_bwn != nullptr)
    {
        float to[4] = { BROWN[0], at[1], BROWN[1], 1.0f };
        to[1] = g_gamMan.getFloorY(to);
        dog.setPos(to);
        s_brown = true;
    }
}
} // namespace

void enter()
{
    leaves();
    RosePanEventJump jump;
    jump.stage = CHAPTER, jump.room = ROOM, jump.step = STEP, jump.restart = true;
    jump.label = "where she waits";
    RosePanEventTest_Request(jump);
    s_is = ASKED, s_busy = false, s_since = 0;
}

bool comes()
{
    return s_is == ASKED;
}

bool failed()
{
    return s_failed;
}

bool there()
{
    return s_is == STANDS;
}

bool waits()
{
    return s_is != NOWHERE;
}

void step()
{
    if (s_is == ASKED)
    {
        s_busy = s_busy || busy();
        if (++s_since > PATIENCE)
        {
            std::fprintf(stderr, "ror15salon she didn't come\n");
            s_is = NOWHERE, s_failed = true;
        }
        else if (s_busy && !busy() && here())
            s_is = STANDS, s_since = 0;
        else
            return;
    }
    if (s_is != STANDS)
        return;
    if (busy() || !here())                      /* somebody plays now: a room out of the Workshop, a save, a new game */
        return leaves();
    if (s_since < 40)
        places();
    s_since++;
    plays();
}

void leaves()
{
    if (s_record >= 0)
        g_sndMan.stopStream(s_record);
    s_record = -1;
    s_is = NOWHERE;
}

bool view(float *eye, float *at, float *lens)
{
    if (s_is != STANDS || s_since < 1 || !(launcher::shows() || launcher::slides() > 0.0f))
        return false;
    const float t = (float)s_since / ROUND * 6.2832f, a = std::sin(t), b = std::sin(t * 0.63f + 1.0f);          /* so slowly that one only sees it after a while */
    for (int i = 0; i < 3; i++)
        eye[i] = EYE[i], at[i] = TOWARD[i];
    eye[0] += 16.0f * a, eye[2] += 20.0f * b;
    eye[1] = s_floor - EYE[1] - 5.0f * b, at[1] = s_floor - TOWARD[1];
    *lens = LENS;
    return true;
}

void facts(std::map<std::string, std::string> *f)
{
    (*f)["salon"] = s_is == STANDS ? "there" : s_is == ASKED ? "comes" : "no";
    (*f)["salon.music"] = s_record >= 0 ? "plays" : "none";
}
} // namespace ror15::salon
