/* The watcher's eyes (witness.h).
 *
 * Cheap looks in every step: where she is, what she does, the camera. The dear one, her skin and cloth point by point, every EVERY steps, and every CLOSE steps while
 * something is wrong. Which steps those are hangs on the clock of the room alone, so the same test is looked at in the same steps each time. */
#include "ror15/witness.h"
#include "ror15/acts.h"
#include "ror15/ask.h"
#include "ror15/carry.h"
#include "ror15/clash.h"
#include "ror15/dens.h"
#include "ror15/feel.h"
#include "ror15/furnish.h"
#include "ror15/kept.h"
#include "ror15/leans.h"
#include "ror15/limbs.h"
#include "ror15/notice.h"
#include "ror15/ror15.h"
#include "ror15/sick.h"
#include "ror15/tumble.h"
#include "ror15/tuned.h"
#include "ror15/yard.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <map>
#include <vector>

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

namespace ror15::witness
{
namespace
{
TUNED float EVERY = 8.0f, CLOSE = 3.0f, STILL = 2.0f, BEGINS = 6.0f, SCENE = 4.0f;         /* steps between two dear looks: usually, and while something is wrong (not in a scene of 2006, her hands are tied through her there); so many times more while she stands and does nothing; and as while something is wrong for the first steps of another move; and so many times more in a scene of 2006, where it is her old moves that are seen */
TUNED float DEAF = -1.0f;                      /* a fault on purpose, for tools/watcher.py planted: 1: she is taken for one who listens to nothing; -1: no */
constexpr float WRONG = 2.0f, SLEEVE = 3.0f;    /* cm: from here on something is wrong. A sleeve always lies on her a little */

struct Spot                                     /* one part of her or of what she holds, and where its deepest point is in the picture */
{
    float deep = 0.0f, x = 0.0f, y = 0.0f, size = 0.0f, faces = 0.0f, open = 0.0f;       /* x, y: -1 to 1; size: ten cm there, as a part of the picture's height; faces: the way out of her is towards the camera, -1 to 1; open: 1 when nothing of herself is before it */
    std::string bone = "-";                     /* its name, taken while her model is surely there: a step later she can be gone, and with her all names */
};

constexpr int WALL = carry::EYES, SPOTS = WALL + 1;         /* after what is in her: what she holds, in a wall */
enum { HAND_R, HAND_L, TIP, HEAD, FOOT_R, FOOT_L, POINTS };

struct Seen
{
    DogActor *she;
    Spot      in[SPOTS];                        /* carry::Eyes, and WALL */
    Spot      her;                              /* the middle of her: where she is in the picture, and how large ten cm of her are */
    float     long_ = 0.0f, bones[POINTS][3] = {}, hips = 0.0f;
    int       looked = 0;                           /* the last dear look: 1, or 2 when she wasn't drawn */
    long      steps = 0, clock = 0;
};

std::FILE                 *s_file;
std::vector<int>           s_was;
std::map<std::string, int> s_words;
std::string                s_out;               /* not yet written */
int                        s_deaf;               /* so many steps in a row she has listened to no button, though no scene, no text and no menu has her */
int                        s_line, s_steps, s_dear, s_looked;
long                       s_since;             /* steps since the last one that was written */
double                     s_cost, s_most;      /* ms */
Spot                       s_in[SPOTS];
carry::Within              s_seen[SPOTS];      /* the same in the room */
bool                       s_done, s_bones;    /* the dear look was taken for this step already; the places of her hands, feet and head are written down too */
struct Later { int line; long steps; std::string what; };
std::vector<Later>         s_later;

void varint(unsigned v)
{
    for (; v >= 0x80; v >>= 7)
        s_out += (char)(v | 0x80);
    s_out += (char)v;
}

/* A word as a number: the first time it goes into the file as well. */
int word(const char *text)
{
    const auto [at, fresh] = s_words.try_emplace(text != nullptr ? text : "-", (int)s_words.size());
    if (fresh)
        s_out += 'W', varint((unsigned)at->first.size()), s_out += at->first;
    return at->second;
}

int life()
{
    u_short v = 0;
    g_gamMan.getPcParam(0x1b, &v);
    return v;
}

const char *move(DogActor *she)
{
    const int no = she->getMotionNo();
    return no >= 0 && she->m_motion_data != nullptr ? she->m_motion_data[no].m_name : nullptr;
}

/* The map of the floor has holes where there is a floor all the same (outdoors, at some steps of the story): so the picture of the room is asked too. */
bool nothingUnder(const float *at)
{
    const float        eye[3] = { at[0], at[1] - 90.0f, at[2] }, down[3] = { 0.0f, 1.0f, 0.0f };
    const furnish::Hit floor = furnish::look(eye, down);
    return floor.kind == furnish::Hit::NOTHING || floor.far > 150.0f;
}

/* The room's shape is dear to ask, and in a room with a hole in its map she may stand over it for a whole scene: so only now and then, and in between it is as it was. */
bool noFloor(const float *at, int out)
{
    static bool s_none;
    if (out <= 1 || out % 16 == 0)
        s_none = nothingUnder(at);
    return s_none;
}

/* From close by the middle of her is under the picture, and one sees her head and her shoulders all the same. */
bool headShows(const float *at)
{
    const float head[3] = { at[0], at[1] - 145.0f, at[2] };
    float       c[4];
    toClip(head, c);
    return c[3] > 1.0f && std::fabs(c[0]) < c[3] && std::fabs(c[1]) < c[3];
}

/* So many steps the picture doesn't show her though it should. In a hiding place, lying down and at a puzzle it isn't meant to; and that time doesn't count either when she comes out again. */
int lost(const float *at)
{
    static int s_lost;
    const bool meant = yard::unseen() || dens::busy() || sick::busy() || sick::unseen() || kept::busy();
    return s_lost = watched().unseen > 0 && (watched().sure || (!meant && !headShows(at))) ? s_lost + 1 : 0;
}

float least(float v, float from) { return v < from ? 0.0f : v; }

/* Every number that is written down: its name, how fine (so many parts of one), and where it comes from. WORD: it is a word. */
constexpr float WORD = 0.0f;
struct Measure { const char *name; float fine; float (*get)(const Seen &); };
#define NUMBER(name, fine, what) { name, fine, [](const Seen &s) -> float { (void)s; return (float)(what); } }
#define PART(name, k) \
    NUMBER(name ".deep", 10.0f, s.in[k].deep), NUMBER(name ".bone", WORD, word(s.in[k].bone.c_str())), NUMBER(name ".x", 50.0f, s.in[k].x), \
    NUMBER(name ".y", 50.0f, s.in[k].y), NUMBER(name ".size", 1000.0f, s.in[k].size), NUMBER(name ".faces", 10.0f, s.in[k].faces), NUMBER(name ".open", 1.0f, s.in[k].open)
#define PLACE(name, k) NUMBER(name ".aside", 2.0f, s.bones[k][0]), NUMBER(name ".down", 2.0f, s.bones[k][1]), NUMBER(name ".ahead", 2.0f, s.bones[k][2])
const Measure MEASURES[] = {
    NUMBER("there", 1.0f, 1),                   /* the first one: 0 while she is nowhere, and all others stay as they were */
    PART("right", 0), PART("left", 1), PART("held", 2), PART("across", 3),
    PART("sleeve_r", carry::RIGHT_SLEEVE), PART("sleeve_l", carry::LEFT_SLEEVE), PART("leg", carry::LEG), PART("wall", WALL),
    NUMBER("her.x", 20.0f, s.her.x), NUMBER("her.y", 20.0f, s.her.y), NUMBER("her.size", 500.0f, s.her.size),
    /* what each step knows anyway: her bones, percent of their length; joints; feet; less than can be seen is 0 */
    NUMBER("bones", 1.0f, limbs::now().off), NUMBER("bends", 1.0f, limbs::now().wrong), NUMBER("wrist", 0.2f, limbs::now().wrist), NUMBER("swings", 0.2f, limbs::now().swing),
    NUMBER("crosses", 0.5f, limbs::now().crosses), NUMBER("foot", 0.1f, limbs::now().twists), NUMBER("slides", 2.0f, least(acts::slipsNow(), 0.5f)), NUMBER("jerks", 1.0f, least(acts::twitchesNow(), 2.0f)),
    NUMBER("long", 1.0f, s.long_), NUMBER("head.off", 1.0f, sceneRuns() ? notice::headOff() : 0.0f),
    NUMBER("wall.head", 2.0f, least(leans::now(0), 1.0f)), NUMBER("wall.shoulders", 2.0f, least(leans::now(1), 1.0f)),
    NUMBER("floor.out", 1.0f, watched().out > 0 && (watched().sure || (!sick::inBed() && noFloor(s.she->m_trans, watched().out))) ? watched().out : 0), NUMBER("floor.off", 1.0f, watched().sunk), NUMBER("camera.lost", 1.0f, lost(s.she->m_trans)), NUMBER("camera.cuts", 1.0f, watched().cuts),
    NUMBER("deaf", 0.2f, std::min(s_deaf, 3000)), NUMBER("menu", 1.0f, g_magSystem.m_scene.m_sub_mode.m_mode),
    PLACE("hand_r", HAND_R), PLACE("hand_l", HAND_L), PLACE("tip", TIP), PLACE("head", HEAD), PLACE("foot_r", FOOT_R), PLACE("foot_l", FOOT_L), NUMBER("hips", 2.0f, s.hips),
    NUMBER("looked", 1.0f, s.looked),
    NUMBER("began", 1.0f, s.clock - s.steps),   /* this line of the test, on the clock of the room */
    NUMBER("chapter", 1.0f, g_gamMan.m_chapter), NUMBER("room", 1.0f, g_gamMan.m_wrdNo), NUMBER("view", 1.0f, feel().view),
    NUMBER("x", 1.0f, s.she->m_trans[0]), NUMBER("y", 1.0f, s.she->m_trans[1]), NUMBER("z", 1.0f, s.she->m_trans[2]), NUMBER("turn", 0.5f, s.she->m_rotate[1] * 57.2958f),
    NUMBER("state", 1.0f, g_magSystem.m_scene.m_pc.m_state), NUMBER("move", WORD, word(move(s.she))), NUMBER("item", 1.0f, g_gamMan.m_equipItem),
    NUMBER("low", 1.0f, acts::low()), NUMBER("by", 1.0f, tumble::held()), NUMBER("life", 1.0f, life()),
    NUMBER("listens", 1.0f, controlFrame() + 2 >= gameStep()), NUMBER("fallen", 1.0f, tumble::does()[0] != 'n'), NUMBER("scene", 1.0f, sceneRuns()),
};
constexpr int COUNT = (int)std::size(MEASURES);

Spot placed(const carry::Within &in)
{
    Spot out;
    out.deep = in.deep, out.bone = in.bone >= 0 ? carry::boneName(in.bone) : in.bone == -2 ? "a door" : in.bone == -3 ? "a wall" : "-";
    if (in.deep <= 0.0f)
        return out;
    float at[4], up[4], gone[4], to[3];
    float far = 1e-3f;
    for (std::size_t i = 0; i < 3; i++)
        to[i] = in.out[i] - in.at[i], far += to[i] * to[i];
    far = std::sqrt(far);
    const float higher[3] = { in.at[0], in.at[1] - 10.0f, in.at[2] }, further[3] = { in.at[0] + to[0] / far * 10.0f, in.at[1] + to[1] / far * 10.0f, in.at[2] + to[2] / far * 10.0f };
    toClip(in.at.data(), at), toClip(higher, up), toClip(further, gone);
    if (at[3] < 5.0f)                           /* behind the camera, or it doesn't know one yet */
        return out;
    out.x = std::clamp(at[0] / at[3], -9.0f, 9.0f), out.y = std::clamp(at[1] / at[3], -9.0f, 9.0f);
    out.size = std::min(std::hypot(up[0] / up[3] - at[0] / at[3], up[1] / up[3] - at[1] / at[3]) * 0.5f, 9.0f);
    out.faces = std::clamp((at[3] - gone[3]) / 10.0f, -1.0f, 1.0f), out.open = in.open;
    return out;
}

/* The dear look: her skin and cloth point by point, and what she holds beside the walls. */
void looks()
{
    bool             was = false;
    carry::Within    body[carry::EYES];
    s_looked = carry::within(body, &was) ? 1 : 2;
    s_dear += s_looked == 1;
    std::copy(std::begin(body), std::end(body), std::begin(s_seen));
    carry::Within &wall = s_seen[WALL];
    bool           door = false;
    wall = carry::Within();
    wall.deep = clash::behind(wall.at.data(), wall.out.data(), &door), wall.bone = door ? -2 : -3, wall.open = true;
    for (int k = 0; k < SPOTS; k++)
        s_in[k] = placed(s_seen[k]);
}

/* Where her hands, her feet, her head and the tip of what she holds are, seen from her: aside to her right, down from her middle, ahead. */
void bones(Seen &seen)
{
    static const char *const NAMES[POINTS] = { "Bip01 R Hand", "Bip01 L Hand", nullptr, "Bip01 Head", "Bip01 R Foot", "Bip01 L Foot" };
    const float  way = seen.she->m_rotate[1], s = std::sin(way), c = std::cos(way), *at = seen.she->m_trans;
    const auto   place = [&](const float *p, float *out) {
        const float x = p[0] - at[0], z = p[2] - at[2];
        out[0] = x * c - z * s, out[1] = p[1] - at[1], out[2] = x * s + z * c;
    };
    for (int k = 0; k < POINTS; k++)
    {
        float     p[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        const int node = NAMES[k] != nullptr ? seen.she->getNodeIndexByName(NAMES[k]) : -1;
        if (k == TIP ? carry::tipNow(p) : node >= 0)
        {
            if (k != TIP)
                p[0] = p[1] = p[2] = 0.0f, seen.she->getNodeWorldPos(p, node);
            place(p, seen.bones[k]);
        }
    }
    if (const int node = seen.she->getNodeIndexByName("Bip01 Pelvis"); node >= 0)
    {
        float p[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        seen.she->getNodeWorldPos(p, node);
        seen.hips = p[1] - at[1];
    }
}

void flush()
{
    std::fwrite(s_out.data(), 1, s_out.size(), s_file);
    std::fflush(s_file);
    s_out.clear();
}
} // namespace

int numberOf(const std::string &part)
{
    static const char *const PARTS[SPOTS] = { "right", "left", "held", "across", "sleeve_r", "sleeve_l", "leg", "wall" };
    const auto k = std::find(std::begin(PARTS), std::end(PARTS), part) - std::begin(PARTS);
    return k < SPOTS ? (int)k : -1;
}

bool on()
{
    return s_file != nullptr;
}

float deepest()
{
    return std::max({ s_in[0].deep, s_in[1].deep, s_in[2].deep });
}

float deep(const char *part)
{
    const int k = numberOf(part);
    return k >= 0 ? s_in[k].deep : 0.0f;
}

void bonesToo(bool on)
{
    s_bones = on;
}

bool spot(const std::string &part, float *at, float *out)
{
    if (s_file != nullptr)                      /* asked for at this very step: so the look is taken now, at what was drawn last. That is what the picture shows */
        looks(), s_done = true;
    const int k = numberOf(part);
    if (k < 0 || s_file == nullptr || s_seen[k].deep <= 0.0f)
        return false;
    std::copy(s_seen[k].at.begin(), s_seen[k].at.end(), at), std::copy(s_seen[k].out.begin(), s_seen[k].out.end(), out);
    return true;
}

std::string begin(const std::string &file)
{
    if (s_file != nullptr)
        end();
    s_later.clear();
    s_words.clear(), s_out.clear();
    s_was.assign((std::size_t)COUNT, 0);
    s_line = s_steps = s_dear = s_looked = 0, s_since = 0, s_cost = s_most = 0.0, s_done = s_bones = false, s_deaf = 0;
    std::fill(std::begin(s_in), std::end(s_in), Spot());
    s_file = std::fopen(file.c_str(), "wb");
    if (s_file == nullptr)
        return "this file can't be written";
    s_out = "ror15watch 1";
    for (const Measure &m : MEASURES)
    {
        char one[64];
        std::snprintf(one, sizeof(one), "\t%s:%g", m.name, (double)m.fine);
        s_out += one;
    }
    s_out += '\n';
    return "";
}

std::string end()
{
    if (s_file == nullptr)
        return "it wasn't on";
    s_out += 'E', varint((unsigned)s_since), varint((unsigned)(s_cost * 1000.0));
    flush();
    std::fclose(s_file);
    s_file = nullptr;
    s_later.clear();
    char text[160];
    std::snprintf(text, sizeof(text), "%d steps, %d dear looks, %.1f ms, the longest %.2f ms", s_steps, s_dear, s_cost, s_most);
    return text;
}

void order(const std::string &words)
{
    s_line++;
    if (s_file != nullptr)
        s_out += 'L', varint((unsigned)s_since), varint((unsigned)words.size()), s_out += words;
    s_since = 0;
}

void step(long steps, long clock)
{
    MagLifePC &pc = g_magSystem.m_scene.m_pc;
    if (s_file == nullptr)
        return;
    s_since++;
    const auto began = std::chrono::steady_clock::now();
    const bool there = pc.m_actor != nullptr && pc.m_actor->isAlive() && g_gamMan.m_pcPtr != NULL;
    int        now[COUNT];
    std::copy(s_was.begin(), s_was.end(), now);
    now[0] = there;
    s_deaf = there && !sceneRuns() && g_magSystem.m_scene.m_sub_mode.m_mode == 1 && (gameStep() - controlFrame() > 2 || DEAF > 0.0f) ? s_deaf + 1 : 0;
    if (there)
    {
        const bool scene = sceneRuns(), some = !scene && std::any_of(std::begin(s_in), std::end(s_in), [&](const Spot &s) { const auto k = &s - s_in; return s.deep >= (k == carry::RIGHT_SLEEVE || k == carry::LEFT_SLEEVE || k == WALL ? SLEEVE : WRONG); });
        static float s_stood[3];                /* standing, with the weapon up or not, and in the same place as a step ago */
        const float *at = pc.m_actor->m_trans;
        const bool   still = (pc.m_state == 1 || pc.m_state == 6) && std::hypot(at[0] - s_stood[0], at[1] - s_stood[1], at[2] - s_stood[2]) < 0.1f;
        std::copy_n(at, 3, s_stood);
        static int s_state, s_since;            /* setting off, stopping, beginning a blow: there most things go wrong, and only for a moment */
        s_since = pc.m_state == s_state ? s_since + 1 : 0, s_state = pc.m_state;
        const bool  begins = s_since < BEGINS && !scene;
        if (clock % std::max((int)((some || begins ? CLOSE : EVERY) * (scene ? SCENE : still && !begins ? STILL : 1.0f)), 1) == 0 && !s_done)
            looks();
        s_done = false;
        Seen seen;
        seen.she = pc.m_actor, seen.looked = s_looked, seen.steps = steps, seen.clock = clock;
        carry::Within middle;                   /* where she is in the picture */
        middle.deep = 1.0f, middle.at = middle.out = { pc.m_actor->m_trans[0], pc.m_actor->m_trans[1] - 100.0f, pc.m_actor->m_trans[2] };
        seen.her = placed(middle), seen.long_ = carry::longNow();
        if (s_bones)
            bones(seen);
        std::copy(std::begin(s_in), std::end(s_in), std::begin(seen.in));   /* between two looks: as in the last one */
        for (int i = 0; i < COUNT; i++)
        {
            const float v = MEASURES[i].get(seen);
            now[i] = !std::isfinite(v) ? -999999 : (int)std::lround(MEASURES[i].fine == WORD ? v : std::clamp(v, -1.0e6f, 1.0e6f) * MEASURES[i].fine);
        }
    }
    else if (sceneRuns())                       /* a scene file has taken her figure out of the game's hands; it is drawn all the same, and her head is looked at (mark 748) */
        for (int i = 0; i < COUNT; i++)
            if (const std::string name = MEASURES[i].name; name == "head.off" || name == "scene")
                now[i] = name == "scene" ? 1 : (int)std::lround(notice::headOff());
    s_steps++;
    int changes = 0;
    for (int i = 0; i < COUNT; i++)
        changes += now[i] != s_was[(std::size_t)i];
    if (changes > 0)
    {
        s_out += 'S', varint((unsigned)s_since), varint((unsigned)changes);
        for (int i = 0, last = -1; i < COUNT; i++)
            if (const int by = now[i] - s_was[(std::size_t)i]; by != 0)
                varint((unsigned)(i - last - 1)), varint(((unsigned)by << 1) ^ (unsigned)(by >> 31)), last = i, s_was[(std::size_t)i] = now[i];
        s_since = 0;
    }
    if (s_out.size() > 32768)
        flush();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
    s_cost += ms, s_most = std::max(s_most, ms);
}

bool later(int line, long steps, const std::string &what)
{
    if (line < 1 || steps < 0 || what.empty())
        return false;
    s_later.push_back({ line, steps, what });
    return true;
}

std::string due(long steps)
{
    const auto at = std::find_if(s_later.begin(), s_later.end(), [&](const Later &l) { return l.line == s_line && l.steps == steps; });
    if (at == s_later.end())
        return "";
    const std::string what = at->what;
    s_later.erase(at);
    return what;
}
} // namespace ror15::witness
