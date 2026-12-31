/* The launcher's try: what can be chosen, by controller, keys and mouse, and what it does (launcher.h). */
#include "ror15/launcher.h"
#include "ror15/newer.h"
#include "ror15/salon.h"
#include "ror15/outfits.h"

#include "ror15/ask.h"
#include "ror15/controls.h"
#include "ror15/feel.h"
#include "ror15/home.h"
#include "ror15/markkey.h"
#include "ror15/moments.h"
#include "ror15/ror15.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/slate.h"
#include "ror15/ui/ui.h"

#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rosepan_eventtest.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>

namespace ror15::launcher
{
namespace
{
/* ---- the switches of the new things ---- */
struct Number
{
    const char *name;
    float Feel::*value;
    float        old, now;
};
const Number NUMBERS[] = {
#define SLIDER(name, old, now, low, high, label, help) { #name, &Feel::name, old, now },
#include "ror15/feel.def"
};

struct Thing
{
    const char *name, *words, *more;            /* what it is, and how one comes to it */
    float Feel::*says;                          /* the one that says whether it is on; null: the view */
    const char  *all;                           /* its switches, by their names in feel.def; "door_*": all that begin so */
    const char  *film;                          /* in the folder ROR15_BOOK: doors.mp4 or doors.png */
};
const Thing THINGS[] = {
    { "Doors", "In 2006 the picture went black at every door. Now the next room is already there.",
      "A door she knows needs no button, and running she goes straight through.", &Feel::door_one, "door_* rooms_ahead", "doors" },
    { "Fights", "They come one after the other. She can block, step aside, and strike back.",
      "A blow counts where it touches. One turned aside in time costs them their balance.", &Feel::new_blows,
      "attack_turns awake_most safe_time quick_blows weapon_pace true_hits step_in enemy_edge her_edge hurt_row fall_frees hurt_run chain_hits hit_* blow_* enemy_reacts balance break_off wall_blows new_blows block charge hands hand_damage own_blows panic_blows "
      "own_fists fist_rows lock_on dodge armed_* weapon_low edge_first both_hands", "fights" },
    { "Views", "The camera hung on the wall. Now it can go behind her, or look through her eyes.",
      "V, or Select with the right stick pressed, goes to the next one at any time.", nullptr, "", "views" },
    { "Moves", "She runs, leaps, ducks and steps aside, and her feet know where they stand.",
      "L3, or Shift: she sprints, as long as her breath lasts.", &Feel::gait_flow,
      "run_speed run_from walk_speed sprint_speed turn_* quick_turn step_aside soft_moves own_moves feet_stand light_feet step_body gait_flow way_paces leap jump_spot dive dive_roll crouch pace_eases effort_only skirt_lies", "moves" },
    { "Hide and seek", "The children play upstairs, and one of them has to be found.",
      "Chapter 1, behind the shut door of the gallery. It costs her no life, and the story goes on without it.", &Feel::hide_and_seek, "hide_* hide_and_seek more_children holds_breath lamp_out", "seek" },
    { "The backyard", "Two doors were always shut. Now they lead out, behind the house.",
      "Chapter 1. A puzzle leads to the key, and something is buried out there.", &Feel::backyard, "backyard", "yard" },
    { "Brown", "He takes up the scent of what she lost, and leads her there.",
      "When she has died and left something behind: say Go to him. He waits beside it.", &Feel::brown_scent, "brown_scent", "brown" },
    { "Outfits", "Five more dresses for her and four for Brown lie on the disc. Four can be mixed.",
      "New Game asks what they wear. During a game: the Workshop, What they wear.", &Feel::outfits, "outfits", "outfits" },
    { "They follow", "Who hears her comes after her, from one room to the next.",
      "Two at the most. Right at the door she holds it shut, as long as her breath lasts.", &Feel::enemies_roam, "enemies_* stealth", "follow" },
};
constexpr int THINGS_MANY = (int)std::size(THINGS);

bool belongs(const char *all, const char *name)
{
    for (const char *p = all; *p != '\0';)
    {
        const std::size_t n = std::strcspn(p, " ");
        if (p[n - 1] == '*' ? std::strncmp(p, name, n - 1) == 0 : std::strlen(name) == n && std::strncmp(p, name, n) == 0)
            return true;
        p += n;
        p += std::strspn(p, " ");
    }
    return false;
}

bool isOn(const Thing &t)
{
    return t.says != nullptr ? feel().*t.says != 0.0f : feel().view != VIEW_ORIGINAL;
}

/* What somebody has set by hand comes back with the thing, not the numbers of 1.5. */
struct Own
{
    bool kept = false;
    Feel feel;
};
Own s_own[THINGS_MANY], s_ownAll;

void turn(const Thing &t, bool to)
{
    Own  &own = s_own[&t - THINGS];
    Feel &f = editFeel();
    if (!to)
        own.kept = true, own.feel = f;
    const bool back = to && own.kept;
    if (t.says == nullptr)
        f.view = !to ? VIEW_ORIGINAL : back && own.feel.view != VIEW_ORIGINAL ? own.feel.view : VIEW_BEHIND;
    for (const Number &n : NUMBERS)
        if (n.now != TRIED && belongs(t.all, n.name))
            f.*n.value = !to ? n.old : back ? own.feel.*n.value : n.now;
    saveFeel();
}

bool allOld()
{
    return std::none_of(std::begin(THINGS), std::end(THINGS), isOn);
}

void turnAll(bool to)
{
    Feel &f = editFeel();
    if (!to)
        s_ownAll.kept = true, s_ownAll.feel = f;
    if (to && s_ownAll.kept)
        f = s_ownAll.feel;
    else
    {
        f = presetFeel(to, f);
        f.view = to ? VIEW_BEHIND : VIEW_ORIGINAL;
    }
    saveFeel();
}

/* ---- where one is ---- */
constexpr unsigned UP = 0x1000, DOWN = 0x4000, LEFT = 0x8000, RIGHT = 0x2000, CROSS = 0x40, CIRCLE = 0x20, TRIANGLE = 0x10, SHOULDER_L = 0x4, SHOULDER_R = 0x8, GO = 0x800,
                   WAYS = UP | DOWN | LEFT | RIGHT;
constexpr double   REPEATS = 0.38, EACH = 0.14;
constexpr double   PATIENCE = 25.0;             /* seconds: whatever doesn't come, the cover goes */
enum Pick { NEW_GAME, LOAD_GAME, OPTION };      /* the three lines of 2006 */
Page     s_page = START;
bool     s_wears, s_forNew;                      /* the outfits are there; for a game that begins then */
bool     s_start = true, s_new, s_asks;         /* the start page is up; the book lies over it; it asks before a new game */
int      s_row[6];
double   s_since[6];
Page     s_which = NEW_THINGS;                 /* the book that lies there when s_new is true */
float    s_there[2], s_warm, s_slide;                   /* how far they have come in; how far the Workshop has */
int      s_reads, s_titleRead = -100;           /* of the controller; when the title last asked */
int      s_pick = -1;
bool     s_tried;                               /* the last time was looked for */
bool     s_covers;                              /* black, until what was asked for is there */
float    s_cover = 1.0f;
double   s_coverSince = -1.0;
int      s_steps;                               /* the game goes on for so many, so what was changed can be seen */
unsigned s_was, s_kept;                         /* down at the last read; not the game's until let go */
double   s_again;
std::vector<Box> s_boxes;                       /* of the start page, as it was drawn last */
std::string      s_place;                       /* where Go on leads */

double now()
{
    return slate::now();
}

bool titleThere()                               /* counted in reads: in a test pictures go on while the time stands */
{
    return atTitle() && s_reads - s_titleRead < 6;
}

bool busy()
{
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    return status.busy;
}

bool playing()
{
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    return !atTitle() && !status.busy && g_gamMan.m_pcPtr != nullptr && RosePanEventTest_ChapterOfStage(status.stage) >= 0;
}

bool menuOpen()                                 /* one of the game's own */
{
    return (int)g_magSystem.m_scene.m_menu_id != -1;
}

/* The start page can be seen: over the running game, or over the title of 2006. */
bool startThere()
{
    return s_start && !s_covers && !stationOpen() && (playing() ? !menuOpen() && s_steps == 0 : titleThere() && s_pick < 0);
}

bool here()
{
    return startThere();
}

bool danger()                                   /* somebody who could hurt her while a menu lies over her */
{
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || g_gamMan.getActorNo(emy->GetOid()) < 0)
            continue;
        u_short life = 0;
        g_gamMan.getObjParam(emy->GetOid(), 0x1b, &life);
        if (life > 0)
            return true;
    }
    return false;
}

void cover()
{
    s_covers = true;
    s_coverSince = now();
}

/* The tales as the disc has them. The numbers are those of its folders, as everywhere in ROR; the end has two. */
constexpr struct { int chapter, cover; const char *name, *words; } TALES[] = {
    { 1, 1, "The Little Princess", "A bus stops in the night, and a boy hands her a book that isn't finished." },
    { 2, 2, "The Clover Field", "She wakes up in the air, and the children have rules." },
    { 3, 3, "Sir Peter", "A rabbit is gone, and somebody has to know where." },
    { 4, 4, "The Rag Princess", "Needle, thread, and a bear that has to be mended." },
    { 5, 8, "The Funeral", "Everybody is in black, and nobody says why." },
    { 6, 9, "The Stray Dog", "They tell of a dog that eats children." },
    { 7, 10, "Once Upon a Time", "The house, as it was." },
    { 10, 5, "The Bird of Happiness", "A red feather, and a cage." },
    { 11, 6, "The Goat Sisters", "Two sisters, one letter, and a cold day." },
    { 12, 7, "The Mermaid Princess", "Something from the sea lies where it can't swim." },
};

std::string whenWas(int64_t when)
{
    const std::time_t t = (std::time_t)when;
    std::tm           at = {};
#ifdef _WIN32
    localtime_s(&at, &t);
#else
    localtime_r(&t, &at);
#endif
    constexpr const char *MONTHS[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    char out[48];
    std::snprintf(out, sizeof(out), "%d %s, %d:%02d", at.tm_mday, MONTHS[std::clamp(at.tm_mon, 0, 11)], at.tm_hour, at.tm_min);
    return out;
}

std::string ours(const std::string &name)       /* one of our own drawings (art/covers) */
{
    const char *folder = home::setting("ROR15_PROJECT");
    return folder == nullptr ? "" : std::string(folder) + "/mods/ror15/" + name + ".png";
}

std::string coverOf(int number)                 /* 0: still wrapped */
{
    return ours("covers/" + (number > 0 ? std::to_string(number) : std::string("shut")));
}

bool reached(int chapter)
{
    if (chapter == 1 || (!atTitle() && !salon::waits() && g_gamMan.m_chapter == chapter))
        return true;
    const std::vector<moments::Card> all = moments::album();
    return std::any_of(all.begin(), all.end(), [&](const moments::Card &c) { return c.chapter == chapter || (chapter == 7 && c.chapter == 8) || (chapter == 5 && c.chapter == 13); });
}

std::vector<moments::Card> saves()              /* what somebody marked as wrong isn't a place to play from */
{
    std::vector<moments::Card> all = moments::album();
    std::erase_if(all, [](const moments::Card &c) { return c.name.starts_with("Wrong: "); });
    return all;
}

std::vector<Entry> entries(Page page)
{
    std::vector<Entry> all;
    if (page == CHAPTERS)
    {
        for (const auto &t : TALES)
        {
            const bool open = reached(t.chapter);
            Entry      e = { t.name, "", open ? t.words : "Still wrapped: she hasn't come here yet." };
            e.below = open ? "From its beginning. Your own place stays under Load Game." : "The Workshop opens every chapter, for those who know the story.";
            e.picture = coverOf(open ? t.cover : 0), e.shut = !open, e.number = t.chapter;
            all.push_back(e);
        }
        all.push_back({ "Close the book", "", "" });
        return all;
    }
    if (page == SAVES)
    {
        for (const moments::Card &c : saves())
        {
            const std::string place = ui::roomTitle(c.chapter, c.room), when = whenWas(c.when);
            Entry             e = { c.itself ? "Where you were" : !c.name.empty() ? c.name : !place.empty() ? place : "Chapter " + std::to_string(c.chapter), when,
                                    (place.empty() ? "" : place + ", ") + "chapter " + std::to_string(c.chapter) };
            char played[24];
            std::snprintf(played, sizeof(played), "%d:%02d", c.minutes / 60, c.minutes % 60);
            e.words[0] = (char)std::toupper((unsigned char)e.words[0]);
            e.below = when + ". Played " + played + (c.said.empty() ? "" : "\n\"" + c.said + "\"");
            e.picture = c.picture, e.number = c.chapter;
            all.push_back(e);
        }
        all.push_back({ "The memory card of 2006", "", "" });
        all.push_back({ "Close the book", "", "" });
        return all;
    }
    if (page == START)
    {
        if ((!atTitle() && !salon::waits()) || !s_place.empty())
            all.push_back({ "Go on", "", s_place });
        for (const char *name : { "New Game", "Load Game", "Chapters", "What is new", "Workshop", "Settings", "Quit" })
            all.push_back({ name, "", "" });
        if (!newer::there().empty())
            all.push_back({ "New version", "", newer::there() + " is there: open its page" });
        return all;
    }
    if (page == LEAVE)
        return { { "Stay here", "", "" }, { "Begin anew", "", "" } };
    if (page == WEARS)
    {
        for (int p = 0; p < outfits::PIECES; p++)
            all.push_back({ outfits::name((outfits::Piece)p), outfits::worn((outfits::Piece)p), "" });
        all.push_back({ s_forNew ? "Begin" : "Done", "", "" });
        return all;
    }
    for (const Thing &t : THINGS)
    {
        Entry e = { t.name, isOn(t) ? "on" : "off", t.words, isOn(t), t.more, t.film };
        e.below = t.more;
        e.picture = ours("news/wide-" + std::string(t.film));
        e.card = ours("news/card-" + std::string(t.film) + (isOn(t) ? "" : "-old"));
        all.push_back(e);
    }
    all.push_back({ allOld() ? "All as it is now" : "All as in 2006", "", "" });
    all.push_back({ "Close the book", "", "" });
    return all;
}

constexpr char BEFORE_NEW[] = "Before the new game";

void goOn()
{
    moments::Card c;
    if (!atTitle() && !salon::waits())
        s_start = false;                        /* she stands there already */
    else if (moments::lastTime(&c) && moments::go(c.id))
        s_start = false, salon::leaves(), cover();
    else
        slate::sound(slate::CANT);
}

void dress(bool forNew)
{
    s_wears = true, s_forNew = forNew;
    s_row[WEARS] = 0, s_since[WEARS] = now();
}

void change(int row, int by)
{
    slate::sound(outfits::change((outfits::Piece)row, by) ? slate::MOVES : slate::CANT);
}

/* New Game and Load Game are the title's: there and pressed, behind a black picture. */
void title(int which)
{
    if (which == NEW_GAME && !atTitle() && !salon::waits() && !s_asks)
    {
        s_asks = true, s_row[LEAVE] = 0, s_since[LEAVE] = now();
        return;
    }
    if (s_asks)
    {
        moments::keep(BEFORE_NEW);              /* nothing of hers is lost by it */
        s_asks = false;
        if (feel().outfits != 0.0f)             /* she goes to the Salon and dresses there */
        {
            cover();
            salon::enter();
            return dress(true);
        }
    }
    else if (which == NEW_GAME && !s_wears && salon::there() && feel().outfits != 0.0f)
        return dress(true);
    if (s_wears && which == NEW_GAME)
        outfits::begins();
    s_wears = false;
    s_pick = which;
    s_start = which == OPTION;
    if (atTitle())
        return;
    cover();
    salon::leaves();
    toTitle();
}

void open(Page book)
{
    s_new = true, s_which = book;
    s_row[book] = 0, s_since[book] = now();
    slate::sound(slate::TURNS);
}

/* Into a save or to the beginning of a chapter: from wherever one is. */
void leads(bool there)
{
    if (!there)
        return slate::sound(slate::CANT);
    s_new = s_start = false;
    salon::leaves();
    cover();
}

void chooseIn(Page book, int row)
{
    const int many = (int)entries(book).size() - tail(book);
    if (row >= many)
    {
        s_new = false;
        if (book == SAVES && row == many)
            title(LOAD_GAME);
        return;
    }
    if (book == SAVES)
        return leads(moments::go(saves()[(std::size_t)row].id));
    if (!reached(TALES[row].chapter))
        return leads(false);
    if (atTitle() || salon::waits())
        moments::anotherGame();
    else
        moments::keep("Before the chapter");
    RosePanEventJump jump;
    jump.stage = TALES[row].chapter, jump.restart = true;
    jump.label = TALES[row].name;
    RosePanEventTest_Request(jump);
    leads(true);
}

void choose(int row)
{
    const std::vector<Entry> all = entries(s_page);
    const std::string        name = all[(std::size_t)std::clamp(row, 0, (int)all.size() - 1)].name;
    if (s_page == WEARS && row < outfits::PIECES)
        return change(row, 1);
    slate::sound(slate::CHOSEN);
    if (s_page == CHAPTERS || s_page == SAVES)
        chooseIn(s_page, row);
    else if (s_page == WEARS)
        s_forNew ? title(NEW_GAME) : (void)(s_wears = s_start = false);
    else if (s_page == NEW_THINGS)
    {
        if (row < THINGS_MANY)
            turn(THINGS[row], !isOn(THINGS[row]));
        else if (row == THINGS_MANY)
            turnAll(allOld());
        else
            s_new = false;
    }
    else if (s_page == LEAVE)
        row == 1 ? title(NEW_GAME) : (void)(s_asks = false);
    else if (name == "Go on")
        goOn();
    else if (name == "New Game")
        title(NEW_GAME);
    else if (name == "Load Game")
        open(SAVES);
    else if (name == "Chapters")
        open(CHAPTERS);
    else if (name == "What is new")
        open(NEW_THINGS);
    else if (name == "Workshop")
        openStation(true);
    else if (name == "Settings")
        ui::openSettings(), openStation(true);
    else if (name == "New version")
        newer::opens();
    else if (name == "Quit")                    /* as the cross of the window: where she stands is kept, and Go on leads back to it */
    {
        SDL_Event quit = {};
        quit.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit);
    }
}

void back()
{
    if (!s_new && !s_asks && !s_wears)
        return;
    slate::sound(slate::BACK);
    s_new = s_asks = s_wears = false;
}

void moveTo(int row)
{
    const int many = (int)entries(s_page).size();
    row = (row + many) % many;
    if (row == s_row[s_page])
        return;
    s_row[s_page] = row;
    s_since[s_page] = now();
    slate::sound(slate::MOVES);
}

/* What was pressed, whichever way it came. */
void does(unsigned p)
{
    const int row = s_row[s_page];
    if (s_page == CHAPTERS || s_page == SAVES || s_page == NEW_THINGS)
    {
        const int many = (int)entries(s_page).size() - tail(s_page);
        if ((p & (LEFT | RIGHT)) != 0)
            moveTo(row + ((p & RIGHT) != 0 ? 1 : -1));
        else if ((p & UP) != 0)
            moveTo(row > many ? row - 1 : row == many ? many - 1 : row < ACROSS ? -1 : row - ACROSS);
        else if ((p & DOWN) != 0)
            moveTo(row >= many ? row + 1 : row + ACROSS < many ? row + ACROSS : row / ACROSS < (many - 1) / ACROSS ? many - 1 : many);
    }
    else if ((p & UP) != 0)
        moveTo(row - 1);
    else if ((p & DOWN) != 0)
        moveTo(row + 1);
    if (s_page == WEARS && (p & (LEFT | RIGHT)) != 0 && row < outfits::PIECES)
        change(row, (p & RIGHT) != 0 ? 1 : -1);
    if (s_page == NEW_THINGS && (p & TRIANGLE) != 0)
        moveTo(THINGS_MANY), choose(THINGS_MANY);
    if ((p & GO) != 0)                          /* Escape too: never what one has only looked at */
        s_page == START ? choose(0) : back();
    else if ((p & CROSS) != 0)
        choose(s_row[s_page]);
    else if ((p & CIRCLE) != 0)
        back();
}

/* ---- the Workshop with a controller: a red ring goes from one thing to the next, whatever stands there ---- */
std::string s_ring;                             /* what it lies round */
ImVec2      s_ringAt;                           /* its middle, for when that has gone */
int         s_click;                            /* 3, 2, 1: goes there, down, up */
bool        s_ringShown;                        /* the controller was used last, not the mouse */

const crayon::Seen *ringOf(const std::vector<crayon::Seen> &all)
{
    const crayon::Seen *best = nullptr;
    float               least = 1e9f;
    for (const crayon::Seen &s : all)
    {
        if (s.label == s_ring)
            return &s;
        const float away = std::hypot((s.a.x + s.b.x) * 0.5f - s_ringAt.x, (s.a.y + s.b.y) * 0.5f - s_ringAt.y);
        if (away < least)
            least = away, best = &s;
    }
    return best;
}

void ringTo(const crayon::Seen &s)
{
    s_ring = s.label;
    s_ringAt = ImVec2((s.a.x + s.b.x) * 0.5f, (s.a.y + s.b.y) * 0.5f);
}

void ringMoves(int x, int y)
{
    const std::vector<crayon::Seen> all = crayon::seen();
    const crayon::Seen             *from = ringOf(all);
    if (from == nullptr)
        return;
    const crayon::Seen *to = nullptr;
    float               best = 1e9f;
    for (const crayon::Seen &s : all)
    {
        if (&s == from)
            continue;
        /* from edge to edge along the way, and how far it lies off it; what overlaps sideways is straight ahead */
        const float along = x != 0 ? (x > 0 ? s.a.x - from->b.x : from->a.x - s.b.x) : (y > 0 ? s.a.y - from->b.y : from->a.y - s.b.y);
        const float off = x != 0 ? std::max({ 0.0f, s.a.y - from->b.y, from->a.y - s.b.y }) : std::max({ 0.0f, s.a.x - from->b.x, from->a.x - s.b.x });
        const float middle = x != 0 ? std::fabs(s.a.y + s.b.y - from->a.y - from->b.y) : std::fabs(s.a.x - from->a.x);
        if (along < -6.0f || (x != 0 && off > 0.0f))
            continue;
        if (const float far_ = std::max(along, 0.0f) + off * 2.0f + middle * 0.05f; far_ < best)
            best = far_, to = &s;
    }
    if (to == nullptr)
        return;
    ringTo(*to);
    slate::sound(slate::MOVES);
}

void workshopHears(unsigned p)
{
    if ((p & (WAYS | CROSS | SHOULDER_L | SHOULDER_R)) != 0)
        s_ringShown = true;
    if ((p & CIRCLE) != 0)
        return key();
    if ((p & TRIANGLE) != 0)                    /* the list of keys says so at its foot */
        return controls::shows(), slate::sound(slate::CHOSEN);
    if ((p & (SHOULDER_L | SHOULDER_R)) != 0)
    {
        ui::turnDrawer((p & SHOULDER_L) != 0 ? -1 : 1);
        slate::sound(slate::TURNS);
        s_ring.clear(), s_ringAt = ImVec2();
        return;
    }
    const std::vector<crayon::Seen> all = crayon::seen();
    const crayon::Seen             *at = ringOf(all);
    if (at == nullptr)
        return;
    if (s_ring != at->label)
        ringTo(*at);
    if ((p & (LEFT | RIGHT)) != 0 && at->slides)
    {
        crayon::nudge(at->label, (p & LEFT) != 0 ? -1 : 1);
        s_steps = 3;
        return slate::sound(slate::MOVES);
    }
    if ((p & WAYS) != 0)
        ringMoves((p & RIGHT) != 0 ? 1 : (p & LEFT) != 0 ? -1 : 0, (p & (LEFT | RIGHT)) != 0 ? 0 : (p & DOWN) != 0 ? 1 : -1);
    if ((p & CROSS) != 0 && !at->slides)
        s_click = 3;
}

/* The ring itself, the click of the cross, and the page that follows the ring. Once a picture, after the Workshop was drawn. */
void drawRing()
{
    ImGuiIO &io = ImGui::GetIO();
    if ((io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f) && s_click == 0)
        s_ringShown = false;
    if (!s_ringShown || !ui::drawer().open)
        return;
    const std::vector<crayon::Seen> all = crayon::seen();
    const crayon::Seen             *at = ringOf(all);
    if (at == nullptr)
        return;
    ringTo(*at);
    if (s_click > 0)
    {
        if (s_click == 3)
            io.AddMousePosEvent(s_ringAt.x, s_ringAt.y);
        else
            io.AddMouseButtonEvent(0, s_click == 2);
        if (--s_click == 0)
            s_steps = std::max(s_steps, 6);
        return;
    }
    const float top = at->clip_a.y, foot = at->clip_b.y;
    if (at->a.y < top || at->b.y > foot)        /* it stands further up or down on the page */
    {
        if (at->b.y - at->a.y < foot - top)
        {
            io.AddMousePosEvent((at->clip_a.x + at->clip_b.x) * 0.5f, (top + foot) * 0.5f);
            io.AddMouseWheelEvent(0.0f, at->a.y < top ? 0.5f : -0.5f);
        }
    }
    const float grow = 3.0f;
    crayon::frame(ImGui::GetForegroundDrawList(), ImVec2(at->a.x - grow, std::max(at->a.y, top) - grow), ImVec2(at->b.x + grow, std::min(at->b.y, foot) + grow), crayon::ROSE, 2.4f, 5 + (int)(now() * 4.0) % 3);
}

unsigned downs(const unsigned char *six)
{
    unsigned d = ~((unsigned)six[0] << 8 | six[1]) & 0xffffu;
    d |= (six[4] < 0x38 ? LEFT : 0u) | (six[4] > 0xc8 ? RIGHT : 0u) | (six[5] < 0x38 ? UP : 0u) | (six[5] > 0xc8 ? DOWN : 0u);
    return d;
}

bool workshopListens()
{
    return stationOpen() && ui::drawer().open && !ImGui::GetIO().WantTextInput;
}

/* The controller and the keys that stand for it, as they are at this read. */
void hears(const unsigned char *six)
{
    const unsigned d = downs(six);
    unsigned       fresh = d & ~s_was;
    if ((fresh & WAYS) != 0)
        s_again = now() + REPEATS;
    else if ((d & WAYS) != 0 && now() > s_again)
        fresh |= d & WAYS, s_again = now() + EACH;
    s_was = d;
    if (fresh == 0)
        return;
    if (here())
        s_kept |= d, does(fresh);
    else if (workshopListens())
        s_kept |= d, workshopHears(fresh);
}

/* The program has just begun. The last time is loaded at once, before the title's own film: she is to stand there, behind the menu. */
int s_stood;                                    /* steps the title has stood */
void begins()
{
    if (salon::waits())
        return;
    if (s_stood == 0 && s_coverSince < 0.0)
    {
        if (!atTitle())
            return;
        cover();
    }
    if ((g_gamMan.m_flags2 & 3) != 0 || g_gamMan.m_pcPtr == nullptr || ++s_stood < 16)
        return;
    s_tried = true;
    salon::enter();
    cover();
}

/* Who begins for the first time has the list of keys beside the picture, to learn the new moves. Once: a small file beside the numbers says that it was there, and turned off it stays off. */
void firstTime()
{
    const char *numbers = home::setting("ROR15_FEEL");
    if (numbers == nullptr || *numbers == '\0')
        return;
    const std::filesystem::path told = std::filesystem::path(numbers).parent_path() / "keys-shown.txt";
    std::error_code             ec;
    if (std::filesystem::exists(told, ec))
        return;
    std::ofstream out(told);
    if (!(out << "The list of keys was shown at the first start. Without this file it comes once more.\n").flush())
        return;                                 /* it would come back at every start */
    Feel &f = editFeel();
    f.controls = f.controls_form = 1.0f;
    saveFeel();
}

/* What the last time was: "Hallway, chapter 1". */
void look4place()
{
    int chapter = g_gamMan.m_chapter, room = g_gamMan.m_wrdNo;
    if (atTitle() || salon::waits())
    {
        moments::Card c;
        if (!moments::lastTime(&c))
            return s_place.clear();
        chapter = c.chapter, room = c.room;
    }
    const std::string words = ui::roomTitle(chapter, room);
    s_place = (!words.empty() ? words + ", chapter " : "Chapter ") + std::to_string(chapter);
}
} // namespace

namespace
{
bool s_oursShown;                              /* everything we build with is there, in the place of the launcher */
}

bool on()
{
    static const bool s_on = [] {
        const char *v = std::getenv("ROR15_LAUNCHER");
        return v != nullptr && *v != 0 ? *v == '1' : home::player();        /* a download always has it */
    }();
    return s_on && !(s_oursShown && stationOpen());
}

bool hasOurs()
{
    static const bool s_theirs = home::player() || std::getenv("ROR15_AS_PLAYER") != nullptr;      /* a test sees what a player sees */
    return !s_theirs;
}

/* The bar with every page, Stream and Team among them. The game stays as it is. */
void ours(bool to)
{
    if (!hasOurs())
        return;
    s_oursShown = to;
    s_slide = 1.0f;
    openStation(true);
}

bool oursShown()
{
    return s_oursShown;
}

void key()
{
    if (!stationOpen() && ((!playing() && !titleThere()) || menuOpen()))       /* a menu of the game's own first wants its answer */
        return;
    s_new = false;
    openStation(!stationOpen());
    ui::drawer().open = true;
    s_ring.clear(), s_ringAt = ImVec2();
    slate::sound(stationOpen() ? slate::TURNS : slate::BACK);
}

void gone()
{
    s_start = s_new = s_asks = s_wears = s_covers = false;
    s_tried = true;
    s_pick = -1;
}

void clothes()
{
    toStart();
    dress(false);
}

void options2006()
{
    toStart();
    if (atTitle())
        title(OPTION);
    else
        g_magSystem.m_scene.requestMenu(0x10006, 0), s_steps = 30;
}

void toStart()
{
    openStation(false);
    s_start = true;
    s_asks = false;
    s_row[START] = 0;
}

float slides()
{
    return on() ? s_slide * s_slide * (3.0f - 2.0f * s_slide) : 0.0f;
}

void pad(unsigned char *six)
{
    if (!on())
        return;
    s_reads++;
    hears(six);
    const unsigned d = downs(six);
    s_kept &= d;
    if (here() || s_covers || workshopListens())
    {
        six[0] = six[1] = 0xff;
        six[2] = six[3] = six[4] = six[5] = 0x7f;
        s_kept = d;
    }
    else if (s_kept != 0)                       /* what closed the page isn't a button of hers until it was let go */
    {
        six[0] = (unsigned char)(six[0] | (s_kept >> 8 & 0xff));
        six[1] = (unsigned char)(six[1] | (s_kept & 0xff));
        if ((s_kept & WAYS) != 0)
            six[4] = six[5] = 0x7f;
    }
}

float warmth()
{
    return on() ? s_warm * s_warm * (3.0f - 2.0f * s_warm) : 0.0f;
}

bool shows()
{
    return on() && s_start && !stationOpen() && s_slide <= 0.0f;
}

bool stands()
{
    if (on() && !s_tried)
        begins();
    salon::step();
    if (!salon::waits() && playing())
        outfits::step();
    static int s_ran;                           /* steps since the game came: the room fades in first, else it would stand black behind the Workshop */
    s_ran = !on() || !playing() ? 0 : s_ran + 1;
    if (s_ran == 0 || menuOpen() || s_ran < 40)
        return false;
    if (s_steps > 0)
    {
        s_steps--;
        return false;
    }
    if (!workshopListens() && !(startThere() && danger()))
        return false;
    unsigned char six[6];                       /* nobody reads them now */
    padNow(six);
    s_reads++;
    hears(six);
    return s_steps == 0;
}

int titleStep()
{
    s_titleRead = s_reads;
    if (busy() || (s_covers && s_pick < 0))
        return -1;
    const int pick = s_pick;
    s_pick = -1;
    if (pick >= 0)
        s_covers = false;
    else
    {
        s_start = true;                         /* back from the memory card or the options too */
        if (s_tried && !salon::failed())        /* and she waits in the Salon again */
            s_tried = false, s_stood = 0, s_coverSince = -1.0;
    }
    return pick;
}

void draw()
{
    if (!on())
        return;
    static const bool s_first = (firstTime(), true);
    (void)s_first;
    const float dt = std::min(ImGui::GetIO().DeltaTime, 0.05f);
    whereNot();                             /* Go on is what the page "Where was I?" was for */
    if (playing() && !busy())
        s_tried = true;
    static bool s_played;
    if (const bool plays = playing(); plays != s_played)
    {
        s_played = plays;
        look4place();
    }
    else if (s_start && ImGui::GetFrameCount() % 30 == 0)
        look4place();
    if (s_covers && s_tried && !salon::comes() && (playing() || now() - s_coverSince > PATIENCE) && s_pick < 0)
        s_covers = false;
    s_cover = s_covers ? std::min(1.0f, s_cover + dt * 6.0f) : playing() || atTitle() ? std::max(0.0f, s_cover - dt * 1.4f) : s_cover;
    if (stationOpen() && busy())                /* a save out of the drawer: play it */
    {
        openStation(false);
        s_start = false;
    }
    s_slide = std::clamp(s_slide + (stationOpen() ? dt : -dt) * 3.4f, 0.0f, 1.0f);
    if (stationOpen())
        drawRing();

    if (!startThere() && s_steps == 0)
        s_new = s_new && s_start && playing();
    s_asks = s_asks && s_start && playing();
    s_wears = s_wears && s_start && (playing() || s_covers || salon::waits());
    s_page = s_new ? s_which : s_asks ? LEAVE : s_wears ? WEARS : START;
    s_warm = std::clamp(s_warm + (s_start && !stationOpen() && playing() ? dt : -dt) * 1.1f, 0.0f, 1.0f);
    const bool there[2] = { startThere() || (s_new && s_start), s_new };
    for (int i = 0; i < 2; i++)
        s_there[i] = std::clamp(s_there[i] + (there[i] ? dt : -dt) * (i == START ? 3.0f : 2.4f), 0.0f, 1.0f);

    const ImGuiViewport *view = ImGui::GetMainViewport();
    const ImVec2         a = view->WorkPos, b(a.x + view->WorkSize.x, a.y + view->WorkSize.y);
    ImDrawList          *paint = ImGui::GetBackgroundDrawList();
    if (s_slide <= 0.0f)
        for (const Page page : { s_asks ? LEAVE : s_wears ? WEARS : START, s_which })
        {
            const float in = s_there[page == s_which ? 1 : 0];
            if (in <= 0.0f)
                continue;
            const std::vector<Entry> all = entries(page);
            s_row[page] = std::clamp(s_row[page], 0, (int)all.size() - 1);
            const Shown            s = { page, all, s_row[page], in, a, b, now() - s_since[page], !atTitle(), s_new, page == LEAVE ? "Leave this game?" : page == WEARS ? "What do they wear?" : "",
                                 page == WEARS ? "Left and right: another one" : page != LEAVE ? "" : moments::can() ? "This place is kept under Saves." : "What came after the last door is lost." };
            const std::vector<Box> boxes = look(paint, s);
            if (page != s_page || !startThere())
                continue;
            const ImGuiIO &io = ImGui::GetIO();
            for (int i = 0; i < (int)boxes.size() && i < (int)all.size(); i++)
            {
                const Box &box = boxes[(std::size_t)i];
                crayon::spotAt(all[(std::size_t)i].name.c_str(), box.a, box.b);
                if (io.WantCaptureMouse || io.MousePos.x < box.a.x || io.MousePos.x >= box.b.x || io.MousePos.y < box.a.y || io.MousePos.y >= box.b.y)
                    continue;
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                const bool click = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
                if (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f || click)
                    moveTo(i);
                if (click)
                    choose(i);
            }
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                back();
            if (ImGui::IsKeyPressed(ImGuiKey_Enter, false))         /* Space is Cross already */
                choose(s_row[page]);
        }
    if (s_cover > 0.0f)
        waits(ImGui::GetForegroundDrawList(), a, b, s_cover);
}

void facts(std::map<std::string, std::string> *f)
{
    const std::vector<Entry> all = entries(s_page);
    const Entry             &one = all[(std::size_t)std::clamp(s_row[s_page], 0, (int)all.size() - 1)];
    (*f)["launcher"] = !on() ? "off" : s_covers ? "covered" : stationOpen() ? "workshop" : s_new ? s_which == CHAPTERS ? "chapters" : s_which == SAVES ? "saves" : "new things" : s_asks ? "asks" : s_wears && startThere() ? "outfits" : startThere() ? "start" : "away";
    salon::facts(f);
    outfits::facts(f);
    (*f)["launcher.chosen"] = one.name;
    (*f)["launcher.value"] = one.value;
    (*f)["launcher.ring"] = s_ring;
    (*f)["launcher.lamp"] = std::to_string((int)std::lround(warmth() * 100.0f));
}
} // namespace ror15::launcher
