#include "ror15/debug.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "i3d/i3mroot.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "ror15/fights.h"
#include "ror15/launcher.h"
#include "ror15/markkey.h"
#include "ror15/ror15.h"
#include "ror15/ask.h"
#include "ror15/feel.h"
#include "ror15/floorcut.h"
#include "ror15/furnish.h"
#include "ror15/hits.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/ui.h"
#include "rosepan/rosepan_eventtest.h"
#include "sequence/sequence.h"
#include "utl/utlgame.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>

namespace ror15::debug
{
bool     unhurt;
unsigned chosen;

namespace
{
bool                               s_paused, s_stands, s_asked;
int                                s_steps, s_slow = 1, s_wait;
long                               s_frame;
std::vector<std::function<void()>> s_later;

std::deque<Happened> s_happened;
std::size_t          s_ever;
std::deque<Blow>     s_blows;

enum Phase { IDLE, GOING, CALM_DOWN };
Fight s_fight;
int   s_phase = IDLE, s_calm, s_seen, s_fights;

Look s_look = []
{
    const char *const show = std::getenv("ROR15_SHOW");             /* "hits": drawn from the start, for the album */
    Look              look;
    look.hits = show != nullptr && std::strstr(show, "hits") != nullptr;
    look.walls = show != nullptr && std::strstr(show, "walls") != nullptr;
    return look;
}();

/* What was tested in the last steps, to be drawn. */
struct Ball
{
    float at[3], radius;
    bool  hers, flat;
    long  frame;
};
std::vector<Ball> s_balls;

const char *const LIFE_WORDS = " left";

MagLifePC &pc()
{
    return g_magSystem.m_scene.m_pc;
}

bool alive()
{
    return pc().m_actor != nullptr && pc().m_actor->isAlive() && g_gamMan.m_pcPtr != NULL;
}

int param(unsigned oid, int which)
{
    u_short v = 0;
    g_gamMan.getObjParam(oid, which, &v);
    return v;
}

int herLife(int which = 0x1b)
{
    u_short v = 0;
    g_gamMan.getPcParam(which, &v);
    return v;
}

std::string text(const char *format, ...)
{
    char    out[240];
    va_list args;
    va_start(args, format);
    std::vsnprintf(out, sizeof(out), format, args);
    va_end(args);
    return out;
}

void say(What what, const std::string &words)
{
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    if (s_log)
        std::fprintf(stderr, "ror15debug %ld %s\n", s_frame, words.c_str());
    if (!s_happened.empty() && s_happened.back().text == words && s_frame - s_happened.back().frame < 300)
    {
        s_happened.back().times++;
        s_happened.back().frame = s_frame;
        return;
    }
    s_happened.push_back({ s_frame, what, words });
    s_ever++;
    if (s_happened.size() > 400)
        s_happened.pop_front();
}

/* "the imp", or "imp 2" where there are more of them. */
struct Someone
{
    std::string kind;
    int         number, life;
    Mood        mood = CALM;
    bool        seen = false;
};
std::map<unsigned, Someone> s_all;
std::map<std::string, int>  s_numbers;

Someone &someone(unsigned oid)
{
    const auto known = s_all.find(oid);
    if (known != s_all.end())
        return known->second;
    std::string     kind = "enemy";
    const ACHRstat *who = g_gamMan.getAchr(oid);
    if (who != nullptr)
    {
        u_short type[8] = { 0xffff };
        g_gamMan.m_sysData.getField((short)who->m_kind, 0x72, type);
        char name[33] = "";
        if (const void *rec = g_gamMan.m_sysData.getRec((short)who->m_kind))
            std::memcpy(name, ((const GamSysRec *)rec)->m_name_eng, 32);
        kind = type[0] == 0 ? "imp" : type[0] == 1 ? "pig" : type[0] == 2 ? "goat" : name[0] != '\0' ? name : kind;
    }
    Someone s;
    s.kind = kind;
    s.number = ++s_numbers[kind];
    s.life = param(oid, 0x1b);
    return s_all.emplace(oid, s).first->second;
}

std::string nameOf(unsigned oid)
{
    const Someone &s = someone(oid);
    return s_numbers[s.kind] > 1 ? s.kind + " " + std::to_string(s.number) : "the " + s.kind;
}

std::string begins(std::string words)
{
    if (!words.empty())
        words[0] = (char)std::toupper((unsigned char)words[0]);
    return words;
}

/* A figure has no move for a moment while it is taken away or a room loads: the game stops on asking for its name. */
bool hasMove(DogActor &actor)
{
    return actor.isAlive() && actor.m_motion_data != NULL && actor.getMotionNo() >= 0 && actor.getMotionNo() < actor.m_max_motion && actor.m_motion_data[actor.getMotionNo()].m_i3m_root != NULL;
}

/* Of the move it is in, in frames. */
float lengthOf(DogActor &actor)
{
    return i3mGetLength(actor.m_motion_data[actor.getMotionNo()].m_i3m_root) * 60.0f;
}

/* ---- blows ---- */

Blow *under(bool hers, unsigned oid)
{
    for (auto b = s_blows.rbegin(); b != s_blows.rend(); ++b)
        if (!b->over && b->hers == hers && b->oid == oid)
            return &*b;
    return nullptr;
}

DogActor *actorOf(const Blow &b)
{
    if (b.hers)
        return pc().m_actor;
    const int no = g_gamMan.getActorNo(b.oid);
    return no >= 0 ? &g_magSystem.m_scene.m_actors[no] : nullptr;
}

void add(Blow b)
{
    s_blows.push_back(std::move(b));
    if (s_blows.size() > 40)
        s_blows.pop_front();
}

void ends(Blow &b)
{
    b.over = true;
    if (b.hit >= 0.0f || b.to < 0.0f)
        return;
    if (b.hers && b.nearest.empty())
        say(SHE_MISSES, "Hits the air: no enemy is here");
    else if (b.hers)
        say(SHE_MISSES, b.gap > 0.0f ? text("Misses %s by %.0f cm", b.nearest.c_str(), b.gap) : text("Goes through %s: it can't be hit while it reacts to the last blow", b.nearest.c_str()));
    else
        say(THEY_MISS, b.gap > 0.0f ? text("%s misses her by %.0f cm", begins(b.who).c_str(), b.gap) : text("%s reaches her, but it does nothing: she dodges, or lies on the floor", begins(b.who).c_str()));
}

void takeMove(Blow &b, DogActor &actor)
{
    b.motion = actor.getMotionNo();
    b.now = actor.getMotionFrame();
    b.length = lengthOf(actor);
    const char *name = actor.m_motion_data[b.motion].m_name;
    b.move = name != nullptr ? name : "";
}

void follow()
{
    for (Blow &b : s_blows)
    {
        if (b.over)
            continue;
        DogActor   *actor = actorOf(b);
        const float at = actor != nullptr && hasMove(*actor) ? actor->getMotionFrame() : -1.0f;
        if (b.hers && s_frame - b.born <= 2)        /* the game changes to the new move a step after it was asked to */
        {
            if (at >= 0.0f)
                takeMove(b, *actor);
            continue;
        }
        if (at < 0.0f || at < b.now - 0.5f || actor->getMotionNo() != b.motion || !actor->isModeSet())
        {
            ends(b);
            continue;
        }
        b.now = at;
    }
}

/* Who lost life in the last step, and by what. */
void lives()
{
    static int s_hers = -1;
    static int s_room = -1;
    if (g_gamMan.m_wrdNo != s_room)
    {
        s_room = g_gamMan.m_wrdNo;
        s_all.clear();
        s_numbers.clear();
        s_hers = -1;
        for (Blow &b : s_blows)
            b.over = true;
    }
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr)
            continue;
        const unsigned oid = emy->GetOid();
        Someone       &s = someone(oid);
        const int      life = param(oid, 0x1b), lost = s.life - life;
        s.life = life;
        if (lost <= 0)
            continue;
        Blow *b = under(true, 0);
        if (b != nullptr)
        {
            b->hit = b->now;
            b->nearest = nameOf(oid);
            b->gap = std::min(b->gap, 0.0f);
        }
        say(b != nullptr ? SHE_HITS : OTHER, text(b != nullptr ? "Hits %s: %d, %d of %d%s" : "%s loses %d, %d of %d%s", (b != nullptr ? nameOf(oid) : begins(nameOf(oid))).c_str(), lost, life, param(oid, 0x1c), LIFE_WORDS));
        if (life == 0)
            say(OTHER, begins(nameOf(oid)) + " falls");
    }
    const int life = herLife(), lost = s_hers - life;
    if (s_hers >= 0 && lost > 0)
    {
        Blow *by = nullptr;
        for (Blow &b : s_blows)
            if (!b.hers && !b.over && b.gap <= 0.0f && (by == nullptr || b.gap < by->gap))
                by = &b;
        if (by != nullptr)
            by->hit = by->now;
        say(SHE_IS_HIT, by != nullptr ? text("%s hits her: %d, %d of %d%s", begins(by->who).c_str(), lost, life, herLife(0x1c), LIFE_WORDS) : text("She loses %d, %d of %d%s", lost, life, herLife(0x1c), LIFE_WORDS));
        if (life == 0)
            say(SHE_IS_HIT, "She dies");
    }
    s_hers = life;
}

void senses()
{
    std::set<unsigned> now;
    for (const EnemySign &sign : enemySigns())
    {
        Someone &s = someone(sign.oid);
        now.insert(sign.oid);
        if (s.mood == sign.mood)
            continue;
        const char *why = sign.seen ? "sees her" : sign.heard > 0.0f ? "hears something" : "";
        const std::string who = begins(nameOf(sign.oid));
        if (sign.mood == HUNTING)
            say(SENSES, who + (why[0] != '\0' ? std::string(" ") + why + " and comes for her" : std::string(" comes for her")));
        else if (sign.mood == CURIOUS)
            say(SENSES, who + (why[0] != '\0' ? std::string(" ") + why + " and has a look" : std::string(" has a look")));
        else if (sign.mood == SEARCHING)
            say(SENSES, who + " lost her and searches");
        s.mood = sign.mood;
    }
    for (auto &[oid, s] : s_all)
        if (now.count(oid) == 0 && s.mood != CALM && feel().stealth != 0.0f)
        {
            s.mood = CALM;
            if (s.life > 0)
                say(SENSES, begins(nameOf(oid)) + " calms down");
        }
}

void keepHer()
{
    static bool s_ours;
    if (g_gamMan.m_pcPtr == NULL)
        return;
    if (unhurt)                                 /* full each step: a blow bigger than what is left kills her even now */
    {
        u_short full = 0;
        g_gamMan.getPcParam(0x1c, &full);
        g_gamMan.setPcParam(0x1b, &full);
    }
    if (unhurt && (g_gamMan.m_pcPtr->m_flags & 0x400) == 0)
    {
        g_gamMan.m_pcPtr->m_flags |= 0x400;
        s_ours = true;
    }
    else if (!unhurt && s_ours)
    {
        g_gamMan.m_pcPtr->m_flags &= ~0x400u;
        s_ours = false;
    }
}

/* ---- a fight ---- */

void prepare()
{
    s_phase = IDLE;
    s_fights++;
    u_short life = (u_short)std::max(1, herLife(0x1c) * s_fight.life / 100);
    g_gamMan.setPcParam(0x1b, &life);
    const short weapon = (short)s_fight.weapon;
    bool        full = false;
    if (weapon != 0xa00 && g_gamMan.hasItem(weapon, 0) == 0)
        full = g_gamMan.addItem(weapon, 0) != 0;
    if (!full)
        g_gamMan.equipItem(weapon);
    s_all.clear();
    s_numbers.clear();
    sameLuck();                             /* F8 is the same fight once more: the same ones, in the same places */
    stepsBegin();
    const int here = bringEnemies(s_fight.count, s_fight.who, s_fight.guard);
    say(OTHER, text("Fight %d begins: %d of %d came", s_fights, here, s_fight.count));
    if (full)
        say(OTHER, "Her bag is full: she keeps the weapon she has");
}

void fightTick()
{
    if (s_phase == IDLE)
        return;
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    if (s_phase == GOING)           /* the jump begins in this step or the next */
    {
        s_phase = ++s_calm > 5 || status.busy ? CALM_DOWN : GOING;
        if (s_phase == CALM_DOWN)
            s_calm = 0;
        return;
    }
    s_calm = controlFrame() != s_seen && !status.busy ? s_calm + 1 : 0;
    s_seen = controlFrame();
    if (s_calm >= 12)
        prepare();
}
} // namespace

/* ---- the clock ---- */

bool still()
{
    const std::vector<std::function<void()>> now = std::move(s_later);
    s_later.clear();
    for (const auto &what : now)
        what();
    furnish::tick();
    floorcut::watches();
    s_stands = false;
    if (s_slow > 1)                         /* a jump to a room or a new start: nobody remembers by then that it was on */
    {
        RosePanEventStatus status;
        RosePanEventTest_GetStatus(&status);
        if (status.busy || RosePanEventTest_ChapterOfStage(status.stage) < 0)
            s_slow = 1;
    }
    struct Then                             /* whatever is decided here */
    {
        ~Then() { unseenTick(); }
    } then;
    s_asked = askTick();
    if (s_asked)                            /* a test game: nobody asks for anything */
        return s_stands = true;
    if (markkey::stands())                  /* something was marked, and it asks what it was */
        s_stands = true;
    else if (launcher::stands())            /* the paper beside the picture is out */
        s_stands = true;
    else if (ui::filmsShown())              /* somebody looks at the film of a mark */
        s_stands = true;
    else if (sceneTick())                   /* a scene that waits */
        s_stands = true;
    else if (whereStands())                 /* she reads where she was */
        s_stands = true;
    else if (impactStands())                /* a blow has just landed */
        s_stands = true;
    else if (s_steps > 0)
        s_steps--;
    else if (s_paused)
        s_stands = true;
    else if (s_slow > 1)
        s_stands = ++s_wait % s_slow != 0;
    return s_stands;
}

bool stands()
{
    return s_stands;
}

bool standsForTest()
{
    return s_asked;
}

void pause(bool on)
{
    s_paused = on;
    s_steps = 0;
}

bool paused()
{
    return s_paused;
}

void step(int frames)
{
    s_paused = true;
    s_steps = frames;
}

void slow(int times)
{
    s_slow = std::clamp(times, 1, 8);
}

int slowness()
{
    return s_slow;
}

long frame()
{
    return s_frame;
}

void later(std::function<void()> what)
{
    s_later.push_back(std::move(what));
}

/* ---- what the game tells ---- */

/* For tests: ROR15_PUT="x,z,turn" stands her there, once, a second after she could first move. ROR15_WEAPON=a39 puts that into her hand. */
static void putFirst()
{
    static const char *s_put = std::getenv("ROR15_PUT");
    static int         s_wait;
    float              x, z, turn;
    const MagLifePC   &pc = g_magSystem.m_scene.m_pc;
    if (s_put == nullptr || pc.m_actor == nullptr || pc.m_state != 1 || (g_gamMan.m_flags2 & 3) != 0 || ++s_wait < 30)
        return;
    if (std::sscanf(s_put, "%f,%f,%f", &x, &z, &turn) == 3)
    {
        putHer(x, z);
        const float rot[4] = { 0.0f, turn, 0.0f, 0.0f };
        g_gamMan.setPcRot(rot);
    }
    if (const char *weapon = std::getenv("ROR15_WEAPON"); weapon != nullptr)
    {
        const short id = (short)std::strtol(weapon, nullptr, 16);
        if (g_gamMan.hasItem(id, 0) != 0 || g_gamMan.addItem(id, 0) == 0)
            g_gamMan.equipItem(id);
    }
    s_put = nullptr;
}

/* What the Workshop puts into her hand. */
static int s_give, s_giveWait;

int inHand()
{
    return g_magSystem.m_scene.m_pc.m_actor != nullptr ? g_gamMan.m_equipItem : 0;
}

void give(int weapon)
{
    s_give = weapon;
    s_giveWait = 0;
}

static void giveTick()
{
    if (s_give == 0 || g_magSystem.m_scene.m_pc.m_state != 1)
        return;
    if (s_giveWait++ == 0 && inHand() == s_give)
        g_gamMan.equipItem(0xa00);
    else if (inHand() != s_give && (s_giveWait == 1 || s_giveWait > 8))     /* the old model needs a moment to go */
    {
        if (g_gamMan.hasItem((short)s_give, 0) == 0)
            g_gamMan.addItem((short)s_give, 0);                             /* a full bag doesn't matter here: she takes it all the same */
        g_gamMan.equipItem((short)s_give);
        s_give = 0;
    }
}

/* ROR15_MOVES=1 names every move she has, with its length at the pace of 2006, in steps. */
static void moves()
{
    static bool s_told = std::getenv("ROR15_MOVES") == nullptr;
    DogActor   *she = g_magSystem.m_scene.m_pc.m_actor;
    if (s_told || she == nullptr)
        return;
    s_told = true;
    for (int i = 0; i < 400; i++)
        if (const char *name = she->getMotionName(i); name != nullptr)
            std::fprintf(stderr, "ror15moves %d %s %.0f\n", i, name, she->getMotionLength(i) * 60.0f);
}

/* For tools/models.py: ROR15_GRIPS=1 puts every weapon into her hands, one after the other, and tells where the hands and the places
 * that hit are, seen from the weapon. */
static void grips()
{
    static const bool s_on = std::getenv("ROR15_GRIPS") != nullptr;
    static size_t     s_which;
    static int        s_wait;
    MagLifePC        &pc = g_magSystem.m_scene.m_pc;
    if (!s_on || pc.m_actor == nullptr || pc.m_state != 1 || (g_gamMan.m_flags2 & 3) != 0 || s_which >= weapons().size())
        return;
    const int id = weapons()[s_which].first;
    if (s_wait++ == 0)
        g_gamMan.equipItem((short)id);
    if (s_wait < 70)
        return;
    s_wait = 0;
    s_which++;
    const int no = pc.getEquipItemChrNo();
    if (no < 0)
    {
        std::fprintf(stderr, "ror15grip %x nothing\n", id);
        return;
    }
    MagScene       &scene = g_magSystem.m_scene;
    DogActor       &weapon = scene.m_actors[no];
    MagCharaLoader &loader = scene.m_chara_loader;
    const int       entry = loader.getIndex(weapon.m_id);
    const char     *name = entry >= 0 ? loader.m_index.m_name[entry] : "?";
    std::string     line = text("ror15grip %x %s", id, name);
    sceVu0FMATRIX   base;
    const I3rItem  &nodes = weapon.getI3rRootPtr()->m_item.getChildren()[3];
    int             hangs = 0;                                  /* the node with the shape on it */
    for (int i = (int)nodes.getNumChild() - 1; i >= 0; i--)
        if (nodes.getChildren()[i].getChildren()[1].getNumChild() > 0)
            hangs = i;
    weapon.getNodeWorldMatrix(base, hangs);
    const auto seen = [&](DogActor &who, const char *node, const char *called, float along) {
        const int n = who.getNodeIndexByName(node);
        if (n < 0)
            return;
        sceVu0FMATRIX m;
        who.getNodeWorldMatrix(m, n);
        line += text(" %s", called);
        for (int i = 0; i < 3; i++)                             /* the base only turns and moves */
        {
            float sum = 0.0f;
            for (int k = 0; k < 3; k++)
                sum += (m[3][k] + m[0][k] * along - base[3][k]) * base[i][k];
            line += text(" %.1f", sum);
        }
    };
    seen(*pc.m_actor, "Bip01 R Hand", "wrist", 0.0f);
    seen(*pc.m_actor, "Bip01 R Hand", "palm", 8.0f);
    seen(*pc.m_actor, "Bip01 L Hand", "other", 8.0f);
    for (const char *hit : { "p_hit", "p_hit1", "p_hit2", "p_hit3", "p_hit4", "p_hit5", "p_hit6", "p_hit7" })
        seen(weapon, hit, hit, 0.0f);
    std::fprintf(stderr, "%s\n", line.c_str());
}

void tick()
{
    putFirst();
    grips();
    moves();
    giveTick();
    s_frame++;
    s_balls.erase(std::remove_if(s_balls.begin(), s_balls.end(), [](const Ball &b) { return s_frame - b.frame > 12; }), s_balls.end());
    if (!alive())
    {
        s_phase = s_phase == CALM_DOWN ? s_phase : s_phase == GOING ? CALM_DOWN : IDLE;
        s_calm = 0;
        return;
    }
    lives();
    follow();
    senses();
    keepHer();
    fightTick();
}

void blowBegins(MagLifePC *her)
{
    if (Blow *last = under(true, 0))
        ends(*last);
    if (!hasMove(*her->m_actor))
        return;
    Blow b = {};
    b.hers = true;
    b.who = "Jennifer";
    b.born = s_frame;
    takeMove(b, *her->m_actor);
    b.from = b.to = -1.0f;
    b.gap = 1e9f;
    b.hit = -1.0f;
    add(b);
}

void swing(const float (*points)[4], const float *radius, const UtlEnemyInfoBuf &all, int count)
{
    Blow *b = under(true, 0);
    for (int j = 0; j < 8 && radius[j] > 0.0f; j++)
        s_balls.push_back({ { points[j][0], points[j][1], points[j][2] }, radius[j], true, false, s_frame });
    if (b == nullptr)
        return;
    const float at = pc().m_actor->getMotionFrame();
    b->from = b->from < 0.0f ? at : b->from;
    b->to = at;
    for (int i = 0; i < count; i++)
    {
        const UtlEnemyInfo &e = all.m_info[i];
        if (hits::on())
        {
            const float gap = hits::herGap(e);
            if (gap < b->gap)
            {
                b->gap = gap;
                b->nearest = nameOf(e.m_obj_id);
            }
            continue;
        }
        for (int j = 0; j < 8 && radius[j] > 0.0f; j++)
        {
            const float gap = std::hypot(e.m_pos[0] - points[j][0], e.m_pos[1] - points[j][1], e.m_pos[2] - points[j][2]) - e.m_radius - radius[j];
            if (gap < b->gap)
            {
                b->gap = gap;
                b->nearest = nameOf(e.m_obj_id);
            }
        }
    }
}

void reach(unsigned oid, const char *const *nodes, int count, float range, bool flat, unsigned target, int touches)
{
    if (g_gamMan.m_pcPtr == NULL || target != g_gamMan.m_pcPtr->m_oid)
        return;
    const int no = g_gamMan.getActorNo(oid);
    if (no < 0)
        return;
    DogActor &actor = g_magSystem.m_scene.m_actors[no];
    if (!hasMove(actor))
        return;
    const float at = actor.getMotionFrame();
    const int   motion = actor.getMotionNo();
    Blow       *b = under(false, oid);
    if (b != nullptr && (b->motion != motion || at < b->now - 0.5f))
    {
        ends(*b);
        b = nullptr;
    }
    if (b == nullptr)
    {
        Blow fresh = {};
        fresh.oid = oid;
        fresh.who = nameOf(oid);
        fresh.born = s_frame;
        takeMove(fresh, actor);
        fresh.from = at;
        fresh.gap = 1e9f;
        fresh.nearest = "Jennifer";
        fresh.hit = -1.0f;
        add(fresh);
        b = &s_blows.back();
    }
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    b->now = b->to = at;
    float her[4] = {};
    emyGetNodePos(g_gamMan.getActorNo(target), "Bip01 Spine1", her);
    for (int i = 0; i < count; i++)
    {
        float hand[4] = {};
        emyGetNodePos(no, nodes[i], hand);
        s_balls.push_back({ { hand[0], hand[1], hand[2] }, touches < 0 ? range : hits::HAND, false, flat, s_frame });
        const float old = std::hypot(hand[0] - her[0], hand[2] - her[2]) - range;
        b->gap = std::min(b->gap, touches < 0 ? old : hits::clawGap());
        if (s_log && touches >= 0)
            std::fprintf(stderr, "ror15claw %d %x at %.0f gap %.0f old %.0f %s\n", gameStep(), oid, at, hits::clawGap(), old, touches ? "touches" : "misses");
    }
}

void tell(const std::string &words)
{
    say(OTHER, words);
}

const std::deque<Happened> &happened()
{
    return s_happened;
}

std::size_t happenedEver()
{
    return s_ever;
}

void forget()
{
    s_happened.clear();
    s_blows.clear();
}

const std::deque<Blow> &blows()
{
    return s_blows;
}

/* ---- a fight ---- */

Fight &fight()
{
    return s_fight;
}

void start()
{
    int chapter = 0, room = 0;
    if (s_fight.room == 0 && !ui::here(&chapter, &room))
    {
        ui::tell("Go into a room first: she isn't in the game yet", true);
        return;
    }
    s_phase = GOING;
    s_calm = 0;
    s_seen = controlFrame();
    pause(false);
    if (s_fight.room == 0)
        ui::goTo(chapter, room, "Fight");
    else
        ui::goTo(s_fight.chapter, s_fight.room, "Fight");
}

bool starting()
{
    return s_phase != IDLE;
}

int fights()
{
    return s_fights;
}

const std::vector<std::pair<int, std::string>> &weapons()
{
    static const std::vector<std::pair<int, std::string>> s_weapons = {
        { 0xa00, "Bare hands" }, { 0xa36, "Knife" },  { 0xa39, "Iron pipe" }, { 0xa3d, "Stick" },    { 0xa40, "Ice pick" },
        { 0xa3a, "Shovel" },     { 0xa29, "Ax" },     { 0xa28, "Hammer" },    { 0xa2f, "Sickle" },   { 0xa2a, "Saw" },
        { 0xa2e, "Scissors" },   { 0xa25, "Dustpan" }, { 0xa26, "Broom" },    { 0xa27, "Deck brush" }, { 0xa37, "Small knife" },
    };
    return s_weapons;
}

/* ---- looking inside ---- */

Look &looks()
{
    return s_look;
}

std::vector<Thing> things()
{
    std::vector<Thing> all;
    if (!alive())
        return all;
    const auto place = [](const float *at) { return text("%.0f, %.0f, height %.0f", at[0], at[2], -at[1]); };
    const auto moves = [](DogActor &actor) {
        if (!hasMove(actor))
            return std::string("-");
        const char *name = actor.m_motion_data[actor.getMotionNo()].m_name;
        return text("%s, frame %.0f of %.0f", name != nullptr ? name : "-", actor.getMotionFrame(), lengthOf(actor));
    };
    const DogActor &her = *pc().m_actor;
    Thing           she = { Thing::SHE, g_gamMan.m_pcPtr->m_oid, "Jennifer", { her.m_trans[0], her.m_trans[1], her.m_trans[2] }, {} };
    she.facts = { { "Life", text("%d of %d", herLife(), herLife(0x1c)) },
                  { "Breath", text("%.0f%%", breathLeft() * 100.0f) },
                  { "Doing", text("state %d", pc().m_state) },
                  { "Move", moves(*pc().m_actor) },
                  { "Weapon", text("item %x", (unsigned)(u_short)g_gamMan.m_equipItem) },
                  { "Place", place(her.m_trans) } };
    all.push_back(she);
    const std::vector<EnemySign> signs = enemySigns();
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || g_gamMan.getActorNo(emy->GetOid()) < 0)
            continue;
        const unsigned oid = emy->GetOid();
        float          at[4] = {};
        emy->getBasePos(at);
        static const char *const MOODS[] = { "calm", "curious", "hunting her", "searching" };
        const auto               sign = std::find_if(signs.begin(), signs.end(), [&](const EnemySign &s) { return s.oid == oid; });
        Thing                    t = { Thing::ENEMY, oid, begins(nameOf(oid)), { at[0], at[1], at[2] }, {} };
        t.facts = { { "Life", param(oid, 0x1b) == 0 ? std::string("fallen") : text("%d of %d", param(oid, 0x1b), param(oid, 0x1c)) },
                    { "Strength", text("%d, armour %d", param(oid, 0x1d), param(oid, 0x1e)) },
                    { "Mood", sign != signs.end() ? text("%s, %.0f%% sure%s", MOODS[sign->mood], sign->alert * 100.0f, sign->seen ? ", sees her" : sign->heard > 0.0f ? ", hears her" : "") : std::string("calm") },
                    { "Doing", text("state %d%s", emy->GetState(), g_emyManager.testEmyHittable(oid) ? "" : ", can't be hit now") },
                    { "Move", moves(g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(oid)]) },
                    { "Body", text("ball of %.0f cm", g_emyManager.getEmyTypeDist(oid)) },
                    { "Away", text("%.1f m", std::hypot(at[0] - her.m_trans[0], at[2] - her.m_trans[2]) / 100.0f) },
                    { "Place", place(at) } };
        all.push_back(t);
    }
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        const unsigned oid = node->m_data->m_oid;
        float          at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        node->m_data->getPos(at);
        const bool door = gamOidType(oid) == 9;
        if (!door && (short)node->m_data->m_kind == -1)
            continue;                                           /* scenery */
        Thing      t = { door ? Thing::DOOR : Thing::THING, oid, "Thing", { at[0], at[1], at[2] }, {} };
        if (door)
        {
            int param[4] = {}, room[2] = {};
            node->m_data->getParam(0x41, param);
            g_gamMan.ctlObjParam((u_int)param[0], 0xc, room, 0);
            const int to = room[0] == g_gamMan.m_wrdNo ? room[1] : room[0];
            t.name = text("Door to room %d", to);
            t.facts = { { "Joins", text("room %d and room %d", room[0], room[1]) }, { "Number", text("%d", param[0]) } };
        }
        else
        {
            char        name[33] = "";
            const short kind = (short)node->m_data->m_kind;
            if (const void *rec = g_gamMan.m_sysData.getRec(kind))
                std::memcpy(name, ((const GamSysRec *)rec)->m_name_eng, 32);
            t.name = name[0] != '\0' ? std::string(name) : text("Thing %x", (unsigned)(u_short)kind);
            t.facts = { { "Kind", text("%x", (unsigned)(u_short)kind) } };
        }
        t.facts.push_back({ "Away", text("%.1f m", std::hypot(at[0] - her.m_trans[0], at[2] - her.m_trans[2]) / 100.0f) });
        t.facts.push_back({ "Place", place(at) });
        all.push_back(t);
    }
    return all;
}

bool putHer(float x, float z)
{
    if (!alive())
        return false;
    const float y = pc().m_actor->m_trans[1];
    float       to[4] = { x, y, z, 1.0f };
    if (g_gamMan.pickSectaCell(to, 0) == NULL)                  /* not at her height: on another floor of the room? */
        for (const Place &p : places())
        {
            to[1] = p.at[1];
            if (g_gamMan.pickSectaCell(to, 0) != NULL)
                break;
        }
    if (g_gamMan.pickSectaCell(to, 0) == NULL)
        return false;
    to[1] = g_gamMan.getFloorY(to);
    later([to0 = to[0], to1 = to[1], to2 = to[2]] {
        const float there[4] = { to0, to1, to2, 1.0f };
        if (!alive())
            return;
        g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, there);
        say(OTHER, text("She is put at %.0f, %.0f", to0, to2));
    });
    return true;
}

/* ---- drawn over the game ---- */

namespace
{
struct Pen
{
    ImDrawList *draw;
    ImVec2      a, b;

    bool dot(const float *p, ImVec2 *out) const
    {
        float c[4];
        toClip(p, c);
        if (c[3] <= 1.0f)
            return false;
        *out = at(c);
        return true;
    }
    ImVec2 at(const float *c) const
    {
        return ImVec2(a.x + (c[0] / c[3] + 1.0f) * 0.5f * (b.x - a.x), a.y + (c[1] / c[3] + 1.0f) * 0.5f * (b.y - a.y));
    }
    /* Cut off at the camera: a wall may begin behind it. */
    void line(const float *p, const float *q, ImU32 color, float width) const
    {
        float c[4], d[4];
        toClip(p, c);
        toClip(q, d);
        if (c[3] <= 1.0f && d[3] <= 1.0f)
            return;
        if (c[3] <= 1.0f || d[3] <= 1.0f)
        {
            const float t = (1.01f - c[3]) / (d[3] - c[3]);
            float      *cut = c[3] <= 1.0f ? c : d;
            float       m[4];
            for (int i = 0; i < 4; i++)
                m[i] = c[i] + (d[i] - c[i]) * t;
            std::copy_n(m, 4, cut);
        }
        const ImVec2 from = at(c), to = at(d);
        if (std::max(from.x, to.x) < a.x || std::min(from.x, to.x) > b.x || std::max(from.y, to.y) < a.y || std::min(from.y, to.y) > b.y)
            return;
        draw->AddLine(from, to, color, width);
    }
    void ring(const float *middle, float radius, ImU32 color, float width) const
    {
        constexpr int N = 28;
        float         last[3] = { middle[0] + radius, middle[1], middle[2] };
        for (int i = 1; i <= N; i++)
        {
            const float w = 6.2831853f * (float)i / N, next[3] = { middle[0] + std::cos(w) * radius, middle[1], middle[2] + std::sin(w) * radius };
            line(last, next, color, width);
            std::copy_n(next, 3, last);
        }
    }
    void ball(const float *middle, float radius, ImU32 color, float width, bool filled) const
    {
        ImVec2      m, up;
        const float top[3] = { middle[0], middle[1] - radius, middle[2] };
        if (!dot(middle, &m) || !dot(top, &up))
            return;
        const float r = std::clamp(std::hypot(up.x - m.x, up.y - m.y), 2.0f, 2000.0f);
        if (filled)
            draw->AddCircleFilled(m, r, crayon::faded(color, 0.25f), 32);
        draw->AddCircle(m, r, color, 32, width);
    }
    void words(const float *p, const std::string &what, ImU32 color) const
    {
        ImVec2 m;
        if (!dot(p, &m))
            return;
        const ImVec2 size = ImGui::CalcTextSize(what.c_str());
        m.x -= size.x * 0.5f;
        if (m.x < a.x || m.x + size.x > b.x || m.y < a.y || m.y + size.y > b.y)
            return;
        draw->AddRectFilled(ImVec2(m.x - 5.0f, m.y - 2.0f), ImVec2(m.x + size.x + 5.0f, m.y + size.y + 2.0f), IM_COL32(20, 14, 12, 190), 3.0f);
        draw->AddText(m, color, what.c_str());
    }
};

constexpr ImU32 HERS = IM_COL32(120, 200, 255, 255), THEIRS = IM_COL32(255, 96, 70, 255), WALL = IM_COL32(120, 230, 150, 150), AREA = IM_COL32(255, 205, 90, 220);

void drawHits(const Pen &pen)
{
    const DogActor &her = *pc().m_actor;
    float           spine[4] = {};
    emyGetNodePos(g_gamMan.getActorNo(g_gamMan.m_pcPtr->m_oid), "Bip01 Spine1", spine);
    const float r = g_gamMan.getObjRadius(g_gamMan.m_pcPtr->m_oid, NULL);
    const auto limbs = [&](unsigned oid, ImU32 color)
    {
        const std::vector<hits::Bone> all = hits::on() ? hits::bodyOf(oid) : std::vector<hits::Bone>{};
        for (const hits::Bone &bone : all)
        {
            pen.line(bone.a, bone.b, color, 1.2f);
            pen.ball(bone.a, bone.radius, color, 1.4f, false);
            pen.ball(bone.b, bone.radius, color, 1.4f, false);
        }
        return !all.empty();
    };
    const bool shown = limbs(g_gamMan.m_pcPtr->m_oid, HERS);
    for (const float high : { 0.0f, -75.0f, -150.0f })
    {
        if (shown)
            break;
        const float at[3] = { spine[0], her.m_trans[1] + high, spine[2] };
        pen.ring(at, r, HERS, 1.6f);
    }
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || g_gamMan.getActorNo(emy->GetOid()) < 0)
            continue;
        if (param(emy->GetOid(), 0x1b) == 0)
            continue;
        float at[4] = {};
        emyGetNodePos(g_gamMan.getActorNo(emy->GetOid()), "Bip01 Spine1", at);
        const bool can = g_emyManager.testEmyHittable(emy->GetOid());
        if (!limbs(emy->GetOid(), crayon::faded(THEIRS, can ? 1.0f : 0.35f)))
            pen.ball(at, g_emyManager.getEmyTypeDist(emy->GetOid()), crayon::faded(THEIRS, can ? 1.0f : 0.35f), 1.8f, false);
    }
    for (const Ball &b : s_balls)           /* what was tested in the last steps: the newest is the brightest */
    {
        const ImU32 color = crayon::faded(b.hers ? HERS : THEIRS, 1.0f - (float)(s_frame - b.frame) / 13.0f);
        if (b.flat)
            pen.ring(b.at, b.radius, color, 2.0f);
        else
            pen.ball(b.at, b.radius, color, 1.5f, s_frame - b.frame <= 1);
    }
}

void drawWalls(const Pen &pen)
{
    const float *her = pc().m_actor->m_trans;
    for (const auto &w : wallsHere())
    {
        const float x = std::clamp(her[0], std::min(w[0], w[2]), std::max(w[0], w[2])), z = std::clamp(her[2], std::min(w[1], w[3]), std::max(w[1], w[3]));
        const float away = std::hypot(x - her[0], z - her[2]);
        if (away > 900.0f)
            continue;
        const ImU32 color = crayon::faded(WALL, 1.0f - away / 1000.0f);
        const float p[4][3] = { { w[0], w[5], w[1] }, { w[2], w[5], w[3] }, { w[2], w[4], w[3] }, { w[0], w[4], w[1] } };
        for (int i = 0; i < 4; i++)
            pen.line(p[i], p[(i + 1) % 4], color, i == 0 ? 2.0f : 1.0f);
    }
}

/* What a place on the floor starts, where the chapter's script has a name for it. */
std::string storyOf(const GamAreaTrg &t)
{
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    if (const RosePanEventChapter *chapter = RosePanEventTest_Chapter(RosePanEventTest_ChapterOfStage(status.stage)))
        for (const RosePanEvent &e : chapter->events)
            if (e.entry != 0 && e.entry == (unsigned)t.m_entry)
                return "Story: " + e.name;
    return "Story place";
}

void drawAreas(const Pen &pen)
{
    const float *her = pc().m_actor->m_trans;
    for (SeqNode<GamAreaTrg> *node = g_gamMan.m_area.m_active.m_used.begin(); node != g_gamMan.m_area.m_active.m_used.end(); node = node->m_next)
    {
        const GamAreaTrg &t = node->m_data;
        const float       y = her[1] - 4.0f;
        float             p[4][3] = { { t.m_rect[0], y, t.m_rect[1] }, { t.m_rect[2], y, t.m_rect[1] }, { t.m_rect[2], y, t.m_rect[3] }, { t.m_rect[0], y, t.m_rect[3] } };
        if ((t.m_flags & 0x40000) != 0)
        {
            const float corners[4][2] = { { t.m_rect[0], t.m_rect[1] }, { t.m_rect[2], t.m_rect[3] }, { t.m_pt2[0], t.m_pt2[1] }, { t.m_pt3[0], t.m_pt3[1] } };
            for (int i = 0; i < 4; i++)
            {
                p[i][0] = corners[i][0];
                p[i][2] = corners[i][1];
            }
        }
        else if ((t.m_flags & 0x103) == 0)
            continue;                                           /* no place of its own */
        const float middle[3] = { (p[0][0] + p[1][0] + p[2][0] + p[3][0]) * 0.25f, y, (p[0][2] + p[1][2] + p[2][2] + p[3][2]) * 0.25f };
        if (std::hypot(middle[0] - her[0], middle[2] - her[2]) > 3000.0f)
            continue;
        for (int i = 0; i < 4; i++)
            pen.line(p[i], p[(i + 1) % 4], AREA, 2.0f);
        pen.words(middle, storyOf(t), AREA);
    }
    for (const Thing &t : things())
        if (t.kind == Thing::DOOR)
        {
            const float at[3] = { t.at[0], t.at[1] - 110.0f, t.at[2] };
            pen.words(at, t.name, AREA);
        }
}

void drawSight(const Pen &pen)
{
    const std::vector<EnemySign> signs = enemySigns();
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || !g_emyManager.testEmyHittable(emy->GetOid()))
            continue;
        float at[4] = {};
        emy->getBasePos(at);
        at[1] -= 3.0f;
        const auto  sign = std::find_if(signs.begin(), signs.end(), [&](const EnemySign &s) { return s.oid == emy->GetOid(); });
        const Mood  mood = sign != signs.end() ? sign->mood : CALM;
        const ImU32 color = mood == HUNTING ? THEIRS : mood == CALM ? IM_COL32(215, 205, 190, 190) : AREA;
        const float to = g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(emy->GetOid())].getRotY(), far = feel().enemy_sight, front = 3.1415927f / 3.0f;
        const auto  part = [&](float from, float until, float reach, ImU32 ink) {
            float last[3] = { at[0], at[1], at[2] };
            for (int i = 0; i <= 12; i++)
            {
                const float w = to + from + (until - from) * (float)i / 12.0f;
                float       next[3] = { at[0] + std::sin(w) * reach, at[1], at[2] + std::cos(w) * reach };
                for (float part_way = 0.1f; part_way < 1.0f; part_way += 0.1f)          /* walls end what it sees */
                {
                    const float there[4] = { at[0] + std::sin(w) * reach * part_way, at[1], at[2] + std::cos(w) * reach * part_way, 1.0f };
                    if (!wallBetween(at, there))
                        continue;
                    next[0] = there[0];
                    next[2] = there[2];
                    break;
                }
                pen.line(last, next, ink, 1.8f);
                std::copy_n(next, 3, last);
            }
            pen.line(last, at, ink, 1.8f);
        };
        part(-front, front, far, color);
        part(-3.1415927f * 0.56f, 3.1415927f * 0.56f, far * 0.4f, crayon::faded(color, 0.5f));
    }
}
} // namespace

void drawLook()
{
    if (!alive() || (int)g_magSystem.m_scene.m_menu_id != -1 || !(s_look.hits || s_look.walls || s_look.areas || s_look.sight || s_look.names || chosen != 0))
        return;
    Pen pen;
    ui::picture(&pen.a, &pen.b);
    pen.draw = ImGui::GetBackgroundDrawList();
    pen.draw->PushClipRect(pen.a, pen.b, true);
    if (s_look.walls)
        drawWalls(pen);
    if (s_look.areas)
        drawAreas(pen);
    if (s_look.sight && feel().stealth != 0.0f)
        drawSight(pen);
    if (s_look.hits)
        drawHits(pen);
    if (s_look.names || chosen != 0)
        for (const Thing &t : things())
        {
            if (!(t.oid == chosen || (s_look.names && t.kind == Thing::ENEMY && param(t.oid, 0x1b) != 0)))
                continue;
            const float over[3] = { t.at[0], t.at[1] - (t.kind == Thing::ENEMY || t.kind == Thing::SHE ? 175.0f : 40.0f), t.at[2] };
            pen.words(over, t.kind == Thing::ENEMY ? t.name + "  " + t.facts[0].second : t.name, t.oid == chosen ? crayon::YELLOW : crayon::CHALK);
            if (t.oid == chosen)
                pen.ring(t.at, 45.0f, crayon::YELLOW, 2.5f);
        }
    pen.draw->PopClipRect();
}

/* Where a place in the room is in the picture between a and b; false: behind the camera. */
bool onScreen(const float *p, ImVec2 a, ImVec2 b, ImVec2 *out)
{
    return Pen{ nullptr, a, b }.dot(p, out);
}

} // namespace ror15::debug
