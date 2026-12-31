/* The Sewing Room (sewing.h).
 *
 * The answer is on the player's side all the time: each stop asks for a part of the dress that Jennifer wears, and the children's drawings on the wall are wrong. After two mistakes at one
 * stop the picture shows that part of her, without a word.
 *
 * What stands in the room, the doll, its clothes, the thread, the drawings, are lines of the file with words behind them. Here is only what moves: the pieces at the stop, the wheel, and the
 * thread when somebody tugs at it. A stop that is done is a word of the yard at once, so leaving, saving and dying lose nothing. */
#include "ror15/sewing.h"

#include "ror15/aid.h"
#include "ror15/ask.h"
#include "ror15/dress.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/luck.h"
#include "ror15/notice.h"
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

namespace ror15::sewing
{
namespace
{
constexpr float SECOND = 30.0f, PI = 3.14159265f;
constexpr int   STOPS = 4, PIECES = 3, WHEEL = 50, HEAD = 51, BLINK = 9;   /* steps until the picture is black */
constexpr const char *DONE[STOPS] = { "cut", "pinned", "sewn", "ironed" };
constexpr int   STORY = 0x27, LEADS_FROM = 1014, LEADS_TO = 1017;    /* where the step of the story stands, and at which ones it goes on behind the door to the stairs */
constexpr int   SEW = 2;                                        /* the stop at the machine */
enum Picture { NONE, CHOOSES, WORKS, SNAPS, HERSELF, DRESSES };

struct Camera { float eye[3] = {}, at[3] = {}, lens = 0.7f; };
struct Sound  { float after = 0.0f; std::string name; float loud = 80.0f, pitch = 1.0f; };
struct Stop
{
    std::string           kind;                                 /* collar: its pieces are own/yard-piece-collar-1 to 3, and 1 is the right one */
    std::array<int, 3>    lie = { 1, 2, 3 };                    /* from left to right, as the file has it */
    int                   which = 0;
    int lies(std::size_t k) const                               /* and in this game: moved on by some places, and the two wrong ones may have changed */
    {
        const int is = lie[(k + (std::size_t)luck::of(3, which)) % 3];
        return is == 1 || !luck::swaps(which) ? is : 5 - is;
    }
    int right(int piece = 1) const { return lies(0) == piece ? 0 : lies(1) == piece ? 1 : 2; }
    float                 first[3] = {}, last[3] = {}, turn = 0.0f, size = 1.0f, stand[2] = {}, reach = 80.0f;
    Camera                seen;
    float                 high = 130.0f, far = 60.0f, lens = 0.6f, side = 0.0f;      /* the same part of her: how high it is, from how far and from which side it is seen */
    std::vector<Sound>    sounds;
};
struct All
{
    std::vector<Stop>  stops;
    float              doll[3] = {}, reach = 95.0f, machine[3] = {}, loud = 88.0f, near = 150.0f, far = 1100.0f, runs_out = 2.4f, wheel[3] = {}, wheel_turn = 0.0f;
    std::string        start = "wo_mishin_start", move = "wo_mishin_move", stop = "wo_mishin_stop", snap, tug, dressing;
    std::vector<std::string> giggles;
    float              giggle[3] = {}, breath = 1.1f, helps = 2.0f;
    std::vector<std::array<float, 3>> drawings;
    float              head[3] = {}, head_turn = 0.0f, head_aside = 48.0f, nod = 0.0f, creak_loud = 70.0f, creak_pitch = 1.0f;     /* the doll's; head[1] is its neck */
    std::string        creak;
} s_all;

Picture  s_picture = NONE;
int      s_steps, s_at, s_near, s_last = -1, s_tug, s_in, s_beat, s_stands;       /* s_near: 1 to 4 a stop, 5 the doll */
int      s_wrong[STOPS], s_tugs, s_giggles, s_room = -1;
float    s_turn, s_speed, s_up[PIECES];
bool     s_leads;
int      s_followed;                                            /* steps behind the door to which the thread leads */
int      s_looks, s_turned;                                     /* the stop the doll looks at; 0: straight ahead, and so at the first one. How often it has turned */
unsigned s_state = 1;

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }
bool has(const char *word) { return yard::hasWord(yard::wordNumber(word)); }
void gets(const char *word, bool so = true) { yard::has(yard::wordNumber(word), so); }

int next()                                                      /* the stop at which the thread begins; STOPS: all is done */
{
    int n = 0;
    while (n < STOPS && has(DONE[n]))
        n++;
    return n;
}

void plays(const std::string &name, const float *where, float loud, float pitch = 1.0f, float near = 250.0f, float far = 1500.0f)
{
    if (name.empty() || her() == nullptr)
        return;
    const float at[3] = { where[0], her()->m_trans[1] + where[1], where[2] };
    ears::How   how;
    how.loud = loud, how.pitch = pitch, how.near = near, how.far = far;
    ears::plays(name, at, how);
}

void turnTo(Picture p)
{
    s_picture = p, s_steps = 0, s_state++;
}

/* ---- the machine ---- */
bool runs()
{
    if (!on() || (g_gamMan.getWrdNo() != ROOM && g_gamMan.getWrdNo() != HALLWAY))
        return false;
    return !has("ranout") || (has("sewn") && !has("ironed")) || (s_picture == WORKS && next() == SEW);
}

void machine(bool in)
{
    const bool now = runs() && !(in && !has("ranout") && (float)s_in > s_all.runs_out * SECOND);
    if (in && !has("ranout") && !now)
    {
        gets("ranout");
        std::fprintf(stderr, "ror15sew %d the machine has run out\n", gameStep());
    }
    if (now && s_speed < 0.1f)
        plays(s_all.start, s_all.machine, s_all.loud, 1.0f, s_all.near, s_all.far), s_beat = 14;
    else if (now && --s_beat <= 0)
        plays(s_all.move, s_all.machine, s_all.loud, 1.0f, s_all.near, s_all.far), s_beat = 16;
    else if (!now && s_speed >= 0.95f)
        plays(s_all.stop, s_all.machine, s_all.loud, 1.0f, s_all.near, s_all.far);
    s_speed += ((now ? 1.0f : 0.0f) - s_speed) * (now ? 0.3f : 0.055f);       /* it runs out: slower and slower */
    if (!now && s_speed < 0.02f)
        s_speed = 0.0f;
    s_turn = std::remainder(s_turn + s_speed * 0.62f, 2.0f * PI);
}

/* ---- what turns while nobody sees it ---- */
bool pictured(float x, float up, float z, float wide)           /* is that in the picture, or as good as in it? */
{
    const float at[3] = { x, her()->m_trans[1] - up, z };
    float       c[4];
    toClip(at, c);
    return c[3] > 0.0f && std::fabs(c[0]) < c[3] * wide && std::fabs(c[1]) < c[3] * (wide + 0.05f);
}

/* The doll's face is always towards the stop that comes next, and its head is never seen moving. */
void head(bool entered)
{
    const int n = next(), to = has("draped") && n < STOPS && feel().doll_turns != 0.0f && aid::how() != aid::NEVER ? n : 0;
    if (to == s_looks || (!entered && pictured(s_all.head[0], s_all.head[1] + 14.0f, s_all.head[2], 1.35f)))
        return;
    s_looks = to;
    if (entered)
        return;
    s_turned++;
    const float at[3] = { s_all.head[0], -s_all.head[1], s_all.head[2] };
    plays(s_all.creak, at, s_all.creak_loud, s_all.creak_pitch);
    std::fprintf(stderr, "ror15sew %d the doll has turned its head, to the %s\n", gameStep(), s_all.stops[(std::size_t)to].kind.c_str());
}

void looks(float *m)                                            /* its head's matrix: turned on its neck, and bent a little to what it looks at */
{
    if (std::hypot(viewAt()[0] - m[12], viewAt()[2] - m[14]) < s_all.head_aside)
        m[13] += 9000.0f;                                       /* out of sight (furnish.cpp) */
    if (s_looks == 0 || s_all.stops.size() != STOPS)
        return;
    const Stop &s = s_all.stops[(std::size_t)s_looks];
    const float x = (s.first[0] + s.last[0]) * 0.5f - s_all.head[0], z = (s.first[2] + s.last[2]) * 0.5f - s_all.head[2];
    const float a = std::remainder(std::atan2(x, z) - s_all.head_turn / 180.0f * PI, 2.0f * PI), n = s_all.nod / 180.0f * PI;
    const float sa = std::sin(a), ca = std::cos(a), sn = std::sin(n), cn = std::cos(n), neck = -s_all.head[1];
    for (int i = 0; i < 3; i++)
    {
        const float across = m[i], up = m[4 + i], ahead = m[8 + i], face = sa * across + ca * ahead;
        m[i] = ca * across - sa * ahead;
        m[4 + i] = cn * up + sn * face, m[8 + i] = cn * face - sn * up;
        m[12 + i] += neck * (up - m[4 + i]);                    /* round the neck */
    }
}

/* ---- the drawings: nobody sees them turn ---- */
void drawings()
{
    if (has("faced") || !has("ironed") || s_picture != NONE || s_all.drawings.empty())
        return;
    for (const auto &d : s_all.drawings)
    {
        if (pictured(d[0], d[1], d[2], 1.25f))
            return;
    }
    gets("faced");
}

void wrong(int stop)
{
    s_wrong[stop]++, s_giggles++;
    plays(s_all.snap, s_all.stops[(std::size_t)stop].first, 112.0f, 1.5f);
    if (!s_all.giggles.empty())
        plays(s_all.giggles[(std::size_t)s_giggles % s_all.giggles.size()], s_all.giggle, 84.0f);
    turnTo(SNAPS);
    std::fprintf(stderr, "ror15sew %d wrong at the %s, the thread snaps\n", gameStep(), s_all.stops[(std::size_t)stop].kind.c_str());
}
} // namespace

bool on() { return feel().sewing_room != 0.0f && feel().backyard != 0.0f && feel().own_rooms != 0.0f; }

void clears()
{
    s_all = {};
    dress::clears();
    s_state++;
}

bool reads(const std::string &kind, std::istringstream &in)
{
    const auto camera = [&](Camera &c) { return yard::place(in, c.eye) && yard::place(in, c.at) && in >> c.lens; };
    if (kind == "sew_stop")
    {
        Stop s;
        if (!(in >> s.kind >> s.lie[0] >> s.lie[1] >> s.lie[2]))
            return false;
        for (std::string word; in >> word;)
        {
            bool good = true;
            if (word == "from")
                good = yard::place(in, s.first);
            else if (word == "to")
                good = yard::place(in, s.last) && in >> s.turn >> s.size;
            else if (word == "stand")
                good = (bool)(in >> s.stand[0] >> s.stand[1] >> s.reach);
            else if (word == "seen")
                good = camera(s.seen);
            else if (word == "herself")
                good = (bool)(in >> s.high >> s.far >> s.side >> s.lens);
            else if (word == "sound")
            {
                Sound one;
                good  = (bool)(in >> one.after >> one.name >> one.loud >> one.pitch);
                s.sounds.push_back(one);
            }
            else
                return false;
            if (!good)
                return false;
        }
        s.which = (int)s_all.stops.size();
        s_all.stops.push_back(s);
        return s_all.stops.size() <= STOPS;
    }
    if (kind == "sew_doll")
        return yard::place(in, s_all.doll) && in >> s_all.reach >> s_all.dressing;
    if (kind == "sew_head")
        return (bool)(in >> s_all.head[0] >> s_all.head[2] >> s_all.head[1] >> s_all.head_turn >> s_all.head_aside >> s_all.nod >> s_all.creak >> s_all.creak_loud >> s_all.creak_pitch);
    if (kind == "sew_machine")
        return yard::place(in, s_all.machine) && in >> s_all.loud >> s_all.near >> s_all.far >> s_all.runs_out >> s_all.start >> s_all.move >> s_all.stop;
    if (kind == "sew_wheel")
        return yard::place(in, s_all.wheel) && in >> s_all.wheel_turn;
    if (kind == "sew_thread")
        return (bool)(in >> s_all.snap >> s_all.tug);
    if (kind == "sew_giggles")
    {
        if (!yard::place(in, s_all.giggle))
            return false;
        for (std::string name; in >> name;)
            s_all.giggles.push_back(name);
        return !s_all.giggles.empty();
    }
    if (kind == "sew_drawing")
    {
        float p[3];
        if (!yard::place(in, p))
            return false;
        s_all.drawings.push_back({ p[0], -p[1], p[2] });
        return true;
    }
    if (kind == "sew_breath")
        return (bool)(in >> s_all.breath);
    return kind == "dress" && dress::reads(in);
}

bool leads()
{
    const int step = g_sequence.m_global[STORY];
    return on() && feel().thread_leads != 0.0f && has("ironed") && step >= LEADS_FROM && step <= LEADS_TO && !soothes::flag(soothes::THREAD_FOLLOWED);
}

bool near() { return s_near != 0; }
bool busy() { return s_picture != NONE; }
bool unseen() { return s_picture == CHOOSES || s_picture == WORKS || s_picture == SNAPS; }

void leaves()
{
    if (s_picture == DRESSES && s_steps < BLINK)
        g_magSystem.m_scene.fadeIn(BLINK, 7, 0);
    if (s_picture != NONE)
        turnTo(NONE);
    s_near = 0;
}

void cross()
{
    if (s_near == 0 || s_picture != NONE)
        return;
    if (s_near == STOPS + 1)
    {
        g_magSystem.m_scene.fadeOut(BLINK, 7, 0);
        plays(s_all.dressing, s_all.doll, 90.0f);
        return turnTo(DRESSES);
    }
    if (!has("draped") || s_near - 1 != next())                 /* not its turn: the thread only trembles, and says where it begins */
    {
        s_tug = 36, s_tugs++;
        plays(s_all.tug, s_all.stops[(std::size_t)s_near - 1].first, 60.0f, 1.7f);
        return;
    }
    s_at = 1;
    turnTo(CHOOSES);
}

void presses(unsigned pressed)
{
    if (s_picture == HERSELF && s_steps > 12 && (pressed & (papers::CROSS | papers::CIRCLE | papers::TRIANGLE)) != 0)
        return leaves();
    if (s_picture != CHOOSES || s_steps < 5)
        return;
    const int to = std::clamp(s_at + ((pressed & papers::RIGHT) != 0) - ((pressed & papers::LEFT) != 0), 0, PIECES - 1);
    if (to != s_at)
        s_at = to, slate::sound(slate::MOVES);
    if ((pressed & (papers::CIRCLE | papers::TRIANGLE)) != 0)
        return leaves();
    if ((pressed & papers::CROSS) == 0)
        return;
    const int stop = next();
    if (stop >= (int)s_all.stops.size())
        return leaves();
    if (s_all.stops[(std::size_t)stop].lies((std::size_t)s_at) != 1)
        return wrong(stop);
    turnTo(WORKS);
    std::fprintf(stderr, "ror15sew %d the right %s\n", gameStep(), s_all.stops[(std::size_t)stop].kind.c_str());
}

void step(bool free)
{
    if (gameStep() == s_last)
        return;
    s_last = gameStep();
    const int  room = g_gamMan.getWrdNo();
    const bool in = on() && room == ROOM && her() != nullptr && (g_gamMan.m_flags2 & 3) == 0;
    if (room != s_room)
        s_room = room, s_in = 0, s_speed = 0.0f;
    s_near = 0;
    s_followed = room == STAIRS && leads() ? s_followed + 1 : 0;        /* not at once: the open door still shows the hallway */
    if ((float)s_followed > 3.0f * SECOND)
    {
        soothes::flag(soothes::THREAD_FOLLOWED, true);
        std::fprintf(stderr, "ror15sew %d she has come to where the thread leads\n", gameStep());
    }
    if (leads() != s_leads)
        s_leads = !s_leads, s_state++;
    if (!on() || her() == nullptr || sceneRuns() || (g_gamMan.m_flags2 & 3) != 0 || (!in && room != HALLWAY))
        return leaves();
    s_in++;
    machine(in);
    if (!in || s_all.stops.size() != STOPS)
        return leaves();
    drawings();
    head(s_in <= 1);
    if (s_tug > 0)
        s_tug--;
    const int stop = std::min(next(), STOPS - 1);
    for (int i = 0; i < PIECES; i++)
    {
        const bool up = i == s_at && (s_picture == CHOOSES || s_picture == WORKS);
        s_up[i] += ((up ? (s_picture == WORKS ? (next() == SEW ? 1.5f : 9.0f) : 5.0f + 0.5f * std::sin((float)gameStep() * 0.16f)) : 0.0f) - s_up[i]) * 0.34f;
    }
    if (s_picture != NONE)
    {
        s_steps++;
        const Stop &s = s_all.stops[(std::size_t)stop];
        if (s_picture == WORKS)
        {
            float ends = 0.7f;
            for (const Sound &one : s.sounds)
            {
                if (s_steps == 1 + (int)(one.after * SECOND))
                    plays(one.name, s.first, one.loud, one.pitch);
                ends = std::max(ends, one.after + 0.6f);
            }
            if ((float)s_steps > ends * SECOND)
            {
                gets(DONE[stop]);
                s_wrong[stop] = 0;
                std::fprintf(stderr, "ror15sew %d %s\n", gameStep(), DONE[stop]);
                leaves();
            }
        }
        else if (s_picture == SNAPS && s_steps > (int)(1.5f * SECOND))
        {
            s_tug = 20;
            if (s_wrong[stop] >= aid::after(1, (int)s_all.helps))
                turnTo(HERSELF);
            else
                leaves();
        }
        else if (s_picture == HERSELF && s_steps > (int)(3.2f * SECOND))
            leaves();
        else if (s_picture == DRESSES && s_steps == BLINK)
        {
            gets("worn", !has("worn"));
            g_magSystem.m_scene.fadeIn(BLINK, 7, 0);
        }
        else if (s_picture == DRESSES && s_steps > 2 * BLINK)
            leaves();
        return;
    }
    if (!free)
        return;
    const float *she = her()->m_trans;
    float        least = 1e9f;
    const auto   takes = [&](float x, float z, float reach, int what, float toX, float toZ) {
        const float far = std::hypot(x - she[0], z - she[2]), off = std::fabs(std::remainder(std::atan2(toX - she[0], toZ - she[2]) - her()->getRotY(), 2.0f * PI));
        if (far < reach && far < least && off < 1.25f)
            least = far, s_near = what;
    };
    for (int i = 0; i < STOPS; i++)
        if (const Stop &s = s_all.stops[(std::size_t)i]; !has(DONE[i]))
            takes(s.stand[0], s.stand[1], s.reach, i + 1, (s.first[0] + s.last[0]) * 0.5f, (s.first[2] + s.last[2]) * 0.5f);
    if (has("ironed"))
        takes(s_all.doll[0], s_all.doll[2], s_all.reach, STOPS + 1, s_all.doll[0], s_all.doll[2]);
}

void anywhere()
{
    if (has("worn") || has("mended"))
        yard::read();
    dress::wears(has("worn") ? "wool" : "");
}

float breath() { return feel().sewing_room != 0.0f && has("mended") && has("rabbit") ? std::clamp(s_all.breath, 1.0f, 2.0f) : 1.0f; }

bool sees(float *at)
{
    if (!on() || busy() || g_gamMan.getWrdNo() != ROOM || her() == nullptr || s_all.stops.size() != STOPS)
        return false;
    float      least = 1e9f;
    const auto takes = [&](float x, float up, float z) {
        if (const float far = notice::counts(x, z); far < least)
            least = far, at[0] = x, at[1] = her()->m_trans[1] + up, at[2] = z;
    };
    if (const int n = next(); has("draped") && n < STOPS)
    {
        const Stop &s = s_all.stops[(std::size_t)n];
        takes((s.first[0] + s.last[0]) * 0.5f, s.first[1] - 6.0f, (s.first[2] + s.last[2]) * 0.5f);
    }
    if (has("ironed"))
        takes(s_all.doll[0], s_all.doll[1], s_all.doll[2]);
    return least < 1e9f;
}

bool view(float *eye, float *at, float *lens)
{
    if (s_picture == NONE || s_picture == DRESSES || her() == nullptr || s_all.stops.size() != STOPS)
        return false;
    const Stop  &s = s_all.stops[(std::size_t)std::min(next(), STOPS - 1)];
    const float *she = her()->m_trans;
    if (s_picture == HERSELF)                                   /* she looks at what she wears herself */
    {
        const float a = her()->getRotY() + s.side / 180.0f * PI;
        at[0] = she[0], at[1] = she[1] - s.high, at[2] = she[2];
        eye[0] = she[0] + std::sin(a) * s.far, eye[1] = at[1] - 12.0f, eye[2] = she[2] + std::cos(a) * s.far;
        *lens = s.lens * (1.0f - 0.0009f * (float)s_steps);
        return true;
    }
    std::copy_n(s.seen.eye, 3, eye), std::copy_n(s.seen.at, 3, at);
    eye[1] += she[1], at[1] += she[1];
    *lens = s.seen.lens * (1.0f + 0.10f * std::max(0.0f, 1.0f - (float)s_steps / 12.0f) * (s_picture == CHOOSES ? 1.0f : 0.0f));
    return true;
}

/* ---- its things ---- */
std::vector<furnish::Thing> things(int room)
{
    std::vector<furnish::Thing> all;
    if (!on() || room != ROOM || s_all.stops.size() != STOPS)
        return all;
    const auto put = [&](int id, const std::string &what, const float *at, float turn, float size) {
        furnish::Thing t;
        t.id = FIRST_THING + id, t.what = "own/yard-" + what;
        std::copy_n(at, 3, t.at);
        t.turn[0] = turn, t.size = size, t.free = true, t.blocks = furnish::PASSES;
        all.push_back(t);
    };
    const int now = has("draped") ? next() : 0;                 /* the pieces lie there before she has the cloth on the doll, too: she sees where it will go on */
    for (int i = now; i < STOPS; i++)
        for (int k = 0; k < PIECES; k++)
        {
            const Stop &s = s_all.stops[(std::size_t)i];
            float       at[3];
            for (int c = 0; c < 3; c++)
                at[c] = s.first[c] + (s.last[c] - s.first[c]) * (float)k / (PIECES - 1);
            put(i * PIECES + k, "piece-" + s.kind + "-" + std::to_string(s.lies((std::size_t)k)), at, s.turn, s.size);
        }
    put(WHEEL, "wheel", s_all.wheel, s_all.wheel_turn, 1.0f);
    const float neck[3] = { s_all.head[0], -s_all.head[1], s_all.head[2] };
    if (!s_all.creak.empty())
        put(HEAD, "doll-head", neck, s_all.head_turn, 1.0f);
    return all;
}

void moves(int id, float *m)
{
    const int which = id - FIRST_THING;
    if (which == HEAD)
        return looks(m);
    if (which == WHEEL)
    {
        const float s = std::sin(s_turn), c = std::cos(s_turn);
        for (int i = 0; i < 3; i++)
        {
            const float y = m[4 + i], z = m[8 + i];
            m[4 + i] = c * y + s * z, m[8 + i] = c * z - s * y;
        }
    }
    else if (which >= 0 && which < STOPS * PIECES && which / PIECES == next())
    {
        m[13] -= s_up[which % PIECES];
        if (s_picture == WORKS && which / PIECES == SEW && which % PIECES == s_at)      /* it goes through under the needle, a little with each turn of the wheel */
            m[12] += 4.5f * (float)s_steps / SECOND, m[13] -= 0.35f * std::fabs(std::sin(s_turn));
        if (s_picture == SNAPS && which % PIECES == s_at)       /* torn out of her fingers */
            m[13] -= 5.0f * std::max(0.0f, 1.0f - (float)s_steps / 7.0f), m[12] += 1.6f * std::sin((float)s_steps * 2.1f) * std::exp(-0.2f * (float)s_steps);
    }
}

/* The thread is a line of the file; it asks here how it lies. */
void trembles(float *m)
{
    if (s_picture == SNAPS)                                     /* it is torn: it jumps away and lies there again when the picture goes back */
        m[13] -= 6.0f * std::exp(-0.12f * (float)s_steps) * std::fabs(std::sin((float)s_steps * 0.9f));
    else if (s_tug > 0)
        m[12] += 1.1f * std::sin((float)s_tug * 1.9f) * (float)s_tug / 36.0f, m[13] -= 1.6f * std::fabs(std::sin((float)s_tug * 1.3f)) * (float)s_tug / 36.0f;
}

unsigned state() { return on() ? s_state : 0; }

void forgets()
{
    std::fill(std::begin(s_wrong), std::end(s_wrong), 0);
    s_tugs = s_giggles = s_in = s_looks = s_turned = 0;
    s_speed = 0.0f;
    soothes::flag(soothes::THREAD_FOLLOWED, false);
    leaves();
    s_state++;
}

/* ---- tests ---- */
void facts(std::map<std::string, std::string> *f)
{
    static const char *const PICTURES[] = { "nothing", "chooses", "works", "snaps", "herself", "dresses" };
    const int   n = next();
    (*f)["sew.shows"] = PICTURES[s_picture];
    (*f)["sew.near"] = s_near == 0 ? "nothing" : s_near == STOPS + 1 ? "doll" : (std::size_t)s_near <= s_all.stops.size() ? s_all.stops[(std::size_t)s_near - 1].kind : "?";
    (*f)["sew.next"] = n >= STOPS ? "done" : (std::size_t)n < s_all.stops.size() ? s_all.stops[(std::size_t)n].kind : "?";
    (*f)["sew.at"] = std::to_string(s_at + 1);
    (*f)["sew.right"] = std::to_string(n < (int)s_all.stops.size() ? 1 + s_all.stops[(std::size_t)n].right() : 0);
    (*f)["sew.machine"] = s_speed >= 0.95f ? "runs" : s_speed > 0.0f ? "slows" : "stands";
    (*f)["sew.tugs"] = std::to_string(s_tugs);
    (*f)["sew.giggles"] = std::to_string(s_giggles);
    (*f)["sew.wears"] = dress::now();
    (*f)["sew.thread"] = leads() ? "leads" : soothes::flag(soothes::THREAD_FOLLOWED) ? "followed" : "no";
    (*f)["sew.head"] = s_looks == 0 ? "ahead" : (std::size_t)s_looks < s_all.stops.size() ? s_all.stops[(std::size_t)s_looks].kind : "?";
    (*f)["sew.head.turned"] = std::to_string(s_turned);
    (*f)["sew.head.seen"] = g_gamMan.getWrdNo() == ROOM && her() != nullptr && pictured(s_all.head[0], s_all.head[1] + 14.0f, s_all.head[2], 1.0f) ? "yes" : "no";
    char words[16];
    std::snprintf(words, sizeof(words), "%.2f", (double)breath());
    (*f)["sew.breath"] = words;
}

bool order(std::istringstream &in, std::string *more)           /* yard sew new | followed (the thread) | at N | right | wrong: that piece is chosen, not taken yet */
{
    std::string word;
    int         n = 0;
    in >> word;
    if (word == "new")
        forgets();
    else if (word == "followed")
        soothes::flag(soothes::THREAD_FOLLOWED, true);
    else if (word == "at" && in >> n && n >= 1 && n <= PIECES)
        s_at = n - 1;
    else if ((word == "right" || word == "wrong") && next() < (int)s_all.stops.size())
        s_at = s_all.stops[(std::size_t)next()].right(word == "right" ? 1 : 2);
    else
        return *more = "yard sew new | followed | at N | right | wrong", false;
    return true;
}
} // namespace ror15::sewing
