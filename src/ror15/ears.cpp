/* Sounds with a place that go along with the picture (ears.h). */
#include "ror15/ears.h"

#include "ror15/cuts.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "game/gamsnd.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"
#include "snd/sndman.h"
#include "utl/utlgame.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>

namespace ror15::ears
{
namespace
{
struct Voice
{
    int         which = 0, track = -1, steps = 0;
    unsigned    se = 0;                                         /* 0: cut out of another pack */
    float       at[3] = {};
    How         how;
    int         left = 0, right = 0;
    std::string name;
};
constexpr float    KEEP = (float)SND_KEEP;                      /* its pitch stays as it is */
std::vector<Voice> s_voices;
int                s_last;
Voice              s_newest;                                    /* for tests */
std::string        s_outOf = "none", s_strange;                 /* the last sound the game itself has played, and its pack; those that came out of a pack they don't belong to */

float strength(float decibels) { return std::pow(10.0f, decibels / 20.0f); }

/* Both ears, 0 to 127. Which way it lies is reckoned from her and by the picture: what is to the left of her in the picture is heard on the left. */
void reckons(Voice &v)
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she == nullptr)
        return;
    const float dx = v.at[0] - she->m_trans[0], dz = v.at[2] - she->m_trans[2], far = std::hypot(dx, dz, v.at[1] - (she->m_trans[1] - 145.0f));
    float       way = 0.0f;
    viewRotY(&way);
    const float off = std::atan2(dx, dz) - way, flat = std::hypot(dx, dz), share = std::clamp(flat / 60.0f, 0.0f, 1.0f);           /* right above her it has no side */
    const float side = std::sin(off) * share, front = flat > 1.0f ? std::cos(off) : 1.0f;                                           /* greater is further to the right */
    const float near = std::clamp((v.how.far - far) / std::max(v.how.far - v.how.near, 1.0f), 0.0f, 1.0f);
    const float loud = v.how.loud * near * near * strength(-v.how.behind * std::max(-front, 0.0f) * share);
    v.left = (int)std::lround(std::clamp(loud * strength(-v.how.sides * std::max(side, 0.0f)), 0.0f, 127.0f));
    v.right = (int)std::lround(std::clamp(loud * strength(-v.how.sides * std::max(-side, 0.0f)), 0.0f, 127.0f));
}

bool lives(const Voice &v)
{
    return v.se != 0 ? g_gamMan.m_sndMan.getStatSEtrack(v.se, v.track) : v.track >= 0 && g_sndMan.getSeState(v.track) != -1;
}
} // namespace

/* A sound is a number in a pack, and a bank holds one pack at a time. With another pack in it the same number is another sound: Meg's laugh for Olivia's sobs. The game of 2006 doesn't look. */
void outOf(const char *name, int pack, int bank, int there)
{
    char words[64];
    std::snprintf(words, sizeof(words), "%.28s of %02d%02d", name, bank, there);
    s_outOf = words;
    if (pack == there)
        return;
    std::fprintf(stderr, "ror15pack %s, and it belongs to %02d%02d\n", words, bank, pack);
    if (s_strange.find(name) == std::string::npos)
        s_strange += (s_strange.empty() ? "" : ", ") + std::string(name);
}

bool loaded(int id)
{
    GamSndMan   &all = g_gamMan.m_sndMan;
    GamSndEntry *entry = nullptr;
    return all.isSndBankLoaded(id) != 0 && all.findSnd(id, &entry, 1) != 0 && all.m_bankId[entry->m_bank] == (id >> 16 & 0xff);
}

int called(const std::string &name)
{
    if (name.compare(0, 3, "SE_") == 0)
        for (int i = 0; i < 200; i++)
            if (const char *is = utlGetSoundName(i); is != nullptr && name == is)
                return (int)utlGetSoundSE((u_int)i);
    return g_gamMan.m_sndMan.getSeID(name.c_str());
}

int plays(const std::string &names, const float *at, const How &how)
{
    GamSndMan &all = g_gamMan.m_sndMan;
    if ((g_gamMan.m_flags2 & 1) != 0 || g_magSystem.m_scene.m_pc.m_actor == nullptr)
        return -1;
    Voice v;
    v.how = how;
    std::copy_n(at, 3, v.at);
    reckons(v);
    std::istringstream in(names);
    bool               known = false;
    while (v.track < 0 && std::getline(in, v.name, '|'))
    {
        const int    id = called(v.name);
        GamSndEntry *entry = nullptr;
        if (id == 0 || all.findSnd(id, &entry, 1) == 0)
            continue;
        known = true;
        if (loaded(id))
        {
            v.se = (unsigned)id;
            v.track = all.playSE(v.se, v.left, v.right, how.pitch, 0, 0, 0);
        }
        else
        {
            v.se = 0;
            v.track = cuts::plays(std::string(entry->m_name, strnlen(entry->m_name, sizeof(entry->m_name))).c_str(), v.left, v.right, how.pitch);
        }
    }
    if (!known)
        std::fprintf(stderr, "ror15pack nothing is called %s: it stays silent\n", names.c_str());
    if (v.track < 0)
        return -1;
    v.which = ++s_last;
    s_voices.push_back(v);
    s_newest = v;
    return v.which;
}

void goes(int which, const float *at)
{
    for (Voice &v : s_voices)
        if (v.which == which)
            std::copy_n(at, 3, v.at);
}

bool sounds(int which)
{
    return std::any_of(s_voices.begin(), s_voices.end(), [&](const Voice &v) { return v.which == which; });
}

bool any() { return !s_voices.empty(); }

void step()
{
    std::erase_if(s_voices, [](const Voice &v) { return (v.steps > 1 && !lives(v)) || v.steps > 60 * 30; });
    for (Voice &v : s_voices)
    {
        v.steps++;
        reckons(v);
        if (v.se != 0)
            g_gamMan.m_sndMan.setVolSEtrack(v.se, v.track, v.left, v.right);
        else
            g_sndMan.setSe(v.track, v.left, v.right, KEEP, 0);
        if (v.which == s_newest.which)
            s_newest = v;
    }
}

void ends(int which)
{
    for (const Voice &v : s_voices)
        if (v.which == which && lives(v))
            g_sndMan.stopSe(v.track);
    std::erase_if(s_voices, [&](const Voice &v) { return v.which == which; });
}

void quiet()
{
    for (const Voice &v : s_voices)
        if (lives(v))
            g_sndMan.setSe(v.track, 0, 0, KEEP, 0);
    s_voices.clear();
}

void facts(std::map<std::string, std::string> *f)
{
    (*f)["ears.sounds"] = std::to_string(s_voices.size());
    std::string all;
    for (const Voice &v : s_voices)
        all += (all.empty() ? "" : ", ") + v.name + " " + std::to_string(v.which) + (v.se == 0 ? " track " + std::to_string(v.track) + " state " + std::to_string(g_sndMan.getSeState(v.track)) : "") + " step " + std::to_string(v.steps);
    (*f)["ears.all"] = all.empty() ? "none" : all;
    (*f)["ears.name"] = s_newest.which != 0 ? s_newest.name : "none";
    (*f)["ears.outof"] = s_outOf;
    (*f)["ears.strange"] = s_strange.empty() ? "none" : s_strange;
    (*f)["ears.left"] = std::to_string(s_newest.left);
    (*f)["ears.right"] = std::to_string(s_newest.right);
    /* how loud a placed sound of the game itself is in each ear, 300 cm to the right of the picture: the right one has to be the louder one */
    if (const DogActor *she = g_magSystem.m_scene.m_pc.m_actor)
    {
        float way = 0.0f;
        viewRotY(&way);
        const float at[4] = { she->m_trans[0] + std::sin(way + 1.5707963f) * 300.0f, she->m_trans[1] - 145.0f, she->m_trans[2] + std::cos(way + 1.5707963f) * 300.0f, 1.0f };
        GamSndEntry one = {};
        one.m_near = 100, one.m_far = 2000, one.m_nearVol = 127, one.m_farVol = 10;
        int left = 0, right = 0;
        gamSnd3dVolume(1, at, &one, &left, &right, 1.0f);
        (*f)["ears.game"] = std::to_string(left) + " " + std::to_string(right);
        (*f)["ears.game.right"] = std::to_string(right - left);
    }
    (*f)["ears.count"] = std::to_string(s_last);
}
} // namespace ror15::ears
