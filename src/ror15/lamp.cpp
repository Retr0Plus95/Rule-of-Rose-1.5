/* The lamp in the Sick Bay (lamp.h).
 *
 * Its light. The colour of every corner of that room is what fell on it when the room was made: a little from everywhere, the moon through the windows, and this lamp. Each of the three has one colour,
 * so for each corner one can reckon how much of each it has got (tools/corners.py; over 4300 corners round the lamp what is left over is under 0.03 for 97 of 100). The lamp's share is taken out,
 * and what is left is the corner as it would have been made without it. Only where a colour stood at its upper end (the top of the desk) the moon's share is taken from the corners beside it.
 * What only glows, a disc of light on the desk and a cone in the air, goes altogether. People and loose things have a lamp of the game in the same place for them: that one goes down with it. */
#include "ror15/lamp.h"

#include "ror15/about.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/hide.h"
#include "ror15/lost.h"
#include "ror15/ror15.h"
#include "ror15/soothes.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "i3d/i3rroot.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace ror15::lamp
{
namespace
{
constexpr int   SOON = 11, BACK = 17;                           /* steps after the press: her hand is there, and it goes back */
constexpr float PACE = 1.0f / 34.0f;                            /* of that move, seconds in a step: a little quicker than she looks through a shelf */
constexpr float GOES[] = { 0.45f, 0.80f, 0.93f, 1.0f };         /* the light that is gone, step for step: the wire glows for a moment. And when it is lit again */
constexpr float COMES[] = { 0.55f, 0.85f, 0.25f, 0.0f };

struct All
{
    float at[3] = { -871.0f, -122.0f, 553.0f }, reach = 140.0f, from[2] = { -755.0f, 520.0f }, sight = 0.55f;
} s_all;
bool     s_was, s_known;                                        /* as it was in the last step */
float    s_gone;
int      s_changes = 99, s_steps = -1, s_last = -1, s_times;    /* steps since it was put out or lit; since her press; the last step of the game */
unsigned s_down;
long     s_corners;                                             /* for tests: so many corners were made darker since the last question */

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }

bool can()
{
    const MagScene &scene = g_magSystem.m_scene;
    if (!on() || g_gamMan.m_chapter != 1 || g_gamMan.getWrdNo() != ROOM || her() == nullptr || (g_gamMan.m_flags2 & 3) != 0 || (int)scene.m_menu_id != -1 || (g_gamMan.m_flags & 0x10000) != 0 || sceneRuns() ||
        scene.m_pc.m_state < 1 || scene.m_pc.m_state > 3 || lost::hand() >= 0 || lost::busy())
        return false;
    const float dx = s_all.at[0] - her()->m_trans[0], dz = s_all.at[2] - her()->m_trans[2];
    float       yaw = her()->getRotY();
    if (float eyes; feel().view == VIEW_EYES && viewNow(&eyes))
        yaw = eyes;
    return std::hypot(dx, dz) < s_all.reach && std::fabs(std::remainder(std::atan2(dx, dz) - yaw, 6.2831853f)) < 1.4f;       /* everywhere where 2006 would say that the light is on */
}

bool read() { return soothes::flag(soothes::LAMP_READ); }

/* The lamp of the game beside it, for people and loose things: the only warm one of that room. */
DogPointLight *hers()
{
    DogLightPool &pool = g_magSystem.m_scene.m_light_pool;
    if (g_gamMan.getWrdNo() != ROOM || g_gamMan.m_chapter != 1 || pool.m_light[DOG_LIGHT_POINT] == nullptr)
        return nullptr;
    for (int i = 0; i < 16; i++)
        if ((pool.m_used[DOG_LIGHT_POINT] >> i & 1u) != 0)
            if (DogPointLight *l = pool.getPointLight(i); l->m_color[0] > l->m_color[2] && std::hypot(l->m_pos[0] - s_all.at[0], l->m_pos[1] - s_all.at[1], l->m_pos[2] - s_all.at[2]) < 60.0f)
                return l;
    return nullptr;
}
} // namespace

bool         on() { return feel().lamp_out != 0.0f && hide::on(); }
bool         out() { return on() && g_gamMan.m_chapter == 1 && soothes::flag(soothes::LAMP_OUT); }
const float *at() { return s_all.at; }
const float *from() { return s_all.from; }
float        sight(int room) { return room == ROOM && out() ? s_all.sight : 1.0f; }

void puts(bool dark, const char *who)
{
    if (dark == soothes::flag(soothes::LAMP_OUT))
        return;
    soothes::flag(soothes::LAMP_OUT, dark);
    s_was = dark, s_changes = 0, s_times++;
    std::fprintf(stderr, "ror15hide %d %s %s the lamp\n", gameStep(), who, dark ? "puts out" : "lights");
    if (g_gamMan.getWrdNo() != ROOM || her() == nullptr)
        return;
    ears::How how;
    how.loud = 88.0f, how.pitch = dark ? 0.92f : 1.12f;
    const float here[3] = { s_all.at[0], her()->m_trans[1] + s_all.at[1], s_all.at[2] };
    ears::plays("elevator_switch|SE_DIAL_OPEN", here, how);
}

const char *reads(const char *text)
{
    if (g_gamMan.m_chapter != 1 || g_gamMan.getWrdNo() != ROOM || text == nullptr || std::strncmp(text, "#R", 2) != 0)
        return nullptr;
    if (std::strncmp(text + 2, "\x96\xbe\x82\xa9\x82\xe8", 6) == 0)
    {
        soothes::flag(soothes::LAMP_READ, true);
        return "#RThe light is on.#K003##";
    }
    if (std::strncmp(text + 2, "\x81\x64\x81\x64", 4) == 0 || std::strncmp(text + 2, "\x81\x63\x81\x63", 4) == 0)
        return "#RIt shines on a document, but#nthe letters are too faded#nto read.#K003##";
    return nullptr;
}

void clears() { s_all = {}; }

bool reads(const std::string &kind, std::istringstream &in)
{
    if (kind == "lamp")                                         /* X Z HIGH, and from how near */
    {
        float high = 0.0f;
        if (!(in >> s_all.at[0] >> s_all.at[2] >> high >> s_all.reach))
            return false;
        s_all.at[1] = -high;
        return true;
    }
    return kind == "lamp_lights" ? (bool)(in >> s_all.from[0] >> s_all.from[1]) : kind == "lamp_dark" && in >> s_all.sight;
}

void step(bool there)
{
    const int now = gameStep(), by = s_last < 0 ? 0 : std::max(now - s_last, 0);
    s_last = now;
    if (!there)
    {
        s_steps = -1, s_known = false;
        if (!on() || g_gamMan.m_chapter != 1)                   /* else only a door: behind it the lamp is as it was */
            s_gone = 0.0f;
        return;
    }
    if (const bool dark = out(); !s_known || dark != s_was)      /* a save, a jump, the switch: it is so at once */
        s_was = dark, s_known = true, s_changes = 99;
    if (s_steps >= 0 && by > 0)
    {
        const int before = s_steps;
        s_steps += by;
        if (before < SOON && s_steps >= SOON)
            puts(!soothes::flag(soothes::LAMP_OUT), "she");
        if (s_steps >= BACK)
        {
            s_steps = -1;
            if (DogActor *she = her(); she != nullptr)
                if (const int in = she->findMotionByName("pc_check_mi_in"), back = she->findMotionByName("pc_check_mi_out"); back >= 0 && she->getMotionNo() == in)
                    she->changeMotion(PACE, back, 0, she->findMotionByName("pc_wait"), 6);
        }
    }
    const int   many = (int)std::size(GOES);
    const float end = s_was ? 1.0f : 0.0f;
    s_gone = s_changes >= many ? end : s_was ? GOES[s_changes] : COMES[s_changes];
    s_changes = std::min(s_changes + by, 99);
}

bool sees(float *there)
{
    if (!can())
        return false;
    there[0] = s_all.at[0], there[1] = her()->m_trans[1] + s_all.at[1], there[2] = s_all.at[2];
    return true;
}

/* As long as she hasn't read what lies under it, a press is the game's own: "The light is on." */
bool pad(unsigned char *six)
{
    constexpr unsigned CROSS = 0x40, R1 = 0x08;                 /* a button that is down is a bit that is 0; with R1 it is a blow */
    static bool        s_ours;                                  /* the same press isn't for the game as well */
    const unsigned     now = ~(unsigned)six[1] & CROSS, fresh = now & ~s_down;
    s_down = now;
    if (now == 0)
        s_ours = false;
    if (fresh != 0 && (~(unsigned)six[1] & R1) == 0 && s_steps < 0 && can() && (read() || out()))
    {
        s_ours = true, s_steps = 0;
        if (DogActor *she = her(); she->findMotionByName("pc_check_mi_in") >= 0)
            she->changeMotion(PACE, she->findMotionByName("pc_check_mi_in"), 0, she->findMotionByName("pc_wait"), 4);
    }
    if (s_ours)
        six[1] |= CROSS;
    return s_ours;
}

bool order(std::istringstream &in, std::string *more)
{
    std::string word;
    in >> word;
    if (word == "out" || word == "lit")
        soothes::flag(soothes::LAMP_OUT, word == "out"), s_times = 0;
    else if (word == "read" || word == "unread")
        soothes::flag(soothes::LAMP_READ, word == "read");
    else
        return *more = "hide lamp out | lit | read | unread", false;
    return true;
}

void facts(std::map<std::string, std::string> *f)
{
    char text[16];
    std::snprintf(text, sizeof(text), "%.2f", (double)(1.0f - s_gone));
    (*f)["lamp"] = !on() || g_gamMan.m_chapter != 1 ? "no" : out() ? "out" : "burns";
    (*f)["lamp.light"] = text;                                  /* 1: all of it */
    (*f)["lamp.near"] = can() ? "yes" : "no";
    (*f)["lamp.read"] = read() ? "yes" : "no";
    (*f)["lamp.times"] = std::to_string(s_times);
    (*f)["lamp.corners"] = std::to_string(s_corners);
    s_corners = 0;
    const DogPointLight *shines = hers();
    std::snprintf(text, sizeof(text), "%.1f", shines != nullptr ? (double)(shines->m_color[0] * (1.0f - s_gone)) : 0.0);
    (*f)["lamp.on.people"] = text;
}

/* ---- the picture ---- */
namespace
{
struct Painted { float all[3], lamp[3], moon[3]; };             /* what falls on everything; the lamp; the moon */
constexpr Painted ROOMS_ = { { 0.13f, 0.21f, 0.30f }, { 0.81f, 0.55f, 0.12f }, { 0.48f, 0.61f, 0.50f } };
constexpr Painted DESKS = { { 0.158f, 0.223f, 0.493f }, { 0.823f, 0.727f, 0.265f }, { 0.323f, 0.671f, 0.348f } };        /* its wood is painted bluer */
constexpr float   SHADY[] = { 0.30f, 0.475f, 0.645f };          /* the cabinet where the lamp doesn't reach it: its front */
constexpr float   WHOLE = 250.0f, NONE = 340.0f, FULL = 0.99f, BESIDE = 0.12f;     /* cm: up to there all of its share goes, from there on nothing; a colour at its end; the moon's share there */
constexpr float   DISC[4] = { -871.0f, -81.0f, 555.0f, 60.0f };          /* what glows: the light on the desk, and the cone above it */

const I3rRoot    *s_root;
std::vector<Kind> s_kinds;

/* The Sick Bay of chapter 1, or the cabinet in it, by their materials: in the evening and at the end of the game that room is another file. */
bool isIt(const I3rRoot *root)
{
    if (root == nullptr || root->m_item.getNumChild() < 4)
        return false;
    const I3rItem &all = root->m_item.getChildren()[0];
    const auto     named = [&](int i, const char *name) { return all.getChildren()[i].m_name != 0 && std::strcmp(all.getChildren()[i].getName(), name) == 0; };
    return (all.getNumChild() == 59 && named(14, "sortOff__medicalrecord") && named(21, "sortOff__rain1_01")) || (all.getNumChild() == 3 && named(0, "sortOff__fix_bin_bundle") && named(2, "sortOn__fix_shelf_door"));
}

Kind kindOf(const char *name)
{
    const auto has = [&](std::initializer_list<const char *> words) { return std::any_of(words.begin(), words.end(), [&](const char *w) { return std::strstr(name, w) != nullptr; }); };
    if (has({ "__fix_" }))
        return CABINET;
    if (has({ "hansya", "sashikomi" }))
        return GLOWS;
    if (has({ "wall", "window", "rain", "maku", "shadow", "Material", "clock", "poster", "o2sw" }))       /* no light of the lamp on them */
        return NOTHING;
    return has({ "desk" }) ? DESK : LIT;
}
} // namespace

float gone(const I3rRoot *root)
{
    if (s_gone <= 0.0f || g_gamMan.m_chapter != 1 || !isIt(root))
        return 0.0f;
    if (const I3rItem &all = root->m_item.getChildren()[0]; root != s_root || s_kinds.size() != all.getNumChild())
    {
        s_root = root;
        s_kinds.clear();
        for (u_int i = 0; i < all.getNumChild(); i++)
            s_kinds.push_back(all.getChildren()[i].m_name != 0 ? kindOf(all.getChildren()[i].getName()) : NOTHING);
    }
    return s_gone;
}

Kind kind(int material)
{
    return material >= 0 && material < (int)s_kinds.size() ? s_kinds[(std::size_t)material] : NOTHING;
}

void dims(Kind kind, const float at_[3], float c[3], float gone)
{
    if (kind == GLOWS)
    {
        if (std::hypot(at_[0] - DISC[0], at_[1] - DISC[1], at_[2] - DISC[2]) < DISC[3] && c[0] > c[2])        /* warm: the lamp's. The cold ones are the moon's */
        {
            for (int i = 0; i < 3; i++)
                c[i] *= 1.0f - gone;
            s_corners++;
        }
        return;
    }
    if (kind == CABINET)
    {
        for (int i = 0; i < 3; i++)
            c[i] += (std::min(c[i], SHADY[i]) - c[i]) * gone;
        return;
    }
    const float far = std::hypot(at_[0] - s_all.at[0], at_[1] - s_all.at[1], at_[2] - s_all.at[2]);
    if (far > NONE)
        return;
    const Painted &p = kind == DESK ? DESKS : ROOMS_;
    float          ll = 0.0f, mm = 0.0f, lm = 0.0f, dl = 0.0f, dm = 0.0f;
    for (int i = 0; i < 3; i++)
    {
        const float d = c[i] - p.all[i];
        ll += p.lamp[i] * p.lamp[i], mm += p.moon[i] * p.moon[i], lm += p.lamp[i] * p.moon[i], dl += d * p.lamp[i], dm += d * p.moon[i];
    }
    const float whole = ll * mm - lm * lm, moon = (dm * ll - dl * lm) / whole, lamp = moon < 0.0f ? dl / ll : (dl * mm - dm * lm) / whole;
    if (lamp <= 0.02f)
        return;
    const float part = gone * std::clamp((NONE - far) / (NONE - WHOLE), 0.0f, 1.0f);
    const bool  full = kind == DESK && c[0] > FULL && c[1] > FULL;
    for (int i = 0; i < 3; i++)
    {
        const float dark = full ? p.all[i] + p.moon[i] * BESIDE : std::max(c[i] - p.lamp[i] * lamp, 0.0f);
        c[i] += (dark - c[i]) * part;
    }
    s_corners++;
}

Light::Light()
{
    DogPointLight *l = s_gone > 0.0f ? hers() : nullptr;
    if (l == nullptr)
        return;
    m_at = l->m_color;
    std::copy_n(m_at, 3, m_was);
    for (int i = 0; i < 3; i++)
        m_at[i] *= 1.0f - s_gone;
}

Light::~Light()
{
    if (m_at != nullptr)
        std::copy_n(m_was, 3, m_at);
}
} // namespace ror15::lamp
