/* A good picture by itself (goodpicture.h).
 *
 * The steps, from the finest to the lightest: edges 4x, 2x, none, then a picture of twice the PS2's size, then 30 pictures a second. In the first three, floors and walls that run away from her
 * are drawn sharp as well (anisotropic filtering). It measures ten seconds of play at a time; more than one picture
 * in ten late is a step down. Two good stretches in a row, or the last step, and it is settled for good: a line in the player's folder says so. */
#include "ror15/goodpicture.h"

#include "ror15/home.h"
#include "rosepan/rendering/rosepan_renderer.h"
#include "rosepan/rosepan_config.h"
#include "rosepan/io/rosepan_paths.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace ror15::goodpicture
{
namespace
{
constexpr int    LAST = 4, SHARP = 8;           /* SHARP: samples along a floor seen from the side; the renderer takes less where the card can't */
constexpr double STRETCH = 10000.0;             /* ms of play */

enum Is { ASKS, FIRST, MEASURES, SETTLED } s_is;
int    s_step, s_good, s_pictures, s_late;
double s_time;
bool   s_down, s_ends;
int    s_msaa, s_sharp, s_mode, s_extra;                /* as it left them: something else means that somebody chose */
float  s_scale;

std::string noteFile()
{
    return std::string(RosePan_PathUserDir()) + "/picture.txt";
}

double beat()                                   /* ms between two pictures on this screen, never less than 60 a second asks for */
{
    static const double s_beat = [] {
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
        const double           rate = mode != nullptr && mode->refresh_rate > 20.0f ? mode->refresh_rate : 60.0;
        return 1000.0 / std::min(rate, 60.0);
    }();
    return s_beat;
}

void remembers()
{
    s_msaa = RosePan_RendererGetMsaaSamples();
    s_sharp = RosePan_RendererGetAnisotropy();
    s_extra = RosePan_RendererGetExtraPresents();
    RosePan_RendererGetRenderResolution(&s_mode, &s_scale);
}

bool somebodyChose()
{
    int   mode = 0;
    float scale = 0.0f;
    RosePan_RendererGetRenderResolution(&mode, &scale);
    return s_msaa != RosePan_RendererGetMsaaSamples() || s_sharp != RosePan_RendererGetAnisotropy() || s_extra != RosePan_RendererGetExtraPresents() || mode != s_mode || scale != s_scale;
}

void settles(const char *why)
{
    s_is = SETTLED;
    std::ofstream(noteFile()) << why << ", step " << s_step << "\n";
    RosePan_ConfigCaptureAndSave();
}

void sets()
{
    const int most = std::max(1, RosePan_RendererGetMsaaMaxSamples());
    RosePan_RendererSetAnisotropy(s_step <= 2 ? SHARP : 1);
    if (s_step <= 2)
        RosePan_RendererSetMsaaSamples(std::min(most, 4 >> s_step));
    else if (s_step == 3)
        RosePan_RendererSetRenderResolution(ROSEPAN_RENDER_RES_NATIVE_PS2, 2.0f);
    else
    {
        RosePan_RendererSetExtraPresents(0);
        RosePan_RendererSetPresentInterpolation(0);
        RosePan_RendererSetGeometryInterpolation(0);
    }
    remembers();
    s_time = 0.0, s_pictures = s_late = 0;
}
} // namespace

void takes(double gap, bool counts)
{
    if (s_is != MEASURES || !counts || s_down || s_ends)
        return;
    static const char *const s_test = std::getenv("ROR15_GAP");
    if (s_test != nullptr)
        gap = std::atof(s_test);
    if (gap > 400.0)                            /* the window was moved, or the PC slept */
        return;
    s_time += gap;
    s_pictures++;
    s_late += gap > beat() * 1.4;
    if (s_time < (s_test != nullptr ? 500.0 : STRETCH))
        return;
    if (s_late * 10 > s_pictures)
        s_down = true, s_good = 0;
    else if (++s_good >= 2)
        s_ends = true;
    s_time = 0.0, s_pictures = s_late = 0;
}

void step()
{
    if (s_is == SETTLED)
        return;
    if (s_is == ASKS)
    {
        std::error_code ec;
        const bool      wanted = home::player() || std::getenv("ROR15_GAP") != nullptr;
        s_is = wanted && !std::filesystem::exists(noteFile(), ec) ? FIRST : SETTLED;
        return;
    }
    if (s_is == FIRST)
    {
        if (home::player())
            RosePan_RendererSetWindowMode(ROSEPAN_WINDOW_MODE_BORDERLESS);
        sets();
        s_is = MEASURES;
        return;
    }
    if (somebodyChose())
        settles("chosen by hand");
    else if (s_ends)
        settles("good");
    else if (s_down)
    {
        s_down = false;
        if (s_step < LAST)
            s_step++, sets();
        if (s_step == LAST)
            settles("the lightest");
    }
}

void facts(std::map<std::string, std::string> *f)
{
    static const char *const s_words[] = { "asks", "first", "measures", "settled" };
    (*f)["picture"] = s_words[s_is];
    (*f)["picture.step"] = std::to_string(s_step);
}
} // namespace ror15::goodpicture
