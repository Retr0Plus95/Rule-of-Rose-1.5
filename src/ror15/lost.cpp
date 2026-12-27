/* What the children lost (lost.h). */
#include "ror15/lost.h"

#include "ror15/controls.h"
#include "ror15/ears.h"
#include "ror15/kept.h"
#include "ror15/about.h"
#include "ror15/feel.h"
#include "ror15/fights.h"
#include "ror15/papers.h"
#include "ror15/ror15.h"
#include "ror15/soothes.h"
#include "ror15/ui/slate.h"
#include "ror15/yard.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/magsystem.h"
#include "sequence/sequence.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace ror15::lost
{
const char *const NAMES[THINGS] = { "button", "shell", "tooth", "moth", "ribbon" };

namespace
{
constexpr float SECOND = 30.0f, GRID = 10.0f;                   /* a place is kept in steps of 10 cm */
constexpr int   FIRST = 6720, WORDS[4] = { 1, 3, 4, 5 }, EACH = 25;      /* our words of the save (yard.cpp) that these fill: 6 bits for the room, 1 for the floor above, 9 and 9 for the place */
constexpr int   ROOMS = 163;                                    /* room 164 is 1 and so on; and these are no rooms: */
enum { DRAWER = 0, GIRL = 59, DONE = 60, KENNEL = 61, HIS = 62, HER = 63 };

struct Kind                                                     /* a line of the file */
{
    std::string picture, sounds;                                /* on the floor: own/yard-NAME */
    float       heard = 0.0f;                                   /* so far off it is heard when it lands, cm; 0: it makes no sound */
    bool        wanted = false;                                 /* at the kennel, and there is its place: X Z TURN */
    float       place[3] = {};
};
struct
{
    std::array<Kind, THINGS> kinds;
    int   room = 0;                                             /* the kennel */
    std::string moves;                                          /* what is heard out of it when it gets something */
    float at[2] = {}, near = 120.0f, nearest = 60.0f, furthest = 600.0f, seconds = 1.0f;      /* a throw: as far as that at the least, and at the most after so long */
} s_all;
const auto s_none = s_all;

struct Flight
{
    int   which = -1, step = 0, steps = 1;
    float from[3] = {}, to[3] = {};
    bool  soft = false;                                         /* only laid down */
    bool  under = false;                                        /* it goes below a door, and then it lies behind it */
} s_flight;
unsigned s_state;
int      s_hand = -1, s_busy, s_thrown, s_landed;               /* s_busy: steps in which her arm does it */
float    s_charge = -1.0f;                                      /* seconds the button has been down */
double   s_since;

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }

/* ---- the save ---- */
unsigned bits(int from, int many)
{
    unsigned value = 0;
    for (int i = 0; i < many; i++)
        value |= (g_sequence.m_bits[(FIRST >> 5) + WORDS[(from + i) / 32]] >> ((from + i) % 32) & 1u) << i;
    return value;
}

void bits(int from, int many, unsigned value)
{
    for (int i = 0; i < many; i++)
    {
        unsigned &word = g_sequence.m_bits[(FIRST >> 5) + WORDS[(from + i) / 32]];
        word = (word & ~(1u << ((from + i) % 32))) | (value >> i & 1u) << ((from + i) % 32);
    }
}

int  where(int which) { return (int)bits(which * EACH, 6); }

void goes(int which, int place, const float *at = nullptr)
{
    bits(which * EACH, 6, (unsigned)place);
    bits(which * EACH + 6, 1, at != nullptr && at[1] < -200.0f ? 1u : 0u);
    bits(which * EACH + 7, 9, at != nullptr ? (unsigned)std::clamp((int)std::lround(at[0] / GRID) + 256, 0, 511) : 0u);
    bits(which * EACH + 16, 9, at != nullptr ? (unsigned)std::clamp((int)std::lround(at[2] / GRID) + 256, 0, 511) : 0u);
    s_state++;
    std::fprintf(stderr, "ror15lost %d %s: %s\n", gameStep(), NAMES[which], place == DRAWER ? "in its drawer" : place == KENNEL ? "at the kennel" : place == GIRL ? "the girl has it" : place == HIS ? "in his pocket" : place == HER ? "hers" : place == DONE ? "given" : "on the floor");
}

/* The floor she could stand on, under that point; false: there is none. */
bool floorAt(float x, float z, float near, float *y)
{
    const float    from[4] = { x, near - 60.0f, z, 1.0f }, down[4] = { 0.0f, 140.0f, 0.0f, 1.0f };
    MagSceneRayHit hit = {};
    hit.m_50 = -1;
    const float t = g_magSystem.m_scene.castRay(&hit, from, down, -1);
    if (t < 0.0f || t > 1.0f)
        return false;
    *y = from[1] + down[1] * t;
    return true;
}

bool atKennel(int which, int room, float x, float z)
{
    return s_all.kinds[(std::size_t)which].wanted && room == s_all.room && std::hypot(x - s_all.at[0], z - s_all.at[1]) < s_all.near;
}

/* It leaves her hand: straight on as far as the floor goes and nothing stands in the way, so she can always walk to where it lies. */
void throws(float far)
{
    DogActor *she = her();
    if (she == nullptr || s_hand < 0)
        return;
    float yaw = she->getRotY();
    if (float eyes; feel().view == VIEW_EYES && viewNow(&eyes))
        yaw = eyes;
    const float *from = she->m_trans, dx = std::sin(yaw), dz = std::cos(yaw);
    float        to[4] = { from[0], from[1], from[2], 1.0f };
    std::vector<std::array<float, 3>> went = { { from[0], from[1], from[2] } };
    bool         stops = false;
    for (float way = 15.0f; way <= far; way += 15.0f)
    {
        float next[4] = { from[0] + dx * way, to[1], from[2] + dz * way, 1.0f }, y;
        if (!floorAt(next[0], next[2], to[1], &y) || std::fabs(y - to[1]) > 40.0f || wallBetween(from, next) || std::fabs(next[0]) > 2500.0f || std::fabs(next[2]) > 2500.0f)
        {
            stops = true;
            break;
        }
        next[1] = y;
        std::copy_n(next, 4, to);
        went.push_back({ next[0], next[1], next[2] });
    }
    if (stops)                                                  /* her shoulders are wider than a button: it bounces back a little from the wall, to where she gets at it */
        std::copy_n(went[went.size() > 4 ? went.size() - 4 : 0].data(), 3, to);
    const bool  under = kept::slips(from, yaw, far, to);         /* through the gap below the door of the Sickroom, and then it lies in the hallway */
    const float dist = std::hypot(to[0] - from[0], to[2] - from[2]);
    s_flight.which = s_hand;
    s_flight.step = -6;                                         /* her arm first */
    s_flight.steps = std::max(8, (int)(dist / 26.0f));
    s_flight.soft = far <= s_all.nearest;
    s_flight.from[0] = from[0] + dx * 25.0f, s_flight.from[1] = from[1] - (s_flight.soft ? 60.0f : 135.0f), s_flight.from[2] = from[2] + dz * 25.0f;
    for (int i = 0; i < 3; i += 2)                              /* where the save will have it, so that it doesn't jump afterwards */
        to[i] = std::round(to[i] / GRID) * GRID;
    std::copy_n(to, 3, s_flight.to);
    s_flight.under = under;
    const int room = g_gamMan.getWrdNo();
    if (atKennel(s_hand, room, to[0], to[2]))
        goes(s_hand, KENNEL);
    else
        goes(s_hand, std::clamp(room - ROOMS, 1, DONE - 1), to);      /* at once, so that a save in the middle of it has it too */
    if (const int no = she->findMotionByName(s_flight.soft ? "pc_item_in" : "pc_com_go"); no >= 0)
        she->changeMotion(1.0f / 60.0f, no, 0, she->findMotionByName("pc_wait"), 4);
    s_busy = s_flight.soft ? 24 : 18;
    s_thrown++;
    s_hand = -1;
    s_charge = -1.0f;
}
} // namespace

void clears() { s_all = s_none; }

bool reads(const std::string &kind, std::istringstream &in)
{
    if (kind == "kennel")
    {
        in >> s_all.room >> s_all.at[0] >> s_all.at[1] >> s_all.near;
        for (std::string what; in && in >> what;)               /* what it wants, and where each lies then */
            if (what == "sounds")
                in >> s_all.moves;
            else if (const auto which = std::find(std::begin(NAMES), std::end(NAMES), what); which != std::end(NAMES))
            {
                Kind &k = s_all.kinds[(std::size_t)(which - std::begin(NAMES))];
                k.wanted = (bool)(in >> k.place[0] >> k.place[1] >> k.place[2]);
            }
            else
                return false;
        return in.eof() || (bool)in;
    }
    if (kind == "throw")
        return (bool)(in >> s_all.nearest >> s_all.furthest >> s_all.seconds);
    if (kind != "lost")
        return false;
    std::string name, word;
    in >> name;
    const auto which = std::find(std::begin(NAMES), std::end(NAMES), name);
    if (which == std::end(NAMES))
        return false;
    Kind &k = s_all.kinds[(std::size_t)(which - std::begin(NAMES))];
    while (in >> word)
        if (!(word == "shows" ? (bool)(in >> k.picture) : word == "sounds" ? (bool)(in >> k.sounds) : word == "heard" && (bool)(in >> k.heard)))
            return false;
    return !k.picture.empty();
}

int word(const std::string &name)
{
    for (int i = 0; i < THINGS; i++)
        if (const std::size_t many = std::string(NAMES[i]).size(); name.compare(0, many, NAMES[i]) == 0)
            return name.size() == many ? HERS - i : name.substr(many) == "-out" ? OUT - i : name.substr(many) == "-given" ? GIVEN - i : 0;
    return 0;
}

bool holds(int word)
{
    if (word <= GIVEN)
        return where(GIVEN - word) == KENNEL || where(GIVEN - word) == DONE;
    return word <= OUT ? where(OUT - word) != DRAWER : where(HERS - word) == HER;
}

void takes(int which)
{
    goes(which, HER);
}

std::vector<Lies> lying(int room)
{
    std::vector<Lies> all;
    for (int i = 0; i < THINGS; i++)
    {
        const int place = where(i);
        if (const Kind &k = s_all.kinds[(std::size_t)i]; place == KENNEL && room == s_all.room && k.wanted)
            all.push_back({ i, { k.place[0], 0.0f, k.place[1] } });
        else if (place == KENNEL && room == s_all.room)         /* a save from when it wanted all five: side by side before its door */
            all.push_back({ i, { s_all.at[0] + 22.0f + 15.0f * (float)i, 0.0f, s_all.at[1] + 66.0f + 7.0f * (float)(i % 2) } });
        else if (place > DRAWER && place < DONE && place + ROOMS == room)
            all.push_back({ i, { ((float)bits(i * EACH + 7, 9) - 256.0f) * GRID, bits(i * EACH + 6, 1) != 0 ? -400.0f : 0.0f, ((float)bits(i * EACH + 16, 9) - 256.0f) * GRID } });
    }
    for (Lies &l : all)
        if (float y; g_gamMan.getWrdNo() == room && her() != nullptr && floorAt(l.at[0], l.at[2], l.at[1] < -200.0f ? her()->m_trans[1] : l.at[1], &y))
            l.at[1] = y;
    return all;
}

std::vector<furnish::Thing> things(int room)
{
    std::vector<furnish::Thing> all;
    for (const Lies &l : lying(room))
    {
        furnish::Thing t;
        t.id = FIRST_THING + l.which;
        t.what = s_all.kinds[(std::size_t)l.which].picture;
        t.at[0] = l.at[0], t.at[1] = l.at[1] - 1.2f, t.at[2] = l.at[2];
        t.turn[0] = where(l.which) == KENNEL ? s_all.kinds[(std::size_t)l.which].place[2] : (float)((int)(l.at[0] * 7.0f + l.at[2] * 3.0f) % 360);
        t.size = 1.25f, t.light = 1.35f;                        /* small things on a dark floor: found again */
        t.free = true, t.blocks = furnish::PASSES;
        all.push_back(t);
    }
    return all;
}

void moves(int id, float *m)
{
    if (s_flight.which < 0 || id != FIRST_THING + s_flight.which)
        return;
    if (s_flight.step < 0)                                      /* still in her hand */
    {
        m[13] += 4000.0f;
        return;
    }
    const float t = std::min(1.0f, (float)s_flight.step / (float)s_flight.steps), back = 1.0f - t, far = std::hypot(s_flight.to[0] - s_flight.from[0], s_flight.to[2] - s_flight.from[2]);
    for (int i = 0; i < 3; i++)
        m[12 + i] += (s_flight.from[i] - s_flight.to[i]) * (i == 1 ? 1.0f - t * t : back);
    m[13] -= s_flight.soft ? 0.0f : std::sin(t * 3.14159f) * far * 0.10f;
    if (s_flight.step > s_flight.steps && !s_flight.soft)       /* two small hops when it is down */
    {
        const float h = (float)(s_flight.step - s_flight.steps);
        m[13] -= h < 7.0f ? std::sin(h / 7.0f * 3.14159f) * 9.0f : std::sin(std::min(1.0f, (h - 7.0f) / 5.0f) * 3.14159f) * 3.0f;
    }
}

unsigned state() { return s_state; }

void inHand(int which)
{
    s_hand = which >= 0 && where(which) == HER ? which : -1;
    s_charge = -1.0f;
    s_since = slate::now();
}

int hand() { return s_hand; }

void step(bool free)
{
    if (s_busy > 0)
        s_busy--;
    if (s_flight.which >= 0)
    {
        const Kind &k = s_all.kinds[(std::size_t)s_flight.which];
        if (++s_flight.step == s_flight.steps)
        {
            s_landed++;
            if (s_flight.which == RIBBON && soothes::lands(s_flight.to))
                s_flight.which = -1;
            if (s_flight.which < 0)
                return;
            if (s_flight.under)
            {
                const float *at = kept::landsAt(), there[3] = { at[0], s_flight.to[1], at[1] };
                goes(s_flight.which, 194 - ROOMS, there);
            }
            if (k.heard > 0.0f)
            {
                const float reach = k.heard * (s_flight.soft ? 0.12f : 1.0f);
                ears::How   how;
                how.loud = s_flight.soft ? 45.0f : 105.0f, how.near = 200.0f, how.far = 1800.0f;
                ears::plays(k.sounds, s_flight.to, how);
                makeNoise(s_flight.to, reach);
            }
            if (where(s_flight.which) == KENNEL && !s_all.moves.empty())      /* something in there has noticed */
            {
                const float in[3] = { s_all.at[0], s_flight.to[1] - 25.0f, s_all.at[1] };
                ears::How   how;
                how.loud = 52.0f, how.near = 120.0f, how.far = 900.0f;
                ears::plays(s_all.moves, in, how);
            }
        }
        if (s_flight.step > s_flight.steps + 12)
            s_flight.which = -1;
    }
    if (s_hand < 0)
        return;
    if (!free && s_busy == 0)                                   /* a scene, a door, her bag: it is in her pocket again */
        s_hand = -1;
    else if (s_charge >= 0.0f)
        s_charge += 1.0f / SECOND;
}

bool pad(unsigned pressed, unsigned held)
{
    if (s_busy > 0)
        return true;
    if (s_hand < 0)
        return false;
    if ((pressed & papers::CIRCLE) != 0)
    {
        inHand(-1);
        slate::sound(slate::BACK);
        return true;
    }
    if ((pressed & papers::CROSS) != 0)
        s_charge = 0.0f;
    else if (s_charge >= 0.0f && (held & papers::CROSS) == 0)
        throws(s_charge < 0.2f ? s_all.nearest : s_all.nearest + (s_all.furthest - s_all.nearest) * std::min(1.0f, s_charge / s_all.seconds));
    return ((pressed | held) & (papers::CROSS | papers::CIRCLE)) != 0;
}

bool pockets(int room, const float *me, float reach)
{
    for (const Lies &l : lying(room))
        if (where(l.which) != KENNEL && s_flight.which != l.which && std::hypot(l.at[0] - me[0], l.at[2] - me[2]) < reach)
        {
            goes(l.which, HIS);
            return true;
        }
    return false;
}

bool busy() { return s_busy > 0; }
void toGirl(bool so) { goes(RIBBON, so ? GIRL : HER); }
bool withGirl() { return where(RIBBON) == GIRL; }
std::string picture(int which) { return s_all.kinds[(std::size_t)which].picture; }

bool allGiven()
{
    int many = 0;
    for (int i = 0; i < THINGS; i++)
        if (s_all.kinds[(std::size_t)i].wanted)
        {
            if (where(i) != KENNEL)
                return false;
            many++;
        }
    return many > 0;
}

void sewn()
{
    for (int i = 0; i < THINGS; i++)
        if (!s_all.kinds[(std::size_t)i].wanted && where(i) != DONE && where(i) != DRAWER)          /* what the kennel doesn't want */
            goes(i, DONE);
}

void accepted()
{
    for (int i = 0; i < THINGS; i++)
        if (s_all.kinds[(std::size_t)i].wanted)
            goes(i, DONE);
}

void homewards(bool all)
{
    for (int i = 0; i < THINGS; i++)
        if (const int place = where(i), room = place + ROOMS; place != DRAWER && place != DONE && place != HER)
        {
            if (place == GIRL)
            {
                goes(i, HER);
                continue;
            }
            const bool keeps = !s_all.kinds[(std::size_t)i].wanted, up = place < DONE && room >= 190 && room <= 207;
            if (place == HIS || (up && room != g_gamMan.getWrdNo()))
                goes(i, keeps ? HER : KENNEL);
            else if (all && keeps && (place == KENNEL || room != g_gamMan.getWrdNo()))      /* the rabbit is mended with it later on, and there is no way back to where it lies */
                goes(i, HER);
        }
}

int his()
{
    int many = 0;
    for (int i = 0; i < THINGS; i++)
        many += where(i) == HIS;
    return many;
}

int hisLoud()
{
    int many = 0;
    for (int i = 0; i < THINGS; i++)
        many += where(i) == HIS && s_all.kinds[(std::size_t)i].heard > 0.0f;
    return many;
}

std::vector<int> givesBack()
{
    std::vector<int> all;
    for (int i = 0; i < THINGS; i++)
        if (where(i) == HIS || where(i) == GIRL)
            goes(i, HER), all.push_back(i);
    return all;
}

void draw(ImDrawList *draw, ImVec2 a, ImVec2 b)
{
    if (s_hand < 0)
        return;
    const float  high = b.y - a.y, u = slate::unit(a, b), in = slate::comes(s_since), pull = std::clamp(s_charge / s_all.seconds, 0.0f, 1.0f);
    const ImVec2 at(b.x - high * 0.11f, b.y - high * 0.20f - pull * high * 0.02f);
    papers::paint(draw, std::string("flat-") + NAMES[s_hand], at, high * 0.13f, in, -0.1f - 0.25f * pull);
    if (s_charge >= 0.2f)                                       /* how far: a line of chalk that grows */
        slate::line(draw, ImVec2(b.x - high * 0.19f, b.y - high * 0.125f), ImVec2(b.x - high * (0.19f - 0.155f * pull), b.y - high * 0.125f), u, slate::BRIGHT, 7, true);
}

void forgets()
{
    s_hand = -1, s_busy = 0, s_flight = {}, s_thrown = s_landed = 0;
    s_state++;
}

void facts(std::map<std::string, std::string> *f)
{
    for (int i = 0; i < THINGS; i++)
    {
        const int place = where(i);
        (*f)[std::string("lost.") + NAMES[i]] = place == DRAWER ? "drawer" : place == KENNEL ? "kennel" : place == GIRL ? "the girl's" : place == HIS ? "his" : place == HER ? "hers" : place == DONE ? "given" : "room " + std::to_string(place + ROOMS) + " at " +
            std::to_string(((int)bits(i * EACH + 7, 9) - 256) * 10) + " " + std::to_string(((int)bits(i * EACH + 16, 9) - 256) * 10);
    }
    (*f)["lost.hand"] = s_hand < 0 ? "none" : NAMES[s_hand];
    (*f)["lost.thrown"] = std::to_string(s_thrown);
    (*f)["lost.landed"] = std::to_string(s_landed);
}

bool order(std::istringstream &in, std::string *more)           /* yard lost NAME hers | his | drawer | kennel | given | hand */
{
    std::string name, place;
    in >> name >> place;
    const auto which = std::find(std::begin(NAMES), std::end(NAMES), name);
    if (which == std::end(NAMES))
        return *more = "yard lost button|shell|tooth|moth|ribbon hers|his|drawer|kennel|given|hand", false;
    const int i = (int)(which - std::begin(NAMES));
    if (place == "hand")
        takes(i), inHand(i);
    else
        goes(i, place == "his" ? HIS : place == "drawer" ? DRAWER : place == "kennel" ? KENNEL : place == "given" ? DONE : HER);
    return true;
}
} // namespace ror15::lost
