/* Doors without the black picture (no ROM counterpart).
 *
 * The next room behind an open door: the game's world table (wrd/wrdsrv.h) gives every room its place in the world, and
 * the two sides of nearly every door meet there. When a door starts to open, the model of the room behind it is loaded and drawn
 * where it stands: its walls and furniture; who lives in it comes when she enters. The rooms' own models have a small
 * dark box behind each door. What the camera would see of it through the doorway is left out while the door is open, and of the
 * next room only what shows through the doorway is drawn.
 *
 * The change of the room: instead of a fade to black and back, the last picture stays and melts into the new room. */
#include "ror15/ask.h"
#include "ror15/doorway.h"
#include "ror15/feel.h"
#include "ror15/furnish.h"
#include "ror15/nextroom.h"
#include "ror15/tuned.h"
#include "ror15/outdoors.h"
#include "ror15/ror15.h"
#include "ror15/twins.h"
#include "ror15/crosslight.h"

#include "bed/bedmemory.h"
#include "dog/dogmodel.h"
#include "game/gamman.h"
#include "i3d/i3dview.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/rendering/rosepan_renderer.h"
#include "task/tsk_man.h"
#include "utl/utlmisc.h"
#include "wrd/wrdsrv.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

namespace ror15
{
namespace
{
constexpr int   SPARE = 4 << 20;                /* what must stay free in the game's memory */
constexpr int   OPEN_STEPS = 240;               /* a door that leads nowhere is forgotten after so long */
constexpr int   UNSEEN_STEPS = 10;              /* the room before, when a scene has taken the camera */
constexpr int   GLASS_SPARE = 8 << 20;          /* and behind the glass of a shut door, where it stays as long as she is in the room */
constexpr float REACHES = 60.0f;                /* cm into the other room: no frame and no doorstep any more */
constexpr int   SKY = 3;                        /* where the next room's sky is kept: of four such places the game uses the first */
constexpr float ABOVE = 205.0f;                 /* the wall over the door begins here */

struct Fit
{
    short room[2];
    short shift[3];     /* the second room must move by this to meet the first; all 9999: they don't meet at all */
};
const Fit FITS[] = {
#include "ror15/doors_fit.inc"
    { { 169, 185 }, { 0, -60, 0 } },            /* the washhouse. Its door is locked, so no tester has measured it: from where both leafs stand */
};

/* The doors with panes of glass: three in the garden and the yards, and the same ones once more by the light of chapter 5. */
constexpr int GLASS[] = { 0x1821, 0x1822, 0x1841, 0x18ab, 0x18c8 };

/* What one looks through, from the middle of the door: to each side, and from there to there up from the floor. */
struct Opening
{
    float half, low, high;
};
constexpr Opening DOORWAY = { 75.0f, -30.0f, 260.0f }, PANES = { 39.0f, 82.0f, 196.0f };       /* the one with its frame, the other a little over the glass of the leafs above */

/* The room behind the open door. */
struct Next
{
    int                       room = -1;
    int                       from = -1;        /* the room she is in */
    int                       since = 0;
    void                     *pack = nullptr;
    std::unique_ptr<DogModel> model;
    bool                      gate = false;     /* outdoors: all of it is in the picture anyway (outdoors.cpp), only the way through is ours */
    float                     at[3];            /* the door, on the floor, in the room she is in */
    float                     way[2];           /* into the next room: x, z */
    bool                      turned = false;   /* she is through, the camera is not: this is the room before */
    bool                      behind = false;   /* the camera is through too: the room before, as long as its door stands open */
    bool                      others = false;   /* somebody comes in from there: its door stands open for him, not for her */
    bool                      shut = false;     /* the door is shut and has glass: the room behind it shows through the panes */
    Opening                   opening = DOORWAY;
    bool                      sky = false;      /* it has brought a sky, and this one has none */
    bool                      seen = true;      /* the panes are in the picture: else nothing of either room needs to be looked at */

    bool there() const { return model != nullptr || gate; }
} s_next;

int         s_loads;                            /* for tests: how often a room was put behind a door or taken away again */
std::string s_why = "never asked";              /* for the door test: the room that shows, or why none does */
float s_eye[3];         /* the camera of this picture */
float s_over;           /* for the tests: how far a piece of one room that begins at the wall with the door was seen in the other one, cm */

enum { MELT_NOT, MELT_HOLD, MELT_LAST, MELT_AWAY } s_melt;
Uint64 s_meltSince;
int    s_meltRoom;
constexpr int      EMPTY = 40;                  /* pieces: fewer are no room */
constexpr unsigned KEPT = 0x15151515u;          /* the name of the kept picture */
TUNED double   MELT_TIME = 0.45, MELT_SHORT = 0.2, HOLD_MOST = 2.5, HURRY_MOST = 1.0;

const bool s_log = std::getenv("ROR15_LOG") != nullptr;

double seconds(Uint64 since)
{
    return (double)(SDL_GetTicksNS() - since) * 1e-9;
}

/* How far the next room must be moved to meet this one at the door; false: they don't meet. */
bool shiftOf(int here, int there, float *shift)
{
    shift[0] = shift[1] = shift[2] = 0.0f;
    for (const Fit &fit : FITS)
    {
        const bool same = fit.room[0] == here && fit.room[1] == there, turned = fit.room[1] == here && fit.room[0] == there;
        if (!same && !turned)
            continue;
        if (fit.shift[0] == 9999)
            return false;
        for (int i = 0; i < 3; i++)
            shift[i] = same ? fit.shift[i] : -fit.shift[i];
        return true;
    }
    return true;
}

bool load(const WrdEntry *mine, const WrdEntry *next, const float *shift)
{
    MagScene    &scene = g_magSystem.m_scene;
    const Uint64 since = SDL_GetTicksNS();
    const int    unit = scene.m_map_loader.m_index.find(next->m_name);
    if (unit < 0 || scene.m_map_loader.m_index.m_size[unit] <= 0)
    {
        s_why = std::string("no model named ") + next->m_name;
        return false;
    }
    BEDMEMINFO memory;
    g_utlMemory.getInfo(&memory);
    if (memory.m_max_free < scene.m_map_loader.m_index.m_size[unit] + SPARE)
    {
        s_why = "no memory";
        std::fprintf(stderr, "ror15beyond no memory for %s: %d of %d\n", next->m_name, memory.m_max_free, scene.m_map_loader.m_index.m_size[unit]);
        return false;
    }
    s_next.pack = scene.m_map_loader.loadByName(next->m_name);
    if (s_next.pack == nullptr)
        return false;
    s_next.model = std::make_unique<DogModel>();
    const twins::Beside beside;
    if (s_next.model->loadPack(&scene.m_tex_info, BedPfh(BedPfh(s_next.pack).getFile(0)), scene.m_sepia, 0) != 0)
    {
        s_next.model.reset();
        g_utlMemory.free(s_next.pack);
        s_next.pack = nullptr;
        return false;
    }
    s_loads++;
    s_next.model->setupNodeFlags();
    for (int i = 0; i < 3; i++)
        s_next.model->m_trans[i] = next->m_ofs[i] - mine->m_ofs[i] + shift[i];
    nextroom::comes(next->m_id, *s_next.model, BedPfh(s_next.pack));
    if (std::none_of(std::begin(scene.m_tenkyu), std::end(scene.m_tenkyu), [](const MagSceneTenkyu &of) { return of.m_sky != nullptr; }))
    {
        const BedPfh files(s_next.pack);
        scene.loadTenkyuTex(SKY, &files, &g_magSystem.m_i3d);
        s_next.sky = scene.m_tenkyu[SKY].m_sky != nullptr;
    }
    scene.m_tex_info.setTexTable(&g_magSystem.m_i3d);
    if (s_log)
        std::fprintf(stderr, "ror15beyond %s behind %s, %d kB in %.1f ms, %d kB free\n", next->m_name, mine->m_name,
                     scene.m_map_loader.m_index.m_size[unit] >> 10, seconds(since) * 1e3, memory.m_max_free >> 10);
    return true;
}
} // namespace

static void asksToCross();
static void through();

void roomLeaves()
{
    furnish::leaves();
    aheadStops();
    if (doorway::walking())         /* she is over the doorstep: the last picture stays for the blink in which the rooms change */
    {
        meltHold(true);
        nextroom::leaves();
        doorway::leaves();
    }
    asksToCross();
    leaveBeyond();
    doorway::roomGone();
}

void leaveBeyond()
{
    nextroom::goes();
    if (s_next.sky)
        g_magSystem.m_scene.releaseTenkyuTex(SKY);
    if (s_next.model)
    {
        s_loads++;
        s_next.model->release(1);
        g_utlMemory.free(s_next.pack);
    }
    s_next = Next{};
}

/* The number of the room behind a door of this one, -1: none. */
static int roomBehind(FCHRstat *door, int here, int *room)
{
    int param[4];
    room[0] = room[1] = -1;
    door->getParam(0x41, param);
    g_gamMan.ctlObjParam((u_int)param[0], 0xc, room, 0);
    /* Some doors name only the room behind them. */
    return room[0] == here ? room[1] : room[1] == here ? room[0] : room[0] < 0 ? room[1] : room[1] < 0 ? room[0] : -1;
}

/* Where a door stands, and the way through it from her side. How far she is before it. */
static float wayThrough(FCHRstat *door, float *at, float *way)
{
    float place[4] = { 0.0f, 0.0f, 0.0f, 1.0f }, rot[4] = {}, her[3] = {};
    door->getPos(place);
    door->getRot(rot);
    g_gamMan.getPcPos(her);
    std::copy_n(place, 3, at);
    way[0] = std::sin(rot[1]), way[1] = std::cos(rot[1]);
    const float she = (her[0] - at[0]) * way[0] + (her[2] - at[2]) * way[1];
    if (she > 0.0f)
        way[0] = -way[0], way[1] = -way[1];
    return std::fabs(she);
}

/* A door starts to move. */
void doorOpens(unsigned oid)
{
    if (feel().door_view == 0.0f)
        return;
    const int  here = g_gamMan.getWrdNo();
    FCHRstat  *door = g_gamMan.getFchr(oid);
    if (door == nullptr || here < 0)
        return;
    int             room[2];
    const int       there = roomBehind(door, here, room);
    const WrdEntry *mine = g_wrdSrv.get(here), *next = there >= 0 && there != here ? g_wrdSrv.get(there) : nullptr;
    float           shift[3];
    if (s_log)
        std::fprintf(stderr, "ror15beyond door %x between %d and %d, she is in %d\n", oid, room[0], room[1], here);
    if (mine == nullptr || next == nullptr || !shiftOf(here, there, shift))
    {
        s_why = mine == nullptr ? "this room is not in the table" : next == nullptr ? "no room behind it, " + std::to_string(there) :
                "the rooms do not meet, " + std::to_string(there);
        doorway::noWay();
        return;
    }
    const bool gate = outdoors::joined(here, there);
    const bool shown = !gate && s_next.model && !s_next.turned && s_next.room == there;       /* she has just come out of it, or it showed through the glass */
    if (!shown)
        leaveBeyond();
    aheadStops();
    float       at[3], way[2];
    const float she = wayThrough(door, at, way);
    if (s_log)
        std::fprintf(stderr, "ror15beyond door %.0f %.0f %.0f, way %.2f %.2f, she stands %.0f before it, to room %d\n", at[0], at[1], at[2], way[0], way[1], she, there);
    float back[3], over[3];
    shiftOf(there, here, back);
    for (int i = 0; i < 3; i++)
        over[i] = mine->m_ofs[i] - next->m_ofs[i] + back[i];
    doorway::begins(here, there, at, way, over);
    s_next.since = 0;
    s_next.gate = gate;
    if (!shown && !gate && !load(mine, next, shift))
        return;
    s_why = std::string(next->m_name) + " " + std::to_string(there);
    s_next.room = there;
    s_next.from = here;
    s_next.behind = s_next.shut = s_next.others = false;
    s_next.opening = DOORWAY;
    s_next.seen = true;
    std::copy(at, at + 3, s_next.at);
    std::copy(way, way + 2, s_next.way);
}

/* The door of this room with glass in it that is nearest to her. */
static FCHRstat *glassDoor()
{
    FCHRstat *best = nullptr;
    float     nearest = 1e9f, her[3] = {};
    g_gamMan.getPcPos(her);
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        FCHRstat *door = node->m_data;
        if (gamOidType(door->m_oid) != 9 || door->m_actor < 0)
            continue;
        const int model = g_magSystem.m_scene.m_actors[door->m_actor].getId();
        float     at[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (std::find(std::begin(GLASS), std::end(GLASS), model) == std::end(GLASS))
            continue;
        door->getPos(at);
        if (const float far = std::hypot(at[0] - her[0], at[2] - her[2]); far < nearest)
            nearest = far, best = door;
    }
    return best;
}

/* The door whose room shows is shut. With glass in it the room stays, behind the panes. */
static void shuts()
{
    FCHRstat *door = feel().door_glass != 0.0f ? glassDoor() : nullptr;
    float     at[4] = { 1e9f, 0.0f, 1e9f, 1.0f };
    if (door != nullptr)
        door->getPos(at);
    if (std::hypot(at[0] - s_next.at[0], at[2] - s_next.at[2]) > 80.0f)
        return leaveBeyond();
    s_next.behind = s_next.others = false;
    s_next.shut = true;
    s_next.opening = PANES;
}

/* Every step. The room behind a shut door with glass: the rooms' own models have a small flat picture behind the panes, made for the camera of 2006, which looks at it
 * straight. From behind her one looks past its edge into nothing. So the real room is there as long as she is on this side, and what is behind the wall of this one is
 * left out as at an open door. */
static bool s_forgets;                      /* the room behind the door isn't needed any more */

static void glassStep()
{
    /* Only that room. All that belongs to the one she stands in stays: it went too, and at the next door the game drew what lay in its memory by then, or crashed. */
    if (std::exchange(s_forgets, false) && s_next.there() && !doorway::walking())
    {
        if (s_next.turned)
            through();
        else
            leaveBeyond();
    }
    outdoors::step();
    static int  s_control = -1, s_room = -1, s_wait;
    const int   here = g_gamMan.getWrdNo();
    const bool  hers = controlFrame() != s_control;             /* she can be moved: no scene and no script */
    s_control = controlFrame();
    if (s_next.model && s_next.shut)
    {
        BEDMEMINFO memory{};
        memory.m_max_free = SPARE;
        if (gameStep() % 32 == 0)
            g_utlMemory.getInfo(&memory);
        if (memory.m_max_free < SPARE)
            s_wait = 300;                       /* this room needs it all itself */
        else if (feel().door_glass != 0.0f && feel().door_view != 0.0f && here == s_next.from)
            return;
        leaveBeyond();
        return;
    }
    if (here != s_room)
        s_room = here, s_wait = 0;
    if (s_next.model && !s_next.turned && !s_next.behind && !s_next.others && hers && s_next.since > 20 && !atDoor() && !doorway::walking() && glassDoor() != nullptr)
        return shuts();                         /* it was locked: it only shook */
    if (s_next.there() || !hers || atDoor() || doorway::walking() || here < 0 || feel().door_glass == 0.0f || feel().door_view == 0.0f || s_wait-- > 0)
        return;
    s_wait = 30;
    FCHRstat *door = glassDoor();
    if (door == nullptr)
        return;
    int             room[2];
    float           shift[3], at[3], way[2];
    int             there = roomBehind(door, here, room);
    const WrdEntry *mine = g_wrdSrv.get(here);
    wayThrough(door, at, way);
    if (there < 0 && mine != nullptr)
        there = nextroom::sameDoor(here, at, g_magSystem.m_scene.m_actors[door->m_actor].getId(), [&](int other, float *by) {
            const WrdEntry *its = g_wrdSrv.get(other);
            if (its == nullptr || !shiftOf(here, other, by))
                return false;
            for (int i = 0; i < 3; i++)
                by[i] += its->m_ofs[i] - mine->m_ofs[i];
            return true;
        });
    const WrdEntry *next = there >= 0 && there != here ? g_wrdSrv.get(there) : nullptr;
    BEDMEMINFO      memory;
    g_utlMemory.getInfo(&memory);
    if (mine == nullptr || next == nullptr || !shiftOf(here, there, shift) || memory.m_max_free < GLASS_SPARE || aheadReads())
        return;
    const auto floor = [&](float deep) {
        float p[4] = { at[0] + way[0] * deep, at[1], at[2] + way[1] * deep, 1.0f };
        return g_gamMan.pickSectaCell(p, 0) != nullptr;
    };
    if (floor(60.0f) && !floor(-60.0f))         /* a yard goes round the house: she may be behind the door's wall and yet on this side */
        way[0] = -way[0], way[1] = -way[1];
    if (!load(mine, next, shift))
        return;
    s_wait = 0;
    s_next.room = there;
    s_next.from = here;
    s_next.shut = true;
    s_next.opening = PANES;
    s_next.seen = false;
    std::copy_n(at, 3, s_next.at);
    std::copy_n(way, 2, s_next.way);
}

/* Is any of the doorway in the picture? */
static bool doorwaySeen()
{
    bool left = true, right = true, over = true, under = true, back = true;
    for (int i = 0; i < 4; i++)
    {
        const float side = (i & 1) != 0 ? s_next.opening.half : -s_next.opening.half;
        const float p[3] = { s_next.at[0] + s_next.way[1] * side, s_next.at[1] - ((i & 2) != 0 ? s_next.opening.high : s_next.opening.low), s_next.at[2] - s_next.way[0] * side };
        float       c[4];
        toClip(p, c);
        left &= c[0] < -c[3], right &= c[0] > c[3], over &= c[1] > c[3], under &= c[1] < -c[3], back &= c[3] <= 0.0f;
    }
    return !(back || left || right || over || under);
}

/* The sky it has brought is drawn. */
bool beyondSky()
{
    return s_next.sky && s_next.seen;
}

const char *skyShows()
{
    const auto &skies = g_magSystem.m_scene.m_tenkyu;
    return std::any_of(skies, skies + SKY, [](const MagSceneTenkyu &of) { return of.m_sky != nullptr; }) ? "own" : beyondSky() ? "behind the door" : "none";
}

/* For the tests: the room that shows through a shut door now, and whether its panes are in the picture. */
std::string glassShows()
{
    return s_next.model && s_next.shut ? std::to_string(s_next.room) + (s_next.seen ? " seen" : " not in the picture") : "none";
}

int beyondLoads()
{
    return s_loads;
}

std::string beyondShows()
{
    return s_next.there() && !s_next.shut ? std::to_string(s_next.room) : "none";
}

const char *beyondName()
{
    return s_why.c_str();
}

void drawBeyond(i3dContext *ctx, I3dLayer *layer, const I3dView *view)
{
    outdoors::draw(ctx, layer, view);
    if (!s_next.there())
        return;
    /* the room before stays as long as the camera looks out of it; a door that leads nowhere is forgotten after a while */
    if (s_next.shut)
    {
        const float before = (view->m_inverse[3][0] - s_next.at[0]) * s_next.way[0] + (view->m_inverse[3][2] - s_next.at[2]) * s_next.way[1];
        const bool  seen = s_next.from == g_gamMan.getWrdNo() && before < -5.0f && doorwaySeen();       /* a yard goes round the house: from behind the door's wall nothing is seen through its glass */
        s_next.since = 0;
        s_next.seen = seen;
        if (!seen)
            return;
    }
    if ((s_next.from != g_gamMan.getWrdNo() && !doorway::walking()) || (++s_next.since > (s_next.turned ? UNSEEN_STEPS : OPEN_STEPS) && !(s_next.behind && doorway::leafStands()) && !s_next.others))
    {
        s_forgets = true;                       /* at the next step: nothing is let go while a picture is being put together */
        return;
    }
    for (int i = 0; i < 3; i++)
        s_eye[i] = view->m_inverse[3][i];
    if (s_next.gate)
        return;
    layer = nextroom::layer(ctx, layer, view);
    s_next.model->m_dirty = 1;
    s_next.model->draw(layer, nullptr, nullptr);
    nextroom::draw(layer);
}

/* ------------------------------------------------------------------ the camera goes through the door with her
 *
 * She arrives in the new room at the same place of the world, half a metre past the door. The camera is still behind her, in the room
 * before. That one is loaded once more and stands behind the doorway until the camera is through; the rooms have changed places. */

static struct
{
    bool     asked = false;                 /* the rooms change right now */
    int      from = -1, to = -1;
    float    at[3] = {}, way[2] = {};
    float    strain = 0.0f;                 /* how far the camera had to be pushed aside to see her through the doorway, cm */
    unsigned door = 0;                      /* the new room's own door, closed: not there until the camera is past it */
} s_cross;

static bool walks()
{
    return feel().door_walk != 0.0f && feel().view != VIEW_ORIGINAL;
}

/* The new room's own door stands between her and the camera: left out of the picture, the game knows nothing of it. */
bool doorBetween(const DogActor *who)
{
    FCHRstat *door = s_next.turned && s_cross.door != 0 ? g_gamMan.getFchr(s_cross.door) : nullptr;
    return door != nullptr && door->m_actor >= 0 && &g_magSystem.m_scene.m_actors[door->m_actor] == who && !doorway::leafStands(who);
}

/* The camera is in the new room now. While the door behind her stands open the room before is seen through it, if she looks back. */
static void through()
{
    s_cross.door = 0;
    if (!s_next.turned || !doorway::leafStands())
    {
        leaveBeyond();
        return;
    }
    s_next.turned = false;
    s_next.behind = true;
    s_next.since = 0;
    for (float &way : s_next.way)
        way = -way;
}

/* She is through, and the camera of 2006 is in the new room at once. at, way: the door and the way she came, counted from here. */
void beyondBehind(int from, const float *at, const float *way)
{
    const int       here = g_gamMan.getWrdNo();
    const WrdEntry *mine = g_wrdSrv.get(here), *old = g_wrdSrv.get(from);
    float           shift[3];
    if (walks() || feel().door_view == 0.0f || mine == nullptr || old == nullptr || !shiftOf(here, from, shift))
        return;
    leaveBeyond();
    outdoors::arrives();
    const bool gate = outdoors::joined(here, from);
    if (!gate && !load(mine, old, shift))
        return;
    s_next.gate = gate;
    s_next.room = from;
    s_next.from = here;
    std::copy_n(at, 3, s_next.at);
    s_next.way[0] = -way[0], s_next.way[1] = -way[1];
    s_next.behind = true;
}

/* The door behind her is shut. */
void beyondShut()
{
    if (s_next.behind || s_next.others)
        shuts();
}

bool beyondOpens(unsigned oid)
{
    const int       here = g_gamMan.getWrdNo();
    FCHRstat       *door = g_gamMan.getFchr(oid);
    const WrdEntry *mine = here >= 0 ? g_wrdSrv.get(here) : nullptr;
    if (feel().door_view == 0.0f || door == nullptr || mine == nullptr || atDoor() || doorway::walking() || s_next.turned)
        return false;
    int             room[2];
    float           shift[3], at[3], way[2];
    const int       there = roomBehind(door, here, room);
    const WrdEntry *next = there >= 0 && there != here ? g_wrdSrv.get(there) : nullptr;
    if (next == nullptr || !shiftOf(here, there, shift))
        return false;
    wayThrough(door, at, way);
    const bool gate = outdoors::joined(here, there);
    if (gate || !s_next.model || s_next.room != there)                  /* else it showed through the glass already */
    {
        leaveBeyond();
        aheadStops();
        if (!gate && !load(mine, next, shift))
            return false;
    }
    s_why = std::string(next->m_name) + " " + std::to_string(there);
    s_next.gate = gate;
    s_next.room = there;
    s_next.from = here;
    s_next.since = 0;
    s_next.behind = s_next.shut = false;
    s_next.others = s_next.seen = true;
    s_next.opening = DOORWAY;
    std::copy_n(at, 3, s_next.at);
    std::copy_n(way, 2, s_next.way);
    return true;
}

/* The rooms change while the next one shows: remember where the door is. */
static void asksToCross()
{
    if (!walks() || !s_next.there() || s_next.turned || s_next.shut || s_next.room != g_gamMan.getWrdNo())
        return;
    s_cross.asked = true;
    s_cross.from = s_next.from;
    s_cross.to = s_next.room;
    std::copy_n(s_next.at, 3, s_cross.at);
    std::copy_n(s_next.way, 2, s_cross.way);
}

bool crossDoor(const float *her, float *over)
{
    if (!s_cross.asked)
        return false;
    const WrdEntry *mine = g_wrdSrv.get(s_cross.to), *old = g_wrdSrv.get(s_cross.from);
    float           shift[3];
    s_cross.asked = false;
    if (g_gamMan.getWrdNo() != s_cross.to || mine == nullptr || old == nullptr || !shiftOf(s_cross.to, s_cross.from, shift))
        return false;
    leaveBeyond();
    float at[3];
    for (int i = 0; i < 3; i++)
    {
        over[i] = old->m_ofs[i] - mine->m_ofs[i] + shift[i];
        at[i] = s_cross.at[i] + over[i];
    }
    const float past = (her[0] - at[0]) * s_cross.way[0] + (her[2] - at[2]) * s_cross.way[1];
    if (past < 0.0f || std::hypot(her[0] - at[0], her[2] - at[2]) > 200.0f || std::fabs(her[1] - at[1]) > 60.0f)
        return false;                       /* the story put her somewhere else */
    outdoors::arrives();
    const bool gate = outdoors::joined(s_cross.to, s_cross.from);
    if (!gate && !load(mine, old, shift))
        return false;
    s_next.gate = gate;
    s_next.room = s_cross.from;
    s_next.from = s_cross.to;
    s_next.turned = true;
    std::copy_n(at, 3, s_next.at);
    std::copy_n(s_cross.way, 2, s_next.way);
    s_cross.strain = 0.0f;
    s_cross.door = 0;
    float best = 80.0f;
    for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
    {
        float place[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (gamOidType(node->m_data->m_oid) != 9)
            continue;
        node->m_data->getPos(place);
        if (const float d = std::hypot(place[0] - at[0], place[1] - at[1], place[2] - at[2]); d < best)     /* the floor below has doors too */
            best = d, s_cross.door = node->m_data->m_oid;
    }
    doorLearned(s_cross.from, s_cross.at);
    if (FCHRstat *mineIs = g_gamMan.getFchr(s_cross.door); s_cross.door != 0 && mineIs != nullptr)
    {
        float place[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        mineIs->getPos(place);
        doorLearned(s_cross.to, place);
    }
    crosslight::begins(s_cross.from, over, s_cross.door);
    if (s_log)
        std::fprintf(stderr, "ror15beyond %d she is through, %.0f past the door; the camera follows\n", gameStep(), past);
    return true;
}

bool crossing()
{
    return s_next.turned;
}

/* She has gone aside: the camera should come through now. */
bool doorwayTight()
{
    return s_next.turned && s_cross.strain > 35.0f;
}

/* Keeps the camera's look at her inside the doorway. False: it is through. */
bool throughDoorway(const float *her, float *eye)
{
    if (!s_next.turned)
        return false;
    const float *way = s_next.way;
    const auto   deep = [&](const float *p) { return (p[0] - s_next.at[0]) * way[0] + (p[2] - s_next.at[2]) * way[1]; };
    const auto   aside = [&](const float *p) { return (p[0] - s_next.at[0]) * way[1] - (p[2] - s_next.at[2]) * way[0]; };
    const float  d = deep(eye), h = deep(her);
    if (d >= -6.0f || h < 5.0f)
    {
        through();
        return false;
    }
    const float part = -d / (h - d), at = aside(eye) + (aside(her) - aside(eye)) * part, over = at - std::clamp(at, -22.0f, 22.0f);
    const float move = std::clamp(over / (1.0f - part), -120.0f, 120.0f);
    s_cross.strain = std::fabs(move);
    s_next.since = 0;
    eye[0] -= move * way[1];
    eye[2] += move * way[0];
    return true;
}

/* The way through the door that opens now, as an angle; false: none, or it leads nowhere she can be followed to. */
bool doorAhead(float *yaw)
{
    if (!walks() || !s_next.there() || s_next.turned || s_next.shut)
        return false;
    *yaw = std::atan2(s_next.way[0], s_next.way[1]);
    return true;
}

/* The walls know of no open door: a line to the camera has to begin before it, also when she steps through already. */
void beforeDoor(float *from)
{
    if (!s_next.there() || s_next.turned || s_next.shut)
        return;
    const float deep = (from[0] - s_next.at[0]) * s_next.way[0] + (from[2] - s_next.at[2]) * s_next.way[1], back = std::max(deep + 35.0f, 0.0f);
    from[0] -= s_next.way[0] * back;
    from[2] -= s_next.way[1] * back;
}

/* What of a model must be cut while the next room shows: 1 this room, behind the doorway; 2 the next room, all but what shows through it. */
int beyondSide(const void *root)
{

    if (!s_next.model || root == nullptr || !s_next.seen)
        return 0;
    if (s_next.sky && root == g_magSystem.m_scene.m_tenkyu[SKY].m_sky)
        return 3;
    if (root == s_next.model->m_i3r_root)
        return s_next.turned ? 1 : 2;
    for (const auto &map : g_magSystem.m_scene.m_tenkyu)
        for (const DogModel &model : map.m_model)
            if (root == model.m_i3r_root)
                return s_next.turned ? 2 : 1;
    return 0;
}

/* Does any of it show through the doorway? deep: how far its corners are behind the wall with the door; eye: the camera, before it. */
static bool seenThrough(const float corner[3][3], const float *deep, float eye)
{
    const float *way = s_next.way;
    /* where the lines from the camera to the corners go through the wall with the door */
    float left = 1e9f, right = -1e9f, top = 1e9f, bottom = -1e9f;
    for (int i = 0; i < 3; i++)
    {
        const float part = eye / (eye - std::max(deep[i], 0.0f));
        const float x = s_eye[0] + (corner[i][0] - s_eye[0]) * part - s_next.at[0], z = s_eye[2] + (corner[i][2] - s_eye[2]) * part - s_next.at[2];
        const float y = s_eye[1] + (corner[i][1] - s_eye[1]) * part - s_next.at[1], aside = x * way[1] - z * way[0];
        left = std::min(left, aside), right = std::max(right, aside);
        top = std::min(top, y), bottom = std::max(bottom, y);
    }
    return right > -s_next.opening.half && left < s_next.opening.half && bottom > -s_next.opening.high && top < -s_next.opening.low;
}

/* The sky of the next room is only for the opening: many rooms have no ceiling, and it stood over their walls. Four planes from the camera along its edges, what lies on their
 * positive side stays. False: the camera is in the opening, all of it stays. */
bool skyPlanes(float planes[4][4])
{
    const float *way = s_next.way;
    const float  half = std::min(s_next.opening.half + 5.0f, 52.0f), low = std::max(s_next.opening.low - 6.0f, 0.0f), high = std::min(s_next.opening.high + 4.0f, ABOVE);
    if ((s_eye[0] - s_next.at[0]) * way[0] + (s_eye[2] - s_next.at[2]) * way[1] > -5.0f)
        return false;
    float to[4][3];                             /* from the camera to the corners, once round */
    for (int i = 0; i < 4; i++)
    {
        const float side = i == 0 || i == 3 ? -half : half;
        to[i][0] = s_next.at[0] + way[1] * side - s_eye[0];
        to[i][1] = s_next.at[1] - (i < 2 ? low : high) - s_eye[1];
        to[i][2] = s_next.at[2] - way[0] * side - s_eye[2];
    }
    for (int i = 0; i < 4; i++)
    {
        const float *a = to[i], *b = to[(i + 1) % 4], *c = to[(i + 2) % 4];
        float        n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
        const float  sign = n[0] * c[0] + n[1] * c[1] + n[2] * c[2] < 0.0f ? -1.0f : 1.0f;
        for (int k = 0; k < 3; k++)
            planes[i][k] = n[k] * sign;
        planes[i][3] = -(planes[i][0] * s_eye[0] + planes[i][1] * s_eye[1] + planes[i][2] * s_eye[2]);
    }
    return true;
}

/* Is this triangle to be left out? Its corners as they stand in the room. keep: how far each corner is on the side that stays; one below 0 is clipped off.
 *
 * A room with windows has a ground outside of its own, in large pieces that begin under its wall (1:180, the yard is 1:189). There the other room's ground lies at the same height, and the two
 * flickered through each other. So such a piece ends at the wall with the door. A frame or a doorstep reaches only a little way into the other room, and stays whole. */
bool beyondCut(int side, const float corner[3][3], float *keep)
{
    const float *way = s_next.way;
    float        deep[3], low = 1e9f, far_ = -1e9f;
    for (int i = 0; i < 3; i++)
    {
        deep[i] = (corner[i][0] - s_next.at[0]) * way[0] + (corner[i][2] - s_next.at[2]) * way[1];
        low = std::min(low, deep[i]);
        far_ = std::max(far_, deep[i]);
        keep[i] = 1.0f;
    }
    /* A roof over the door outside, or the like: a strip of it stood in the wall of this room. */
    const bool  over = std::max({ corner[0][1], corner[1][1], corner[2][1] }) < s_next.at[1] - ABOVE;
    const bool  reaches = side == 2 ? low < (over || s_next.shut ? -3.0f : -REACHES) && far_ >= 3.0f : far_ > REACHES && low < -3.0f;
    const auto  ends = [&] {
        for (int i = 0; reaches && i < 3; i++)
            keep[i] = side == 2 ? deep[i] - 3.0f : 3.0f - deep[i];
    };
    const float eye = (s_eye[0] - s_next.at[0]) * way[0] + (s_eye[2] - s_next.at[2]) * way[1];
    if (eye > -5.0f)                            /* the camera is in the doorway or past it */
    {
        ends();
        return side == 1 ? low >= -3.0f && far_ > 20.0f : far_ < 3.0f;      /* and never the other room's dark box: looking away from it that box is before the camera */
    }
    if (side == 2 && far_ < 3.0f)               /* the next room's own dark box, on this side */
        return true;
    if (side == 1 && ((low < -3.0f && !reaches) || far_ < 20.0f))
        return false;
    const bool through = seenThrough(corner, deep, eye);
    if (through)
        ends();
    return side == 1 ? through && !reaches : !through;      /* of one that reaches through this room keeps its own part */
}

/* Does anything of this box of her own room lie behind the wall with the door, so that beyondCut may leave it out? */
bool beyondReaches(const float *from, const float *to)
{
    const float *way = s_next.way;
    return (way[0] > 0.0f ? to[0] - s_next.at[0] : from[0] - s_next.at[0]) * way[0] + (way[1] > 0.0f ? to[2] - s_next.at[2] : from[2] - s_next.at[2]) * way[1] >= 20.0f;
}

/* A triangle that is drawn after all. */
void beyondDrawn(int side, const float corner[3][3])
{
    float deep[3], low = 1e9f, far_ = -1e9f;
    for (int i = 0; i < 3; i++)
    {
        deep[i] = (corner[i][0] - s_next.at[0]) * s_next.way[0] + (corner[i][2] - s_next.at[2]) * s_next.way[1];
        low = std::min(low, deep[i]), far_ = std::max(far_, deep[i]);
    }
    const float eye = (s_eye[0] - s_next.at[0]) * s_next.way[0] + (s_eye[2] - s_next.at[2]) * s_next.way[1];
    if (low < 4.0f && far_ > 2.0f && (eye > -5.0f || seenThrough(corner, deep, eye)))           /* beside the doorway it is what the windows show */
        s_over = std::max(s_over, side == 2 ? -low : far_);
}

float beyondOver()
{
    return s_over;
}

void beyondMark()
{
    s_over = 0.0f;
}

/* ------------------------------------------------------------------ the picture that melts away */

/* The picture of this step, in case it is the last one of the room. */
void meltKeeps()
{
    if (s_melt == MELT_NOT && !unseen())    /* nothing is drawn in that one: to keep it cost a whole picture in every step, a fifth of a test's time */
        RosePan_RendererCaptureWhole(KEPT, true);
}

void meltHold(bool kept)
{
    if (s_melt == MELT_HOLD)
        return;
    s_melt = MELT_HOLD;
    s_meltSince = SDL_GetTicksNS();
    s_meltRoom = g_gamMan.getWrdNo();
    if (s_log)
        std::fprintf(stderr, "ror15beyond %d the picture is held, %s\n", gameStep(), kept ? "the one before" : "this one");
    if (!kept)
        RosePan_RendererCaptureWhole(KEPT, false);
}

void meltDrop()
{
    if (s_log && s_melt == MELT_HOLD)
        std::fprintf(stderr, "ror15beyond %d the picture stood for %.0f ms, from room %d to %d, and goes on\n", gameStep(), seconds(s_meltSince) * 1000.0, s_meltRoom, g_gamMan.getWrdNo());
    if (s_melt == MELT_HOLD)
        s_melt = MELT_LAST;         /* what is drawn in this step is on the screen in the next one */
}

void meltAway()
{
    if (s_melt != MELT_HOLD)
        return;
    if (s_log)
        std::fprintf(stderr, "ror15beyond %d the picture stood for %.0f ms, from room %d to %d\n", gameStep(), seconds(s_meltSince) * 1000.0,
                     s_meltRoom, g_gamMan.getWrdNo());
    s_melt = MELT_AWAY;
    s_meltSince = SDL_GetTicksNS();
}

/* A jump to somewhere else: the picture from before has nothing to do with it. It goes by the clock, and a test plays ten doors while one melts. */
void meltForget()
{
    s_melt = MELT_NOT;
}

bool meltHeld()
{
    return s_melt == MELT_HOLD;
}

bool melting()
{
    return s_melt != MELT_NOT;
}

/* The old picture stands while the script counts and the room changes: six steps, a fifth of a second for nothing. A script that
 * hangs there is left to the clock again. */
bool doorHurries()
{
    return s_melt == MELT_HOLD && seconds(s_meltSince) < HURRY_MOST;
}

/* The name of the room: the game writes it on the black picture and takes it away with the room before. Without the black it
 * comes when the new room does. */
static int s_nameRoom = -1, s_nameStep;

bool doorName(int room)
{
    if (feel().door_melt == 0.0f || !(atDoor() || s_melt == MELT_HOLD))
        return false;
    s_nameRoom = doorNoNews() ? -1 : room;
    s_nameStep = 0;
    return true;
}

/* What it was the name of is left behind: another chapter begins, a save is loaded, a jump. The one of the room she had just walked into stood over the first question of the
 * new chapter ("Hallway" on "Would you like to save?"). As TskSysFunc::term does it with the game's own. */
void doorNameEnds()
{
    s_nameRoom = -1;
    S2dMes &caption = g_magSystem.m_scene.m_mes;
    caption.m_map_name_on = 0;
    caption.m_fade_time = 0;
}

void doorStep()
{
    constexpr int COMES = 30, STAYS = 27, GOES = 15, LATEST = 120;         /* as TskSysFunc has it: it goes 27 steps after it began to come */
    leafOpens(nullptr);                 /* nobody moved for it: a scene opens it */
    doorway::step();
    glassStep();
    if (s_nameRoom < 0)
        return;
    S2dMes &caption = g_magSystem.m_scene.m_mes;
    if (s_nameStep <= 0)                /* counts down while she isn't there yet */
    {
        if (g_gamMan.getWrdNo() != s_nameRoom || s_melt == MELT_HOLD)
        {
            if (--s_nameStep < -LATEST)
                s_nameRoom = -1;
            return;
        }
        caption.setMapNumber(s_nameRoom);
        caption.setMapNameFadeIn(COMES);
        s_nameStep = 1;
    }
    else if (++s_nameStep > STAYS)
    {
        caption.setMapNameFadeOut(GOES);
        s_nameRoom = -1;
    }
}

/* For tests: the name that stands in the picture now, or "none". */
std::string placeShown()
{
    const S2dMes &caption = g_magSystem.m_scene.m_mes;
    return s_nameRoom >= 0 && s_nameStep > 0 ? caption.m_map_name : "none";
}

/* Over the finished scene, before the picture is shown. */
void drawMelt()
{
    if (s_melt == MELT_NOT)
        return;
    if (g_taskMan.getTask(g_gamMan.m_movieTaskId) != 0)
        s_melt = MELT_NOT;
    else if (s_melt == MELT_HOLD && seconds(s_meltSince) > HOLD_MOST)
        s_melt = MELT_NOT;
    double left = 1.0;
    if (s_melt == MELT_AWAY)
    {
        const double t = seconds(s_meltSince) / (s_next.turned ? MELT_SHORT : MELT_TIME);
        if (t >= 1.0)
            s_melt = MELT_NOT;
        left = 1.0 - t * t * (3.0 - 2.0 * t);
    }
    if (s_melt == MELT_AWAY)
        doorway::melted();
    /* what a step draws is on the screen in the next one: the first pictures after the change are still empty */
    if (s_melt == MELT_LAST && (RosePan_RendererDrawsSoFar() > EMPTY || seconds(s_meltSince) > 0.4))
        s_melt = MELT_NOT;
    if (s_log && s_melt != MELT_NOT && s_melt != MELT_AWAY)
        std::fprintf(stderr, "ror15beyond %d shows the held picture instead of %d pieces\n", gameStep(), RosePan_RendererDrawsSoFar());
    if (s_melt != MELT_NOT)
        RosePan_RendererDrawCapturedScreen(KEPT, 0x80, 0x80, 0x80, (unsigned char)std::lround(left * 128.0));
}

} // namespace ror15
