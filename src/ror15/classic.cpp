/* The classic cameras, as in 2006, only calmer and fair. Only the picture: the game itself goes on with its own camera, and gets it back.
 *
 * Calmer (classic_soft): they turn and glide after her without a jolt, and when the next one stands close by, the picture moves over there
 * instead of cutting. A camera that has just come stays at least a second, and the one before it doesn't come back within two and a half,
 * as long as she can still be seen. In 2006 she had to stand on the line between two of them, and the picture jumped to and fro.
 *
 * Fair (classic_fair): somebody beside her who is out of the picture, or she herself: the camera turns a little, sees a little wider, and
 * in the end goes back a little, until both are in it. It never leaves its place for another: the picture stays the one of 2006. */
#include "ror15/camera.h"
#include "ror15/feel.h"
#include "ror15/lockon.h"
#include "ror15/moves.h"
#include "ror15/ror15.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "game/gamman.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "utl/utlmath.h"

namespace ror15
{
namespace
{
constexpr float PI = 3.14159265f;
constexpr float NEAR_BY = 340.0f, NEAR_TURN = 0.62f;     /* cm and radians: closer than this, two cameras are one that moves */
constexpr float SOFT = 0.34f;
constexpr int   STAYS = 30, NOT_BACK = 75;              /* steps a camera stays; and until the one before it may come back */
constexpr float BESIDE = 260.0f, LEAVES = 340.0f;       /* cm: from here on somebody is beside her, and until there he stays it */
constexpr float MOST_TURN = 0.55f, MOST_TILT = 0.35f, MOST_WIDE = 1.35f, MOST_BACK = 220.0f;

float wrap(float a)
{
    return std::remainder(a, 2.0f * PI);
}

struct Pose
{
    float at[3], turn[2], lens;
};

struct Which                            /* camera: the game counts them by the piece of the room they belong to */
{
    int  map = -1, path = -1, room = -1;
    bool operator==(const Which &o) const { return map == o.map && path == o.path && room == o.room; }
    bool operator!=(const Which &o) const { return !(*this == o); }
};

int   s_cuts, s_asked, s_heldAt = -10;
float s_heldYaw;
bool  s_leans, s_heHides;             /* the second: one beside her was outside of the last picture */
int   s_hidden;                       /* and in how many steps */

Pose now(const DogCamera &cam)
{
    return { { cam.m_trans[0], cam.m_trans[1], cam.m_trans[2] }, { cam.m_rotate[0], cam.m_rotate[1] }, cam.m_angle };
}

void put(DogCamera &cam, const Pose &p)
{
    std::copy_n(p.at, 3, cam.m_trans);
    std::copy_n(p.turn, 2, cam.m_rotate);
    cam.m_angle = p.lens;
    cam.m_dirty = 1;
    cam.transform();
}

/* Half of what it sees, as angles: to the side and up. The middle of a wide picture, so nothing hangs at its edge. */
void sees(DogCamera &cam, float lens, float *side, float *up)
{
    const float was = cam.m_angle;
    cam.m_angle = lens;
    const float t = std::tan(std::min(cam.getLensFov(), 3.0f) * 0.5f);
    cam.m_angle = was;
    *side = std::atan(0.56f * t);
    *up = std::atan(0.36f * t);
}

/* How far a point is from the middle of the picture, as angles. */
void off(const Pose &p, const float *point, float *side, float *up)
{
    float d[4] = { point[0] - p.at[0], point[1] - p.at[1], point[2] - p.at[2], 1.0f }, rot[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    utlVecToRot(d, rot);
    *side = wrap(rot[1] - p.turn[1]);
    *up = wrap(rot[0] - p.turn[0]);
}

bool shows(DogCamera &cam, const Pose &p, const float *point)
{
    float side, up, wide, high;
    off(p, point, &side, &up);
    sees(cam, p.lens, &wide, &high);
    return std::fabs(side) < wide && std::fabs(up) < high;
}

/* Where another camera of the room would stand now, with her where she is. */
bool poseOf(MagScene *scene, const Which &which, Pose *out)
{
    if (which.map < 0 || which.map >= MagScene::MAX_MAP_MODEL || which.path < 0 || which.path >= scene->m_tenkyu[which.map].m_c_num || which.room != g_gamMan.m_wrdNo)
        return false;
    MagSceneCRec *rec = scene->m_tenkyu[which.map].m_path_data[which.path];
    if (rec == nullptr)
        return false;
    if (rec->m_pos_num == 1 && rec->m_alt == 1 && rec->m_alt_side != 0)         /* its second view stands right behind it */
        rec = (MagSceneCRec *)((unsigned char *)rec + 0x40);
    DogCamera  &cam = scene->m_camera_entity;
    const Pose  was = now(cam);
    const float roll = cam.m_rotate[2], *she = scene->m_pc.m_actor->m_trans;
    const float target[4] = { she[0], she[1] - 120.0f, she[2], 1.0f };
    if ((scene->m_camera_mode & 0xf) == 4 && rec->m_pos_num > 1)
        scene->scoreCameraPath(rec, target, 0);                                 /* it slides along with her */
    scene->setCameraOnPath(rec->m_seg_t, rec->points(), rec->m_seg, rec->m_pos_num);
    if (rec->m_look_tag != 0 && (scene->m_camera_mode & 0xf) != 3)
    {
        float x, y;
        scene->getCameraLookLimit(rec->m_look_tag - 'a', &x, &y);
        scene->clampCameraLook(x, y, target, rec->m_look_rot);
    }
    else
        cam.lookAt(target, 0);
    *out = now(cam);
    out->lens = rec->m_fov * PI / 180.0f;
    cam.m_rotate[2] = roll;
    put(cam, was);
    return true;
}

bool herThere(MagScene *scene, const Pose &p)
{
    const float *she = scene->m_pc.m_actor->m_trans, chest[3] = { she[0], she[1] - 100.0f, she[2] };
    const float  eye[4] = { p.at[0], p.at[1] + 90.0f, p.at[2], 1.0f }, there[4] = { chest[0], chest[1] + 90.0f, chest[2], 1.0f };
    return shows(scene->m_camera_entity, p, chest) && std::hypot(she[0] - p.at[0], she[2] - p.at[2]) < 1500.0f && !wallBetween(eye, there);
}

/* Who has to be in the picture beside her: the one she is locked on, else the nearest one close by. */
bool beside(MagScene *scene, float *at)
{
    static unsigned s_oid;
    static int      s_last = -10;
    float           best = 0.0f;
    unsigned        who = 0;
    const float    *she = scene->m_pc.m_actor->m_trans;
    if (g_magSystem.m_frame - s_last > 5)
        s_oid = 0;
    s_last = g_magSystem.m_frame;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || g_gamMan.getActorNo(emy->GetOid()) < 0 || !g_emyManager.testEmyHittable(emy->GetOid()))
            continue;
        const unsigned oid = emy->GetOid();
        float          p[4] = {};
        u_short        life = 0;
        g_gamMan.getObjParam(oid, 0x1b, &life);
        emy->getBasePos(p);
        const float far = std::hypot(p[0] - she[0], p[2] - she[2]), most = oid == lockon::who() ? 450.0f : oid == s_oid ? LEAVES : BESIDE;
        if (life == 0 || far > most || std::fabs(p[1] - she[1]) > 120.0f || wallBetween(she, p))
            continue;
        const float worth = far - (oid == lockon::who() ? 1000.0f : oid == s_oid ? 60.0f : 0.0f);
        if (who != 0 && worth >= best)
            continue;
        best = worth;
        who = oid;
        std::copy_n(p, 3, at);
    }
    s_oid = who;
    at[1] -= 70.0f;
    return who != 0;
}

/* How far it has to turn so that everything from `low` to `high` is within `half` of its middle. Nothing to do: 0. */
float turnFor(float low, float high, float half)
{
    if (high - low > 2.0f * half)
        return (low + high) * 0.5f;
    return low < -half ? low + half : high > half ? high - half : 0.0f;
}

/* What is added to a camera so it shows them. */
struct Lean
{
    float side = 0.0f, up = 0.0f, wide = 1.0f, back = 0.0f;
};

Lean leanFor(MagScene *scene, const Pose &p)
{
    Lean         out;
    const float *she = scene->m_pc.m_actor->m_trans;
    const float  head[3] = { she[0], she[1] - 150.0f, she[2] }, feet[3] = { she[0], she[1] - 25.0f, she[2] };
    float        he[3];
    const bool   both = beside(scene, he);
    float        side[3], up[3];
    Pose         q = p;
    for (int go = 0; go < 4; go++)                  /* back in thirds, when turning and seeing wider isn't enough */
    {
        out.back = MOST_BACK * (float)go / 3.0f;
        q.at[0] = p.at[0] - std::sin(p.turn[1]) * out.back;
        q.at[2] = p.at[2] - std::cos(p.turn[1]) * out.back;
        const float from[4] = { p.at[0], p.at[1] + 90.0f, p.at[2], 1.0f }, to[4] = { q.at[0], q.at[1] + 90.0f, q.at[2], 1.0f };
        if (go > 0 && wallBetween(from, to))
        {
            out.back = MOST_BACK * (float)(go - 1) / 3.0f;
            break;
        }
        off(q, head, &side[0], &up[0]);
        off(q, feet, &side[1], &up[1]);
        if (both)
            off(q, he, &side[2], &up[2]);
        const int   n = both ? 3 : 2;
        const float left = *std::min_element(side, side + n), right = *std::max_element(side, side + n), low = *std::min_element(up, up + n), high = *std::max_element(up, up + n);
        float       half, tall;
        sees(scene->m_camera_entity, p.lens, &half, &tall);
        half *= 0.86f;
        tall *= 0.95f;
        const float need = std::max({ (right - left) * 0.5f / half, both ? (high - low) * 0.5f / tall : 1.0f, 1.0f });
        out.wide = std::min(need, MOST_WIDE);
        out.side = turnFor(left, right, half * out.wide);
        out.up = both || up[0] * up[1] > 0.0f ? turnFor(low, high, tall * out.wide) : 0.0f;            /* cut off at the knees alone is how 2006 framed her */
        if (need <= MOST_WIDE && std::fabs(out.side) <= MOST_TURN)
            break;
    }
    /* never so far that she herself is lost */
    float half, tall, mine, myUp;
    sees(scene->m_camera_entity, p.lens * out.wide, &half, &tall);
    off(q, head, &mine, &myUp);
    const float most = shows(scene->m_camera_entity, p, head) ? MOST_TURN : 1.4f;       /* out of the picture altogether: whatever it takes */
    out.side = std::clamp(std::clamp(out.side, -most, most), mine - half * 0.85f, mine + half * 0.85f);
    out.up = std::clamp(out.up, -MOST_TILT, MOST_TILT);
    return out;
}
} // namespace

namespace camera
{
int cuts()
{
    return s_cuts;
}

int asked()
{
    return s_asked;
}

int hidden()
{
    return s_hidden;
}

void mark()
{
    s_cuts = s_asked = s_hidden = 0;
}

bool held(float *yaw)
{
    if (g_magSystem.m_frame - s_heldAt > 1)
        return false;
    *yaw = s_heldYaw;
    return true;
}

bool leans()
{
    return s_leans;
}
} // namespace camera

namespace moves
{
/* Moves the camera of this picture. False: it stays as the game has it. */
bool classic(MagScene *scene)
{
    static Pose  s_at, s_was;                       /* where the picture is; where the camera it follows was */
    static float s_soft = SOFT;
    static Which s_follows, s_before, s_games;      /* the one the picture shows, the one before it, and the one the game is at */
    static int   s_frame = -10, s_cutAt = -1000;
    static Lean  s_lean;
    DogCamera   &cam = scene->m_camera_entity;
    const int    mode = scene->m_camera_mode & 0xf;
    const bool   free = (mode == 1 || (mode >= 3 && mode <= 5)) && cam.getParent() == nullptr && scene->m_pc.m_actor != nullptr && controlFrame() + 3 >= g_magSystem.m_frame;
    const bool   soft = feel().classic_soft != 0.0f, fair = feel().classic_fair != 0.0f;
    s_leans = false;
    if (!free)
    {
        s_frame = -10;
        return false;
    }
    if (s_frame == g_magSystem.m_frame)             /* the same step once more: nothing goes on */
    {
        if (soft || fair)
            put(cam, s_at);
        return soft || fair;
    }
    const bool  goes_on = s_frame >= g_magSystem.m_frame - 2 && s_games.room == g_gamMan.m_wrdNo;
    const Which game = mode == 1 ? Which{ -1, -1, g_gamMan.m_wrdNo } : Which{ scene->m_cam_map_no, scene->m_cam_path_no, g_gamMan.m_wrdNo };
    Pose        to = now(cam);
    s_frame = g_magSystem.m_frame;
    if (!goes_on)
    {
        s_follows = game;
        s_before = {};
        s_cutAt = -1000;
    }
    else if (game != s_games)
        s_asked++;
    s_games = game;
    if (goes_on && soft && game != s_follows)       /* the game is at the next one: is it time? */
    {
        const int  since = s_frame - s_cutAt;
        Pose       old;
        const bool stays = since < (game == s_before ? NOT_BACK : STAYS) && poseOf(scene, s_follows, &old) && herThere(scene, old);
        if (stays)
        {
            to = old;
            s_heldAt = s_frame;
            s_heldYaw = to.turn[1];
        }
        else
        {
            s_before = s_follows;
            s_follows = game;
        }
    }
    else if (!soft)
        s_follows = game;
    const float jump = std::hypot(to.at[0] - s_was.at[0], to.at[1] - s_was.at[1], to.at[2] - s_was.at[2]);
    const float turn = std::max(std::fabs(wrap(to.turn[0] - s_was.turn[0])), std::fabs(wrap(to.turn[1] - s_was.turn[1])));
    bool        hard = !goes_on;
    if (goes_on && (jump > 60.0f || turn > 0.25f))                              /* another camera, or the other view of this one */
    {
        const float far = std::hypot(to.at[0] - s_at.at[0], to.at[1] - s_at.at[1], to.at[2] - s_at.at[2]), around = std::fabs(wrap(to.turn[1] - s_at.turn[1]));
        const float from[4] = { s_at.at[0], s_at.at[1] + 90.0f, s_at.at[2], 1.0f }, there[4] = { to.at[0], to.at[1] + 90.0f, to.at[2], 1.0f };
        hard = !soft || far > NEAR_BY || around > NEAR_TURN || wallBetween(from, there);
        if (!hard)
        {
            s_soft = 0.03f;
            std::fprintf(stderr, "ror15: the camera glides %.0f cm to the next one\n", far);
        }
        else
        {
            s_cuts++;
            s_cutAt = s_frame;
            std::fprintf(stderr, "ror15cut %d to %d/%d\n", s_frame, game.map, game.path);
        }
    }
    s_was = to;
    const Lean want = fair ? leanFor(scene, to) : Lean{};
    if (hard)
    {
        s_lean = want;
        s_at = to;
        s_soft = SOFT;
    }
    else
    {
        s_soft += (SOFT - s_soft) * 0.09f;          /* a glide begins slowly, and is over after about a second */
        const float slow = s_heHides ? 0.24f : 0.11f;       /* somebody beside her isn't in it at all: quicker */
        s_lean.side += (want.side - s_lean.side) * slow;
        s_lean.up += (want.up - s_lean.up) * slow;
        s_lean.wide += (want.wide - s_lean.wide) * slow;
        s_lean.back += (want.back - s_lean.back) * slow;
    }
    if (!soft && !fair)
        return false;
    /* the camera with its lean is what the picture goes to */
    Pose aim = to;
    aim.at[0] -= std::sin(to.turn[1]) * s_lean.back;
    aim.at[2] -= std::cos(to.turn[1]) * s_lean.back;
    aim.turn[0] = wrap(to.turn[0] + s_lean.up);
    aim.turn[1] = wrap(to.turn[1] + s_lean.side);
    aim.lens = to.lens * s_lean.wide;
    s_leans = std::fabs(s_lean.side) > 0.03f || std::fabs(s_lean.up) > 0.03f || s_lean.wide > 1.03f || s_lean.back > 8.0f;
    const float part = hard || !soft ? 1.0f : s_soft;
    for (int i = 0; i < 3; i++)
        s_at.at[i] += (aim.at[i] - s_at.at[i]) * part;
    for (int i = 0; i < 2; i++)
        s_at.turn[i] = wrap(s_at.turn[i] + wrap(aim.turn[i] - s_at.turn[i]) * part);
    s_at.lens += (aim.lens - s_at.lens) * part;
    static const bool s_log = std::getenv("ROR15_LOG") != nullptr;
    float      he[3];
    const bool both = beside(scene, he);
    s_heHides = both && !shows(cam, s_at, he);
    s_hidden += s_heHides;
    if (s_log)                                      /* tools read it: is she in the picture, and who is beside her? */
    {
        const float *she = scene->m_pc.m_actor->m_trans, head[3] = { she[0], she[1] - 140.0f, she[2] };
        std::fprintf(stderr, "ror15pic %d %d/%d %.0f %.0f %.0f %.3f %.3f %.2f her %.0f %.0f %s%s%s\n", s_frame, s_follows.map, s_follows.path, s_at.at[0], s_at.at[1], s_at.at[2],
                     s_at.turn[0], s_at.turn[1], s_at.lens, she[0], she[2], shows(cam, s_at, head) ? "in" : "OUT", !both ? "" : s_heHides ? " he-OUT" : " he-in",
                     hard ? " cut" : s_leans ? " leans" : "");
    }
    if (hard && !s_leans)
        return false;
    put(cam, s_at);
    return true;
}

/* Two cuts right after each other: for a second the camera that has just come is worth more. */
float classicKeeps(const MagScene *scene)
{
    static int s_path = -1, s_map = -1, s_since;
    if (feel().classic_soft == 0.0f)
        return 0.0f;
    if (s_path != scene->m_cam_path_no || s_map != scene->m_cam_map_no)
    {
        s_path = scene->m_cam_path_no;
        s_map = scene->m_cam_map_no;
        s_since = g_magSystem.m_frame;
    }
    return g_magSystem.m_frame - s_since < STAYS ? 500000.0f : 0.0f;
}
} // namespace moves
} // namespace ror15
