#include "ror15/salon.h"
#include "ror15/moments.h"
#include "ror15/report.h"
#include "ror15/markkey.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/ask.h"
#include "ror15/ror15.h"
#include "ror15/fightagain.h"
#include "ror15/midway.h"
#include "ror15/truth.h"

#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/io/rosepan_paths.h"
#include "rosepan/rendering/rosepan_renderer.h"
#include "rosepan/rosepan_eventtest.h"
#include "sequence/sequence.h"
#include "utl/utlrand.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>

namespace ror15::moments
{
namespace
{
namespace fs = std::filesystem;
constexpr int  IMAGE = 0x3000, STEPS = 30, BACK = 70, NOW_EVERY = 20;       /* bytes; steps a second; seconds kept; seconds between two "now" */
constexpr int  PHOTO = 480;                     /* points wide */
constexpr char MAGIC[] = "ROR15MO1", NOW[] = "now", BEFORE[] = "before";      /* before: the "now" of the time before this one */

struct Foe
{
    int      kind;
    unsigned oid;
    float    at[3], facing;
    int      life;
};
struct Moment
{
    unsigned char    image[IMAGE];
    std::string      cost, said, name;
    int              chapter = 0, room = 0, step = 0, minutes = 0, life = 0, full = 0;
    int64_t          when = 0;
    float            at[3] = {}, facing = 0.0f;
    std::vector<Foe> foes;
    bool             pinned = false, exact = false;
    long             clock = 0;                 /* rewinding: steps */
    long             reads = 0;                 /* of the pad, until then */
    uint32_t         chance = 0;                /* the game's random numbers */
    int              view = 0;
    std::string      pad;                       /* what was pressed after it */
    marks::Lines     more;                      /* and what belongs to that (marks.h) */
    std::shared_ptr<const Moment> before;       /* it is from the middle of a script that holds the doors: whoever loads it gets this one (midway.h) */
};

uint32_t                      s_chance;
double                        s_spent;          /* seconds, for the saves of every second */
int                           s_saves;
std::deque<std::shared_ptr<const Moment>> s_back;
marks::Lines                  s_beside;
std::unique_ptr<Moment>       s_left;           /* where she was before something was loaded */
const std::time_t             s_began = std::time(nullptr);
std::unique_ptr<Moment>       s_there;          /* loaded: she is put there as soon as she stands */
int                           s_foesIn = -1;    /* steps until the others are put in their places */
std::deque<std::pair<std::string, int>> s_photos;       /* files that still wait for their picture, and how wide it shall be; 0: as large as the window */
bool                          s_taking, s_changed = true;
long                          s_clock, s_wrote = -100000;
std::vector<Card>             s_album;
int                           s_seen = -1, s_listens;

fs::path folder()
{
    static const char *const s_folder = std::getenv("ROR15_SAVES");
    return (s_folder != nullptr ? fs::path(s_folder) : fs::path(RosePan_PathUserDir()) / "autosave") / "album";
}

/* The clean saves, made by tools/starts.py out of a game it plays itself. Only read here: they are nobody's own. */
constexpr char START[] = "start-";

fs::path starting()
{
    static const char *const s_folder = std::getenv("ROR15_STARTS");
    return s_folder != nullptr ? fs::path(s_folder) : fs::path(RosePan_PathUserDir()) / "../../starts";
}

fs::path folderOf(const std::string &id)
{
    return id.rfind(START, 0) == 0 ? starting() : folder();
}

bool good(const std::string &id)                /* an id is a file's name and nothing else */
{
    return !id.empty() && id.size() < 80 && id.find_first_of("/\\\t\n") == id.npos && id[0] != '.';
}

std::string oneLine(std::string text)
{
    std::replace_if(text.begin(), text.end(), [](unsigned char c) { return c < 32; }, ' ');
    std::size_t end = std::min<std::size_t>(text.size(), 1000);
    while (end < text.size() && end > 0 && ((unsigned char)text[end] & 0xc0) == 0x80)        /* never in the middle of an ö */
        end--;
    return text.substr(0, end);
}

const DogActor *she()
{
    return g_gamMan.m_pcPtr != NULL ? g_magSystem.m_scene.m_pc.m_actor : nullptr;
}

/* A room whose fight goes on where it was saved (fightagain.cpp). The rest begins anew, and with ROR15_NO_ROWS all of it: tools/midsave.py --one-rule. */
bool ownFight(int chapter, int room)
{
    static const bool s_none = std::getenv("ROR15_NO_ROWS") != nullptr;
    return !s_none && fights::knows(chapter, room);
}

/* The save from before the script that shuts her in now; none when now is as good. One of another chapter is from before a jump. */
std::shared_ptr<const Moment> beforeNow()
{
    if (ownFight(g_gamMan.m_chapter, g_gamMan.m_wrdNo))
        return nullptr;
    const auto its = std::static_pointer_cast<const Moment>(midway::before());
    return its != nullptr && its->chapter == g_gamMan.m_chapter ? its : nullptr;
}

void take(Moment &m)
{
    const DogActor *her = she();
    s_taking = true;
    g_gamMan.writeSaveData(m.image);
    s_taking = false;
    m.cost = costKept();
    m.said = oneLine(whereLast());
    m.chapter = g_gamMan.m_chapter;
    m.room = g_gamMan.m_wrdNo;
    m.step = g_sequence.m_global[0x27];
    m.minutes = g_gamMan.getPlayMinutes();
    m.when = (int64_t)std::time(nullptr);
    m.clock = s_clock;
    m.reads = padReads();
    m.chance = g_utl_rand_seed;
    m.view = (int)feel().view;
    float look[2];
    viewLooks(&look[0], &look[1]);
    char words[48];
    std::snprintf(words, sizeof(words), "%.9g %.9g", (double)look[0], (double)look[1]);
    m.more = { { "looks", words }, { "eases", viewKept() }, { "breath", breathKept() } };
    u_short life = 0, full = 0;
    g_gamMan.getPcParam(0x1b, &life);
    g_gamMan.getPcParam(0x33, &full);
    m.life = life;
    m.full = full;
    std::copy_n(her->m_trans, 3, m.at);
    m.facing = her->m_rotate[1];
    m.exact = true;
    for (const EmyMain *emy : g_emyManager.m_emy)
    {
        const ACHRstat *chr = emy != nullptr ? g_gamMan.getAchr(emy->m_oid) : nullptr;
        const int       actor = chr != nullptr ? g_gamMan.getActorNo(emy->m_oid) : -1;
        if (actor < 0)
            continue;
        u_short its = 0;
        g_gamMan.getObjParam(emy->m_oid, 0x1b, &its);
        if (its > 0)
            m.foes.push_back({ chr->m_kind, emy->m_oid, { chr->m_pos[0], chr->m_pos[1], chr->m_pos[2] }, g_magSystem.m_scene.m_actors[actor].m_rotate[1], its });
    }
    m.before = beforeNow();
}

/* What is loaded, or written for later: this one, or the one from before the script that is under way. The name and the hour stay. */
Moment stands(const Moment &m)
{
    if (m.before == nullptr)
        return m;
    Moment its = *m.before;
    its.name = m.name;
    its.when = m.when;
    its.pinned = m.pinned;
    its.clock = m.clock;
    return its;
}

/* ID.sav is the image, ID.txt what belongs to it, ID.png the photo. */
void write(const std::string &id, const Moment &m, const fs::path &into = {})
{
    static std::mutex     s_one;
    const std::lock_guard guard(s_one);
    std::error_code       ec;
    const fs::path its = into.empty() ? folder() : into;
    fs::create_directories(its, ec);
    const fs::path sav = its / (id + ".sav"), txt = its / (id + ".txt");
    std::ofstream  image(sav.string() + ".new", std::ios::binary), words(txt.string() + ".new");
    words.precision(9);                         /* to the last bit */
    image.write(MAGIC, 8);
    image.write((const char *)m.image, IMAGE);
    words << "chapter\t" << m.chapter << "\nroom\t" << m.room << "\nstep\t" << m.step << "\nminutes\t" << m.minutes << "\nlife\t" << m.life << "\nfull\t" << m.full
          << "\nwhen\t" << (long long)m.when << "\nat\t" << m.at[0] << ' ' << m.at[1] << ' ' << m.at[2] << ' ' << m.facing << "\nname\t" << oneLine(m.name) << "\nsaid\t"
          << oneLine(m.said) << "\npinned\t" << m.pinned << "\ncost\t" << m.cost << '\n';
    for (const Foe &f : m.foes)
        words << "foe\t" << f.kind << ' ' << f.oid << ' ' << f.at[0] << ' ' << f.at[1] << ' ' << f.at[2] << ' ' << f.facing << ' ' << f.life << '\n';
    for (const auto &[name, line] : m.more)
        if (!into.empty() || !m.pad.empty())
            words << name << '\t' << line << '\n';
    if (!into.empty())                          /* a start of a session: what was pressed after it stands in the session */
        words << "reads\t" << m.reads << "\nchance\t" << m.chance << "\nview\t" << m.view << '\n';
    if (!m.pad.empty())
        words << "chance\t" << m.chance << "\nview\t" << m.view << "\npad\t" << m.pad << '\n';
    image.close();
    words.close();
    if (image && words)
    {
        fs::rename(txt.string() + ".new", txt, ec);
        fs::rename(sav.string() + ".new", sav, ec);
    }
    if (!image || !words || ec)
        std::fprintf(stderr, "ror15moment %s wasn't written: %s\n", id.c_str(), ec.message().c_str());
}

bool readWords(const std::string &id, Moment &m)
{
    std::ifstream in(folderOf(id) / (id + ".txt"));
    for (std::string line; std::getline(in, line);)
    {
        const size_t      tab = line.find('\t');
        const std::string what = line.substr(0, tab), rest = tab == line.npos ? "" : line.substr(tab + 1);
        std::istringstream words(rest);
        if (what == "chapter")
            words >> m.chapter;
        else if (what == "room")
            words >> m.room;
        else if (what == "step")
            words >> m.step;
        else if (what == "minutes")
            words >> m.minutes;
        else if (what == "life")
            words >> m.life;
        else if (what == "full")
            words >> m.full;
        else if (what == "when")
            words >> m.when;
        else if (what == "at")
            m.exact = (bool)(words >> m.at[0] >> m.at[1] >> m.at[2] >> m.facing);
        else if (what == "name")
            m.name = rest;
        else if (what == "said")
            m.said = rest;
        else if (what == "pinned")
            m.pinned = rest == "1";
        else if (what == "cost")
            m.cost = rest;
        else if (what == "chance")
            words >> m.chance;
        else if (what == "view")
            words >> m.view;
        else if (what == "pad")
            m.pad = rest;
        else if (marks::belongs(what))
            m.more.emplace_back(what, rest);
        else if (Foe f = {}; what == "foe" && words >> f.kind >> f.oid >> f.at[0] >> f.at[1] >> f.at[2] >> f.facing >> f.life)
            m.foes.push_back(f);
    }
    return m.chapter > 0 && m.room >= 0;
}

bool read(const std::string &id, Moment &m)
{
    char          magic[8];
    std::ifstream in(folderOf(id) / (id + ".sav"), std::ios::binary);
    return in.read(magic, 8) && std::memcmp(magic, MAGIC, 8) == 0 && in.read((char *)m.image, IMAGE) && readWords(id, m);
}

std::string freshId()
{
    char              id[40];
    const std::time_t now = std::time(nullptr);
    std::strftime(id, sizeof(id), "%Y%m%d-%H%M%S", std::localtime(&now));
    std::string its = id;
    for (int n = 2; fs::exists(folder() / (its + ".sav")); n++)
        its = std::string(id) + "-" + std::to_string(n);
    return its;
}

void photo(const std::string &id, bool whole = false)
{
    if (askClock() >= 0.0 && std::getenv("ROR15_PHOTOS") == nullptr)        /* tests keep pictures of their own */
        return;
    s_photos.emplace_back((folder() / (id + ".png")).string(), PHOTO);
    if (whole)
        s_photos.emplace_back((folder() / (id + "-full.png")).string(), 0);
    photos();
}

void load(std::unique_ptr<Moment> m, bool exactly = false)       /* exactly: what was pressed after it is played again */
{
    if (m->before != nullptr && !exactly)
    {
        std::fprintf(stderr, "ror15moment from the middle of a script in %d:%d: back to before it, in %d:%d\n", m->chapter, m->room, m->before->chapter, m->before->room);
        *m = stands(*m);
    }
    markkey::goesOn();
    costRemember(m->image, m->cost);
    loadImage(m->image, m->chapter, m->room);
    s_clock = m->clock;
    midway::calm(std::make_shared<Moment>(*m));     /* until the next one of every second */
    s_there = std::move(m);
    marks::breaks();
    s_foesIn = -1;
    s_listens = 0;
}

void putFoes(const Moment &m)
{
    std::vector<unsigned> taken;
    for (const Foe &f : m.foes)
    {
        u_short        type[8] = { 0xffff };
        const u_short  life = (u_short)f.life;
        const float    at[4] = { f.at[0], f.at[1], f.at[2], 1.0f };
        g_gamMan.m_sysData.getField((short)f.kind, 0x72, type);
        if (type[0] > 2 && f.oid != fights::who())
            continue;                           /* the story's own: its script leads it */
        if (f.oid == fights::who() && g_gamMan.getAchr(f.oid) == nullptr)
            continue;                           /* he didn't come: never a second one that no script waits for */
        unsigned oid = 0;
        for (const bool same : { true, false })         /* the same one; or one like it that the room has brought */
            for (const EmyMain *emy : g_emyManager.m_emy)
                if (const ACHRstat *chr = emy != nullptr && oid == 0 ? g_gamMan.getAchr(emy->m_oid) : nullptr;
                    chr != nullptr && chr->m_kind == f.kind && (!same || emy->m_oid == f.oid) && std::find(taken.begin(), taken.end(), emy->m_oid) == taken.end())
                    oid = emy->m_oid;
        if (oid != 0)
            g_gamMan.setObjPos(oid, at);
        else
        {
            oid = bringOne(f.kind, f.at, f.facing);
            knowsOfHer(oid, false);         /* he sees her soon enough */
        }
        if (oid == 0)
            continue;
        taken.push_back(oid);
        g_gamMan.setObjParam(oid, 0x1b, &life);
        if (const int actor = g_gamMan.getActorNo(oid); actor >= 0)
            g_magSystem.m_scene.m_actors[actor].m_rotate[1] = f.facing;
    }
}
} // namespace

bool taking()
{
    return s_taking;
}

bool arriving()
{
    return s_there != nullptr;
}

bool can()
{
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    const bool plays = g_magSystem.m_scene.m_sub_mode.m_mode == 1;         /* not in the half second between a press and the bag, nor in the one after it: she hears nothing then, and a save knows nothing of it */
    return !salon::waits() && plays && she() != nullptr && g_gamMan.m_chapter > 0 && g_gamMan.m_chapter < 90 && g_gamMan.m_wrdNo >= 0 && (g_gamMan.m_flags2 & 3) == 0 && !status.busy &&
           g_magSystem.m_scene.m_menu_id == -1 && !sceneRuns() && s_there == nullptr && s_listens > 10;
}

void tick()
{
    s_clock++;
    photos();
    s_listens = controlFrame() != s_seen ? std::min(s_listens + 1, 14) : std::max(s_listens - 3, 0);        /* 14: a hole of two steps is nothing, and a longer one counts, however long she has listened before */
    s_seen = controlFrame();
    static bool s_comes;
    if (std::exchange(s_comes, fights::comes()) && !s_comes && s_there != nullptr)
        arrived();
    if (s_foesIn >= 0 && s_foesIn-- == 0 && s_there != nullptr)
    {
        putFoes(*s_there);
        std::fprintf(stderr, "ror15moment she is at %.0f %.0f, %zu others\n", s_there->at[0], s_there->at[2], s_there->foes.size());
        s_there.reset();
    }
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    if (status.busy)                            /* she is put into another room: the seconds before that belong to another place */
    {
        s_back.clear();
        marks::breaks();
    }
    if ((s_clock % STEPS != 0 && !marks::wants()) || !can() || !playStatus().empty())      /* a test that plays is nobody's progress */
        return;
    u_short life = 0;
    g_gamMan.getPcParam(0x1b, &life);
    if (life == 0)
        return;
    const auto began = std::chrono::steady_clock::now();
    const auto one = std::make_shared<Moment>();
    take(*one);
    s_back.push_back(one);
    if (!midway::shutIn())
        midway::calm(one);
    marks::stands(one);
    s_spent += std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    s_saves++;
    while (!s_back.empty() && s_back.front()->clock < s_clock - BACK * STEPS)
        s_back.pop_front();
    if (s_clock - s_wrote < NOW_EVERY * STEPS || feel().autosave == 0.0f || (askClock() >= 0.0 && std::getenv("ROR15_PHOTOS") == nullptr))
        return;
    if (s_wrote < 0)                            /* the first one: what the last time left stays */
    {
        std::error_code ec;
        for (const char *end : { ".sav", ".txt", ".png" })
            if (fs::exists(folder() / (std::string(NOW) + end), ec))
                fs::rename(folder() / (std::string(NOW) + end), folder() / (std::string(BEFORE) + end), ec);
    }
    s_wrote = s_clock;                          /* where she is, for the next time: "Continue" */
    std::thread([one] { write(NOW, stands(*one)); s_changed = true; }).detach();
    photo(NOW);
}

void arrived()
{
    if (s_there == nullptr)
        return;
    const DogActor *her = she();
    if (her == nullptr || g_gamMan.m_wrdNo != s_there->room || g_gamMan.m_chapter != s_there->chapter)
    {
        std::fprintf(stderr, "ror15moment she came to %d:%d instead of %d:%d\n", g_gamMan.m_chapter, g_gamMan.m_wrdNo, s_there->chapter, s_there->room);
        s_there.reset();
        return;
    }
    if (fights::comes())                        /* first his entrance; then she stands where she stood (tick) */
        return;
    if (s_there->exact)
    {
        const float at[4] = { s_there->at[0], s_there->at[1], s_there->at[2], 1.0f };
        g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, at);
        g_magSystem.m_scene.m_pc.m_actor->m_rotate[1] = s_there->facing;
    }
    s_foesIn = 12;                              /* the room's own script brings those it brings */
}

std::string keep(const std::string &name)
{
    if (!can())
        return "";
    Moment m;
    take(m);
    m.name = name;
    const std::string its = freshId();
    write(its, stands(m));
    photo(its);
    s_changed = true;
    std::fprintf(stderr, "ror15moment %s kept in %d:%d\n", its.c_str(), m.chapter, m.room);
    return its;
}

bool startPoint(const std::string &into, const std::string &id)
{
    if (!can())
        return false;
    auto m = std::make_shared<Moment>();
    take(*m);
    std::thread([m, into, id] { write(id, *m, into); }).detach();
    return true;
}

static std::string keepPlayed(const std::string &name, bool toNow)
{
    marks::Kept kept;
    if (!marks::kept(&kept, toNow))
        return "";
    Moment m = *static_cast<const Moment *>(kept.save.get());
    m.name = name;
    m.pad = kept.pad;
    m.more.insert(m.more.begin(), kept.more.begin(), kept.more.end());
    const std::string its = freshId();
    std::error_code   ec;
    fs::create_directories(folder(), ec);
    if (const int many = truth::keep(fileOf(its, ".true"), kept.reads); many > 0)
        m.more.emplace_back("truth", std::to_string(many) + " " + std::to_string(kept.reads.size()));        /* so whoever makes the film knows that it is on its way */
    write(its, m);
    photo(its, true);
    report::write(its);
    s_changed = true;
    return its;
}

std::string keepWrong(const std::string &name)
{
    if (marks::lasts() > 0)
        debug::slow(1);                         /* what was looked at slowly is noted now */
    return keepPlayed(name, false);
}

std::string keepNow(const std::string &name)
{
    const std::string its = keepPlayed(name, true);
    if (!its.empty() || !can())
        return its;
    Moment m;                                   /* nobody has pressed anything yet: at least where she stands */
    take(m);
    m.name = name;
    const std::string here = freshId();
    write(here, m);
    photo(here, true);
    report::write(here);
    s_changed = true;
    return here;
}

/* She has come into a room and hears for the first time: a save from before anything a place of it begins. */
void enters()
{
    if (she() == nullptr || s_there != nullptr || midway::shutIn())
        return;
    const auto one = std::make_shared<Moment>();
    take(*one);
    midway::calm(one);
}

bool beforeIt(unsigned char *image, int *chapter, int *room)
{
    const auto its = beforeNow();
    if (its == nullptr)
        return false;
    std::memcpy(image, its->image, IMAGE);
    *chapter = its->chapter;
    *room = its->room;
    return true;
}

/* A test puts her somewhere else: no button did that, so nothing before it can be played again. */
void elsewhere()
{
    s_back.clear();
    midway::calm(nullptr);
    marks::breaks();
}

void leave()
{
    if (!can())
        return;
    s_left = std::make_unique<Moment>();
    take(*s_left);
}

bool canReturn()
{
    return s_left != nullptr;
}

bool goBack()
{
    if (s_left == nullptr || s_there != nullptr)
        return false;
    s_left->clock = s_clock;
    load(std::move(s_left));
    return true;
}

bool go(const std::string &id)
{
    auto m = std::make_unique<Moment>();
    if (!good(id) || !read(id, *m))
        return false;
    leave();
    m->clock = s_clock;
    s_back.clear();
    whereGive({ m->chapter, m->step, (long long)m->when, m->said, (folderOf(id) / (id + ".png")).string() });
    load(std::move(m));
    return true;
}

bool replay(const std::string &id)
{
    auto m = std::make_unique<Moment>();
    if (!good(id) || !read(id, *m))
        return false;
    leave();
    s_chance = m->chance;
    s_beside = m->more;
    m->clock = s_clock;
    s_back.clear();
    load(std::move(m), true);
    return true;
}

float cost()
{
    return s_saves > 0 ? (float)(s_spent / s_saves * 1e3) : 0.0f;
}

uint32_t chance()
{
    return s_chance;
}

const marks::Lines &beside()
{
    return s_beside;
}

int behind()
{
    return s_back.empty() ? 0 : (int)((s_clock - s_back.front()->clock) / STEPS);
}

bool rewind(int seconds)
{
    if (s_there != nullptr)
        return false;
    const long want = s_clock - (long)seconds * STEPS;
    while (s_back.size() > 1 && s_back.back()->clock > want)
        s_back.pop_back();
    if (s_back.empty())
        return false;
    load(std::make_unique<Moment>(*s_back.back()));
    s_back.pop_back();
    return true;
}

/* One after the other: a picture is on its way for some frames. */
void photos()
{
    if (s_photos.empty() || RosePan_RendererKeepsPicture())
        return;
    RosePan_RendererKeepPhoto(s_photos.front().first.c_str(), s_photos.front().second);
    s_photos.pop_front();
}

namespace
{
Card cardOf(const std::string &id, const Moment &m)
{
    const fs::path png = folderOf(id) / (id + ".png");
    Card c = { id, m.name, m.said, fs::exists(png) ? png.string() : "", m.chapter, m.room, m.step, m.minutes, m.full > 0 ? m.life * 100 / m.full : 0, m.when, m.pinned, id == NOW || id == BEFORE };
    c.plays = !m.pad.empty();
    return c;
}
} // namespace

std::vector<Card> starts()
{
    static std::vector<Card>  s_all;
    static fs::file_time_type s_when;
    std::error_code           ec;
    const auto                when = fs::last_write_time(starting(), ec);
    if (ec || when == s_when)
        return s_all;
    s_when = when;
    s_all.clear();
    for (const auto &entry : fs::directory_iterator(starting(), ec))
    {
        const std::string id = entry.path().stem().string();
        Moment            m;
        if (entry.path().extension() == ".sav" && id.rfind(START, 0) == 0 && readWords(id, m))
            s_all.push_back(cardOf(id, m));
    }
    std::sort(s_all.begin(), s_all.end(), [](const Card &a, const Card &b) { return a.id < b.id; });
    return s_all;
}

std::vector<Card> album()
{
    static fs::file_time_type s_when;
    std::error_code           ec;
    const auto                when = fs::last_write_time(folder(), ec);
    if (!s_changed && !ec && when == s_when)
        return s_album;
    s_changed = false;
    s_when = when;
    s_album.clear();
    for (const auto &entry : fs::directory_iterator(folder(), ec))
    {
        const std::string id = entry.path().stem().string();
        Moment            m;
        if (entry.path().extension() != ".sav" || !readWords(id, m))
            continue;
        s_album.push_back(cardOf(id, m));
    }
    std::sort(s_album.begin(), s_album.end(), [](const Card &a, const Card &b) { return a.when > b.when; });
    return s_album;
}

bool lastTime(Card *out)
{
    for (const Card &c : album())
        if (c.when < (int64_t)s_began || atTitle() || salon::waits())
        {
            *out = c;
            return true;
        }
    return false;
}

/* The files she is played into are written over as soon as she is played. A game of a few minutes is no loss, and who begins three times has no three cards. */
void anotherGame()
{
    constexpr int WORTH = 5;                    /* minutes */
    Moment        m;
    if (!readWords(NOW, m) || m.minutes < WORTH)
        return;
    for (const Card &c : album())
        if (c.id != NOW && c.when == m.when)
            return;                             /* it has one already */
    const std::string its = freshId();
    std::error_code   ec;
    for (const char *end : { ".png", ".txt", ".sav" })
        if (fs::exists(folder() / (std::string(NOW) + end), ec) && !fs::copy_file(folder() / (std::string(NOW) + end), folder() / (its + end), ec))
            std::fprintf(stderr, "ror15moment the game before wasn't kept: %s\n", ec.message().c_str());
    m.name = "The game before";
    if (Moment whole; read(its, whole))
    {
        whole.name = m.name;
        write(its, whole);
    }
    s_changed = true;
    std::fprintf(stderr, "ror15moment the game before stays as %s\n", its.c_str());
}

static void changeWords(const std::string &id, const std::function<void(Moment &)> &what)
{
    Moment m;
    if (!good(id) || folderOf(id) != folder() || !read(id, m))
        return;
    what(m);
    write(id, m);
    s_changed = true;
}

void rename(const std::string &id, const std::string &name)
{
    changeWords(id, [&](Moment &m) { m.name = name; });
}

void pin(const std::string &id, bool on)
{
    changeWords(id, [&](Moment &m) { m.pinned = on; });
}

void remove(const std::string &id)
{
    Moment m;
    if (!good(id) || folderOf(id) != folder() || !readWords(id, m) || m.pinned)
        return;
    std::error_code ec;
    for (const char *end : { ".sav", ".txt", ".png", ".facts", ".true", "-full.png", "-ring.png" })
        fs::remove(folder() / (id + end), ec);
    s_changed = true;
}

std::string fileOf(const std::string &id, const char *end)
{
    return good(id) ? (folderOf(id) / (id + end)).string() : "";
}

int plays(const std::string &id)
{
    int         reads = 0;
    const Play  its = playOf(id);
    for (std::size_t at = its.script.find('*'); at != std::string::npos; at = its.script.find('*', at + 1))
        reads += std::atoi(its.script.c_str() + at + 1);
    return reads / 30;
}

Play playOf(const std::string &id)
{
    Moment m;
    Play   p;
    if (!good(id) || !readWords(id, m) || m.pad.empty())
        return p;
    p.id = id;
    p.name = m.name;
    p.chapter = m.chapter;
    p.room = m.room;
    p.feel = std::string("view = ") + (m.view == VIEW_BEHIND ? "behind" : m.view == VIEW_EYES ? "eyes" : "original") + "; moment = " + id;
    p.feel += "; crouch = 0";                   /* one from before she could crouch doesn't name it, and there R3 was the next view. What the mark says itself comes after it */
    for (const auto &[name, line] : m.more)
        if (name == "feel")                     /* the switches and sliders as they were then */
            p.feel += "; " + line;
    p.script = m.pad;
    return p;
}

} // namespace ror15::moments
