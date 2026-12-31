/* What calls her in the treasure hunt, and its map (hunt.h). */
#include "ror15/hunt.h"

#include "ror15/child.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/hide.h"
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
struct Call                                                     /* she comes in, and after a moment something is heard, once or a few times */
{
    int         room = 0;
    float       at[3] = {}, loud = 90.0f, after = 1.0f, every = 1.0f, again = 0.0f, pitch = 1.0f;    /* again: seconds until the whole of it comes anew while she stays; 0: once */
    int         times = 1, gives = -1;                          /* a word when it is over: then it was heard once and for all */
    std::string sounds;
    yard::When  when;
    bool        loops = false;                                  /* the sound itself goes on and on: until the reason is gone, or she is */
    int         left = -1, wait = 0, sounds_ = -1;              /* now */
};
struct Map                                                      /* where the house lies on the paper: a part of it, 0 to 1, and the same in cm */
{
    std::string      picture;
    float            left = 0.0f, right = 1.0f, top = 0.0f, bottom = 1.0f, x0 = 0.0f, x1 = 1.0f, z0 = 0.0f, z1 = 1.0f, high = 0.08f;
};
struct Stays                                                    /* somebody who doesn't walk about on it any more */
{
    std::string picture;
    float       at[2] = {};
    yard::When  when;
};
struct Drew                                                     /* the poster remembers: this has happened to her, and somebody has drawn it on the map */
{
    std::string picture;
    float       at[2] = {}, high = 0.1f;                        /* parts of the paper: its middle; how high it is */
    yard::When  when;
    bool        there = false;                                  /* since the papers came out */
};
struct Room                                                     /* every room counts from a zero of its own: where that lies in the house */
{
    int   room = 0;
    float x = 0.0f, z = 0.0f;
};
struct Attic                                                    /* a room upstairs has a place of its own on the paper: parts of it, 0 to 1, for these cm of the room. Across the paper lies its z, down lies its x */
{
    int   room = 0;
    float left = 0.0f, right = 0.0f, top = 0.0f, bottom = 0.0f, across[2] = {}, down[2] = {};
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
    std::vector<Call>        calls;
    std::vector<Map>         maps;
    std::vector<Room>        rooms;
    std::vector<Other>       others;
    std::vector<Attic>       attics;
    std::string              upstairs;                          /* their drawing, and where it lies on the paper */
    float                    lies[4] = {}, high = 0.07f;
    std::vector<Stays>       stays;
    std::vector<Drew>        drew;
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

/* ---- what else is heard when she comes in ---- */
int s_in, s_inRoom = -1, s_called;                              /* steps in this room in which nothing kept her; how often something called, for the tests */
std::string s_last = "none";                                    /* and what it was */

void calls()
{
    if (g_gamMan.getWrdNo() != s_inRoom)
    {
        s_inRoom = g_gamMan.getWrdNo(), s_in = 0;
        for (Call &c : s_all.calls)
            c.left = -1;
    }
    for (Call &c : s_all.calls)
        if (c.sounds_ >= 0 && (!on() || c.room != s_inRoom || !yard::holds(c.when)))
            ears::ends(c.sounds_), c.sounds_ = -1;
    if (!on() || !quiet())
        return;
    s_in++;
    for (Call &c : s_all.calls)
    {
        if (c.room != s_inRoom || !yard::holds(c.when))
        {
            c.left = -1;                                        /* the reason is gone, or not there yet */
            continue;
        }
        if (c.left < 0)
            c.left = c.times, c.wait = (int)(c.after * SECOND);
        if (c.left == 0 || --c.wait > 0)
            continue;
        ears::How how;
        how.loud = c.loud, how.near = number("giggle_near"), how.far = number("giggle_far"), how.sides = number("giggle_sides"), how.behind = number("giggle_behind"), how.pitch = c.pitch;
        const int  which = ears::plays(c.sounds, c.at, how);
        const bool heard = which >= 0;
        if (c.loops)
            c.sounds_ = which;
        s_last = heard ? c.sounds : "nothing";
        s_called += heard;
        if (s_log)
            std::fprintf(stderr, "ror15hunt %d calls from %.0f %.0f: %s\n", gameStep(), (double)c.at[0], (double)c.at[2], heard ? c.sounds.c_str() : "nothing to be heard");
        c.wait = (int)(c.every * SECOND);
        if (c.left == 1 && c.gives >= 0)
            yard::has(c.gives);
        if (--c.left == 0 && c.again > 0.0f)
            c.left = c.times, c.wait = (int)(c.again * SECOND);
    }
}

/* ---- to look at any figure of the disc ("yard hunt shows ...") ---- */
child::Body s_arm;

/* ---- the map ---- */
struct
{
    bool        out = false, she = false, other = false;
    float       her[2] = {}, him[2] = {};
    int         times = 0;
    bool        up = false, sheUp = false, himUp = false;       /* the rooms upstairs are on it; and who is there: parts of the paper */
    float       herUp[2] = {}, hisUp[2] = {};
} s_map;

bool upThere(int room, float x, float z, float *on)
{
    const auto a = std::find_if(s_all.attics.begin(), s_all.attics.end(), [&](const Attic &one) { return one.room == room; });
    if (a == s_all.attics.end())
        return false;
    const auto part = [](float v, const float *of, float edge) { return std::clamp((v - of[0]) / (of[1] - of[0]), edge, 1.0f - edge); };
    on[0] = a->left + (a->right - a->left) * part(z, a->across, 0.12f);
    on[1] = a->top + (a->bottom - a->top) * part(x, a->down, std::min(s_all.high * 0.46f / (a->bottom - a->top), 0.5f));      /* the rooms are hardly higher than a figure: nobody stands with the feet in another one */
    return true;
}

/* The papers come out: from now until they are folded again everybody stands still on them. */
void unfolds(const Map &map)
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    s_map.out = true;
    s_map.times++;
    const int room = g_gamMan.getWrdNo();
    s_map.up = feel().map_upstairs != 0.0f && !s_all.upstairs.empty() && hide::letIn();
    s_map.sheUp = s_map.up && she != nullptr && upThere(room, she->m_trans[0], she->m_trans[2], s_map.herUp);
    s_map.himUp = false;
    if (int his = 0; s_map.up && hide::heard(&his, s_map.hisUp))
        s_map.himUp = upThere(his, s_map.hisUp[0], s_map.hisUp[1], s_map.hisUp);
    for (Drew &d : s_all.drew)
        d.there = feel().poster_remembers != 0.0f && yard::holds(d.when);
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
    return feel().backyard != 0.0f && feel().own_rooms != 0.0f;
}

void clears()
{
    s_all.giggles.clear();
    for (const Call &c : s_all.calls)
        if (c.sounds_ >= 0)
            ears::ends(c.sounds_);
    s_all.calls.clear();
    s_all.maps.clear();
    s_all.rooms.clear();
    s_all.others.clear();
    s_all.attics.clear();
    s_all.upstairs.clear();
    s_all.stays.clear();
    s_all.drew.clear();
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
    if (kind == "call")
    {
        Call c;
        if (!(in >> c.room) || !yard::place(in, c.at) || !(in >> c.loud >> c.sounds))
            return false;
        std::string rest;
        for (std::string word, what; in >> word;)
        {
            if (word == "loops")
            {
                c.loops = true;
                continue;
            }
            float *const number = word == "after" ? &c.after : word == "every" ? &c.every : word == "again" ? &c.again : word == "pitch" ? &c.pitch : nullptr;
            if (number != nullptr ? !(in >> *number) : word == "times" ? !(in >> c.times) : word == "gives" ? !(in >> what) || (c.gives = yard::wordNumber(what)) < 0 : (word != "if" && word != "unless") || !(in >> what))
                return false;
            if (word == "if" || word == "unless")
                rest += word + " " + what + " ";
        }
        std::istringstream when(rest);
        if (!yard::when(when, &c.when))
            return false;
        s_all.calls.push_back(c);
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
    if (kind == "stays")
    {
        Stays y;
        if (!(in >> y.picture >> y.at[0] >> y.at[1]) || !yard::when(in, &y.when))
            return false;
        s_all.stays.push_back(y);
        return true;
    }
    if (kind == "drew")
    {
        Drew d;
        if (!(in >> d.picture >> d.at[0] >> d.at[1] >> d.high) || !yard::when(in, &d.when))
            return false;
        s_all.drew.push_back(d);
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
    if (kind == "upstairs")
        return (bool)(in >> s_all.upstairs >> s_all.lies[0] >> s_all.lies[1] >> s_all.lies[2] >> s_all.lies[3] >> s_all.high);
    if (kind == "attic")
    {
        Attic a;
        if (!(in >> a.room >> a.left >> a.right >> a.top >> a.bottom >> a.across[0] >> a.across[1] >> a.down[0] >> a.down[1]) || a.across[0] == a.across[1] || a.down[0] == a.down[1])
            return false;
        s_all.attics.push_back(a);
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

float inHere() { return (float)s_in / SECOND; }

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
    const bool over = std::any_of(s_all.stays.begin(), s_all.stays.end(), [](const Stays &one) { return yard::holds(one.when); });      /* the game is over: whoever is on it now stays where the child has drawn them */
    const auto stands = [&](const char *name, const float *where, float tall) {
        if (ImTextureData *t = ui::photo(yard::folder() + name + ".png"); t != nullptr)
        {
            const ImVec2 c = at(where[0], where[1]);
            const float  y = high * tall * 0.5f, x = y * (float)t->Width / (float)t->Height;
            draw->AddImage(t->GetTexRef(), ImVec2(c.x - x, c.y - y), ImVec2(c.x + x, c.y + y), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, (int)(alpha * 255.0f)));
        }
    };
    if (s_map.up)
        if (ImTextureData *t = ui::photo(yard::folder() + s_all.upstairs + ".png"); t != nullptr)
            draw->AddImage(t->GetTexRef(), at(s_all.lies[0], s_all.lies[2]), at(s_all.lies[1], s_all.lies[3]), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, (int)(alpha * 255.0f)));
    if (s_map.himUp)
        stands("figure-boy", s_map.hisUp, s_all.high);
    if (s_map.sheUp && !over)
        stands("figure-she", s_map.herUp, s_all.high);
    for (const Drew &d : s_all.drew)
        if (d.there)
            stands(d.picture.c_str(), d.at, d.high);
    for (const Stays &s : s_all.stays)
        if (yard::holds(s.when))
            figure(draw, s.picture.c_str(), *map, s.at, at, high, alpha);
    if (over)
        return;
    if (s_map.other)
        figure(draw, "figure-other", *map, s_map.him, at, high, alpha);
    if (s_map.she)
        figure(draw, "figure-she", *map, s_map.her, at, high, alpha);
}

void forgets()
{
    s_giggle = {};
    s_inRoom = -1, s_called = 0, s_last = "none";
    s_map.times = 0;
}

void leaves()
{
    s_giggle.room = -1;
    s_inRoom = -1;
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
    calls();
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
    (*f)["hunt.called"] = std::to_string(s_called);
    (*f)["hunt.last"] = s_last;
    (*f)["hunt.map"] = s_map.out ? "out" : "folded";
    (*f)["hunt.unfolded"] = std::to_string(s_map.times);
    const auto place = [](bool there, const float *at) { return there ? std::to_string((int)std::lround(at[0])) + " " + std::to_string((int)std::lround(at[1])) : std::string("nowhere"); };
    (*f)["hunt.stays"] = std::to_string(std::count_if(s_all.stays.begin(), s_all.stays.end(), [](const Stays &s) { return yard::holds(s.when); }));
    std::string drew;
    for (const Drew &d : s_all.drew)
        if (d.there)
            drew += (drew.empty() ? "" : " ") + d.picture;
    (*f)["hunt.drew"] = drew.empty() ? "nothing" : drew;
    (*f)["hunt.she"] = place(s_map.she, s_map.her);
    (*f)["hunt.upstairs"] = s_map.up ? "drawn" : "no";
    const auto part = [](bool there, const float *at) { return there ? std::to_string((int)std::lround(at[0] * 1000.0f)) + " " + std::to_string((int)std::lround(at[1] * 1000.0f)) : std::string("nowhere"); };
    (*f)["hunt.she.up"] = part(s_map.sheUp, s_map.herUp);
    (*f)["hunt.he.up"] = part(s_map.himUp, s_map.hisUp);
    (*f)["hunt.other"] = place(s_map.other, s_map.him);
}
} // namespace ror15::hunt
