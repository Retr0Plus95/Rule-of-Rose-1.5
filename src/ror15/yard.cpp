/* The backyard of chapter 1 (yard.h).
 *
 * The doors. 3059, the wooden one to the fence road, is bolted on the yard's side; 3088, the glass one in the hallway, and 3082, the washhouse's, want their
 * keys; 3003, from the front hall into the shut wing, has a bolt on the wing's side. All are the locks of 2006, the first marks of a door in the game's own table,
 * so she rattles at them as at every other locked door. They are set anew in every step, because a loaded save and the chapter's own script write that table
 * too. With the switch off they are put back as they were.
 *
 * The washhouse and the shut wing behind it stand on the disc with their furniture, lights and pictures, but the doors in there lead nowhere in this chapter:
 * their entries in the table have no room on one side, nor have the scripts. Chapter 7 has the same doors with both rooms, and those numbers are put in. Classroom, men's lavatory and Martha's
 * room stay shut. Switched off while she is in there, the way out stays open until she has left.
 *
 * The story. Nothing here is needed to go on. No other door is touched, so whatever the story locks stays locked.
 *
 * What she has done is kept in the flags of the game (g_sequence.m_bits), which every save has in it, on the memory card as well. No script of any chapter uses the
 * numbers 6464 to 6911; ours begin at 6720. A chapter that begins anew forgets them. */
#include "ror15/yard.h"

#include "ror15/about.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/fists.h"
#include "ror15/hunt.h"
#include "ror15/lost.h"
#include "ror15/notice.h"
#include "ror15/papers.h"
#include "ror15/ror15.h"
#include "ror15/seize.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/slate.h"
#include "ror15/ui/ui.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/magsystem.h"
#include "sequence/sequence.h"
#include "utl/utlgame.h"

#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace ror15::yard
{
namespace
{
constexpr int CHAPTER = 1, FIRST = 6720, STAMP = 31;            /* the first of our flags; the last bit of the first 32: the doors are as we want them */
constexpr int LOCKED = 1, SHUT = 2;                             /* the first marks of a door: locked, and shut by the story */
constexpr int WRONGS = 64, OPENED = 18, MORE = WRONGS + 8;      /* where the number of wrong drawers stands, eight bits; twelve bits: that drawer was opened; the words after that */
constexpr int KENNEL_ROOM = 170, SHUT_FROM = 1018, STEP = 0x27;              /* the step of the story from which the hallway is shut for good */
constexpr int LAUGHS = 3, CLEARER = 5;                          /* so many wrong drawers: somebody laughs next door; the drawing grows clearer */
/* Each word is a bit of the save, and the number of that bit: what an older save has written keeps its place. */
enum Word { POSTER, CORNER, PAGE1, PAGE2, PAGE3, KEY, GLASSOPEN, BOLT, TOY, DUG, WASHKEY, WASHOPEN, CLOTH, HOMEBOLT, GRABBED, FACE1, FACE2,
    STOPPED = MORE, LAUGHED, MENDED, SWEET, WHINED };
constexpr std::pair<const char *, int> NAMES[] = { { "poster", POSTER }, { "corner", CORNER }, { "page1", PAGE1 }, { "page2", PAGE2 }, { "page3", PAGE3 }, { "key", KEY }, { "glass", GLASSOPEN },
    { "bolt", BOLT }, { "toy", TOY }, { "dug", DUG }, { "washkey", WASHKEY }, { "wash", WASHOPEN }, { "cloth", CLOTH }, { "homebolt", HOMEBOLT }, { "grabbed", GRABBED }, { "face1", FACE1 }, { "face2", FACE2 }, { "stopped", STOPPED },
    { "laughed", LAUGHED }, { "mended", MENDED }, { "sweet", SWEET }, { "whined", WHINED } };
using papers::UP, papers::LEFT, papers::RIGHT, papers::CROSS, papers::CIRCLE, papers::SQUARE, papers::TRIANGLE, papers::SELECT;
constexpr unsigned DOWN_ = papers::DOWN;

constexpr int CLEAR = -2, NEVER = -3, ALWAYS = -4, LIT = -5, ITEM = -10000;      /* instead of a word: enough wrong drawers; there is no such word; something has her wrist; less its number: that thing is in her bag */

struct Ours                                                     /* a door that is another one than in 2006 */
{
    const char *name;
    int         door, opens;                                    /* the word that opens it; ALWAYS: open, NEVER: locked */
    unsigned    mark, then;                                     /* the mark that keeps it shut, and whether 2006 has it */
    int         rooms[2], before[2];                            /* the rooms on its two sides, now and in 2006 */
};
constexpr Ours DOORS[] = {
    { "wooden",   3059, BOLT,      LOCKED, 0,      { 170, 169 }, { 170, 169 } },
    { "glass",    3088, GLASSOPEN, LOCKED, LOCKED, { 175, 170 }, { 175, 170 } },
    { "wash",     3082, WASHOPEN,  LOCKED, LOCKED, { 185, 169 }, { -1, 169 } },
    { "laundry",  3014, ALWAYS,    LOCKED, LOCKED, { 183, 185 }, { 183, -1 } },
    { "bathroom", 3013, ALWAYS,    LOCKED, LOCKED, { 183, 186 }, { 183, -1 } },
    { "kitchen",  3015, ALWAYS,    LOCKED, LOCKED, { 183, 181 }, { 183, -1 } },
    { "martha",   3020, NEVER,     LOCKED, 0,      { 181, 182 }, { -1, 182 } },
    { "home",     3003, HOMEBOLT,  SHUT,   SHUT,   { 171, 183 }, { 171, 183 } },
};
constexpr int WING[] = { 181, 183, 185, 186 };                  /* where nobody gets in 2006 */

struct Stands
{
    int            room = 0;
    furnish::Thing thing;
    When           when;
    bool           flutters = false;                            /* a paper: a draught takes it when she comes in */
    float          beyond = -1.0f;                              /* its light when it is seen from the next room, where only that room's walls' light reaches it; -1: the same */
};
struct Spot                                                     /* a place where Cross does something */
{
    std::string              name;
    int                      room = 0;
    float                    at[3] = {}, reach = 80.0f;
    When                     when;
    std::vector<std::string> shows, sounds;
    std::vector<int>         gives, items;                      /* words, and things for her bag */
    bool                     drawers = false, takes = false;    /* the drawers of the cabinet; she puts her hand in there, and gets what it gives when it is over */
    int                      icon = -1;                         /* the sign shows this instead of the eye */
    float                    up = 0.0f;                         /* and stands so much higher, so that it doesn't cover what it is about */
};
constexpr std::pair<const char *, int> SIGNS[] = { { "eye", crayon::EYE }, { "hand", crayon::HAND }, { "coat", crayon::COAT }, { "door", crayon::DOORWAY } };
struct Drawer
{
    int                      across = 0, down = 0;
    std::vector<std::string> shows, sounds;
    std::vector<int>         gives;
    When                     when;
    bool                     wrong = false, sticks = false;     /* nothing for the hunt in it; it only rattles */
};
struct Front                                                    /* of the cabinet: where its drawers are */
{
    int   room = 0;
    float eye[3] = {}, at[3] = {}, lens = 0.6f, first[3] = {}, across[3] = {}, down[3] = {};
};

struct
{
    std::vector<Stands> things;
    std::vector<Spot>   spots;
    std::vector<std::pair<std::pair<int, int>, When>> gone;     /* room and piece */
    std::vector<Drawer> drawers;
    Front               front;
    std::vector<std::string> laughs;
} s_all;
std::string                     s_wrong;                        /* what couldn't be read in the file */
std::filesystem::file_time_type s_time;
Uint64                          s_looked;
unsigned                        s_state = 1;
bool                            s_read, s_fresh, s_saved;
std::vector<unsigned>           s_before;                       /* our flags when she died */

/* ---- what is open now ---- */
struct
{
    bool   on = false;
    int    across = 1, down = 1;
    float  part = 0.0f, eye[3] = {}, at[3] = {}, lens = 0.72f;  /* the camera goes there and back */
    double shook = -10.0;
} s_drawers;
unsigned    s_held, s_pressed;                                  /* buttons */
bool        s_swallow, s_took;                                  /* Cross was for us: the game gets it when it was let go; and what it was for is still to be done */
const Spot *s_near;
std::vector<Spot> s_lying;                                      /* the lost things on this floor */
int         s_takesOut = -1;                                    /* she wants to throw that one: as soon as the bag is closed */
std::string s_heard = "none", s_last = "nothing";               /* for the tests */
int         s_laughed, s_rattles;
std::vector<int> s_reaches;                                     /* what she gets when her hand is out again */

bool playing()
{
    return g_gamMan.m_chapter == CHAPTER && g_gamMan.m_pcPtr != nullptr;
}

bool on()
{
    return feel().backyard != 0.0f && feel().own_rooms != 0.0f;
}

/* ---- flags ---- */

bool flag(int n)
{
    return (g_sequence.m_bits[(FIRST + n) >> 5] >> ((FIRST + n) & 31) & 1u) != 0;
}

void flag(int n, bool so)
{
    unsigned &word = g_sequence.m_bits[(FIRST + n) >> 5];
    const unsigned bit = 1u << ((FIRST + n) & 31);
    word = so ? word | bit : word & ~bit;
}

int wrongs()
{
    return (int)(g_sequence.m_bits[(FIRST + WRONGS) >> 5] & 0xffu);
}

void wrongs(int n)
{
    unsigned &word = g_sequence.m_bits[(FIRST + WRONGS) >> 5];
    word = (word & ~0xffu) | (unsigned)std::clamp(n, 0, 255);
}

} // namespace

int opened(int across, int down)
{
    if (!flag(OPENED + across - 1 + (down - 1) * ACROSS))
        return 0;
    for (const Drawer &d : s_all.drawers)
        if (d.across == across && d.down == down && !d.sticks && !d.wrong)
            return 2;
    return 1;
}

bool holds(const When &when)
{
    return std::all_of(when.all.begin(), when.all.end(), [](const std::pair<int, bool> &w) {
        return w.first == NEVER ? false : (w.first <= ITEM ? g_gamMan.hasItem((short)(ITEM - w.first), 0) != 0 : w.first <= lost::HERS ? lost::holds(w.first) : w.first == CLEAR ? wrongs() >= CLEARER : w.first == LIT ? seize::lit() : flag(w.first)) == w.second;
    });
}

/* ---- the file ---- */

std::string folder()
{
    const char *project = std::getenv("ROR15_PROJECT");
    return std::string(project != nullptr ? project : ".") + "/mods/ror15/yard/";
}

bool place(std::istringstream &in, float *p)
{
    float x, high, z;
    if (!(in >> x >> z >> high))
        return false;
    p[0] = x, p[1] = -high, p[2] = z;
    return true;
}

namespace
{

/* A thing of the game by its number or by its name on the disc, _ for a space. */
int itemCalled(std::string name)
{
    if (std::isdigit((unsigned char)name[0]) != 0)
        return std::atoi(name.c_str());
    std::replace(name.begin(), name.end(), '_', ' ');
    for (int id = 0xa01; id < 0xb00; id++)
        if (const auto *rec = (const GamSysRec *)g_gamMan.m_sysData.getRec((short)id); rec != nullptr && SDL_strncasecmp(rec->m_name_eng, name.c_str(), 32) == 0)
            return id;
    return 0;
}

int wordOf(const std::string &name)
{
    for (const auto &[is, bit] : NAMES)
        if (name == is)
            return bit;
    if (const int thing = lost::word(name); thing != 0)
        return thing;
    if (name.compare(0, 4, "has:") == 0)
        return ITEM - itemCalled(name.substr(4));
    return name == "clearer" ? CLEAR : name == "lit" ? LIT : NEVER;
}

/* The words that every kind of line may end with. false: one isn't known. */
bool rest(std::istringstream &in, When *when, std::vector<std::string> *shows, std::vector<std::string> *sounds, std::vector<int> *gives, furnish::Thing *thing, Spot *spot, bool *wrong, float *beyond = nullptr, bool *sticks = nullptr, bool *flutters = nullptr)
{
    for (std::string word, what; in >> word;)
    {
        if (word == "if" || word == "unless")
        {
            in >> what;
            when->all.emplace_back(wordOf(what), word == "if");
            if (when->all.back().first == NEVER)
                return false;
        }
        else if (word == "shows" && shows != nullptr && in >> what)
            shows->push_back(what);
        else if (word == "sounds" && sounds != nullptr && in >> what)
            sounds->push_back(what);
        else if (word == "gives" && gives != nullptr && in >> what && (wordOf(what) >= 0 || (wordOf(what) <= lost::HERS && wordOf(what) > lost::OUT)))
            gives->push_back(wordOf(what));
        else if (word == "item" && spot != nullptr && in >> what)
            spot->items.push_back(itemCalled(what));
        else if (word == "wrong" && wrong != nullptr)
            *wrong = true;
        else if (word == "flutters" && flutters != nullptr)
            *flutters = true;
        else if (word == "sticks" && sticks != nullptr)
            *sticks = true;
        else if (word == "opens" && spot != nullptr && in >> what)
            spot->drawers = what == "drawers", spot->takes = what == "reach";
        else if (word == "sign" && spot != nullptr && in >> what >> spot->up)
        {
            const auto known = std::find_if(std::begin(SIGNS), std::end(SIGNS), [&](const auto &s) { return what == s.first; });
            if (known == std::end(SIGNS))
                return false;
            spot->icon = known->second;
        }
        else if (thing != nullptr && word == "high" && in >> thing->at[1])
            thing->at[1] = -thing->at[1];
        else if (thing != nullptr && word == "turn")
            in >> thing->turn[0];
        else if (thing != nullptr && word == "nod")
            in >> thing->turn[1];
        else if (thing != nullptr && word == "lean")
            in >> thing->turn[2];
        else if (thing != nullptr && word == "size")
            in >> thing->size;
        else if (thing != nullptr && word == "light")
            in >> thing->light;
        else if (beyond != nullptr && word == "beyond")
            in >> *beyond;
        else if (thing != nullptr && word == "views")
            thing->views = true;
        else if (thing != nullptr && word == "blocks")
            thing->blocks = furnish::BLOCKS;
        else
            return false;
        if (!in && !in.eof())
            return false;
    }
    return true;
}

void reads()
{
    const Uint64 now = SDL_GetTicks();
    if (s_read && now < s_looked + 1000)
        return;
    s_looked = now;
    std::error_code   ec;
    const std::string path = folder() + "places.txt";
    const auto        time = std::filesystem::last_write_time(path, ec);
    if (s_read && (ec || time == s_time))
        return;
    s_read = true;
    s_time = time;
    s_all = {};
    s_near = nullptr;
    s_wrong.clear();
    hunt::clears();
    papers::clears();
    lost::clears();
    seize::clears();
    std::ifstream file(path);
    int           number = 0, id = FIRST_THING;
    for (std::string line; std::getline(file, line);)
    {
        number++;
        std::istringstream in(line.substr(0, line.find('#')));
        std::string        kind;
        bool               good = true;
        if (!(in >> kind))
            continue;
        if (kind == "thing")
        {
            Stands s;
            good = (bool)(in >> s.room >> s.thing.what >> s.thing.at[0] >> s.thing.at[2]);
            s.thing.id = id++;
            s.thing.free = true;
            s.thing.blocks = furnish::PASSES;
            good = good && rest(in, &s.when, nullptr, nullptr, nullptr, &s.thing, nullptr, nullptr, &s.beyond, nullptr, &s.flutters);
            s_all.things.push_back(s);
        }
        else if (kind == "spot")
        {
            Spot s;
            good = (bool)(in >> s.name >> s.room) && place(in, s.at) && in >> s.reach && rest(in, &s.when, &s.shows, &s.sounds, &s.gives, nullptr, &s, nullptr);
            s_all.spots.push_back(s);
        }
        else if (kind == "gone")
        {
            std::pair<std::pair<int, int>, When> g;
            good = (bool)(in >> g.first.first >> g.first.second) && rest(in, &g.second, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
            s_all.gone.push_back(g);
        }
        else if (kind == "drawer")
        {
            Drawer d;
            good = (bool)(in >> d.across >> d.down) && rest(in, &d.when, &d.shows, &d.sounds, &d.gives, nullptr, nullptr, &d.wrong, nullptr, &d.sticks);
            s_all.drawers.push_back(d);
        }
        else if (kind == "paper" || kind == "fields")
            good = kind == "paper" ? papers::reads(in) : papers::fields(in);
        else if (kind == "laugh")
            for (std::string what; in >> what;)
                s_all.laughs.push_back(what);
        else if (kind == "cabinet")
        {
            Front &f = s_all.front;
            float  a[3], b[3];
            good = (bool)(in >> f.room) && place(in, f.eye) && place(in, f.at) && in >> f.lens && place(in, f.first) && place(in, a) && place(in, b);      /* left top, right top, left bottom of all drawers */
            for (int i = 0; good && i < 3; i++)
                f.across[i] = (a[i] - f.first[i]) / (float)ACROSS, f.down[i] = (b[i] - f.first[i]) / (float)DOWN;
        }
        else
            good = kind == "reach" ? seize::reads(in) : kind == "lost" || kind == "kennel" || kind == "throw" ? lost::reads(kind, in) : hunt::reads(kind, in);
        if (!good)
        {
            s_wrong += (s_wrong.empty() ? "" : ", ") + std::to_string(number);
            std::fprintf(stderr, "ror15yard places.txt, line %d isn't understood: %s\n", number, line.c_str());
        }
    }
    s_state++;
}

/* ---- sounds: one of these names, the first that is there now ---- */

bool sounds(const std::string &names, const float *at = nullptr)
{
    std::istringstream in(names);
    for (std::string name; std::getline(in, name, '|');)
    {
        int id = -1;
        if (name.compare(0, 3, "SE_") == 0)
        {
            for (int i = 0; i < 200 && id < 0; i++)
                if (const char *is = utlGetSoundName(i); is != nullptr && name == is)
                    utlPlaySe(i, 0, at), id = i;
        }
        else
        {
            float where[4] = { at != nullptr ? at[0] : 0.0f, at != nullptr ? at[1] : 0.0f, at != nullptr ? at[2] : 0.0f, 1.0f };
            id = g_gamMan.m_sndMan.playSEByName(name.c_str(), true, at != nullptr ? where : nullptr);
            if (id < 0 && at != nullptr)                        /* out of another chapter's pack */
                id = ears::plays(name, at, {});
        }
        if (id >= 0)
        {
            s_heard = name;
            return true;
        }
    }
    return false;
}

/* ---- doing ---- */

const char *nameOf(int bit)
{
    const auto known = std::find_if(std::begin(NAMES), std::end(NAMES), [&](const auto &n) { return n.second == bit; });
    return known != std::end(NAMES) ? known->first : "?";
}

void gives(const std::vector<int> &words)
{
    for (const int w : words)
        if (w <= lost::HERS)
            lost::takes(lost::HERS - w);
        else if (!flag(w))
        {
            if (w == POSTER)
                papers::forgets();
            flag(w, true);
            s_state++;
            std::fprintf(stderr, "ror15yard %d %s\n", gameStep(), nameOf(w));
        }
}

void show(const std::vector<std::string> &pages)
{
    if (pages.empty())
        return;
    papers::shows(pages);
    s_last = pages.front();
}

void does(const Spot &spot)
{
    std::fprintf(stderr, "ror15yard %d she looks at %s\n", gameStep(), spot.name.c_str());
    s_last = spot.name;
    const Spot now = spot;                                      /* giving something may make another one of it */
    for (const std::string &s : now.sounds)
        sounds(s, now.at);
    if (now.takes)
    {
        if (seize::begins(now.room))
            s_reaches = now.gives;
        return;
    }
    show(now.shows);
    gives(now.gives);
    for (const int item : now.items)
        if (const DogActor *she = g_magSystem.m_scene.m_pc.m_actor; g_gamMan.addItem((short)item, 0) != 0 && she != nullptr)
            leftPut(item, she->m_trans);                        /* a full bag: it lies before her, and what she leaves for it is asked as always */
    if (now.drawers)
    {
        s_drawers.on = true;
        s_drawers.shook = -10.0;
    }
}

const Drawer *drawerNow()
{
    for (const Drawer &d : s_all.drawers)
        if (d.across == s_drawers.across && d.down == s_drawers.down && holds(d.when))
            return &d;
    return nullptr;
}

void laughs()
{
    s_laughed++;
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    float           at[3] = {};
    if (she != nullptr)
        std::copy_n(she->m_trans, 3, at);
    at[0] += 40.0f, at[2] += 420.0f;                            /* behind the wall, where the big room is */
    for (const std::string &names : s_all.laughs)
        sounds(names, at);
    std::fprintf(stderr, "ror15yard %d somebody laughs next door\n", gameStep());
}

void opens()
{
    const Drawer *d = drawerNow();
    if (d == nullptr)
    {
        s_drawers.shook = slate::now();
        slate::sound(slate::CANT);
        return;
    }
    const Drawer now = *d;
    const float  at[3] = { s_all.front.at[0], s_all.front.at[1], s_all.front.at[2] };
    for (const std::string &s : now.sounds)
        sounds(s, at);
    if (now.sticks)                                             /* it isn't its turn: whoever drew the poster wants her to look there first */
    {
        s_drawers.shook = slate::now();
        s_rattles++;
        return;
    }
    show(now.shows);
    if (const int bit = OPENED + now.across - 1 + (now.down - 1) * ACROSS; !flag(bit))
    {
        flag(bit, true);
        papers::marks(now.across, now.down);
    }
    if (now.wrong)
    {
        wrongs(wrongs() + 1);
        if (wrongs() == LAUGHS || (wrongs() > LAUGHS && wrongs() % 6 == 0))
            laughs();
    }
    else if (std::any_of(now.gives.begin(), now.gives.end(), [](int w) { return w >= 0 && !flag(w); }))
        wrongs(0);                                              /* the next drawing begins unclear again */
    gives(now.gives);
}

/* What she stands before: near, and before her. */
const Spot *finds()
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she == nullptr || fists::before() != 0)                 /* Cross pushes somebody away first */
        return nullptr;
    float yaw = const_cast<DogActor *>(she)->getRotY();
    if (float eyes; feel().view == VIEW_EYES && viewNow(&eyes))
        yaw = eyes;                                             /* she looks where the picture looks */
    const Spot *best = nullptr;
    float       least = 1e9f;
    s_lying.clear();
    if (lost::hand() < 0)
        for (const lost::Lies &l : lost::lying(g_gamMan.getWrdNo()))
        {
            Spot one;
            one.name = lost::NAMES[l.which], one.room = g_gamMan.getWrdNo(), one.reach = 105.0f, one.icon = crayon::HAND, one.up = 30.0f;
            std::copy_n(l.at, 3, one.at);
            one.sounds = { "SE_GET_ITEM" }, one.gives = { lost::HERS - l.which };
            s_lying.push_back(one);
        }
    std::vector<const Spot *> all;
    for (const Spot &spot : s_all.spots)
        all.push_back(&spot);
    for (const Spot &spot : s_lying)
        all.push_back(&spot);
    for (const Spot *of : all)
    {
        const Spot &spot = *of;
        if (spot.room != g_gamMan.getWrdNo() || !holds(spot.when))
            continue;
        const float dx = spot.at[0] - she->m_trans[0], dz = spot.at[2] - she->m_trans[2], far = std::hypot(dx, dz);
        const float off = std::fabs(std::remainder(std::atan2(dx, dz) - yaw, 6.2831853f));
        if (far > spot.reach || (far > 30.0f && off > 1.0f) || std::fabs(spot.at[1] - she->m_trans[1]) > 260.0f)
            continue;
        if (const float bad = far + off * 90.0f; bad < least)
            least = bad, best = &spot;
    }
    return best;
}

bool free_()                                                    /* she listens to the buttons: no scene, no bag, no text */
{
    static int s_not;                                           /* so many steps without her being moved. One or two are nothing: after the time stood still the first step has them */
    if (!playing() || g_magSystem.m_scene.m_pc.m_actor == nullptr || (int)g_magSystem.m_scene.m_menu_id != -1 || sceneRuns())
        return false;
    s_not = gameStep() - controlFrame() < 4 ? 0 : s_not + 1;
    return s_not < 3;
}

bool bagOpen()
{
    return playing() && (int)g_magSystem.m_scene.m_menu_id == 0x10000;
}

GamObjRec *entry(int door)
{
    for (int i = 0; i < g_gamMan.m_objTable->m_num; i++)
        if (g_gamMan.m_objRec[i].m_oid == (u_int)door)
            return &g_gamMan.m_objRec[i];
    return nullptr;
}

bool inWing()
{
    return std::find(std::begin(WING), std::end(WING), g_gamMan.getWrdNo()) != std::end(WING);
}

/* In every step: a save brings its own table, a little after its flags. */
void doors()
{
    const bool now = on(), out = !now && inWing();              /* switched off with her in there: she can still go out */
    if (!now && !out && !flag(STAMP))
        return;                                                 /* never switched on: nothing was changed */
    if (now)
        flag(STAMP, true);
    for (const Ours &d : DOORS)
        if (GamObjRec *rec = entry(d.door); rec != nullptr)
        {
            const bool open = now ? d.opens == ALWAYS || (d.opens >= 0 && flag(d.opens)) : out ? d.opens != NEVER : d.then == 0;
            rec->m_flags = open ? rec->m_flags & ~d.mark : rec->m_flags | d.mark;
            rec->m_28 = now || out ? d.rooms[0] : d.before[0], rec->m_2c = now || out ? d.rooms[1] : d.before[1];
        }
}

void forgets()
{
    for (int i = 0; i < 6; i++)
        g_sequence.m_bits[(FIRST >> 5) + i] = 0;
    lost::forgets();
    papers::forgets();
    s_takesOut = -1;
    s_laughed = s_rattles = 0;
    s_state++;
    hunt::forgets();
}

void closes()
{
    papers::folds();
    if (seize::busy())
        seize::ends();
    s_drawers = {};
}

void moves(unsigned pressed)
{
    int across = s_drawers.across + ((pressed & RIGHT) != 0) - ((pressed & LEFT) != 0), down = s_drawers.down + ((pressed & DOWN_) != 0) - ((pressed & UP) != 0);
    across = std::clamp(across, 1, ACROSS), down = std::clamp(down, 1, DOWN);
    if (across == s_drawers.across && down == s_drawers.down)
        return;
    s_drawers.across = across, s_drawers.down = down;
    slate::sound(slate::MOVES);
}

/* A page is open and gets the buttons. */
void leafs(unsigned pressed)
{
    if (const papers::Paper *p = papers::now(); p != nullptr && papers::leafing() && !p->thing.empty() && (pressed & CROSS) != 0)
    {
        s_takesOut = lost::HERS - lost::word(p->thing);
        papers::folds();
        s_drawers.on = false;
        slate::sound(slate::CHOSEN);
        return;
    }
    if (papers::leafs(pressed))
        sounds("a_pict_page_close|SE_EV2_CLOTH_S");
    if (papers::open())
        s_last = papers::shown();
}

/* What she does with the lost things goes on by itself. */
void things()
{
    if (s_takesOut >= 0 && !bagOpen() && free_())
        lost::inHand(s_takesOut), s_takesOut = -1;
    if (!flag(MENDED) && g_gamMan.getWrdNo() != KENNEL_ROOM && lost::allGiven())      /* she has gone away from there: when she comes back, somebody has been at it */
    {
        flag(MENDED, true);
        lost::accepted();
        s_state++;
    }
    if (g_sequence.m_global[STEP] >= SHUT_FROM)                  /* nobody gets upstairs any more */
        lost::homewards();
}

/* What a save of the first round of the puzzle means now: whoever had a drawing had been where it leads. */
void older()
{
    for (const auto &[had, now] : { std::pair(PAGE2, FACE1), std::pair(PAGE3, FACE2) })
        if (flag(had) && !flag(now))
            flag(now, true);
}
} // namespace

/* ---- for the rest of the game ---- */

int wordNumber(const std::string &word) { return wordOf(word); }

void has(int word)
{
    if (!flag(word))
    {
        flag(word, true);
        s_state++;
    }
}

bool when(std::istringstream &in, When *out)
{
    return rest(in, out, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
}

std::vector<furnish::Thing> things(int chapter, int room, bool beyond)
{
    std::vector<furnish::Thing> all;
    if (chapter != CHAPTER || g_gamMan.m_chapter != CHAPTER)
        return all;
    reads();
    for (const Stands &s : s_all.things)
        if (s.room == room && (s.thing.views || on()) && holds(s.when))
        {
            all.push_back(s.thing);
            if (beyond && s.beyond >= 0.0f)
                all.back().light = s.beyond;
        }
    if (on())
        for (const furnish::Thing &t : lost::things(room))
            all.push_back(t);
    return all;
}

std::set<int> gone(int chapter, int room)
{
    std::set<int> all;
    if (chapter == CHAPTER && g_gamMan.m_chapter == CHAPTER && on())
        for (const auto &[which, when] : s_all.gone)
            if (which.first == room && holds(when))
                all.insert(which.second);
    return all;
}

void moves(int id, float *m)
{
    if (id >= lost::FIRST_THING)
        return lost::moves(id, m);
    const std::size_t which = (std::size_t)(id - FIRST_THING);
    if (which >= s_all.things.size() || !s_all.things[which].flutters)
        return;
    const float t = hunt::inHere() - 1.1f;
    if (t <= 0.0f || t > 2.6f)
        return;
    const float lifts = std::fabs(std::sin(t * 7.5f)) * 0.42f * std::exp(-1.1f * t) * std::min(1.0f, t * 6.0f), s = std::sin(lifts), c = std::cos(lifts), high = 64.0f;
    for (int i = 0; i < 3; i++)                                 /* round its upper edge, out of the wall */
    {
        const float y = m[4 + i], z = m[8 + i], now = c * y + s * z;
        m[12 + i] += high * (now - y);
        m[4 + i] = now, m[8 + i] = c * z - s * y;
    }
}

unsigned state()
{
    return on() && g_gamMan.m_chapter == CHAPTER ? (s_state + lost::state()) * 2 + 1 : 0;
}

void stageComes()
{
    s_fresh = !s_saved;
    s_saved = false;
    closes();
    hunt::leaves();
}

void saveComes(const void *)
{
    s_saved = true;
    s_state++;
    lost::inHand(-1);
    if (!s_before.empty())
        for (std::size_t i = 0; i < s_before.size(); i++)
        {
            unsigned &word = g_sequence.m_bits[(FIRST >> 5) + (int)i];
            word = i == 0 ? word | s_before[i] : i == 2 ? (word & ~0xffu) | s_before[i] : s_before[i];     /* what is done stays done; the count and where things lie are as they were a moment ago */
        }
    s_before.clear();
}

void dies()
{
    if (playing())
        s_before.assign(g_sequence.m_bits + (FIRST >> 5), g_sequence.m_bits + (FIRST >> 5) + 6);
}

void step()
{
    if (!playing())
    {
        if (papers::open() || s_drawers.on)
            closes();
        s_near = nullptr;
        return;
    }
    if (s_fresh)                                                /* the chapter from its beginning, not out of a save */
    {
        s_fresh = false;
        forgets();
    }
    reads();
    older();
    if (on())
        things();
    doors();
    if (!on() || g_gamMan.getWrdNo() < 0)
    {
        closes();
        s_near = nullptr;
        s_pressed = 0;
        s_took = false;
        return;
    }
    const unsigned pressed = s_pressed;
    const bool     took = s_took;                               /* never both: a press that the game got isn't ours as well */
    s_pressed = 0;
    s_took = false;
    if (s_drawers.on && g_gamMan.getWrdNo() != s_all.front.room)
        closes();
    s_drawers.part = std::clamp(s_drawers.part + (s_drawers.on ? 1.0f : -1.0f) / 12.0f, 0.0f, 1.0f);
    lost::step(free_());
    if (seize::step())
    {
        gives(s_reaches);
        sounds("SE_GET_ITEM");
    }
    if (seize::busy())
    {
        s_near = nullptr;
        return;
    }
    s_near = !papers::open() && !s_drawers.on && lost::hand() < 0 && !lost::busy() && free_() ? finds() : nullptr;
    if (papers::open())
        return leafs(pressed);
    if (s_drawers.on)
    {
        if ((pressed & (CIRCLE | TRIANGLE)) != 0)
        {
            s_drawers.on = false;
            slate::sound(slate::BACK);
        }
        else if ((pressed & (SQUARE | SELECT)) != 0)
            papers::opens();
        else if ((pressed & CROSS) != 0)
            opens();
        else if (pressed != 0)
            moves(pressed);
        return;
    }
    if (bagOpen() && (pressed & SELECT) != 0)
        return papers::opens();
    if (took && s_near != nullptr)
        does(*s_near);
}

/* Which room lies behind a door is written in the script of each place as well, beside the door's number: -1 at these. Global 130 is where. */
void leads()
{
    if (!playing() || (!on() && !inWing()))
        return;
    const intptr_t asks = seqVmLoadWord((intptr_t)&g_sequence.m_global[130]);
    if (asks == 0 || (int)seqVmLoadWord(asks) != -1)
        return;
    const int door = (int)seqVmLoadWord(asks + 4), here = g_gamMan.getWrdNo();
    for (const Ours &d : DOORS)
        if (d.door == door && d.opens != NEVER)
            seqVmStoreWord(asks, d.rooms[0] == here ? d.rooms[1] : d.rooms[0]);
}

void pad(unsigned char *six)
{
    if (!playing() || !on())
        return;
    if (seize::busy())
    {
        s_swallow = true;                                       /* what is still down when it is over isn't for the game either */
        return seize::pad(six);
    }
    const unsigned low = (unsigned)(unsigned char)~six[1], high = (unsigned)(unsigned char)~six[0];
    unsigned       now = ((low & 0x48) == 0x40 ? CROSS : 0) | ((low & 0x20) != 0 ? CIRCLE : 0) | ((low & 0x80) != 0 ? SQUARE : 0) | ((low & 0x10) != 0 ? TRIANGLE : 0) |
                   ((high & 0x10) != 0 || six[5] < 0x30 ? UP : 0) | ((high & 0x40) != 0 || six[5] > 0xd0 ? DOWN_ : 0) | ((high & 0x80) != 0 || six[4] < 0x30 ? LEFT : 0) |
                   ((high & 0x20) != 0 || six[4] > 0xd0 ? RIGHT : 0) | ((high & 0x01) != 0 && (low & 0x08) == 0 ? SELECT : 0);
    const unsigned fresh = now & ~s_held;
    s_held = now;
    s_pressed |= fresh;
    const bool ours = papers::open() || s_drawers.on, throws = !ours && lost::pad(fresh, now);
    if (s_takesOut >= 0 && !ours && bagOpen())                  /* and the bag closes by itself */
    {
        static int s_calls;
        six[0] = 0xff, six[1] = (unsigned char)(++s_calls % 8 < 3 ? 0xdf : 0xff);
        return;
    }
    if (throws)
    {
        s_pressed = 0, s_took = false, s_swallow = true;
        six[1] |= 0x60;
        if (lost::busy())
            for (int i = 0; i < 6; i++)
                six[i] = i < 2 ? 0xff : 0x7f;
        return;
    }
    if (ours || ((fresh & CROSS) != 0 && s_near != nullptr))
        s_swallow = true, s_took = !ours;
    if (ours)                                                   /* she stands and looks: nothing of it is for the game */
    {
        six[0] = six[1] = 0xff;
        for (int i = 2; i < 6; i++)
            six[i] = 0x7f;
    }
    else if (s_swallow)
    {
        if ((now & (CROSS | CIRCLE | TRIANGLE | SQUARE | SELECT)) == 0)
            s_swallow = false;
        else
            six[1] |= 0xf0, six[0] |= 0x01;
    }
}

bool looks()
{
    return papers::open() || s_drawers.on || seize::busy();
}

bool sees(float *at)
{
    float least = 1e9f;
    if (papers::open() || s_drawers.on || lost::busy() || !free_())
        return false;
    for (const Spot &spot : s_all.spots)
        if (const float far = notice::counts(spot.at[0], spot.at[2]);
            spot.room == g_gamMan.getWrdNo() && far < least && holds(spot.when))
            least = far, at[0] = spot.at[0], at[1] = spot.at[1] - spot.up, at[2] = spot.at[2];
    return least < 1e9f;
}

bool view(float *eye, float *at, float *lens)
{
    if (seize::view(eye, at, lens))
        return true;
    const DogCamera &cam = g_magSystem.m_scene.m_camera_entity;
    if (s_drawers.part <= 0.0f || !playing())
    {
        std::copy_n(cam.m_trans, 3, s_drawers.eye);
        return false;
    }
    std::copy_n(s_all.front.eye, 3, eye);
    std::copy_n(s_all.front.at, 3, at);
    *lens = s_all.front.lens * (1.0f + 0.10f * (1.0f - s_drawers.part));        /* a breath of coming nearer, no flight through her head */
    return s_drawers.on;
}

/* ---- the picture ---- */

namespace
{
bool onPicture(const float *p, ImVec2 *out)
{
    float  c[4];
    ImVec2 a, b;
    toClip(p, c);
    if (c[3] <= 1.0f)
        return false;
    ui::picture(&a, &b);
    *out = ImVec2(a.x + (c[0] / c[3] + 1.0f) * 0.5f * (b.x - a.x), a.y + (c[1] / c[3] + 1.0f) * 0.5f * (b.y - a.y));
    return true;
}

void ring(ImDrawList *draw, float u)
{
    const Front &f = s_all.front;
    ImVec2       corner[4];
    for (int i = 0; i < 4; i++)
    {
        float       p[3];
        const float x = (float)(s_drawers.across - 1 + (i == 1 || i == 2)), y = (float)(s_drawers.down - 1 + (i >= 2));
        for (int k = 0; k < 3; k++)
            p[k] = f.first[k] + f.across[k] * x + f.down[k] * y;
        if (!onPicture(p, &corner[i]))
            return;
    }
    const ImVec2 off = slate::shakes(slate::now() - s_drawers.shook, u);
    const ImVec2 c((corner[0].x + corner[2].x) * 0.5f + off.x, (corner[0].y + corner[2].y) * 0.5f + off.y);
    const float  wide = std::fabs(corner[1].x - corner[0].x) * 0.56f, high = std::fabs(corner[3].y - corner[0].y) * 0.62f;
    std::vector<ImVec2> way;
    for (int i = 0; i <= 26; i++)                               /* once round and a little more, not quite where it began */
    {
        const float a = -2.2f + 6.75f * (float)i / 26.0f, out = 1.0f + 0.05f * (float)i / 26.0f;
        way.emplace_back(c.x + std::cos(a) * wide * out, c.y + std::sin(a) * high * out);
    }
    slate::stroke(draw, way, u, slate::BRIGHT, 5 + s_drawers.across + s_drawers.down * 3, true, 1.7f);
}
} // namespace

void draw()
{
    if (!playing() || !on())
        return;
    ImVec2 a, b;
    ui::picture(&a, &b);
    const float u = slate::unit(a, b);
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    slate::ready();
    if (s_drawers.on && !papers::open())
    {
        ring(draw, u);
        papers::beside(draw, a, b, s_drawers.part);
    }
    if (bagOpen() && !papers::open())
        papers::fan(draw, a, b);
    papers::draw(draw, a, b);
    if (!papers::open() && !s_drawers.on)
        lost::draw(draw, a, b);
}

/* ---- tests ---- */

void facts(std::map<std::string, std::string> *f)
{
    std::string words;
    for (const auto &[name, bit] : NAMES)
        if (flag(bit))
            words += (words.empty() ? "" : " ") + std::string(name);
    (*f)["yard.has"] = words.empty() ? "nothing" : words;
    (*f)["yard.shows"] = papers::shown();
    (*f)["yard.last"] = s_last;
    (*f)["yard.near"] = s_near != nullptr ? s_near->name : "nothing";
    (*f)["yard.sign"] = s_near != nullptr ? "eye" : "none";
    for (const auto &[name, icon] : SIGNS)
        if (s_near != nullptr && s_near->icon == icon)
            (*f)["yard.sign"] = name;
    (*f)["yard.drawer"] = s_drawers.on ? std::to_string(s_drawers.across) + " " + std::to_string(s_drawers.down) : "none";
    (*f)["yard.wrong"] = std::to_string(wrongs());
    std::string marks;
    for (int i = 0; i < ACROSS * DOWN; i++)
        marks += ".xo"[opened(i % ACROSS + 1, i / ACROSS + 1)];
    (*f)["yard.marks"] = marks;                                 /* row by row: not opened, crossed out, ringed */
    (*f)["yard.moved"] = std::to_string(gone(CHAPTER, g_gamMan.getWrdNo()).size());
    (*f)["yard.rattles"] = std::to_string(s_rattles);
    (*f)["yard.laughs"] = std::to_string(s_laughed);
    (*f)["yard.sound"] = s_heard;
    (*f)["yard.file"] = s_wrong.empty() ? "good" : "wrong in line " + s_wrong;
    hunt::facts(f);
    seize::facts(f);
    ears::facts(f);
    lost::facts(f);
    (*f)["yard.papers"] = std::to_string(papers::hers().size());
    for (const Ours &d : DOORS)
        if (const GamObjRec *rec = playing() ? entry(d.door) : nullptr; rec != nullptr)
            (*f)[std::string("yard.") + d.name] = (rec->m_flags & (LOCKED | SHUT)) != 0 ? "locked" : rec->m_28 < 0 || rec->m_2c < 0 ? "nowhere" : "open";
}

bool order(const std::string &line, std::string *more)
{
    std::istringstream in(line);
    std::string        verb, word;
    in >> verb;
    if (verb == "new")
        forgets();
    else if (verb == "hunt")
        return hunt::order(in, more);
    else if (verb == "lost")
        return lost::order(in, more);
    else if (verb == "has" || verb == "hasn't")
        while (in >> word)
        {
            const int w = wordOf(word);
            if (w < 0 && w > lost::HERS)
            {
                *more = "there is no " + word;
                return false;
            }
            if (w >= 0)
                flag(w, verb == "has");
            s_state++;
        }
    else
    {
        *more = "yard new | has WORD ... | hasn't WORD ... | hunt ...";
        return false;
    }
    return true;
}
} // namespace ror15::yard
