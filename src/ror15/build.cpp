/* Building in a room while the game stands (furnish.h; no ROM counterpart): the free camera, the way from the mouse into the room, and the orders of a test,
 * "build put chest 100 200". The tab in ROR does the same by hand (ui/page_build.cpp). */
#include "ror15/furnish.h"
#include "ror15/ui/slate.h"

#include "ror15/ask.h"
#include "ror15/debug.h"
#include "ror15/floorcut.h"
#include "ror15/oldthings.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/magsystem.h"
#include "wrd/wrdsrv.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace ror15::furnish
{
namespace
{
constexpr float LENS = 0.95f;                   /* radians, up and down */
bool            s_building, s_free;             /* the free camera is there: a test may want it without building */
float           s_eye[3], s_round, s_up;

std::string text(const char *form, ...)
{
    char    out[512];
    va_list a;
    va_start(a, form);
    std::vsnprintf(out, sizeof(out), form, a);
    va_end(a);
    return out;
}

void ahead(float *way)
{
    way[0] = std::sin(s_round) * std::cos(s_up);
    way[1] = -std::sin(s_up);
    way[2] = std::cos(s_round) * std::cos(s_up);
}
} // namespace

void build(bool on)
{
    if (on == s_building)
        return;
    if (on)
    {
        const DogCamera &cam = g_magSystem.m_scene.m_camera_entity;
        const float     *eye = viewAt();        /* from where the picture is seen now */
        std::copy_n(eye[0] != 0.0f || eye[2] != 0.0f ? eye : cam.m_trans, 3, s_eye);
        if (const DogActor *she = g_magSystem.m_scene.m_pc.m_actor; she != nullptr)
        {
            const float d[3] = { she->m_trans[0] - s_eye[0], she->m_trans[1] - 90.0f - s_eye[1], she->m_trans[2] - s_eye[2] };
            s_round = std::atan2(d[0], d[2]);
            s_up = std::clamp(-std::atan2(d[1], std::hypot(d[0], d[2])), -1.3f, 1.3f);
        }
    }
    s_building = s_free = on;
    debug::pause(on);
}

bool building()
{
    return s_building;
}

void fly(float forward, float aside, float up)
{
    float way[3];
    ahead(way);
    s_eye[0] += way[0] * forward - std::cos(s_round) * aside;
    s_eye[1] += way[1] * forward - up;
    s_eye[2] += way[2] * forward + std::sin(s_round) * aside;
}

void turnView(float round, float up)
{
    s_round = std::remainder(s_round + round, 6.2831853f);
    s_up = std::clamp(s_up + up, -1.5f, 1.5f);
}

void viewFrom(const float *eye, float round, float up)
{
    std::copy_n(eye, 3, s_eye);
    s_round = round;
    s_up = std::clamp(up, -1.5f, 1.5f);
    s_free = true;
}

const float *flyAt()
{
    return s_eye;
}

bool view(float *eye, float *at, float *lens)
{
    if (showcase(eye, at, lens))
        return true;
    if (!s_free)
        return false;
    float way[3];
    ahead(way);
    for (int k = 0; k < 3; k++)
        eye[k] = s_eye[k], at[k] = s_eye[k] + way[k] * 100.0f;
    *lens = LENS;
    return true;
}

/* The camera's own numbers don't matter: three points of the room are looked for in the picture, and the way is what lies under this place. */
bool rayAt(float a, float b, float *eye, float *way)
{
    float forward[3];
    ahead(forward);
    const float right[3] = { -std::cos(s_round), 0.0f, std::sin(s_round) };
    const float up[3] = { forward[2] * right[1] - forward[1] * right[2], forward[0] * right[2] - forward[2] * right[0], forward[1] * right[0] - forward[0] * right[1] };
    const auto  clip = [&](const float *v, float *c) {
        const float p[3] = { s_eye[0] + v[0] * 100.0f, s_eye[1] + v[1] * 100.0f, s_eye[2] + v[2] * 100.0f };
        toClip(p, c);
    };
    float       f[4], r[4], u[4];
    const float fr[3] = { forward[0] + right[0], forward[1] + right[1], forward[2] + right[2] }, fu[3] = { forward[0] + up[0], forward[1] + up[1], forward[2] + up[2] };
    clip(forward, f);
    clip(fr, r);
    clip(fu, u);
    if (f[3] <= 0.0f || r[3] <= 0.0f || u[3] <= 0.0f)
        return false;
    /* clip is linear: what each step aside and up adds */
    const float wide = (r[0] - f[0]) / f[3], tall = (u[1] - f[1]) / f[3];
    if (std::fabs(wide) < 1e-5f || std::fabs(tall) < 1e-5f)
        return false;
    const float x = (a * 2.0f - 1.0f - f[0] / f[3]) / wide, y = (1.0f - b * 2.0f - f[1] / f[3]) / tall;
    float       size = 0.0f;
    for (int k = 0; k < 3; k++)
    {
        eye[k] = s_eye[k];
        way[k] = forward[k] + right[k] * x + up[k] * y;
        size += way[k] * way[k];
    }
    size = std::sqrt(size);
    for (int k = 0; k < 3; k++)
        way[k] /= size;
    return true;
}

bool kept(std::string *why)
{
    const std::vector<Place> gone = lost();
    if (gone.empty())
        return true;
    *why = "She couldn't get to " + gone.front().what + " any more" + (gone.size() > 1 ? ", and " + std::to_string(gone.size() - 1) + " more places." : ".");
    takeBack();
    return false;
}

/* ---- orders ---- */

static const Thing *find(int id)
{
    for (const Thing &t : room().things)
        if (t.id == id)
            return &t;
    return nullptr;
}

static std::string s_answer;                    /* why the last order wasn't done; empty: it was */

void facts(std::map<std::string, std::string> *f)
{
    const auto &all = room().things;
    (*f)["build"] = building() ? "yes" : "no";
    (*f)["build.things"] = std::to_string(all.size());
    (*f)["build.hidden"] = std::to_string(room().hidden.size());
    (*f)["build.said"] = s_answer.empty() ? "yes" : s_answer;
    (*f)["build.stands"] = std::to_string(std::count_if(all.begin(), all.end(), [](const Thing &t) { return stops(t.id); }));
    (*f)["build.within"] = std::to_string(within());
    (*f)["build.cost"] = text("%.2f", cost());
    (*f)["build.triangles"] = std::to_string(triangles());
    (*f)["build.missing"] = std::to_string(wanted().size());
    if (!all.empty())
    {
        const Thing &t = all.back();            /* the one that was set down last */
        (*f)["build.last"] = text("%s at %.0f %.0f high %.0f turned %.0f", t.what.c_str(), t.at[0], t.at[2], -t.at[1], t.turn[0]);
    }
}

static bool does(const std::string &line, std::string *more);

/* "try ...": it may be refused, the test goes on and looks at the fact build.said. */
bool order(const std::string &line, std::string *more)
{
    const bool        tries = line.compare(0, 4, "try ") == 0;
    std::string       said;
    const bool        good = does(tries ? line.substr(4) : line, &said);
    s_answer = good ? "" : said;
    *more = !good && tries ? "  " + said + "\n" : said;
    return good || tries;
}

static bool does(const std::string &line, std::string *more)
{
    std::istringstream in(line);
    std::string        verb;
    in >> verb;
    const auto no = [&](const std::string &why) { *more = why; return false; };
    if (verb == "folder")
    {
        std::string path;
        in >> path;
        folder(path);
        return true;
    }
    if (verb == "on" || verb == "off")
    {
        build(verb == "on");
        return true;
    }
    if (verb == "view")                         /* X Z HIGH TURN DOWN: from there, in degrees; "view off" */
    {
        float x, z, high, turn = 0.0f, down = 0.0f;
        if (!(in >> x >> z >> high))
        {
            s_free = s_building;
            return true;
        }
        in >> turn >> down;
        const float eye[3] = { x, -high, z };
        viewFrom(eye, turn * 0.0174533f, -down * 0.0174533f);
        return true;
    }
    if (verb == "show")                         /* one thing alone; nothing: the room again */
    {
        std::string what;
        float       round = 0.0f;
        in >> what >> round;
        showcase(what, round);
        float eye[3], at[3], lens;
        if (what.empty())
            return true;
        if (!showcase(eye, at, &lens))
            return no("there is no " + what);
        const Outline o = shown();
        *more = text("  %.0f %.0f %.0f\n", std::fabs(o.corners[1][0] - o.corners[0][0]), std::fabs(o.corners[2][2] - o.corners[0][2]), std::fabs(o.corners[4][1] - o.corners[0][1]));
        return true;
    }
    if (!ready())
        return no("no room that can be furnished, or the switch is off");
    if (verb == "text")
    {
        std::istringstream all(text());
        for (std::string one; std::getline(all, one);)
            *more += "  " + one + "\n";
        return true;
    }
    if (verb == "write")
    {
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(file()).parent_path(), ec);
        std::ofstream(file()) << text();
        saved();
        *more = "  " + file() + "\n";
        return true;
    }
    if (verb == "units")                        /* the rooms' names on the disc by their numbers */
    {
        for (int n = 0; n < 400; n++)
            if (const WrdEntry *e = g_wrdSrv.get(n); e != nullptr && e->m_name != nullptr)
                *more += text("  %d %s\n", n, e->m_name);
        return true;
    }
    if (verb == "slate")                        /* on|off: the drawing kit's page over the picture, ui/slate.h */
    {
        std::string word;
        in >> word;
        slate::sampled() = word == "on";
        slate::hidden() = word == "never";
        return slate::ready() || word != "on" ? true : no("the pictures of the disc aren't read yet");
    }
    if (verb == "called" && !std::isdigit((unsigned char)line[std::min(line.size() - 1, line.find_first_not_of(' ', 6))]))      /* the room; "called 3 lamp" is a thing */
    {
        std::string name;
        std::getline(in, name);
        called(name.substr(std::min(name.size(), name.find_first_not_of(' '))));
        return true;
    }
    if (verb == "keep")
        return keep();
    if (verb == "pieces")                       /* of this room, or of any other by its name on the disc */
    {
        std::string unit;
        in >> unit;
        const std::vector<Piece> other = unit.empty() ? std::vector<Piece>() : piecesOf(unit);
        for (const Piece &p : unit.empty() ? pieces() : other)
            *more += text("  %d %s: %.0f %.0f to %.0f %.0f, %.0f to %.0f high%s%s\n", p.number, p.words.c_str(), p.low[0], p.low[2], p.high[0], p.high[2], -p.high[1], -p.low[1],
                          unit.empty() && room().hidden.count(p.number) != 0 ? ", hidden" : "", p.why.empty() ? "" : ", stays");
        return true;
    }
    if (verb == "facts")
    {
        *more = text("  %d things, %d hidden, %d cells%s, %d triangles, %.3f ms, her light %d\n", (int)room().things.size(), (int)room().hidden.size(), floorcut::cells(), floorcut::ours() ? " of ours" : "", triangles(), cost(),
                     g_magSystem.m_scene.m_pc.m_actor != nullptr ? g_magSystem.m_scene.m_pc.m_actor->getLightID() : -1);
        return true;
    }
    if (verb == "walls")                        /* X Z WITHIN: what stops her there, the disc's and ours */
    {
        float x = 0.0f, z = 0.0f, within = 100.0f;
        in >> x >> z >> within;
        const auto one = [&](float a, float b, float c, float d, float up, float down, const char *whose) {
            if (std::max(a, c) > x - within && std::min(a, c) < x + within && std::max(b, d) > z - within && std::min(b, d) < z + within)
                *more += text("  %s %.0f %.0f to %.0f %.0f, %.0f to %.0f high\n", whose, a, b, c, d, -down, -up);
        };
        for (const auto &w : wallsHere())
            one(w[0], w[1], w[2], w[3], w[4], w[5], "disc");
        for (const MagSceneVecPair &w : g_magSystem.m_scene.m_vec_pair)
            if (w.m_a[1] != w.m_b[1])
                one(w.m_a[0], w.m_a[2], w.m_b[0], w.m_b[2], std::min(w.m_a[1], w.m_b[1]), std::max(w.m_a[1], w.m_b[1]), "put up");
        return true;
    }
    if (verb == "lost")
    {
        const std::vector<Place> all = lost();
        for (const Place &p : all)
            *more += text("  %s, %.0f %.0f to %.0f %.0f\n", p.what.c_str(), p.box[0], p.box[1], p.box[2], p.box[3]);
        return all.empty();
    }
    if (verb == "look")                         /* A B: what is seen there in the picture */
    {
        float a = 0.5f, b = 0.5f, eye[3], way[3];
        in >> a >> b;
        if (!rayAt(a, b, eye, way))
            return no("no way into the picture");
        const Hit hit = look(eye, way);
        static const char *const KINDS[] = { "nothing", "room", "thing", "old" };
        *more = text("  %s %d at %.0f %.0f height %.0f, %.0f away\n", KINDS[hit.kind], hit.number, hit.at[0], hit.at[2], -hit.at[1], hit.far);
        return true;
    }
    if (verb == "undo" || verb == "redo")
        return (verb == "undo" ? undo() : redo()) ? true : no("nothing to " + verb);
    if (verb == "2006")
    {
        original();
        return true;
    }
    if (verb == "put")
    {
        std::string what;
        float       x, z, round = 0.0f, high = 1e9f;
        if (!(in >> what >> x >> z))
            return no("put WHAT X Z [TURNED] [HIGH]");
        in >> round >> high;
        float at[4] = { x, 0.0f, z, 1.0f };
        if (const DogActor *she = g_magSystem.m_scene.m_pc.m_actor; she != nullptr)
            at[1] = she->m_trans[1];
        if (high < 1e8f)
            at[1] = -high;
        else if (g_gamMan.pickSectaCell(at, 0) != nullptr)
            at[1] = g_gamMan.getFloorY(at);
        const int id = add(what, at, round);
        *more = text("  thing %d\n", id);
        std::string why;
        return id == 0 ? no("there is no " + what) : kept(&why) ? true : no(why);
    }
    int number = 0;
    if (verb == "hide" || verb == "back" || verb == "take")
    {
        std::string why;
        if (!(in >> number))
            return no(verb + " which piece?");
        if (verb == "take")
        {
            const int id = moveOld(number);
            *more = text("  thing %d\n", id);
            for (const Piece &p : pieces())
                if (id == 0 && p.number == number && !p.why.empty())
                    return no(p.why);
            return id != 0 ? true : no("this piece can't be taken");
        }
        for (const Piece &p : pieces())
            if (p.number == number && !p.why.empty() && verb == "hide")
                return no(p.why);
        return !hideOld(number, verb == "hide") ? no("this piece can't be hidden, or isn't") : kept(&why) ? true : no(why);
    }
    in >> number;
    const Thing *there = find(number);
    if (there == nullptr)
        return no("on, off, view, show, put, move, turn, high, size, light, blocks, free, settle, away, hide, back, take, undo, redo, 2006, pieces, text, facts, lost, look, write, folder; a thing by its number");
    Thing       t = *there;
    std::string word;
    if (verb == "away")
        return remove(number);
    if (verb == "move")
        in >> t.at[0] >> t.at[2];
    else if (verb == "turn")
        in >> t.turn[0] >> t.turn[1] >> t.turn[2];
    else if (verb == "high")
    {
        in >> t.at[1];
        t.at[1] = -t.at[1];
        t.free = true;
    }
    else if (verb == "size")
        in >> t.size;
    else if (verb == "light")
        in >> t.light;
    else if (verb == "blocks")
    {
        in >> word;
        t.blocks = word == "yes" ? BLOCKS : word == "no" ? PASSES : BY_SIZE;
    }
    else if (verb == "settle")
        t = settled(t, nullptr);
    else if (verb == "called")
        std::getline(in, t.name);
    else
        return no("I don't know \"build " + verb + "\"");
    change(t);
    std::string why;
    if (verb == "settle")
        *more = text("  at %.0f %.0f turned %.0f\n", t.at[0], t.at[2], t.turn[0]);
    return kept(&why) ? true : no(why);
}
} // namespace ror15::furnish
