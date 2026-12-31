/* A test room out of any room: enemies of ours, placed where they can be reached, away from her and from each other.
 *
 * ROR15_ENEMIES="3" or "2 pig" or "3 any", also "1 imp guard": as soon as she can move in a room that has none. Their rules (which sign leads from
 * which state to which) are our own; only the models and the numbers of their kind come from the player's disc. */
#include "ror15/tumble.h"
#include "ror15/boss.h"
#include "ror15/ask.h"
#include "ror15/furnish.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "task/tsk_man.h"
#include "game/gamstat.h"
#include "mag/maglifebwn.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rosepan_eventtest.h"
#include "sct/sctlayer.h"
#include "sequence/sequence.h"
#include "utl/utlrand.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace ror15
{
namespace
{
enum State { NEAR = 3, DEAD = 4, STARES = 5, STROLLS = 8, IRRITATED = 14 };
enum Sign { BARKED = 1, SEES = 5, DONE = 22, FAILED = 23, SIGNS = 24, STATES = 17 };

struct Rule
{
    int state, sign, next;
};
constexpr Rule RULES[] = {
    { STROLLS, SEES, NEAR },    { STROLLS, BARKED, STARES },
    { NEAR, DONE, IRRITATED },  { NEAR, FAILED, IRRITATED },  { NEAR, BARKED, STARES },
    { IRRITATED, FAILED, NEAR }, { IRRITATED, DONE, NEAR },   { IRRITATED, BARKED, STARES },
    { STARES, DONE, NEAR },     { STARES, FAILED, NEAR },     { DEAD, FAILED, NEAR },
};

struct Kind
{
    int  id, type, model;
    char name[33];
};

/* Everybody in the disc's tables who is an imp (0), a pig (1) or a goat (2) and has a model. */
std::vector<Kind> kinds()
{
    static const int  SIZES[4] = { 0xa0, 0xa0, 0xc0, 0xe0 };
    std::vector<Kind> all;
    GamSysData       &data = g_gamMan.m_sysData;
    if (std::getenv("ROR15_LOG") != nullptr)                /* what a blow with each weapon does to one without armour, as scnCalcDamage works it out */
    {
        u_short strength = 0;
        g_gamMan.getPcParam(0x1d, &strength);
        const int items = (int)std::min<intptr_t>((data.m_table[6] - data.m_table[5]) / 0x200, 0x1ff);
        for (int i = 0; i < items; i++)
        {
            const int id = 5 << 9 | i;
            int       kind = 0, bonus = 0;
            float     times = 0.0f;
            char      name[33] = "";
            data.getField((short)id, 0x27, &kind);
            data.getField((short)id, 0x2a, &bonus);
            data.getField((short)id, 0x2b, &times);
            std::memcpy(name, ((const GamSysRec *)data.getRec((short)id))->m_name_eng, 32);
            if (kind >= 3 && kind <= 9)
                std::fprintf(stderr, "ror15weapon %x kind %d damage %.0f %s\n", (unsigned)id, kind, (float)strength * times + (float)bonus, name);
        }
    }
    const int         table = 2;
    const int         count = (int)std::min<intptr_t>((data.m_table[table + 1] - data.m_table[table]) / SIZES[table], 0x1ff);
    for (int i = 0; i < count; i++)
    {
        Kind    k = { table << 9 | i, -1, -1, "" };
        u_short type[8] = { 0xffff }, model[8] = { 0xffff };
        data.getField(k.id, 0x72, type);
        data.getField(k.id, 0xf, model);
        std::memcpy(k.name, ((const GamSysRec *)data.getRec((short)k.id))->m_name_eng, 32);
        k.type = type[0];
        k.model = model[0];
        if (std::getenv("ROR15_LOG") != nullptr)
            std::fprintf(stderr, "ror15kind %x type %d model %x %s\n", (unsigned)k.id, k.type, (unsigned)k.model, k.name);
        u_short life[8] = {};
        data.getField(k.id, 0x1c, life);
        if (life[0] >= 5000)                    /* the story's own, which nobody is meant to kill */
            continue;
        if (k.type <= 2 && k.model != 0xffff && k.model != 0 && k.name[0] != '\0')
            all.push_back(k);
    }
    return all;
}

/* A number of its own for whoever we bring. By itself the game gives them 6f, 70, 71 ... and two scripts of the disc bring their own people by the same ones (chapter 2, room 10; chapter 4, room 36):
 * the second one of a number took the first one's place, and the first stood there for good, dead or alive, and nothing could move it. No script uses 75 to 7f. */
u_int freeNumber()
{
    for (u_int slot = 0x7f; slot >= 0x40; slot--)
        if (g_gamMan.m_achr[slot] == nullptr)
            return 0x91000000 | slot;
    return 0;
}

u_int spawn(const Kind &kind, const float *at, float facing)
{
    static char                s_table[STATES * SIGNS];
    static _tagEnemyTransition s_moves;
    if (s_moves.m_states == 0)
    {
        for (const Rule &r : RULES)
            s_table[r.state * SIGNS + r.sign] = (char)r.next;
        s_moves.m_states = STATES;
        s_moves.m_inputs = SIGNS;
        seqVmStoreWord((intptr_t)&s_moves.m_table, (intptr_t)s_table);
    }
    _tagEnemyParam prm = {};
    prm.m_rot[1] = facing;
    prm.m_start_state = STROLLS;
    prm.m_p5b = 1.0f;
    prm.m_p5f = 600.0f;
    prm.m_item_kind = 0xa00;            /* empty hands */
    prm.m_name = (u_short)kind.id;
    float     pos[4] = { at[0], at[1], at[2], 1.0f };
    const u_int number = freeNumber();
    const int   actor = number == 0 ? -1 : g_gamMan.createObjByModel(kind.model, 0, kind.id, pos, -1, 0);
    if (actor < 0)
        return 0;
    ACHRstat *chr = new ACHRstat(number, actor, (short)kind.id);
    chr->init((short)kind.id);
    chr->initParamFuncs();
    chr->setPos(pos);
    chr->clearSecta(1);                 /* found on her layer of the floor; as an enemy it is on the other, and a cell of hers leads nowhere there */
    g_gamMan.set_achr(number, chr);
    const u_int oid = g_emyManager.addEmy(kind.type, (short)kind.id, chr, &prm, &s_moves, pos, number, 0);
    if (oid == 0)
    {
        g_gamMan.m_achr[number & 0x1ff] = nullptr;
        return 0;
    }
    g_gamMan.setObjPos(oid, pos);
    g_gamMan.m_achrList.add(chr);
    return oid;
}

/* Has he a floor of his own there? As an enemy he is on the other layer of the floor map, where a room has one. */
bool hisFloor(const float *at)
{
    const SctLayer &his = g_magSystem.m_scene.m_8542c.m_list[1];
    return his.m_head == nullptr || his.m_cells == nullptr || g_gamMan.findSectaCell(at, nullptr, 1) != nullptr;
}

/* Places she can walk to, each as far as it can be from her and from the ones before. The floor map alone doesn't know that: it goes on behind walls, and emyCanReach
 * says yes as soon as two parts of it hang together somewhere (hallway 173 of chapter 1: nobody ever stood where she could get to him). */
std::vector<std::vector<float>> places(const float *her, int count)
{
    constexpr float APART = 90.0f;              /* cm: nearer to each other or to her nobody begins */
    const std::vector<std::array<float, 3>> feet = furnish::everywhere();
    const auto good = [&](const float *at) { return furnish::among(feet, at) && hisFloor(at); };
    std::vector<std::vector<float>> could, chosen;
    for (int i = 0; i < 1500; i++)
    {
        const float a = utlRandRangeF(0.0f, 6.28f), d = utlRandRangeF(200.0f, i < 700 ? 2200.0f : 700.0f);
        float       from[4] = { her[0], her[1], her[2], 1.0f }, to[4] = { her[0] + std::sin(a) * d, her[1], her[2] + std::cos(a) * d, 1.0f };
        if (g_gamMan.pickSectaCell(to, 0) != NULL && emyCanReach(from, to))
        {
            to[1] = g_gamMan.getFloorY(to);
            if (std::fabs(to[1] - her[1]) < 150.0f && good(to))
                could.push_back({ to[0], to[1], to[2] });
        }
    }
    for (int looked = 0; (int)chosen.size() < count;)
    {
        float best = -1.0f;
        size_t which = 0;
        for (size_t i = 0; i < could.size(); i++)
        {
            float d = std::hypot(could[i][0] - her[0], could[i][2] - her[2]);
            for (const auto &c : chosen)
                d = std::min(d, 1.3f * std::hypot(could[i][0] - c[0], could[i][2] - c[2]));
            if (d > best)
            {
                best = d;
                which = i;
            }
        }
        if (best < APART)
        {
            if (++looked > (chosen.empty() ? 2 : 1))                /* no room for more: fewer come */
                break;
            could.clear();                      /* a small room has nothing two metres from her: then wherever she could stand, and when she is alone on a gallery, below it */
            for (const auto &p : feet)
                if (const float at[4] = { p[0], p[1], p[2], 1.0f }; (looked == 2 || std::fabs(p[1] - her[1]) < 150.0f) && g_gamMan.pickSectaCell(at, 0) != NULL && hisFloor(at))
                    could.push_back({ p[0], p[1], p[2] });
            continue;
        }
        chosen.push_back(could[which]);
        could.erase(could.begin() + (long)which);
    }
    return chosen;
}
} // namespace

unsigned bringOne(int kind, const float *at, float facing)
{
    static const std::vector<Kind> s_kinds = kinds();
    for (const Kind &k : s_kinds)
        if (k.id == kind)
        {
            const float   spot[4] = { at[0], at[1], at[2], 1.0f };
            const u_int   oid = spawn(k, spot, facing);
            std::fprintf(stderr, "ror15 enemy %x: kind %x type %d %s at %.0f %.0f %.0f\n", oid, (unsigned)k.id, k.type, k.name, at[0], at[1], at[2]);
            return oid;
        }
    return 0;
}

static std::vector<std::pair<Kind, std::vector<float>>> s_same;     /* who came last time, and where: after loading the same ones */
static int s_apart;                             /* so many of them stand where she can't walk to */
static bool                                            s_again;
static bool s_grab;                     /* they want to hold her: the mark the story's scripts give some of them */

int bringEnemies(int count, const std::string &who, bool guard, const float *at, const float *facing)
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she == nullptr)
        return 0;
    std::vector<Kind> can;
    const int         type = who == "pig" ? 1 : who == "goat" ? 2 : who == "any" ? -1 : 0;
    for (const Kind &k : kinds())
        if (type < 0 || k.type == type)
            can.push_back(k);
    int here = 0;
    standGuard(guard);
    if (!s_again || at != nullptr)
    {
        s_same.clear();
        std::vector<std::vector<float>> spots;
        const std::vector<std::array<float, 3>> feet = at != nullptr ? furnish::everywhere() : std::vector<std::array<float, 3>>();
        s_apart = 0;
        bool                                    hers = true;            /* the place that was asked for is one she can walk to: then the others beside it are too */
        for (int i = 0; at != nullptr && i < 19 && (int)spots.size() < count; i++)      /* round it, a metre apart, then another ring */
        {
            const float ring = i == 0 ? 0.0f : i < 7 ? 100.0f : 200.0f, turn = i < 7 ? (float)i * 1.05f : (float)i * 0.5236f;
            float       to[4] = { at[0] + std::sin(turn) * ring, she->m_trans[1], at[1] + std::cos(turn) * ring, 1.0f };
            if (g_gamMan.pickSectaCell(to, 0) == NULL)
                continue;
            to[1] = g_gamMan.getFloorY(to);
            const bool there = furnish::among(feet, to) && hisFloor(to);
            if (i == 0)
                hers = there;
            if (there || !hers)
            {
                spots.push_back({ to[0], to[1], to[2] });
                s_apart += !there;              /* counted before they come: who stands there is in her way himself */
            }
        }
        if (at == nullptr)
            spots = places(she->m_trans, count);
        for (const auto &spot : spots)
            if (!can.empty())
                s_same.push_back({ can[(size_t)utlRandRange(0, (int)can.size() - 1)], spot });
    }
    for (const auto &[k, spot] : s_same)
    {
        const u_int oid = spawn(k, spot.data(), facing != nullptr ? *facing : guard ? std::atan2(spot[0] - she->m_trans[0], spot[2] - she->m_trans[2]) : utlRandRangeF(-3.1f, 3.1f));
        if (s_grab && g_gamMan.getAchr(oid) != nullptr)
            g_gamMan.getAchr(oid)->m_attr[1] |= 1;
        here += oid != 0;
        if (guard)
            knowsOfHer(oid, false);
        std::fprintf(stderr, "ror15 enemy %x: kind %x type %d %s at %.0f %.0f %.0f\n", oid, (unsigned)k.id, k.type, k.name, spot[0], spot[1], spot[2]);
    }
    return here;
}

int apartNow()
{
    return s_apart;
}

/* For tools/spots.py: where a fight would put so many of them, so many times over. Nobody comes; it is only counted who would stand where nobody gets to him. */
std::string wouldStand(int count, int times, std::string *more, int *here, int *bad)
{
    const DogActor *she = g_magSystem.m_scene.m_pc.m_actor;
    if (she == nullptr)
        return "she isn't here";
    const std::vector<std::array<float, 3>> feet = furnish::everywhere();
    const uint32_t luck = g_utl_rand_seed;
    int            asked = 0, came = 0, apart = 0, tight = 0, floorless = 0;
    float          nearest = 1.0e9f;
    for (int i = 0; i < times; i++)
    {
        utlRandSeed(0x15151515u + (uint32_t)i * 7919u);
        const std::vector<std::vector<float>> all = places(she->m_trans, count);
        asked += count;
        came += (int)all.size();
        for (const auto &p : all)
        {
            const float at[4] = { p[0], p[1], p[2], 1.0f };
            const bool  hers = furnish::among(feet, at), his = hisFloor(at);
            const bool  beside = !hers && furnish::among(feet, at, 40.0f);
            nearest = std::min(nearest, std::hypot(p[0] - she->m_trans[0], p[2] - she->m_trans[2]));
            apart += !hers && !beside;
            tight += beside;
            floorless += !his;
            if (!hers || !his)
            {
                char line[120];
                std::snprintf(line, sizeof(line), "  %.0f %.0f height %.0f: %s\n", p[0], p[2], p[1], hers ? "no floor of his own" : beside ? "no room for a body" : "she can't get there");
                *more += line;
            }
        }
    }
    utlRandSeed(luck);
    *here = came;
    *bad = apart + tight + floorless;
    char line[200];
    std::snprintf(line, sizeof(line), "%d asked, %d came, %d apart, %d tight, %d without floor, nearest %.0f, %zu places on foot", asked, came, apart, tight, floorless, came > 0 ? nearest : 0.0f, feet.size());
    return line;
}

void testRoomTick()
{
    static const char *const s_env = std::getenv("ROR15_ENEMIES");
    static int               s_room = -1, s_seen, s_calm;
    if (s_env == nullptr || *s_env == '\0')
        return;
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    s_calm = controlFrame() != s_seen && !status.busy ? s_calm + 1 : 0;
    s_seen = controlFrame();
    static unsigned s_loaded;
    if (s_calm < 10 || g_gamMan.m_wrdNo < 0 || (g_gamMan.m_flags2 & 3) != 0 || (g_gamMan.m_wrdNo == s_room && s_loaded == loads()))
        return;
    s_again = g_gamMan.m_wrdNo == s_room;
    s_loaded = loads();
    s_room = g_gamMan.m_wrdNo;
    char who[16] = "imp", how[16] = "";
    int  count = 3;
    std::sscanf(s_env, "%d %15s %15s", &count, who, how);
    const char *const grabs = std::getenv("ROR15_ENEMIES");
    if (grabs != nullptr && std::strstr(grabs, " grab") != nullptr)
        s_grab = true;
    if (bringEnemies(std::clamp(count, 1, 8), who, std::strcmp(how, "guard") == 0) == 0)
        std::fprintf(stderr, "ror15: no enemy could be brought into this room\n");
}
} // namespace ror15

namespace ror15
{
/* ROR15_PUPPET=still, sneak, run or sprint: for tests, she goes up to the nearest enemy from behind that way, and strikes. fight: until they are
 * dead; fists: the same, with kicks and stomps between. */
bool puppet(unsigned char *stick_x, unsigned char *stick_y, unsigned *buttons)
{
    static const char *const s_env = std::getenv("ROR15_PUPPET");
    if (s_env == nullptr && askLeads().empty())
        return false;
    static const bool s_kills = s_env != nullptr && std::strcmp(s_env, "dead") == 0;        /* fights till they are dead, saves, loads: they have to stay dead */
    const std::string how = s_kills ? "fight" : s_env != nullptr ? s_env : askLeads();
    static int      s_since;                                /* they come one frame before they are in their places */
    static int      s_had, s_none, s_times;
    static unsigned s_tug, s_count, s_number;
    if (s_number != askLeadNumber())
    {
        s_number = askLeadNumber();
        s_since = s_had = s_none = s_times = 0;
        s_tug = s_count = 0;
    }
    if (how.compare(0, 5, "show ") == 0)                    /* "show hold_break,sude_stomp": her motions one after another, in the log by frame */
    {
        static unsigned s_read;
        static size_t   s_which = (size_t)-1;
        std::vector<std::string> names;
        std::string              rest = how.substr(5);
        for (size_t at; !rest.empty(); rest = at == std::string::npos ? "" : rest.substr(at + 1))
        {
            at = rest.find(',');
            names.push_back(rest.substr(0, at));
        }
        if (controlFrame() == 0)
            return true;
        const size_t which = s_read++ / 45;
        if (which != s_which && which < names.size())
        {
            MagLifePC &pc = g_magSystem.m_scene.m_pc;
            const int  no = pc.changeMotion(1.0f / 60.0f, names[which].c_str(), 0, NULL, -1);
            std::fprintf(stderr, "ror15show %s motion %d frames %.0f\n", names[which].c_str(), no, no < 0 ? 0.0f : pc.m_actor->getMotionLength(no));
        }
        s_which = which;
        return true;
    }
    if (how == "scene" || how == "pages" || how == "where")   /* scene: it waits, and goes on. pages: they are turned, in every scene. where: then saved and loaded, once */
    {
        static int s_read, s_since;
        s_read++;
        const bool plays = sceneRuns();
        s_since = plays || sceneStands() ? s_since + 1 : 0;
        static int s_heard, s_after;
        s_heard += plays && g_gamMan.m_chapter > 0 && g_gamMan.m_chapter < 90 ? 1 : 0;
        s_after = s_heard > 0 && !plays && !sceneStands() ? s_after + 1 : 0;
        if (how == "where" && s_after == 90 && s_heard < 1000000)
        {
            s_heard = 1000000;
            saveAndLoad();
        }
        const int at = s_since % 600;
        if (how == "scene")
            *buttons |= (at > 60 && at < 66) || (at > 210 && at < 216) ? 1u << 12 : 0u;
        else
            *buttons |= at > 60 && at < 130 && !sceneHurries() ? 1u << 12 : 0u;
        return true;
    }
    MagLifePC        &pc = g_magSystem.m_scene.m_pc;
    if (pc.m_actor == nullptr)
        return true;
    const bool     caught = how.rfind("caught", 0) == 0;
    const unsigned pulls = caught && how.size() > 7 ? (unsigned)std::clamp(std::atoi(how.c_str() + 7), 3, 90) : 5;
    if ((caught || how == "fight" || how == "fists") && tumble::lies())       /* on the floor: the stick away from the nearest of them */
    {
        float near = 1.0e9f, x = 0.0f, z = 0.0f;
        for (EmyMain *emy : g_emyManager.m_emy)
            if (float at[4] = {}; emy != nullptr)
            {
                emy->getBasePos(at);
                if (const float d = std::hypot(at[0] - pc.m_actor->m_trans[0], at[2] - pc.m_actor->m_trans[2]); d < near)
                    near = d, x = pc.m_actor->m_trans[0] - at[0], z = pc.m_actor->m_trans[2] - at[2];
            }
        float heading = pc.m_scene->m_camera_entity.getRotY();
        viewRotY(&heading);
        const float way = std::atan2(x, z) - heading;
        *stick_x = (unsigned char)std::clamp(127.5f + std::sin(way) * 127.5f, 0.0f, 255.0f);
        *stick_y = (unsigned char)std::clamp(127.5f - std::cos(way) * 127.5f, 0.0f, 255.0f);
        return true;
    }
    if (how == "struggle" || caught || how == "fight" || how == "fists" || how == "boss")                /* held: five or six tugs a second */
    {
        if (pc.m_state == 8)
        {
            *buttons |= ++s_tug % pulls < 2 ? 1u << 5 : 0u;
            return true;
        }
    }
    if (how == "still" || caught)
        return true;
    if (how == "brown")             /* "Go" after two calm seconds, then she stands: where does he go? */
    {
        static int      s_steps;
        MagLifeBwnCtrl &dog = g_magSystem.m_scene.m_bwn_ctrl;
        float           at[4] = {};
        if (dog.m_bwn != nullptr)
            dog.m_bwn->getPosition(at);
        if (s_steps == 40)                          /* 1: he is with her, shown and on his own; the story does that */
        {
            std::fprintf(stderr, "ror15brown mode %d, flags %x, figure %d\n", g_gamMan.m_inuMode, g_gamMan.m_dogPtr != nullptr ? g_gamMan.m_dogPtr->m_flags : 0u, g_gamMan.m_dogChrNo);
            g_gamMan.setInuMode(1);
        }
        if (s_steps == 200)
            std::fprintf(stderr, "ror15brown mode %d, flags %x, figure %d, his %d\n", g_gamMan.m_inuMode, g_gamMan.m_dogPtr != nullptr ? g_gamMan.m_dogPtr->m_flags : 0u, g_gamMan.m_dogChrNo, g_gamMan.m_dogPtr != nullptr ? g_gamMan.m_dogPtr->m_actor : -1);
        if (s_steps == 50 && dog.m_bwn != nullptr && (std::getenv("ROR15_AT") != nullptr || std::fabs(at[0]) + std::fabs(at[2]) < 1.0f))      /* and put him beside her */
        {
            float *her = pc.m_actor->m_trans;
            const char *const spot = std::getenv("ROR15_AT");       /* "X Y Z": she stands there */
            if (spot != nullptr && std::sscanf(spot, "%f %f %f", &her[0], &her[1], &her[2]) == 3)
                pc.m_actor->m_dirty = 1;
            const float  beside[4] = { her[0] + 40.0f, her[1], her[2] + 40.0f, 1.0f };
            dog.setPos(beside);
        }
        if (++s_steps == 60)
        {
            std::fprintf(stderr, "ror15brown go: %d\n", dog.orderGo(0));
            for (int i = 0; dog.m_bwn != nullptr && i < dog.m_bwn->m_num_search_line; i++)
                std::fprintf(stderr, "ror15brown way %d: %.0f %.0f %.0f, %.0f wide\n", i, dog.m_bwn->m_search_line[i][0], dog.m_bwn->m_search_line[i][1], dog.m_bwn->m_search_line[i][2], dog.m_bwn->m_search_width[i]);
        }
        float lies[4];
        if (s_steps == 330 && costLies(lies))       /* she goes there and takes it up; then "Go" again: nothing left to lead her to */
        {
            std::copy(lies, lies + 3, pc.m_actor->m_trans);
            pc.m_actor->m_dirty = 1;
            std::fprintf(stderr, "ror15brown taken up: %d\n", costTakeUp(&pc));
        }
        if (s_steps == 390)
        {
            dog.orderGo(0);
            std::fprintf(stderr, "ror15brown again: state %d, %s\n", dog.m_state, scentRoom(lies) < 0 ? "no scent" : "still a scent");
        }
        if (s_steps % 30 == 0)
            std::fprintf(stderr, "ror15brown room %d %s state %d phase %d why %d mode %d motion %d turn %.2f of %.2f index %.2f at %.0f %.0f %.0f\n", g_gamMan.m_wrdNo, dog.m_bwn != nullptr ? "here" : "not here", dog.m_state, dog.m_08, dog.m_0c, dog.m_bwn != nullptr ? dog.m_bwn->m_state : -9, dog.m_bwn != nullptr ? dog.m_bwn->getMotionSeq() : -9, dog.m_bwn != nullptr ? dog.m_bwn->getRotY() : 0.0f, dog.m_bwn != nullptr ? dog.m_bwn->m_turn_rot_y : 0.0f, dog.m_bwn != nullptr ? dog.m_bwn->m_pos_index / 65536.0f : 0.0f, at[0], at[1], at[2]);
        return true;
    }
    if (how == "full")              /* a full bag and something beside her: cross, L2, cross; then away and back for what she left */
    {
        static int s_read;
        if (controlFrame() == 0)
            return true;
        const int at = ++s_read;
        *buttons |= (at > 150 && at < 154) || (at > 270 && at < 274) || (at > 520 && at < 524) ? 1u << 5 : 0u;
        *buttons |= at > 210 && at < 214 ? 1u << 9 : 0u;
        return true;
    }
    if (how == "swap")              /* L2 every second and a half */
    {
        static int s_read;
        *buttons |= ++s_read % 45 < 3 ? 1u << 9 : 0u;
        return true;
    }
    if (how == "curve")             /* runs straight, a quarter turn, straight, a half circle, and so on */
    {
        static int  s_step;
        const float cam = pc.m_scene->m_camera_entity.getRotY();
        float       heading = cam;
        viewRotY(&heading);
        const int   step = s_step++, part = step % 120;
        const float way = (float)(step / 120) * 1.5708f + (part < 40 ? 0.0f : part < 80 ? 1.5708f : 1.5708f - (float)(part - 80) * 0.08f);
        *stick_x = (unsigned char)std::clamp(127.5f + std::sin(way - heading) * 127.5f, 0.0f, 255.0f);
        *stick_y = (unsigned char)std::clamp(127.5f - std::cos(way - heading) * 127.5f, 0.0f, 255.0f);
        return true;
    }
    if (how == "die")               /* falls; fetches it and falls elsewhere; falls again without fetching; then looks at what is left */
    {
        static int      s_life = 1, s_steps, s_after = -1;
        static unsigned s_loaded;
        if (s_loaded != loads())
        {
            s_loaded = loads();
            s_life++;
            s_steps = 0;
            s_after = -1;
        }
        s_steps++;
        float       lies[3];
        const float cam = pc.m_scene->m_camera_entity.getRotY();
        float       heading = cam, angle = (float)s_life * 1.7f;
        viewRotY(&heading);
        const bool there = costLies(lies);
        if (s_life == 2 && s_after < 0 && there)
        {
            const float x = lies[0] - pc.m_actor->m_trans[0], z = lies[2] - pc.m_actor->m_trans[2];
            if (std::hypot(x, z) < 60.0f)
            {
                *buttons |= s_steps % 12 < 3 ? 1u << 5 : 0u;
                return true;
            }
            angle = std::atan2(x, z) - heading;
        }
        else if (s_life == 2 && s_after < 0 && s_steps > 60)
        {
            s_after = s_steps;
            std::fprintf(stderr, "ror15die has it again, item %x\n", (unsigned)g_gamMan.m_equipItem);
        }
        if (s_steps == (s_after < 0 ? s_life == 2 ? 900 : 100 : s_after + 60) && s_life < 4)
        {
            std::fprintf(stderr, "ror15die %d at %.0f %.0f, item %x\n", s_life, pc.m_actor->m_trans[0], pc.m_actor->m_trans[2], (unsigned)g_gamMan.m_equipItem);
            dieNow();
        }
        if (s_life >= 4 || s_steps < 20)
            return true;
        *stick_x = (unsigned char)std::clamp(127.5f + std::sin(angle) * 127.5f, 0.0f, 255.0f);
        *stick_y = (unsigned char)std::clamp(127.5f - std::cos(angle) * 127.5f, 0.0f, 255.0f);
        return true;
    }
    if (how == "boss")
        return boss::lead(pc, buttons, stick_x, stick_y);
    if (how == "people")
        return boss::leadCrowd(pc, buttons, stick_x, stick_y);
    float       best = 1.0e9f, to[2] = {}, gap = 0.0f;
    const float *me = pc.m_actor->m_trans;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        u_short left = 0;
        if (emy != nullptr)
            g_gamMan.getObjParam(emy->GetOid(), 0x1b, &left);
        if (left == 0 || (!g_emyManager.testEmyHittable(emy->GetOid()) && how != "fight" && how != "fists"))      /* "fight" stamps on one that is down */
            continue;
        float at[4] = {};
        emy->getBasePos(at);
        const float d = std::hypot(at[0] - me[0], at[2] - me[2]);
        const float rot = g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(emy->GetOid())].getRotY();
        if (d >= best)
            continue;
        best = d;
        gap = d;
        const float back = std::min(d * 0.5f, 200.0f);      /* round to its back */
        to[0] = at[0] - std::sin(rot) * back - me[0];
        to[1] = at[2] - std::cos(rot) * back - me[2];
    }
    s_had += best < 1.0e8f;
    s_none = s_had > 20 && best > 1.0e8f ? s_none + 1 : 0;
    if (s_kills && s_none == 90 && s_times++ == 0)
    {
        std::fprintf(stderr, "ror15dead all of them, saving and loading\n");
        s_had = s_none = 0;
        saveAndLoad();
        return true;
    }
    s_since = best < 1.0e8f ? s_since + 1 : 0;
    if (s_since < 20)
        return true;
    const float cam = pc.m_scene->m_camera_entity.getRotY();
    float       heading = cam;
    viewRotY(&heading);
    const float angle = std::atan2(to[0], to[1]) - heading, push = how == "sneak" ? 0.7f : 1.0f;
    s_count++;
    if (how == "struggle" && gap < 200.0f)                  /* let it come */
        return true;
    if (gap < 85.0f)                                        /* near enough: the weapon up, and strike */
    {
        const unsigned strikes = how == "fists" && s_count % 90 >= 60 ? 1u << 6 : 1u << 5;         /* R1, cross: the order in libpad.cpp. "fists": two seconds of punches, one of kicks */
        *buttons |= 1u << 10 | (s_count > 20 && (how == "fight" || how == "fists" ? s_count % 6 < 2 : s_count % 20 < 3) ? strikes : 0u);
        return true;
    }
    *stick_x = (unsigned char)std::clamp(127.5f + std::sin(angle) * push * 127.5f, 0.0f, 255.0f);
    *stick_y = (unsigned char)std::clamp(127.5f - std::cos(angle) * push * 127.5f, 0.0f, 255.0f);
    if (how == "sprint")
        *buttons |= 1u << 14;
    return true;
}
} // namespace ror15
