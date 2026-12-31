/* What was really drawn (truth.h; no ROM counterpart).
 *
 * A figure in a step is its place, a matrix, and one matrix for each bone. A bone's turn is kept as nine numbers of 16 bits, its place as it is: 30 bytes, and nothing of
 * it is further than some thousandths of a cm beside itself. What stands as it stood the step before is kept once. So thirty seconds of an ordinary room are some
 * megabytes, and a step costs the game some hundredths of a millisecond.
 *
 * The film: the numbers go back into the figures of the hidden game. Who is who there says the place in the scene's list and the names of the bones. */
#include "ror15/truth.h"
#include "ror15/ask.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/mirror.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

namespace ror15::truth
{
namespace
{
constexpr char        MAGIC[] = "ROR15TR1";
constexpr std::size_t MOST = 64u << 20;                 /* bytes of memory: a full house of enemies for a minute. Then the oldest goes */
constexpr float       FINE = 32767.0f;
constexpr int         ACTORS = 128, GONE = -1;
constexpr int         STOOD = 30;                       /* reads: for longer no picture stays away */

using Blob = std::vector<unsigned char>;                /* place 16 floats, the greatest number of a turn, then 9 shorts for each bone, then 3 floats for each */
using Kept = std::shared_ptr<const Blob>;

struct Figure
{
    int      slot, bones;
    uint32_t who;                                       /* out of the names of its bones */
};
struct Pose
{
    int  figure;
    bool bones;                                         /* else it is drawn as it was made, without them */
    Kept is;
};
struct Foe
{
    unsigned oid;
    int      kind, life;
    float    at[3], turn;
};
struct Head                                             /* a step, without its figures: as it lies in the file */
{
    int32_t read, chapter, room, view, mode, menu, flags, here, life;
    float   at[4], look[2];                             /* before the step: her place and where she is turned to */
    float   eye[3], turned[3], lens;                    /* the camera of the picture */
    int32_t poses, foes;
};
struct Step
{
    Head              head = {};
    std::vector<Pose> poses;
    std::vector<Foe>  foes;
};

/* ---- written down ---- */
std::deque<Step>    s_steps;
std::vector<Figure> s_figures;
std::vector<Kept>   s_last;                             /* of each figure */
struct { const void *root; int figure; } s_known[ACTORS];
Step                s_now;
bool                s_open, s_draws;                    /* a step has begun; its picture is being drawn */
std::size_t         s_bytes;
double              s_spent;
float               s_worst, s_rounds;
long                s_count;
std::vector<short>  s_shorts;

/* ---- the film ---- */
struct Shown
{
    std::vector<Figure>    figures;
    std::vector<Step>      steps;
    std::vector<int>       of;                          /* for each figure: the slot it has now; GONE: nobody */
    std::map<unsigned, unsigned> foes;                  /* who is who: theirs of then, theirs of now */
    std::vector<char>      hides;                       /* of the hidden game, for the time of a picture */
    const Step            *step = nullptr;
    bool                   here = false;                /* this room is the one of the step */
    int                    read = -1, counted = -1, missed = -1;
};
std::unique_ptr<Shown> s_shown;
bool                   s_film;                          /* a mark is played for a film, with or without what was written down */
int                    s_view = OWN, s_filmRead = -1;
float                  s_beside;
int                    s_lacks, s_put, s_misses;

double                 s_stepSpent;                     /* seconds, for this step so far */

struct Clock
{
    std::chrono::steady_clock::time_point began = std::chrono::steady_clock::now();
    ~Clock() { s_stepSpent += std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(); }
};

int slotOf(const DogActor *who)                         /* only the scene's own: what lies in her bag is drawn by the bag */
{
    const std::ptrdiff_t at = who - g_magSystem.m_scene.m_actors;
    return at >= 0 && at < ACTORS ? (int)at : GONE;
}

int bonesOf(const DogActor *who)
{
    return static_cast<const DogModel *>(who)->get_nNode();
}

uint32_t nameOf(const DogActor *who)
{
    uint32_t its = 2166136261u;
    for (int i = 0; i < bonesOf(who); i++)
        for (const char *c = static_cast<const DogModel *>(who)->getNodeName(i); c != nullptr && *c != '\0'; c++)
            its = (its ^ (unsigned char)*c) * 16777619u;
    return its;
}

int figureOf(DogActor *who, int slot)
{
    if (s_known[slot].root == who->m_i3r_root && s_known[slot].figure < (int)s_figures.size() && s_figures[(std::size_t)s_known[slot].figure].slot == slot)
        return s_known[slot].figure;
    const Figure its = { slot, bonesOf(who), nameOf(who) };
    auto at = std::find_if(s_figures.begin(), s_figures.end(), [&](const Figure &f) { return f.slot == its.slot && f.bones == its.bones && f.who == its.who; });
    if (at == s_figures.end())
    {
        s_figures.push_back(its);
        s_last.emplace_back();
        at = s_figures.end() - 1;
    }
    s_known[slot] = { who->m_i3r_root, (int)(at - s_figures.begin()) };
    return s_known[slot].figure;
}

std::size_t sizeOf(int bones)
{
    return 16 * sizeof(float) + sizeof(float) + (std::size_t)bones * (9 * sizeof(short) + 3 * sizeof(float));
}

void pack(DogActor *who, int bones, Blob &out)
{
    out.resize(sizeOf(bones));
    unsigned char *to = out.data();
    std::memcpy(to, who->m_matrix, 16 * sizeof(float));
    to += 16 * sizeof(float);
    const float *m = bones > 0 ? &who->getModelMatrix()[0][0][0] : nullptr;
    float        most = 1e-6f;
    for (int i = 0; i < bones; i++)
        for (int row = 0; row < 3; row++)
            for (int c = 0; c < 3; c++)
                most = std::max(most, std::fabs(m[i * 16 + row * 4 + c]));
    std::memcpy(to, &most, sizeof(most));
    to += sizeof(most);
    s_shorts.resize((std::size_t)bones * 9);
    const float by = FINE / most;
    short      *turn = s_shorts.data();
    for (int i = 0; i < bones; i++)
        for (int row = 0; row < 3; row++)
            for (int c = 0; c < 3; c++)
                *turn++ = (short)std::lrintf(m[i * 16 + row * 4 + c] * by);
    std::memcpy(to, s_shorts.data(), s_shorts.size() * sizeof(short));
    to += s_shorts.size() * sizeof(short);
    for (int i = 0; i < bones; i++, to += 3 * sizeof(float))
        std::memcpy(to, m + i * 16 + 12, 3 * sizeof(float));
}

/* `place` and `m` may be nothing: then that isn't asked for. */
void unpack(const Blob &its, int bones, float *place, float *m)
{
    const unsigned char *from = its.data();
    if (place != nullptr)
        std::memcpy(place, from, 16 * sizeof(float));
    if (m == nullptr || its.size() < sizeOf(bones))
        return;
    from += 16 * sizeof(float);
    float most;
    std::memcpy(&most, from, sizeof(most));
    from += sizeof(most);
    const unsigned char *at = from + (std::size_t)bones * 9 * sizeof(short);
    for (int i = 0; i < bones; i++)
    {
        short turn[9];
        std::memcpy(turn, from + (std::size_t)i * sizeof(turn), sizeof(turn));
        for (int row = 0; row < 3; row++)
        {
            for (int c = 0; c < 3; c++)
                m[i * 16 + row * 4 + c] = (float)turn[row * 3 + c] * most / FINE;
            m[i * 16 + row * 4 + 3] = 0.0f;
        }
        std::memcpy(m + i * 16 + 12, at + (std::size_t)i * 3 * sizeof(float), 3 * sizeof(float));
        m[i * 16 + 15] = 1.0f;
    }
}

/* cm: the bone that is furthest from where it was, the length of a forearm along each of its three ways counted in. */
float apart(const float *place, const float *m, const float *there, const float *n, int bones)
{
    constexpr float REACH = 25.0f;
    float           most = 0.0f;
    const auto      point = [](const float *p, const float *b, const float *v, float *out) {
        float in[3];
        for (int c = 0; c < 3; c++)
            in[c] = b != nullptr ? v[0] * b[c] + v[1] * b[4 + c] + v[2] * b[8 + c] + b[12 + c] : v[c];
        for (int c = 0; c < 3; c++)
            out[c] = in[0] * p[c] + in[1] * p[4 + c] + in[2] * p[8 + c] + p[12 + c];
    };
    for (int i = 0; i < std::max(bones, 1); i++)
        for (int way = 0; way < 4; way++)
        {
            const float v[3] = { way == 1 ? REACH : 0.0f, way == 2 ? REACH : 0.0f, way == 3 ? REACH : 0.0f };
            float       a[3], b[3];
            point(place, bones > 0 ? m + i * 16 : nullptr, v, a);
            point(there, bones > 0 ? n + i * 16 : nullptr, v, b);
            most = std::max(most, std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]));
        }
    return most;
}

float herLife()
{
    u_short life = 0;
    g_gamMan.getPcParam(0x1b, &life);
    return life;
}

DogActor *her()
{
    return g_gamMan.m_pcPtr != NULL ? g_magSystem.m_scene.m_pc.m_actor : nullptr;
}

void goes(Kept &one)                                    /* nobody else has it */
{
    if (one != nullptr && one.use_count() == 1)
        s_bytes -= one->size();
    one.reset();
}

void goes(Step &s)
{
    for (Pose &p : s.poses)
        goes(p.is);
}

void close()                                            /* the step is whole */
{
    s_open = false;
    if (s_now.poses.empty() && s_now.head.lens == 0.0f)
        return;
    s_steps.push_back(std::move(s_now));
    s_now = Step();
    while (s_bytes > MOST && s_steps.size() > 1)
    {
        goes(s_steps.front());
        s_steps.pop_front();
    }
}

template <class What> void put(std::ofstream &out, const What &what)
{
    out.write((const char *)&what, sizeof(what));
}
template <class What> bool get(std::ifstream &in, What &what)
{
    return (bool)in.read((char *)&what, sizeof(what));
}

struct Sheaf                                            /* what goes into the file: the game goes on meanwhile */
{
    std::vector<Figure> figures;
    std::vector<Step>   steps;
};

void write(const std::string &file, const Sheaf &all)
{
    std::ofstream out(file + ".new", std::ios::binary);
    out.write(MAGIC, 8);
    put(out, (int32_t)all.figures.size());
    for (const Figure &f : all.figures)
        put(out, f);
    std::map<const Blob *, int32_t> number;
    std::vector<const Blob *>       blobs;
    for (const Step &s : all.steps)
        for (const Pose &p : s.poses)
            if (number.emplace(p.is.get(), (int32_t)blobs.size()).second)
                blobs.push_back(p.is.get());
    put(out, (int32_t)blobs.size());
    for (const Blob *b : blobs)
    {
        put(out, (int32_t)b->size());
        out.write((const char *)b->data(), (std::streamsize)b->size());
    }
    put(out, (int32_t)all.steps.size());
    for (const Step &s : all.steps)
    {
        put(out, s.head);
        for (const Pose &p : s.poses)
        {
            const int32_t row[3] = { p.figure, p.bones, number.at(p.is.get()) };
            put(out, row);
        }
        for (const Foe &f : s.foes)
            put(out, f);
    }
    out.close();
    std::error_code ec;
    if (out)
        std::filesystem::rename(file + ".new", file, ec);
    if (!out || ec)
        std::fprintf(stderr, "ror15truth %s wasn't written\n", file.c_str());
}

std::unique_ptr<Shown> readFile(const std::string &file)
{
    std::ifstream in(file, std::ios::binary);
    char          magic[8];
    auto          all = std::make_unique<Shown>();
    int32_t       many = 0;
    if (!in.read(magic, 8) || std::memcmp(magic, MAGIC, 8) != 0 || !get(in, many) || many < 0 || many > 100000)
        return nullptr;
    all->figures.resize((std::size_t)many);
    for (Figure &f : all->figures)
        if (!get(in, f))
            return nullptr;
    if (!get(in, many) || many < 0 || many > 100000000)
        return nullptr;
    std::vector<Kept> blobs((std::size_t)many);
    for (Kept &b : blobs)
    {
        int32_t size = 0;
        if (!get(in, size) || size < (int32_t)sizeOf(0) || size > 1 << 24)
            return nullptr;
        Blob its((std::size_t)size);
        in.read((char *)its.data(), size);
        b = std::make_shared<const Blob>(std::move(its));
    }
    if (!get(in, many) || many < 1 || many > 1000000)
        return nullptr;
    all->steps.resize((std::size_t)many);
    for (Step &s : all->steps)
    {
        if (!get(in, s.head) || s.head.poses < 0 || s.head.poses > 100000 || s.head.foes < 0 || s.head.foes > 100000)
            return nullptr;
        for (int i = 0; i < s.head.poses; i++)
        {
            int32_t row[3];
            if (!get(in, row) || row[0] < 0 || row[0] >= (int32_t)all->figures.size() || row[2] < 0 || row[2] >= (int32_t)blobs.size())
                return nullptr;
            const int bones = all->figures[(std::size_t)row[0]].bones;
            if (row[1] != 0 && blobs[(std::size_t)row[2]]->size() != sizeOf(bones))
                return nullptr;
            s.poses.push_back({ row[0], row[1] != 0, blobs[(std::size_t)row[2]] });
        }
        s.foes.resize((std::size_t)s.head.foes);
        for (Foe &f : s.foes)
            if (!get(in, f))
                return nullptr;
    }
    all->of.assign(all->figures.size(), GONE);
    return all;
}

/* Who is who in this picture: the same slot with the same bones, else the first one with these bones that nobody else is. */
void meet(Shown &all)
{
    DogActor         *actors = g_magSystem.m_scene.m_actors;
    std::vector<bool> taken(ACTORS, false);
    static struct { const void *root; uint32_t who; } s_names[ACTORS];
    const auto fits = [&](const Figure &f, int slot) {
        if (slot < 0 || taken[(std::size_t)slot] || !actors[slot].isAlive() || bonesOf(&actors[slot]) != f.bones)
            return false;
        if (s_names[slot].root != actors[slot].m_i3r_root)
            s_names[slot] = { actors[slot].m_i3r_root, nameOf(&actors[slot]) };
        return s_names[slot].who == f.who;
    };
    for (const bool same : { true, false })
        for (const Pose &p : all.step->poses)
        {
            const Figure &f = all.figures[(std::size_t)p.figure];
            int          &its = all.of[(std::size_t)p.figure];
            if (same)
                its = fits(f, its) ? its : fits(f, f.slot) ? f.slot : GONE;
            for (int slot = 0; !same && its == GONE && slot < ACTORS; slot++)
                its = fits(f, slot) ? slot : GONE;
            if (its != GONE)
                taken[(std::size_t)its] = true;
            else if (!same && all.counted != all.read)
                s_lacks++;
        }
}

const Pose *poseOf(int slot)
{
    if (s_shown == nullptr || s_shown->step == nullptr || !s_shown->here)
        return nullptr;
    for (const Pose &p : s_shown->step->poses)
        if (s_shown->of[(std::size_t)p.figure] == slot)
            return &p;
    return nullptr;
}
} // namespace

/* ---- while somebody plays ---- */

void reads(long read)
{
    const Clock clock;
    goes(s_now);
    s_now = Step();
    s_open = true;
    Head &h = s_now.head;
    h.read = (int32_t)read;
    h.chapter = g_gamMan.m_chapter;
    h.room = g_gamMan.m_wrdNo;
    h.view = feel().view;
    if (const DogActor *she = her(); she != nullptr)
    {
        h.here = 1;
        std::copy_n(she->m_trans, 3, h.at);
        h.at[3] = she->m_rotate[1];
        h.life = (int32_t)herLife();
    }
    viewLooks(&h.look[0], &h.look[1]);
    for (const EmyMain *emy : g_emyManager.m_emy)
    {
        const ACHRstat *chr = emy != nullptr ? g_gamMan.getAchr(emy->m_oid) : nullptr;
        const int       actor = chr != nullptr ? g_gamMan.getActorNo(emy->m_oid) : -1;
        if (actor < 0)
            continue;
        u_short life = 0;
        g_gamMan.getObjParam(emy->m_oid, 0x1b, &life);
        s_now.foes.push_back({ emy->m_oid, chr->m_kind, life, { chr->m_pos[0], chr->m_pos[1], chr->m_pos[2] }, g_magSystem.m_scene.m_actors[actor].m_rotate[1] });
    }
}

int drawn(DogActor *who, int nodes)
{
    const int slot = slotOf(who);
    if (slot == GONE)
        return nodes;
    if (s_shown != nullptr)
    {
        const Pose *its = poseOf(slot);
        if (its == nullptr)
            return nodes;
        const bool turned_over = mirror::on();          /* in the mirror she stands somewhere else, but as she stands */
        const bool bones = its->bones && who->getModelMatrix() != nullptr;
        unpack(*its->is, s_shown->figures[(std::size_t)its->figure].bones, turned_over ? nullptr : &who->m_matrix[0][0], bones ? &who->getModelMatrix()[0][0][0] : nullptr);
        if (!turned_over)
        {
            who->m_dirty = 0;
            if (who->getParent() == nullptr)            /* what hangs on it, and its shadow, ask it once more where it stands */
                std::memcpy(who->m_local_matrix, who->m_matrix, sizeof(who->m_matrix));
        }
        return bones;
    }
    if (!s_draws || mirror::on())
        return nodes;
    const Clock clock;
    const bool  bones = nodes != 0 && who->getModelMatrix() != nullptr;
    const int   figure = figureOf(who, slot), many = bones ? bonesOf(who) : 0;
    static Blob s_blob;
    pack(who, many, s_blob);
    Kept &last = s_last[(std::size_t)figure];
    if (last == nullptr || *last != s_blob)
    {
        goes(last);
        last = std::make_shared<const Blob>(s_blob);
        s_bytes += last->size();
        if (askClock() >= 0.0 && many > 0)              /* only a test asks how fine it is */
        {
            std::vector<float> m((std::size_t)many * 16);
            unpack(*last, many, nullptr, m.data());
            s_rounds = std::max(s_rounds, apart(&who->m_matrix[0][0], &who->getModelMatrix()[0][0][0], &who->m_matrix[0][0], m.data(), many));
        }
    }
    s_now.poses.push_back({ figure, bones, last });
    return nodes;
}

void stays(DogActor *who)
{
    if (s_shown != nullptr && poseOf(slotOf(who)) != nullptr)
        who->m_dirty = 0;
}

void lets(const std::function<bool(long)> &needs)
{
    const Clock clock;
    std::erase_if(s_steps, [&](Step &s) {
        const bool old = !needs(s.head.read);
        if (old)
            goes(s);
        return old;
    });
}

int keep(const std::string &file, const std::vector<long> &reads)
{
    Sheaf all;
    for (const Step &s : s_steps)
        if (const auto at = std::lower_bound(reads.begin(), reads.end(), (long)s.head.read); at != reads.end() && *at == s.head.read)
        {
            all.steps.push_back(s);
            all.steps.back().head.read = (int32_t)(at - reads.begin());
            all.steps.back().head.poses = (int32_t)s.poses.size();
            all.steps.back().head.foes = (int32_t)s.foes.size();
        }
    const int many = (int)all.steps.size();
    if (many == 0)
        return 0;
    all.figures = s_figures;
    std::thread([file, all = std::move(all)] { write(file, all); }).detach();
    return many;
}

/* ---- the film ---- */

bool shows(const std::string &file, int view)
{
    ends();
    s_film = true;
    s_view = view;
    s_beside = 0.0f;
    s_lacks = s_put = s_misses = 0;
    s_shown = readFile(file);
    if (s_shown == nullptr)
        return false;
    std::fprintf(stderr, "ror15truth %zu steps, %zu figures\n", s_shown->steps.size(), s_shown->figures.size());
    return true;
}

void ends()
{
    if (s_film && s_shown != nullptr)
        std::fprintf(stderr, "ror15truth over: %d steps put back, %d figures lacked, %.3f cm, %d pictures without\n", s_put, s_lacks, (double)s_beside, s_misses);
    s_shown.reset();
    s_film = false;
    s_filmRead = -1;
    s_view = OWN;
}

bool films()
{
    return s_film;
}

bool showing()
{
    return s_shown != nullptr;
}

void to(int read)
{
    if (!s_film)
        return;
    s_filmRead = read;
    if (s_shown == nullptr)
        return;
    Shown &all = *s_shown;
    all.read = read;
    const auto at = std::lower_bound(all.steps.begin(), all.steps.end(), read, [](const Step &s, int r) { return s.head.read < r; });
    /* A read without a picture of its own: what was seen then is the picture before. */
    const auto last = at != all.steps.end() && at->head.read == read ? at : at != all.steps.begin() ? std::prev(at) : all.steps.end();
    all.step = last != all.steps.end() && read - last->head.read <= STOOD ? &*last : nullptr;
    if (all.step == nullptr || all.step->head.chapter != g_gamMan.m_chapter || all.step->head.room != g_gamMan.m_wrdNo)
        return;
    const Head &h = all.step->head;
    DogActor   *she = her();
    if (h.here != 0 && she != nullptr)
    {
        const float there[4] = { h.at[0], h.at[1], h.at[2], 1.0f };
        g_gamMan.setObjPos(g_gamMan.m_pcPtr->m_oid, there);
        she->m_rotate[1] = h.at[3];
        she->m_dirty = 1;
        if (const u_short life = (u_short)h.life; life > 0)
            g_gamMan.setPcParam(0x1b, &life);
        lookFrom(h.look[0], h.look[1]);
    }
    for (const Foe &f : all.step->foes)
    {
        const auto fits = [&](unsigned oid) {
            const ACHRstat *chr = g_gamMan.getAchr(oid);
            return chr != nullptr && chr->m_kind == f.kind && g_gamMan.getActorNo(oid) >= 0;
        };
        unsigned &its = all.foes[f.oid];
        if (its == 0 || !fits(its))
            its = fits(f.oid) ? f.oid : 0;
        for (const EmyMain *emy : g_emyManager.m_emy)
            if (its == 0 && emy != nullptr && fits(emy->m_oid) && std::none_of(all.foes.begin(), all.foes.end(), [&](const auto &one) { return one.second == emy->m_oid; }))
                its = emy->m_oid;
        if (its == 0)
            continue;
        const float there[4] = { f.at[0], f.at[1], f.at[2], 1.0f };
        g_gamMan.setObjPos(its, there);
        g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(its)].m_rotate[1] = f.turn;
        if (const u_short life = (u_short)f.life; life > 0)
            g_gamMan.setObjParam(its, 0x1b, &life);
    }
}

Eyes::Eyes(MagScene *scene)
{
    if (s_film && s_view != OWN && s_view != feel().view)
        m_was = viewOther(scene, s_view);
}

Eyes::~Eyes()
{
    if (m_was >= 0)
        viewOwn(m_was);
}

Picture::Picture(MagScene *scene) : m_scene(scene)
{
    DogCamera &cam = scene->m_camera_entity;
    if (s_film && s_filmRead >= 0)
    {
        Shown *all = s_shown.get();
        if (all != nullptr)
            all->here = all->step != nullptr && all->step->head.chapter == g_gamMan.m_chapter && all->step->head.room == g_gamMan.m_wrdNo;
        const bool put = all != nullptr && all->here, menu = put && (all->step->head.menu != (int)scene->m_menu_id);
        /* the film reads this after each picture: which read it belongs to, and whether it shows what was written down */
        std::fprintf(stderr, "ror15true %d %s\n", s_filmRead, all == nullptr || all->step == nullptr ? "played" : !put ? "elsewhere" : menu ? "menu" : "true");
        if (all != nullptr && all->missed != s_filmRead)        /* once for each read: after the press the last one stays */
            s_misses += !put || menu;
        if (all != nullptr)
            all->missed = s_filmRead;
        if (!put)
            return;
        meet(*all);
        s_put += std::exchange(all->counted, s_filmRead) != s_filmRead;
        all->hides.resize(ACTORS);
        for (int i = 0; i < ACTORS; i++)
        {
            DogActor &one = scene->m_actors[i];
            all->hides[(std::size_t)i] = one.isAlive() ? (char)one.isHide() : 0;
            if (one.isAlive())
                one.setHide(poseOf(i) == nullptr);
        }
        if (s_view != OWN && s_view != all->step->head.view)
            return;
        const Head &h = all->step->head;
        m_put = true;
        std::copy_n(cam.m_trans, 4, m_trans);
        std::copy_n(cam.m_rotate, 4, m_rotate);
        m_angle = cam.m_angle;
        std::copy_n(h.eye, 3, cam.m_trans);
        std::copy_n(h.turned, 3, cam.m_rotate);
        cam.m_angle = h.lens;
        cam.m_dirty = 1;
        cam.transform();
        return;
    }
    if (!s_open)                                        /* no read of the pad belongs to it. While a blow stands still one does, and the camera shakes already */
        return;
    s_draws = true;
    Head &h = s_now.head;
    std::copy_n(cam.m_trans, 3, h.eye);
    std::copy_n(cam.m_rotate, 3, h.turned);
    h.lens = cam.m_angle;
    h.mode = scene->m_sub_mode.m_mode;
    h.menu = (int32_t)scene->m_menu_id;
    h.flags = (int32_t)scene->getDrawFlags();
}

Picture::~Picture()
{
    if (s_shown != nullptr && s_shown->here && s_filmRead >= 0)
    {
        for (int i = 0; i < ACTORS; i++)
        {
            DogActor   &one = m_scene->m_actors[i];
            const Pose *its = one.isAlive() ? poseOf(i) : nullptr;
            if (its != nullptr)                         /* are they where they were, now that all is drawn? */
            {
                const int          bones = its->bones ? bonesOf(&one) : 0;
                float              place[16];
                std::vector<float> m((std::size_t)bones * 16);
                unpack(*its->is, bones, place, m.data());
                s_beside = std::max(s_beside, apart(&one.m_matrix[0][0], bones > 0 ? &one.getModelMatrix()[0][0][0] : nullptr, place, m.data(), bones));
            }
            if (one.isAlive())
                one.setHide(s_shown->hides[(std::size_t)i]);
        }
    }
    if (m_put)
    {
        DogCamera &cam = m_scene->m_camera_entity;
        std::copy_n(m_trans, 4, cam.m_trans);
        std::copy_n(m_rotate, 4, cam.m_rotate);
        cam.m_angle = m_angle;
        cam.m_dirty = 1;
        cam.transform();
    }
    if (!s_draws)
        return;
    s_draws = false;
    {
        const Clock clock;
        close();
    }
    const double spent = std::exchange(s_stepSpent, 0.0);
    s_spent += spent;
    s_worst = std::max(s_worst, (float)(spent * 1e6));
    s_count++;
}

Told told()
{
    Told t;
    t.cost = s_count > 0 ? (float)(s_spent / (double)s_count * 1e6) : 0.0f;
    t.worst = s_worst;
    t.steps = (int)s_steps.size();
    t.size = (int)(s_bytes / 1024);
    t.rounds = s_rounds;
    t.beside = s_beside;
    t.lacks = s_lacks;
    t.shown = s_put;
    t.misses = s_misses;
    return t;
}
} // namespace ror15::truth
