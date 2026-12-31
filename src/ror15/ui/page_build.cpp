/* The Build tab of the Play page: the game stands still, the camera flies with the mouse, and furniture is dragged from the strip of photos under the
 * picture into the room. What is in the room and the settings of the picked thing stand in the drawer. F4 goes between building and playing. Every change
 * that is good is written into the room's file at once (furnish.h). */
#include "ror15/home.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/furnish.h"
#include "ror15/ror15.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/slate.h"
#include "ror15/ui/ui.h"

#include "game/gamman.h"
#include "wrd/wrdsrv.h"

#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace ror15::ui
{
namespace
{
using furnish::Hit;
using furnish::Thing;

struct Known                                    /* what can be set down: things.py wrote it down */
{
    std::string what, group, words;
    float       size[3] = {};
};

struct { Hit::Kind kind = Hit::NOTHING; int number = 0; } s_pick;
struct
{
    bool        pressed = false, on = false, fresh = false;     /* the button is down; it moves; it came out of the strip */
    ImVec2      from, off;                                      /* where the button went down; from there to the foot of the thing */
    std::string carries;                                        /* out of the strip, not in the room yet */
    Thing       now;
} s_drag;
bool        s_snap = true, s_tabWas = true, s_first = true;
std::string s_group = "furniture";
char        s_search[40], s_name[60];
int         s_named;                            /* the thing whose name stands in the box */
std::string s_twice;                            /* a button that wants to be pressed twice */

const std::vector<Known> &known()
{
    static std::vector<Known>              s_known;
    static std::filesystem::file_time_type s_time;
    static Uint64                          s_looked;
    if (SDL_GetTicks() < s_looked + 2000 && s_looked != 0)
        return s_known;
    s_looked = SDL_GetTicks();
    const char       *folder = home::setting("ROR15_THINGS");
    const std::string path = std::string(folder != nullptr ? folder : "") + "/list.tsv";
    std::error_code   ec;
    const auto        time = std::filesystem::last_write_time(path, ec);
    if (ec || time == s_time)
        return s_known;
    s_time = time;
    s_known.clear();
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);)
    {
        std::istringstream row(line);
        Known              k;
        std::string        size;
        if (!std::getline(row, k.what, '\t') || !std::getline(row, k.group, '\t') || !std::getline(row, k.words, '\t') || k.group == "nothing")
            continue;
        row >> k.size[0] >> k.size[1] >> k.size[2];
        s_known.push_back(k);
    }
    return s_known;
}

std::string pictureOf(const std::string &what)
{
    std::string name = what;
    std::replace(name.begin(), name.end(), '/', '_');
    const char *folder = home::setting("ROR15_THINGS");
    return std::string(folder != nullptr ? folder : "") + "/pictures/" + name + ".png";
}

std::string wordsOf(const std::string &what)
{
    for (const Known &k : known())
        if (k.what == what)
            return k.words;
    return what.substr(0, what.find('/'));
}

std::string upper(std::string s)
{
    if (!s.empty())
        s[0] = (char)std::toupper((unsigned char)s[0]);
    return s;
}

std::string nameOf(const Thing &t)
{
    return upper(!t.name.empty() ? t.name : wordsOf(t.what));
}

/* "Sewing Room" for o2_old. */
std::string roomOf(const std::string &unit)
{
    static std::map<std::string, std::string> s_names;
    if (const auto it = s_names.find(unit); it != s_names.end())
        return it->second;
    std::string name = unit;
    for (int n = 0; n < 400; n++)
        if (const WrdEntry *e = g_wrdSrv.get(n); e != nullptr && e->m_name != nullptr && unit == e->m_name)
        {
            if (const std::string title = roomTitle(g_gamMan.m_chapter, n); !title.empty())
                name = title;
            break;
        }
    return s_names[unit] = name;
}

const Thing *thing(int id)
{
    for (const Thing &t : furnish::room().things)
        if (t.id == id)
            return &t;
    return nullptr;
}

const furnish::Piece *piece(int number)
{
    for (const furnish::Piece &p : furnish::pieces())
        if (p.number == number)
            return &p;
    return nullptr;
}

void pick(Hit::Kind kind, int number)
{
    s_pick = { kind, number };
    s_twice.clear();
}

void settle()                                   /* what is picked may be gone */
{
    if ((s_pick.kind == Hit::THING && thing(s_pick.number) == nullptr) || (s_pick.kind == Hit::OLD && (piece(s_pick.number) == nullptr || furnish::room().hidden.count(s_pick.number) != 0)))
        pick(Hit::NOTHING, 0);
}

/* After a change: can she still get everywhere? Then it is written down. */
bool good()
{
    std::string why;
    const bool  fine = furnish::kept(&why);
    if (!fine)
        tell(why, true);
    furnish::keep();
    settle();
    return fine;
}

void does(const Thing &t)
{
    furnish::change(t);
    good();
}

void undo(bool forward)
{
    if (forward ? furnish::redo() : furnish::undo())
        furnish::keep();
    settle();
}

void takeAway()
{
    if (s_pick.kind == Hit::THING && furnish::remove(s_pick.number))
        furnish::keep();
    if (s_pick.kind == Hit::OLD)
    {
        const furnish::Piece *p = piece(s_pick.number);
        if (p != nullptr && !p->why.empty())
            tell(p->why, true);
        else if (furnish::hideOld(s_pick.number, true))
            good();
    }
    settle();
}

/* In front of the camera, on what is seen there. */
void setDown(const std::string &what)
{
    float eye[3], way[3];
    if (!furnish::rayAt(0.5f, 0.6f, eye, way))
        return;
    Hit hit = furnish::look(eye, way);
    if (hit.kind == Hit::NOTHING)
        for (int k = 0; k < 3; k++)
            hit.at[k] = eye[k] + way[k] * 250.0f;
    furnish::oneStep(true);
    const int id = furnish::add(what, hit.at, 0.0f);
    if (id == 0)
        tell("This one can't be set down: there is no room left for its pictures, or it isn't on the disc.", true);
    else
    {
        Thing t = *thing(id);
        t.turn[0] = furnish::backTo(id, std::atan2(way[0], way[2]) * 57.29578f);
        t.free = !s_snap;
        furnish::change(s_snap ? furnish::settled(t, nullptr) : t);
        if (good())
            pick(Hit::THING, id);
    }
    furnish::oneStep(false);
}

/* ---- in the picture ---- */

bool inPicture(const float *p, ImVec2 a, ImVec2 b, ImVec2 *out)
{
    return debug::onScreen(p, a, b, out);
}

void drawBox(ImDrawList *draw, const furnish::Outline &o, ImVec2 a, ImVec2 b, ImU32 color, float width)
{
    if (!o.there)
        return;
    const auto line = [&](int i, int k) {
        ImVec2 p, q;
        if (inPicture(o.corners[(std::size_t)i].data(), a, b, &p) && inPicture(o.corners[(std::size_t)k].data(), a, b, &q))
            draw->AddLine(p, q, color, width);
    };
    for (int i = 0; i < 4; i++)
    {
        line(i, (i + 1) % 4);
        line(i + 4, (i + 1) % 4 + 4);
        line(i, i + 4);
    }
}

/* A small piece of slate with a word or two, over the picture. */
void drawWords(ImDrawList *draw, ImVec2 at, const std::string &words, ImU32 color, float u)
{
    if (slate::ready() && slate::knows(words))
    {
        slate::board(draw, ImVec2(at.x - 9.0f * u, at.y - 3.0f * u), ImVec2(at.x + slate::handWide(words, u) + 9.0f * u, at.y + (slate::LINE + 3.0f) * u), u, 0.92f);
        slate::hand(draw, at, u, words, color);
        return;
    }
    const ImVec2 size = ImGui::CalcTextSize(words.c_str());
    draw->AddRectFilled(ImVec2(at.x - 8.0f, at.y - 3.0f), ImVec2(at.x + size.x + 8.0f, at.y + size.y + 3.0f), IM_COL32(20, 14, 12, 205), 3.0f);
    draw->AddText(at, color, words.c_str());
}

/* The thing follows the mouse with its foot, where it was grabbed. */
void dragTo(ImVec2 m, ImVec2 a, ImVec2 b)
{
    float     eye[3], way[3];
    const int id = s_drag.now.id;
    if (!furnish::rayAt((m.x + s_drag.off.x - a.x) / (b.x - a.x), (m.y + s_drag.off.y - a.y) / (b.y - a.y), eye, way))
        return;
    const Hit hit = furnish::look(eye, way, id);
    if (hit.kind == Hit::NOTHING || hit.far > 4000.0f)
        return;
    Thing t = s_drag.now;
    std::copy_n(hit.at, 3, t.at);
    const bool wall = std::fabs(hit.normal[1]) < 0.5f;
    t.free = !s_snap;
    if (wall)                                   /* a little off it, so that the floor below is found */
        for (int k = 0; k < 3; k++)
            t.at[k] += hit.normal[k] * 6.0f;
    if (s_snap)
        t = furnish::settled(t, wall && furnish::hangs(id) ? hit.normal : nullptr);
    s_drag.now = t;
    furnish::shows(t);
}

void endDrag(bool keep)
{
    if (s_drag.on)
    {
        if (keep)
        {
            furnish::change(s_drag.now);
            good();
        }
        else
        {
            furnish::change(s_drag.now);
            furnish::takeBack();
        }
        furnish::oneStep(false);
        settle();
    }
    s_drag = {};
}

void beginDrag(ImVec2 m, ImVec2 a, ImVec2 b)
{
    if (!s_drag.carries.empty())
    {
        float eye[3], way[3];
        if (!furnish::rayAt((m.x - a.x) / (b.x - a.x), (m.y - a.y) / (b.y - a.y), eye, way))
            return;
        Hit hit = furnish::look(eye, way);
        if (hit.kind == Hit::NOTHING)
            for (int k = 0; k < 3; k++)
                hit.at[k] = eye[k] + way[k] * 250.0f;
        furnish::oneStep(true);
        const int id = furnish::add(s_drag.carries, hit.at, 0.0f);
        s_drag.carries.clear();
        if (id == 0)
        {
            furnish::oneStep(false);
            s_drag = {};
            tell("This one can't be set down: there is no room left for its pictures, or it isn't on the disc.", true);
            return;
        }
        pick(Hit::THING, id);
        s_drag.now = *thing(id);
        s_drag.now.turn[0] = furnish::backTo(id, std::atan2(way[0], way[2]) * 57.29578f);      /* its front to the camera */
        s_drag.off = ImVec2();
        s_drag.on = s_drag.fresh = true;
        return;
    }
    int id = s_pick.kind == Hit::THING ? s_pick.number : 0;
    if (s_pick.kind == Hit::OLD)
    {
        const furnish::Piece *p = piece(s_pick.number);
        if (p == nullptr || !p->why.empty())
        {
            tell(p != nullptr ? p->why : "This belongs to the house.", true);
            s_drag = {};
            return;
        }
        furnish::oneStep(true);
        id = furnish::moveOld(s_pick.number);
        pick(Hit::THING, id);
    }
    const Thing *t = thing(id);
    if (t == nullptr)
    {
        furnish::oneStep(false);
        s_drag = {};
        return;
    }
    furnish::oneStep(true);
    s_drag.now = *t;
    ImVec2 foot;
    s_drag.off = inPicture(t->at, a, b, &foot) ? ImVec2(foot.x - s_drag.from.x, foot.y - s_drag.from.y) : ImVec2();
    s_drag.on = true;
}

void flies(bool inside)
{
    const ImGuiIO &io = ImGui::GetIO();
    static bool    s_turns;
    if (inside && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        s_turns = true;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Right))
        s_turns = false;
    if (s_turns)
        furnish::turnView(-io.MouseDelta.x * 0.0036f, -io.MouseDelta.y * 0.0036f);
    if (io.WantTextInput || io.KeyCtrl || io.KeyAlt)
        return;
    const float step = std::min(io.DeltaTime, 0.05f) * (io.KeyShift ? 700.0f : 260.0f);
    const auto  held = [](ImGuiKey k) { return ImGui::IsKeyDown(k) ? 1.0f : 0.0f; };
    furnish::fly((held(ImGuiKey_W) - held(ImGuiKey_S)) * step, (held(ImGuiKey_D) - held(ImGuiKey_A)) * step, (held(ImGuiKey_E) - held(ImGuiKey_Q)) * step);
    if (inside && io.MouseWheel != 0.0f && !s_drag.on)
        furnish::fly(io.MouseWheel * 45.0f, 0.0f, 0.0f);
}

void keys()
{
    const ImGuiIO &io = ImGui::GetIO();
    if (io.WantTextInput)
        return;
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z))
        undo(io.KeyShift);
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y))
        undo(true);
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) && !s_drag.on)
        takeAway();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        s_drag.on || !s_drag.carries.empty() ? endDrag(false) : pick(Hit::NOTHING, 0);
    const float turns = (ImGui::IsKeyPressed(ImGuiKey_R) ? 1.0f : 0.0f) * (io.KeyShift ? -15.0f : 15.0f) + (s_drag.on ? io.MouseWheel * (s_snap ? 15.0f : 3.0f) : 0.0f);
    if (turns != 0.0f && s_drag.on)
    {
        s_drag.now.turn[0] = std::remainder(s_drag.now.turn[0] + turns, 360.0f);
        furnish::shows(s_drag.now);
    }
    else if (const Thing *t = s_pick.kind == Hit::THING ? thing(s_pick.number) : nullptr; t != nullptr && !io.KeyCtrl)
    {
        Thing now = *t;
        now.turn[0] = std::remainder(now.turn[0] + turns, 360.0f);
        const float by = io.KeyShift ? 10.0f : 2.0f;
        const float aside = (ImGui::IsKeyPressed(ImGuiKey_RightArrow) ? by : 0.0f) - (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) ? by : 0.0f);
        const float away = (ImGui::IsKeyPressed(ImGuiKey_UpArrow) ? by : 0.0f) - (ImGui::IsKeyPressed(ImGuiKey_DownArrow) ? by : 0.0f);
        float       eye[3], way[3];
        if ((aside != 0.0f || away != 0.0f) && furnish::rayAt(0.5f, 0.5f, eye, way))
        {
            const float flat = std::max(std::hypot(way[0], way[2]), 0.001f), x = way[0] / flat, z = way[2] / flat;
            now.at[0] += x * away - z * aside;
            now.at[2] += z * away + x * aside;
        }
        if (now.turn[0] != t->turn[0] || now.at[0] != t->at[0] || now.at[2] != t->at[2])
            does(now);
    }
}

void quiet(const char *text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, crayon::FADED);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

/* ---- the drawer ---- */

void drawPicked()
{
    if (s_pick.kind == Hit::OLD)
    {
        const furnish::Piece *p = piece(s_pick.number);
        slate::title(upper(p->words).c_str());
        if (!p->why.empty())
        {
            ImGui::TextWrapped("%s", p->why.c_str());
            return;
        }
        quiet("It stands here since 2006. Drag it in the picture to move it.");
        if (crayon::button("Take it away"))
            takeAway();
        return;
    }
    const Thing *t = s_pick.kind == Hit::THING ? thing(s_pick.number) : nullptr;
    if (t == nullptr)
    {
        quiet("Click on something in the picture, or drag a photo from below into the room.");
        return;
    }
    slate::title(nameOf(*t).c_str());
    if (furnish::missing(t->id))
        ImGui::TextWrapped("Its model isn't there. It shows up as soon as it is made again.");
    static Thing s_now;                         /* while a slider moves, only the picture follows */
    static bool  s_held;
    if (!s_held)
        s_now = *t;
    if (s_named != t->id)
    {
        s_named = t->id;
        SDL_strlcpy(s_name, t->name.c_str(), sizeof(s_name));
    }
    bool       done = false, moves = false;
    const auto slide = [&](const char *label, float *value, float low, float high, const char *help) {
        const float was = *value;
        done = crayon::slider(label, value, low, high, help) || done;
        moves = moves || *value != was;
    };
    slide("Turned", &s_now.turn[0], -180.0f, 180.0f, "In degrees. R in the picture turns it too, by 15");
    float high = -s_now.at[1];
    const float floor = -t->at[1];
    slide("Height", &high, std::floor(floor - 100.0f), std::floor(floor + 250.0f), "Where its foot is, in cm");
    if (-high != s_now.at[1])
    {
        s_now.at[1] = -high;
        s_now.free = true;
    }
    slide("Size", &s_now.size, 0.3f, 2.5f, nullptr);
    slide("Light", &s_now.light, 0.2f, 3.0f, "A piece out of another room brings the light that was painted on it there");
    if (!s_snap)
    {
        slide("Nods", &s_now.turn[1], -90.0f, 90.0f, "Forward or back, in degrees");
        slide("Leans", &s_now.turn[2], -90.0f, 90.0f, "To the side, in degrees");
    }
    if (moves)
    {
        s_held = true;
        furnish::shows(s_now);
    }
    if (done || (s_held && !ImGui::IsAnyItemActive()))
    {
        s_held = false;
        does(s_now);
        return;
    }
    bool stops = t->blocks == furnish::BLOCKS || (t->blocks == furnish::BY_SIZE && furnish::stops(t->id));
    if (crayon::tick("She can't walk through it", &stops))
    {
        Thing now = *t;
        now.blocks = stops ? furnish::BLOCKS : furnish::PASSES;
        does(now);
        return;
    }
    if (crayon::button("Take it away"))
    {
        takeAway();
        return;
    }
    ImGui::SameLine();
    if (crayon::button("One more"))
    {
        Thing now = *t;
        furnish::oneStep(true);
        now.at[0] += 40.0f;
        if (const int id = furnish::add(now.what, now.at, now.turn[0]); id != 0)
        {
            now.id = id;
            now.old = -1;
            furnish::change(now);
            if (good())
                pick(Hit::THING, id);
        }
        furnish::oneStep(false);
        return;
    }
    if (t->old >= 0 && crayon::button("Back to its place of 2006"))
    {
        const int old = t->old;
        furnish::hideOld(old, false);
        good();
        pick(Hit::OLD, old);
        return;
    }
    if (crayon::field("##name", "A name of your own", s_name, sizeof(s_name)) || (ImGui::IsItemDeactivatedAfterEdit() && t->name != s_name))
    {
        Thing now = *t;
        now.name = s_name;
        does(now);
    }
}

void drawInRoom()
{
    const furnish::Room &room = furnish::room();
    int                  gone = 0;
    for (const int piece : room.hidden)
        gone += std::none_of(room.things.begin(), room.things.end(), [&](const Thing &t) { return t.old == piece; });
    slate::title("In this room");
    if (room.empty())
        quiet("Nothing is changed. Everything stands as in 2006.");
    for (const Thing &t : room.things)
        if (crayon::row(("##thing" + std::to_string(t.id)).c_str(), furnish::missing(t.id) ? crayon::BROKEN : crayon::NO_MARK, nameOf(t), "", t.old >= 0 ? "moved" : "", s_pick.kind == Hit::THING && s_pick.number == t.id))
        {
            pick(Hit::THING, t.id);
            return;
        }
    if (gone > 0)
        for (const int number : std::set<int>(room.hidden))
        {
            const furnish::Piece *p = piece(number);
            if (p == nullptr || std::any_of(room.things.begin(), room.things.end(), [&](const Thing &t) { return t.old == number; }))
                continue;
            if (crayon::row(("##gone" + std::to_string(number)).c_str(), crayon::NO_MARK, upper(p->words), "", "put back", false))
            {
                furnish::hideOld(number, false);
                good();
                return;
            }
        }
    if (room.empty())
        return;
    const bool sure = s_twice == "2006";
    if (crayon::button(sure ? "Yes, everything back##2006" : "As in 2006##2006", sure))
    {
        if (sure)
        {
            furnish::original();
            furnish::keep();
            pick(Hit::NOTHING, 0);
            tell("The room is as it was in 2006. Undo brings your things back.", false);
        }
        s_twice = sure ? "" : "2006";
    }
}

/* ---- the strip under the game ---- */

void drawPhoto(const std::string &what, const std::string &words, bool gone, float high)
{
    const float  wide = high * 1.33f;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::PushID(what.c_str());
    ImGui::InvisibleButton("##photo", ImVec2(wide, high + 20.0f));
    const bool hot = ImGui::IsItemHovered(), pressed = ImGui::IsItemActivated(), clicked = ImGui::IsItemDeactivated() && hot && !s_drag.on;
    ImGui::PopID();
    crayon::spotAt(("photo " + what).c_str(), at, ImVec2(at.x + wide, at.y + high));
    if (ImGui::IsItemVisible())
    {
        ImDrawList *draw = ImGui::GetWindowDrawList();
        const ImVec2   p(at.x + 7.0f, at.y + 7.0f), q(at.x + wide - 7.0f, at.y + high - 5.0f);
        if (ImTextureData *image = photo(pictureOf(what)); image != nullptr)
            draw->AddImage(image->GetTexRef(), p, q, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32(255, 255, 255, gone ? 90 : hot ? 255 : 220));
        slate::frame(draw, p, q, 1.0f, hot ? slate::BRIGHT : slate::faded(slate::CHALK, gone ? slate::DIM : 0.8f), (int)(ImGui::GetID(what.c_str()) % 97), hot);
        const std::string name = gone ? words + " (gone)" : words;
        const ImVec2      size = ImGui::CalcTextSize(name.c_str());
        ImGui::PushClipRect(at, ImVec2(at.x + wide, at.y + high + 20.0f), true);
        draw->AddText(ImVec2(at.x + std::max(2.0f, (wide - size.x) * 0.5f), at.y + high), gone ? slate::PENCIL : hot ? crayon::CHALK : crayon::SOFT, name.c_str());
        ImGui::PopClipRect();
    }
    if (pressed)
    {
        s_drag = {};
        s_drag.carries = what;
        s_drag.from = ImGui::GetIO().MousePos;
    }
    if (clicked)
    {
        s_drag = {};
        setDown(what);
    }
}

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

bool ready()
{
    return furnish::building() && furnish::ready();
}

bool shown()
{
    return drawer().open && buildTab();
}
} // namespace

/* Once a frame, on the Play page or not: F4, and what opening and shutting the tab does. */
void buildKeys(bool play)
{
    static bool s_waits;                        /* opened before she was in a room: it begins as soon as she is */
    const bool  now = play && shown(), key = !ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F4, false);
    if (s_first)                                /* the last time's tab lies open: that starts nothing */
    {
        s_first = false;
        s_tabWas = now;
    }
    if (key && furnish::building())
    {
        endDrag(false);
        furnish::build(false);
    }
    else if (key || (now && !s_tabWas))
    {
        if (!now)
            openDrawer("Build");
        s_waits = true;
        s_tabWas = true;
    }
    if (int chapter, room; s_waits && here(&chapter, &room) && furnish::ready())
    {
        s_waits = false;
        furnish::build(true);
    }
    s_waits = s_waits && (now || key);
    if (key)
        return;
    if (!now && s_tabWas && furnish::building())
    {
        endDrag(false);
        furnish::build(false);
    }
    s_tabWas = now;
    if (furnish::building() && !furnish::ready())      /* another room, or the title */
        furnish::build(false);
}

void drawBuild()
{
    int chapter = 0, room = 0;
    if (!here(&chapter, &room))
    {
        quiet("As soon as she is in a room, you can build there.");
        return;
    }
    settle();
    ImGui::TextWrapped("%s", roomWords(chapter, room).c_str());
    if (crayon::button(furnish::building() ? "Try it (F4)##go" : "Build here (F4)##go", true, -1.0f))
    {
        endDrag(false);
        furnish::build(!furnish::building());
    }
    bool on = feel().own_rooms != 0.0f;
    if (crayon::tick("Our furniture in the rooms", &on))
    {
        editFeel().own_rooms = on ? 1.0f : 0.0f;
        saveFeel();
    }
    if (!on)
    {
        quiet("Off: every room is as it was in 2006.");
        return;
    }
    if (!furnish::building())
    {
        quiet("The game goes on. She stands where she stood.");
        return;
    }
    ImGui::BeginDisabled(!furnish::canUndo());
    if (crayon::button("Undo"))
        undo(false);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!furnish::canRedo());
    if (crayon::button("Redo"))
        undo(true);
    ImGui::EndDisabled();
    crayon::tick("Snap to floor and walls", &s_snap);
    static char        s_called[41];             /* how the room is called: the game writes it when she comes in, in the letters of 2006 */
    static std::string s_was = "?";
    if (const std::string own = furnish::room().name; own != s_was && !ImGui::GetIO().WantTextInput)
    {
        SDL_strlcpy(s_called, own.c_str(), sizeof(s_called));
        s_was = own;
    }
    if (crayon::field("##roomname", ("Called \"" + roomTitle(chapter, room) + "\". Another name?").c_str(), s_called, sizeof(s_called)) || ImGui::IsItemDeactivatedAfterEdit())
        if (furnish::room().name != s_called)
        {
            furnish::called(s_called);
            furnish::keep();
            s_was = s_called;
        }
    if (ImGui::BeginChild("##build", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoNav))
    {
        drawPicked();
        settle();
        drawInRoom();
        slate::title("How it goes");
        quiet("Right mouse button: look around. W A S D: fly, E and Q: up and down, Shift: faster. Left: pick and drag, the wheel turns what you drag. Delete: away. Ctrl+Z: undo.");
    }
    ImGui::EndChild();
}

/* The mouse in the picture, and what is drawn over it. */
void drawBuilding(ImVec2 a, ImVec2 b)
{
    if (!ready() || !shown())
        return;
    const ImGuiIO &io = ImGui::GetIO();
    const ImVec2   m = io.MousePos;
    const bool     over = m.x > a.x && m.x < b.x && m.y > a.y && m.y < b.y, inside = over && !io.WantCaptureMouse;
    ImDrawList    *draw = ImGui::GetBackgroundDrawList();
    flies(inside);
    keys();
    Hit hot;
    if (float eye[3], way[3]; inside && !s_drag.on && s_drag.carries.empty() && furnish::rayAt((m.x - a.x) / (b.x - a.x), (m.y - a.y) / (b.y - a.y), eye, way))
        hot = furnish::look(eye, way);
    if (inside && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        pick(hot.kind == Hit::THING || hot.kind == Hit::OLD ? hot.kind : Hit::NOTHING, hot.number);
        s_drag = {};
        s_drag.pressed = s_pick.kind != Hit::NOTHING;
        s_drag.from = m;
    }
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        const bool far = std::hypot(m.x - s_drag.from.x, m.y - s_drag.from.y) > 5.0f;
        if (!s_drag.on && ((s_drag.pressed && far) || (!s_drag.carries.empty() && over)))
            beginDrag(m, a, b);
        if (s_drag.on && over)
            dragTo(m, a, b);
    }
    else if (s_drag.on || s_drag.pressed || !s_drag.carries.empty())
        endDrag(over || !s_drag.fresh);

    draw->PushClipRect(a, b, true);
    if (hot.kind == Hit::OLD || hot.kind == Hit::THING)
    {
        const furnish::Piece *p = hot.kind == Hit::OLD ? piece(hot.number) : nullptr;
        const Thing          *t = hot.kind == Hit::THING ? thing(hot.number) : nullptr;
        drawBox(draw, p != nullptr ? furnish::outlineOld(hot.number) : furnish::outline(hot.number), a, b, crayon::faded(crayon::CHALK, 0.55f), 1.0f);
        drawWords(draw, ImVec2(m.x + 16.0f, m.y + 12.0f), p != nullptr ? upper(p->words) : t != nullptr ? nameOf(*t) : "", slate::BRIGHT, 1.2f);
    }
    if (s_pick.kind != Hit::NOTHING)
        drawBox(draw, s_pick.kind == Hit::OLD ? furnish::outlineOld(s_pick.number) : furnish::outline(s_pick.number), a, b, crayon::YELLOW, 1.8f);
    for (const Thing &t : furnish::room().things)       /* for the click tests: where it is in the picture */
        if (const furnish::Outline o = furnish::outline(t.id); o.there)
        {
            float  middle[3] = {};
            ImVec2 at;
            for (const auto &corner : o.corners)
                for (int k = 0; k < 3; k++)
                    middle[k] += corner[(std::size_t)k] / 8.0f;
            if (inPicture(middle, a, b, &at))
                crayon::spotAt(("thing " + nameOf(t)).c_str(), ImVec2(at.x - 1.0f, at.y - 1.0f), ImVec2(at.x + 1.0f, at.y + 1.0f));
        }
    if (!poses())
    {
        const char *words = "The game stands still. F4: try it";
        const float wide = slate::ready() ? slate::handWide(words, 1.2f) : ImGui::CalcTextSize(words).x;
        drawWords(draw, ImVec2((a.x + b.x - wide) * 0.5f, a.y + 14.0f), words, slate::CHALK, 1.2f);
    }
    draw->PopClipRect();
    if (!s_drag.carries.empty() && !over)       /* on the way from the strip to the picture */
        if (ImTextureData *image = photo(pictureOf(s_drag.carries)); image != nullptr)
            crayon::photo(ImGui::GetForegroundDrawList(), ImVec2(m.x - 44.0f, m.y - 33.0f), ImVec2(m.x + 44.0f, m.y + 33.0f), image, 5, true);
}

/* The photos under the game; how much of the height they take. */
float drawStrip(ImVec2 a, ImVec2 b)
{
    if (!ready() || !shown())
        return 0.0f;
    const float high = std::clamp((b.y - a.y) * 0.22f, 120.0f, 190.0f);
    a.y = b.y - high;
    ImGui::SetNextWindowPos(a);
    ImGui::SetNextWindowSize(ImVec2(b.x - a.x, high));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 6.0f));
    ImGui::Begin("##strip", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoNav |
                                         ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    crayon::onPaper(false);
    if (slate::ready())
        slate::board(ImGui::GetWindowDrawList(), a, b, 1.0f);
    else
        crayon::dust(ImGui::GetWindowDrawList(), a, b, a, b);
    const std::string mine = furnish::unit();
    for (const auto &[label, group] : { std::pair("Furniture", std::string("furniture")), std::pair("Small things", std::string("small")), std::pair("This room", mine) })
    {
        if (slate::button(label, s_group == group))
            s_group = group;
        ImGui::SameLine(0.0f, 18.0f);
    }
    std::vector<std::string> rooms;
    for (const Known &k : known())
        if (k.group != "furniture" && k.group != "small" && k.group != mine && (rooms.empty() || rooms.back() != k.group) && std::find(rooms.begin(), rooms.end(), k.group) == rooms.end())
            rooms.push_back(k.group);
    const bool other = std::find(rooms.begin(), rooms.end(), s_group) != rooms.end();
    if (slate::button(other ? (roomOf(s_group) + "##other").c_str() : "Other rooms##other", other))
        ImGui::OpenPopup("##rooms");
    if (ImGui::BeginPopup("##rooms", ImGuiWindowFlags_NoNav))
    {
        if (rooms.empty())
            ImGui::TextUnformatted("No room has photos yet: tools/things.py pictures chapter 1");
        for (const std::string &unit : rooms)
            if (ImGui::Selectable((roomOf(unit) + "##" + unit).c_str(), s_group == unit))
                s_group = unit;
        ImGui::EndPopup();
    }
    ImGui::SameLine(0.0f, 18.0f);
    crayon::field("##search", "Search", s_search, sizeof(s_search), std::max(80.0f, std::min(200.0f, ImGui::GetContentRegionAvail().x)));
    const float tall = std::max(40.0f, ImGui::GetContentRegionAvail().y - 34.0f);
    if (ImGui::BeginChild("##photos", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollWithMouse))
    {
        if (ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel != 0.0f)
            ImGui::SetScrollX(ImGui::GetScrollX() - ImGui::GetIO().MouseWheel * tall * 2.0f);
        const std::string wanted = lower(s_search);
        int               count = 0;
        const auto        one = [&](const std::string &what, const std::string &words, bool gone) {
            if (!wanted.empty() && lower(words).find(wanted) == std::string::npos && lower(what).find(wanted) == std::string::npos)
                return;
            if (count++ > 0)
                ImGui::SameLine(0.0f, 4.0f);
            const float x = ImGui::GetCursorPosX() - ImGui::GetScrollX();
            if (x < -tall * 2.0f || x > ImGui::GetWindowWidth() + tall)        /* far outside: only its place */
                ImGui::Dummy(ImVec2(tall * 1.33f, tall + 20.0f));
            else
                drawPhoto(what, words, gone, tall);
        };
        if (s_group == mine)
            for (const furnish::Piece &p : furnish::pieces())
                one(mine + "/" + std::to_string(p.number), p.words, furnish::room().hidden.count(p.number) != 0);
        else
            for (const Known &k : known())
                if (k.group == s_group || (!wanted.empty() && s_group == "furniture" && k.group != mine))
                    one(k.what, k.words, false);
        if (count == 0)
            ImGui::TextUnformatted(wanted.empty() ? "No photos yet: tools/things.py pictures furniture" : "Nothing has this name.");
    }
    ImGui::EndChild();
    ImGui::End();
    return high + 4.0f;
}
} // namespace ror15::ui
