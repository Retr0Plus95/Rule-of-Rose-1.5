/* The treasure hunt, tried out (hunt.h). */
#include "ror15/hunt.h"

#include "ror15/child.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/ror15.h"
#include "ror15/seize.h"
#include "ror15/ui/ui.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace ror15::hunt
{
namespace
{
constexpr float SECOND = 30.0f;
const bool      s_log = std::getenv("ROR15_LOG") != nullptr;

/* ---- the lines of the file ---- */
struct Giggle                                                   /* in this room it comes from there */
{
    int        room = 0;
    float      at[3] = {}, loud = 90.0f;
    yard::When when;
};
struct Map                                                      /* where the house lies on the paper: a part of it, 0 to 1, and the same in cm */
{
    std::string      picture;
    float            left = 0.0f, right = 1.0f, top = 0.0f, bottom = 1.0f, x0 = 0.0f, x1 = 1.0f, z0 = 0.0f, z1 = 1.0f, high = 0.08f;
};
struct Room                                                     /* every room counts from a zero of its own: where that lies in the house */
{
    int   room = 0;
    float x = 0.0f, z = 0.0f;
};
struct Other                                                    /* with her in this room somebody else stands there on the paper */
{
    int         room = 0;
    float       x = 0.0f, z = 0.0f;
    bool        near = false;                                   /* counted from her */
    yard::When  when;
};
struct
{
    std::vector<Giggle>      giggles;
    std::vector<Map>         maps;
    std::vector<Room>        rooms;
    std::vector<Other>       others;
    std::vector<std::string> laughs;
    std::map<std::string, float> numbers = { { "giggle_first", 2.0f }, { "giggle_every", 20.0f }, { "giggle_until", 40.0f }, { "giggle_near", 150.0f }, { "giggle_far", 1700.0f }, { "giggle_sides", 14.0f }, { "giggle_behind", 5.0f } };
} s_all;
const auto s_none = s_all.numbers;

/* ---- the giggle ---- */
struct
{
    int           room = -1, which = -1, wait = 0, next = 0, times = 0;
    const Giggle *from = nullptr;
} s_giggle;

float number(const char *name) { return s_all.numbers.at(name); }

int chance(int below)                                           /* not the game's own dice: with them everything else would come differently */
{
    static unsigned s_dice = 20061u;
    s_dice = s_dice * 1103515245u + 12345u;
    return (int)((s_dice >> 16) % (unsigned)std::max(below, 1));
}

const Giggle *giggles()
{
    for (const Giggle &g : s_all.giggles)
        if (g.room == g_gamMan.getWrdNo() && yard::holds(g.when))
            return &g;
    return nullptr;
}

/* She has a quiet moment: she can walk, reads nothing, and nobody hunts her upstairs. */
bool quiet()
{
    return !yard::looks() && !sceneRuns() && (int)g_magSystem.m_scene.m_menu_id == -1 && gameStep() - controlFrame() < 6 && g_gamMan.isMsgBusy() == 0;
}

void giggling()
{
    const Giggle *now = on() ? giggles() : nullptr;
    if (now != s_giggle.from || g_gamMan.getWrdNo() != s_giggle.room)
    {
        s_giggle.from = now, s_giggle.room = g_gamMan.getWrdNo();
        s_giggle.wait = (int)(number("giggle_first") * SECOND);
    }
    if (now == nullptr || s_all.laughs.empty())
        return;
    if (!quiet())
    {
        s_giggle.wait = std::max(s_giggle.wait, (int)SECOND);
        return;
    }
    if (ears::sounds(s_giggle.which) || --s_giggle.wait > 0)
        return;
    ears::How how;
    how.loud = now->loud, how.near = number("giggle_near"), how.far = number("giggle_far"), how.sides = number("giggle_sides"), how.behind = number("giggle_behind");
    const std::string &names = s_all.laughs[(std::size_t)s_giggle.next++ % s_all.laughs.size()];
    s_giggle.which = ears::plays(names, now->at, how);
    s_giggle.times += s_giggle.which >= 0;
    s_giggle.wait = (int)(number("giggle_every") * SECOND) + chance((int)((number("giggle_until") - number("giggle_every")) * SECOND));
    if (s_log)
        std::fprintf(stderr, "ror15hunt %d somebody giggles in %d at %.0f %.0f: %s\n", gameStep(), now->room, (double)now->at[0], (double)now->at[2], s_giggle.which >= 0 ? names.c_str() : "nothing to be heard");
}

/* ---- what takes her hand ---- */
child::Body s_arm;

/* ---- the map ---- */
struct
{
    bool        out = false, she = false, other = false;
    float       her[2] = {}, him[2] = {};
    int         times = 0;
} s_map;

/* The papers come out: from now until they are folded again everybody stands still on them. */
void unfolds(const Map &map)
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    s_map.out = true;
    s_map.times++;
    const int room = g_gamMan.getWrdNo();
    const auto r = std::find_if(s_all.rooms.begin(), s_all.rooms.end(), [&](const Room &one) { return one.room == room; });
    s_map.she = she != nullptr && r != s_all.rooms.end();
    if (s_map.she)
        s_map.her[0] = std::clamp(she->m_trans[0] + r->x, std::min(map.x0, map.x1), std::max(map.x0, map.x1)), s_map.her[1] = std::clamp(she->m_trans[2] + r->z, std::min(map.z0, map.z1), std::max(map.z0, map.z1));
    const auto o = std::find_if(s_all.others.begin(), s_all.others.end(), [&](const Other &one) { return one.room == room && yard::holds(one.when); });
    s_map.other = o != s_all.others.end();
    if (s_map.other)
        s_map.him[0] = o->x + (o->near ? s_map.her[0] : 0.0f), s_map.him[1] = o->z + (o->near ? s_map.her[1] : 0.0f);
}

void figure(ImDrawList *draw, const char *name, const Map &map, const float *where, const std::function<ImVec2(float, float)> &at, float high, float alpha)
{
    ImTextureData *t = ui::photo(yard::folder() + name + ".png");
    if (t == nullptr)
        return;
    const ImVec2 c = at(map.left + (where[0] - map.x0) / (map.x1 - map.x0) * (map.right - map.left), map.top + (where[1] - map.z0) / (map.z1 - map.z0) * (map.bottom - map.top));
    const float  y = high * map.high * 0.5f, x = y * (float)t->Width / (float)t->Height;
    draw->AddImage(t->GetTexRef(), ImVec2(c.x - x, c.y - y), ImVec2(c.x + x, c.y + y), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, (int)(alpha * 255.0f)));
}
} // namespace

bool on()
{
    return feel().hunt_tries > 0.0f && feel().backyard != 0.0f && feel().own_rooms != 0.0f;
}

void clears()
{
    s_all.giggles.clear();
    s_all.maps.clear();
    s_all.rooms.clear();
    s_all.others.clear();
    s_all.laughs.clear();
    s_all.numbers = s_none;
    s_giggle.from = nullptr;
}

bool reads(const std::string &kind, std::istringstream &in)
{
    if (kind == "giggle")
    {
        Giggle g;
        if (!(in >> g.room) || !yard::place(in, g.at) || !(in >> g.loud) || !yard::when(in, &g.when))
            return false;
        s_all.giggles.push_back(g);
        return true;
    }
    if (kind == "giggles")
    {
        for (std::string names; in >> names;)
            s_all.laughs.push_back(names);
        return !s_all.laughs.empty();
    }
    if (kind == "map")
    {
        Map m;
        if (!(in >> m.picture >> m.left >> m.right >> m.top >> m.bottom >> m.x0 >> m.x1 >> m.z0 >> m.z1 >> m.high))
            return false;
        s_all.maps.push_back(m);
        return true;
    }
    if (kind == "plan")
    {
        Room r;
        if (!(in >> r.room >> r.x >> r.z))
            return false;
        s_all.rooms.push_back(r);
        return true;
    }
    if (kind == "other")
    {
        Other       o;
        std::string where;
        in >> o.room >> std::ws;
        if (in.peek() == 'n')
            in >> where, o.near = where == "near";
        if (!(in >> o.x >> o.z) || !yard::when(in, &o.when))
            return false;
        s_all.others.push_back(o);
        return true;
    }
    const auto known = s_all.numbers.find(kind);
    return known != s_all.numbers.end() && in >> known->second;
}

void folds()
{
    s_map.out = false;
}

void onPaper(ImDrawList *draw, const std::string &picture, const std::function<ImVec2(float, float)> &at, float high, float alpha)
{
    const auto map = std::find_if(s_all.maps.begin(), s_all.maps.end(), [&](const Map &m) { return m.picture == picture; });
    if (map == s_all.maps.end() || !on())
        return;
    if (!s_map.out)
        unfolds(*map);
    if (s_map.other)
        figure(draw, "figure-other", *map, s_map.him, at, high, alpha);
    if (s_map.she)
        figure(draw, "figure-she", *map, s_map.her, at, high, alpha);
}

void forgets()
{
    s_giggle = {};
    s_map.times = 0;
}

void leaves()
{
    s_giggle.room = -1;
    folds();
}

void step()
{
    ears::step();
    static int s_last = -1;
    if (gameStep() == s_last)
        return;
    s_last = gameStep();
    if (seize::busy() && !on())                                 /* the switch went off while something had her */
        seize::ends();
    if (g_gamMan.m_chapter != 1 || g_gamMan.m_pcPtr == nullptr || g_magSystem.m_scene.m_pc.m_actor == nullptr)
        return;
    giggling();
}

bool order(std::istringstream &in, std::string *more)
{
    std::string verb;
    in >> verb;
    if (verb == "giggle")                                       /* now, and not in a while */
        s_giggle.wait = 0;
    else if (verb == "shows")                                   /* any figure of the disc, to look at it: NAME X Z HIGH TURN [MOVE [FRAME]] */
    {
        std::string name, move;
        float       x = 0, z = 0, high = 0, turn = 0, frame = -1.0f;
        if (!(in >> name >> x >> z >> high >> turn))
            return s_arm.goes(), true;
        const float at[3] = { x, -high, z };
        if (!s_arm.comes(name, at, turn / 57.29578f))
            return *more = "there is no figure " + name, false;
        DogActor *a = s_arm.actor();
        for (int i = 0; i < a->m_max_motion; i++)
            if (a->m_motion_data[i].m_i3m_root != nullptr)
                *more += std::string(a->getMotionName(i)) + " " + std::to_string((int)a->getMotionLength(i)) + "  ";
        if (in >> move)
        {
            const int no = a->getMotionNoByName(move.c_str());
            if (no < 0)
                return false;
            in >> frame;
            a->changeMotion(frame < 0.0f ? 1.0f / 60.0f : 0.0f, no, 1, -1, 0);
            if (frame >= 0.0f)
                a->setMotionTime(frame);
        }
        std::fprintf(stderr, "ror15hunt %s: %s\n", name.c_str(), more->c_str());
        more->clear();
    }
    else if (verb == "sound")                                   /* a sound at a place round her, by ours or as 2006 reckons it: for tools/ears.py */
    {
        std::string name, how;
        float       degrees = 0.0f, far = 300.0f, way = 0.0f;
        const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
        if (!(in >> name >> degrees >> far) || she == nullptr)
            return *more = "yard hunt sound NAME DEGREES CM [2006]", false;
        viewRotY(&way);
        way += degrees / 57.29578f;                             /* 0: straight on in the picture, 90: to the right */
        float at[4] = { she->m_trans[0] + std::sin(way) * far, she->m_trans[1] - 145.0f, she->m_trans[2] + std::cos(way) * far, 1.0f };
        ears::quiet();
        if (in >> how)
            return g_gamMan.m_sndMan.playSEByName(name.c_str(), true, at) >= 0;
        ears::How h;
        h.near = number("giggle_near"), h.far = number("giggle_far"), h.sides = number("giggle_sides"), h.behind = number("giggle_behind");
        return ears::plays(name, at, h) >= 0;
    }
    else
        return *more = "yard hunt giggle | sound NAME DEGREES CM [2006]", false;
    return true;
}

void facts(std::map<std::string, std::string> *f)
{
    (*f)["hunt.giggles"] = std::to_string(s_giggle.times);
    (*f)["hunt.giggling"] = ears::sounds(s_giggle.which) ? "yes" : "no";
    (*f)["hunt.next"] = std::to_string(s_giggle.from != nullptr ? s_giggle.wait : -1);
    (*f)["hunt.map"] = s_map.out ? "out" : "folded";
    (*f)["hunt.unfolded"] = std::to_string(s_map.times);
    const auto place = [](bool there, const float *at) { return there ? std::to_string((int)std::lround(at[0])) + " " + std::to_string((int)std::lround(at[1])) : std::string("nowhere"); };
    (*f)["hunt.she"] = place(s_map.she, s_map.her);
    (*f)["hunt.other"] = place(s_map.other, s_map.him);
}
} // namespace ror15::hunt
