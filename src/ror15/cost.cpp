/* What dying costs. She is back at the room's door, but what she held lies where she fell, it is a step more worn, and her rose
 * has a petal less. Taking it up again brings the petals back. Dying first, and the children have it.
 *
 * None of that has a place in the game's own save. It stands in cost.tsv beside the autosaves, one line per save image, found
 * again by the image's checksum: so it goes with an autosave and with the memory card alike. */
#include "ror15/moments.h"
#include "ror15/tuned.h"
#include "ror15/ror15.h"
#include "ror15/carry.h"
#include "ror15/yard.h"
#include "ror15/block.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/fights.h"
#include "utl/utlgame.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/io/rosepan_paths.h"
#include "task/tsk_chr.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ror15
{
namespace
{
constexpr int   NOTHING = 0xa00, MOST_WEAR = 2, MOST_PETALS = 2, LINES = 400;
constexpr int   STORY[] = { 0xa3b, 0xa3e, 0xa43 };      /* the rapier and the guns: the end of the story needs them */
constexpr int   IMAGE = 0x2d00;                         /* of a save image, what its checksum here counts */
TUNED float ARM = 90.0f;                            /* how near she must stand to take it up, cm */
constexpr float WORN[MOST_WEAR + 1] = { 1.0f, 0.85f, 0.7f };

struct Lost                                             /* one thing that lies somewhere, or that the children have */
{
    int   id = NOTHING, number = 0, chapter = -1, room = -1;
    float at[3] = {};
};

struct Cost
{
    int                petals = 0;
    Lost               lost, taken;
    std::map<int, int> wear;                            /* weapon: steps, 1 or 2 */
    std::map<int, int> nicks;                           /* weapon: tenths of a blow it has blocked since */

    bool nothing() const { return petals == 0 && lost.id == NOTHING && taken.id == NOTHING && wear.empty() && nicks.empty() && deadNone() && leftNone(); }
};

Cost        s_now;
Cost        s_fell;                                     /* as it was when she died, until she stands at the door again */
Lost        s_drops;                                    /* what she held then */
bool        s_dying;
float       s_stood[3];                                 /* where she last was alive: dying itself puts her elsewhere */
u_int       s_object;                                   /* what lies there in this room */
bool        s_scent;                                    /* Brown follows her scent to it */
std::string s_words;
int         s_wordsUntil;

std::filesystem::path file()
{
    static const char *const s_folder = std::getenv("ROR15_SAVES");         /* for tests, as in saves.cpp */
    return (s_folder != nullptr ? std::filesystem::path(s_folder) : std::filesystem::path(RosePan_PathUserDir()) / "autosave") / "cost.tsv";
}

std::string key(const void *image)
{
    uint64_t h = 14695981039346656037ull;
    for (int i = 0; i < IMAGE; i++)
        h = (h ^ ((const unsigned char *)image)[i]) * 1099511628211ull;
    char out[20];
    std::snprintf(out, sizeof(out), "%016llx", (unsigned long long)h);
    return out;
}

void write(std::ostream &out, const Lost &l)
{
    out << ' ' << l.id << ' ' << l.number << ' ' << l.chapter << ' ' << l.room << ' ' << l.at[0] << ' ' << l.at[1] << ' ' << l.at[2];
}

void read(std::istream &in, Lost &l)
{
    in >> l.id >> l.number >> l.chapter >> l.room >> l.at[0] >> l.at[1] >> l.at[2];
}

std::vector<std::string> lines()
{
    std::vector<std::string> all;
    std::ifstream            in(file());
    for (std::string line; std::getline(in, line);)
        all.push_back(line);
    return all;
}

int kindOf(int id)
{
    int kind = 0;
    if (id != NOTHING)
        g_gamMan.m_sysData.getField((short)id, 0x27, &kind);
    return kind;
}

/* For the player: the disc only has names for programmers. */
std::string nameOf(int id)
{
    static const std::map<int, const char *> NAMES = {
        { 0xa25, "dustpan" },     { 0xa26, "broom" },       { 0xa27, "deck brush" },      { 0xa28, "hammer" },     { 0xa29, "ax" },
        { 0xa2a, "saw" },         { 0xa2d, "rusty scissors" }, { 0xa2e, "scissors" }, { 0xa2f, "sickle" },     { 0xa34, "sickle" },
        { 0xa36, "knife" },       { 0xa37, "small knife" }, { 0xa38, "knife" },       { 0xa39, "iron pipe" },  { 0xa3a, "shovel" },
        { 0xa3c, "ax" },          { 0xa3d, "stick" },       { 0xa40, "ice pick" },
    };
    const auto found = NAMES.find(id);
    return found != NAMES.end() ? found->second : kindOf(id) >= 3 ? "weapon" : "food";
}

bool droppable(int id)
{
    return id != NOTHING && kindOf(id) >= 3 && kindOf(id) <= 9 && std::find(std::begin(STORY), std::end(STORY), id) == std::end(STORY);
}

/* The healing thing that gives most, for one who fell with bare hands. */
int bestHealing()
{
    int best = NOTHING, most = 0;
    for (int i = 0; i < 12; i++)
    {
        const GamItemSlot &slot = g_gamMan.getItemHavePtr()->m_begin[i];
        if (slot.m_id == NOTHING || slot.m_rec == nullptr || ((const GamSysRec5 *)slot.m_rec)->m_b8 != 1)
            continue;
        u_short much = 0;
        g_gamMan.m_sysData.getField(slot.m_id, 0x2d, &much);
        if (much > most)
        {
            most = much;
            best = slot.m_id;
        }
    }
    return best;
}

void say(const std::string &words)
{
    s_words = words;
    s_wordsUntil = gameStep() + 180;
    note(words.c_str());
    std::fprintf(stderr, "ror15cost %d %s; petals %d, lies %x, taken %x\n", gameStep(), words.c_str(), s_now.petals,
                 (unsigned)s_now.lost.id, (unsigned)s_now.taken.id);
}

void layDown()
{
    const Lost &l = s_now.lost;
    if (l.id == NOTHING || l.chapter != g_gamMan.m_chapter || l.room != g_gamMan.m_wrdNo || s_object != 0)
        return;
    const float at[4] = { l.at[0], l.at[1] - 3.0f, l.at[2], 1.0f }, turn[4] = { 0.0f, 0.6f, 0.0f, 0.0f };
    s_object = chrCreateItemObj((short)l.id, at, turn);
    if (const float size = carry::fits(l.id); size != 1.0f)
        g_gamMan.setObjScale(s_object, size);           /* as large as it was in her hand */
    std::fprintf(stderr, "ror15cost %x lies at %.0f %.0f %.0f, object %x\n", (unsigned)l.id, at[0], at[1], at[2], s_object);
}
} // namespace

std::string costKept()
{
    std::ostringstream out;
    if (!s_now.nothing())
    {
        out << ' ' << s_now.petals;
        write(out, s_now.lost);
        write(out, s_now.taken);
        for (const auto &[id, steps] : s_now.wear)
            out << ' ' << id << ' ' << steps;
        for (const auto &[id, tenths] : s_now.nicks)            /* below zero: a build that doesn't know them passes them by */
            out << ' ' << -id << ' ' << tenths;
        out << " |";
        leftWrite(out);
        deadWrite(out);
    }
    return out.str();
}

void costSaved(const void *image)
{
    if (!moments::taking())
        costRemember(image, costKept());
}

void costRemember(const void *image, const std::string &words)
{
    std::vector<std::string> all = lines();
    const std::string        sum = key(image);
    std::erase_if(all, [&](const std::string &line) { return line.compare(0, sum.size(), sum) == 0; });
    if (!words.empty())
        all.push_back(sum + words);
    if (all.size() > (size_t)LINES)
        all.erase(all.begin(), all.end() - LINES);
    std::error_code   ec;
    const std::string fresh = file().string() + ".new";
    std::filesystem::create_directories(file().parent_path(), ec);
    std::ofstream out(fresh);
    for (const std::string &line : all)
        out << line << '\n';
    out.close();
    if (out)
        std::filesystem::rename(fresh, file(), ec);
    if (!out || ec)
        std::fprintf(stderr, "ror15: what dying cost wasn't written\n");
}

void costLoaded(const void *image)
{
    s_now = Cost();
    deadForget();
    leftForget();
    s_object = 0;
    const std::string sum = key(image);
    for (const std::string &line : lines())
        if (line.compare(0, sum.size(), sum) == 0)
        {
            std::istringstream in(line.substr(sum.size()));
            in >> s_now.petals;
            read(in, s_now.lost);
            read(in, s_now.taken);
            for (int id, steps; in >> id >> steps;)
                if (id < 0)
                    s_now.nicks[-id] = std::max(steps, 0);
                else
                    s_now.wear[id] = std::clamp(steps, 1, MOST_WEAR);
            in.clear();
            std::string rest;
            std::getline(in, rest);
            std::istringstream things(rest), dead(rest);
            leftRead(things);
            deadRead(dead);
            s_now.petals = std::clamp(s_now.petals, 0, MOST_PETALS);
        }
}

/* The game's own names say who is one: bshfm (Hoffman), bsbird, bsfish, bsgrg, bsdog. The fish and birds before them are ordinary ones. */
static bool bossHere()
{
    constexpr int HOFFMAN = 6, DOG = 10;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        u_short life = 0;
        if (emy == nullptr || emy->GetType() < HOFFMAN || emy->GetType() > DOG)
            continue;
        g_gamMan.getObjParam(emy->GetOid(), 0x1b, &life);
        if (life > 0)
            return true;
    }
    return false;
}

void costOfDying()
{
    s_dying = feel().death_cost != 0.0f;
    if (s_dying && feel().boss_keeps != 0.0f && bossHere())         /* his second try is as fair as the first */
    {
        s_dying = false;
        debug::tell("A boss: dying costs her nothing");
    }
    if (!s_dying)
        return;
    s_fell = s_now;
    s_drops = Lost();
    const int held = g_gamMan.m_equipItem;
    s_drops.id = droppable(held) ? held : bestHealing();
    s_drops.number = 1;
    s_drops.chapter = g_gamMan.m_chapter;
    s_drops.room = g_gamMan.m_wrdNo;
    std::copy(s_stood, s_stood + 3, s_drops.at);
}

void costTick()
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    u_short         life = 0;
    if (she == nullptr || g_gamMan.m_pcPtr == NULL || (g_gamMan.m_flags2 & 3) != 0)
        return;
    g_gamMan.getPcParam(0x1b, &life);
    if (life > 0)
        std::copy(she->m_trans, she->m_trans + 3, s_stood);
}

bool costLies(float *at)
{
    if (s_object != 0)
        std::copy(s_now.lost.at, s_now.lost.at + 3, at);
    return s_object != 0;
}

void costAtTheDoor()
{
    static const char *s_armed = std::getenv("ROR15_ARMED");    /* for tests: "a39" puts an iron pipe in her hand */
    if (s_armed != nullptr)
    {
        char *rest = const_cast<char *>(s_armed);
        s_armed = nullptr;
        for (bool first = true; *rest != '\0'; first = false)      /* "a39,a36": the first in her hand, the others in the bag */
        {
            const short id = (short)std::strtol(rest, &rest, 16);
            if (g_gamMan.canAddItem(0, id) == 0 && g_magSystem.m_scene.m_pc.m_actor != nullptr)     /* no room: beside her */
                leftPut(id, g_magSystem.m_scene.m_pc.m_actor->m_trans);
            else if (g_gamMan.hasItem(id, 0) == 0)
                g_gamMan.addItem(id, 0);
            if (first)
                g_gamMan.equipItem(id);
            if (*rest != ',')
                break;
            rest++;
        }
    }
    static const char *s_loses = std::getenv("ROR15_LOST");     /* for tests: "a39 ROOM X Y Z": that lies there, as if she had died */
    if (s_loses != nullptr)
    {
        Lost &l = s_now.lost;
        if (std::sscanf(s_loses, "%x %d %f %f %f", (unsigned *)&l.id, &l.room, &l.at[0], &l.at[1], &l.at[2]) == 5)
        {
            l.number = 1;
            l.chapter = g_gamMan.m_chapter;
        }
        s_loses = nullptr;
    }
    if (!s_dying)
        return;
    s_dying = false;
    const Lost lay = s_now.lost;                                /* s_now is the door's again: this lay somewhere when she came in */
    const bool fetched = lay.id != NOTHING && s_fell.lost.id == NOTHING;
    if (fetched)
        g_gamMan.addItem((short)lay.id, 0);                     /* and she had it back before she fell: into her bag, as it was */
    std::string words = "A petal is gone";
    if (s_fell.lost.id != NOTHING)
    {
        s_now.taken = s_fell.lost;
        words = "The children took her " + nameOf(s_fell.lost.id);
    }
    s_now.lost = Lost();
    s_now.petals = std::min(s_fell.petals + 1, MOST_PETALS);
    /* what she only found after the door lies where she found it: nothing to drop then */
    if (s_drops.id != NOTHING && g_gamMan.hasItem((short)s_drops.id, 0) != 0 && !yard::paid(s_drops.id))
    {
        g_gamMan.delItem((short)s_drops.id, 1);
        s_now.lost = s_drops;
        if (droppable(s_drops.id))
            s_now.wear[s_drops.id] = std::min(s_now.wear[s_drops.id] + 1, MOST_WEAR);
        words += ". Her " + nameOf(s_drops.id) + " lies where she fell";
    }
    say(words);
}

void costInTheRoom()
{
    leftInTheRoom();
    layDown();
}

void costLay(int id, int room, const float *at)
{
    if (s_object != 0)
        g_gamMan.releaseChr(s_object);
    s_object = 0;
    s_now.lost = Lost();
    if (id < 0)
        return;
    s_now.lost.id = id;
    s_now.lost.number = 1;
    s_now.lost.chapter = g_gamMan.m_chapter;
    s_now.lost.room = room;
    std::copy(at, at + 3, s_now.lost.at);
    layDown();
}

void costLeaves()
{
    leftLeaves();
    if (s_object != 0)
        g_gamMan.releaseChr(s_object);
    s_object = 0;
}

void costForget()
{
    s_now = Cost();
    deadForget();
    leftForget();
    s_dying = false;
    s_object = 0;
}

bool costTakeUp(MagLifePC *pc)
{
    Lost &l = s_now.lost;
    if (s_object == 0 || l.id == NOTHING || pc->m_actor == nullptr)
        return false;
    const float *at = pc->m_actor->m_trans;
    if (std::hypot(at[0] - l.at[0], at[2] - l.at[2]) > ARM || std::fabs(at[1] - l.at[1]) > 80.0f)
        return false;
    if (leftWants(pc, l.id))
        return true;
    if (g_gamMan.addItem((short)l.id, 0) != 0)
    {
        say("Her bag is full");
        return true;
    }
    if (droppable(l.id))
        g_gamMan.equipItem((short)l.id);
    const std::string name = nameOf(l.id);
    costLeaves();
    l = Lost();
    if (s_scent)
        g_magSystem.m_scene.m_bwn_ctrl.cancelFind();            /* he has done it */
    s_scent = false;
    s_now.petals = 0;
    pc->playSe(1);
    say("She has her " + name + " again");
    return true;
}

int costPetals()
{
    return feel().death_cost != 0.0f ? s_now.petals : 0;
}

float costWear(int item)
{
    const auto found = s_now.wear.find(item);
    return (feel().death_cost == 0.0f && feel().block == 0.0f) || found == s_now.wear.end() ? 1.0f : WORN[found->second];
}

int costStep(int item)
{
    const auto found = s_now.wear.find(item);
    return found == s_now.wear.end() ? 0 : found->second;
}

/* The end of the story needs the rapier: that one doesn't wear. */
void costWears(int item, float blows)
{
    if (item == NOTHING || costStep(item) >= MOST_WEAR || std::find(std::begin(STORY), std::end(STORY), item) != std::end(STORY))
        return;
    int &tenths = s_now.nicks[item];
    tenths += (int)std::lround(blows * 10.0f);
    if (tenths < block::holds(item) * 10)
        return;
    s_now.nicks.erase(item);
    const int step = ++s_now.wear[item];
    utlPlaySe(0x1e, 0, nullptr);
    costSay("Her " + nameOf(item) + (step == 1 ? " is worn" : " is badly worn"), 150);
    debug::tell("Her " + nameOf(item) + (step == 1 ? " is worn" : " is badly worn"));
}

void costRepair(int item)
{
    s_now.wear.erase(item);
    s_now.nicks.erase(item);
}

std::string costName(int item)
{
    return nameOf(item);
}

void costSay(const std::string &words, int frames)
{
    say(words);
    s_wordsUntil = gameStep() + frames;
}

bool costDroppable(int item)
{
    return droppable(item);
}

bool scentTake()
{
    s_scent = feel().brown_scent != 0.0f && s_now.lost.id != NOTHING && s_now.lost.chapter == g_gamMan.m_chapter;
    return s_scent;
}

int scentRoom(float *at)
{
    if (!s_scent || s_now.lost.id == NOTHING || s_now.lost.chapter != g_gamMan.m_chapter)
        return -1;
    std::copy(s_now.lost.at, s_now.lost.at + 3, at);
    at[3] = 1.0f;
    return s_now.lost.room;
}

void scentDrop()
{
    s_scent = false;
}

std::string costLost()
{
    const Lost &l = s_now.lost;
    if (l.id == NOTHING)
        return "";
    return "I dropped my " + nameOf(l.id) + (l.chapter == g_gamMan.m_chapter && l.room == g_gamMan.m_wrdNo ? ". It lies in this room." : ". It still lies where I fell.");
}

const char *costWords()
{
    return gameStep() < s_wordsUntil && !s_words.empty() ? s_words.c_str() : nullptr;
}
} // namespace ror15
