/* A child's body (child.h). Its moves on the disc carry it: every step it goes as far as the move of its feet goes, so they don't slide; only which way it
 * goes is ours. The game does the same with the people of its scenes (TskMtnMove2). */
#include "ror15/child.h"

#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace ror15::child
{
namespace
{
constexpr float PI = 3.14159265f, FRAME = 1.0f / 60.0f;
constexpr float CORNER = 0.20f, CORNER_RUN = 0.24f;         /* radians a step that it turns on its way at most */
constexpr float THERE = 14.0f, PASSES = 34.0f;              /* cm: so near it has arrived; and so near to a corner it goes for the next one */

float wrapped(float a) { return std::remainder(a, 2.0f * PI); }
MagScene &scene() { return g_magSystem.m_scene; }

constexpr unsigned BLOB = 0x20, SHADOWS = 0x60;             /* how a figure throws a shadow: a round one on the floor, as everybody but her has it */
constexpr float SIDEWAYS = 1.25f, UPWARDS = 0.65f, NECK = 0.14f;        /* radians, how far a neck turns; and what part of the way in a step */

/* Its neck. Two bones share the way. */
struct Gaze
{
    float yaw = 0.0f, pitch = 0.0f, heading = 0.0f;
};
std::map<const DogActor *, Gaze> s_gazes;
constexpr struct { const char *bone; float part; } BONES[] = { { "Bip01 Neck", 0.4f }, { "Bip01 Head", 0.6f } };
constexpr int RECORD = 0x30, TURN = 0x10;                   /* one bone's pose, and its turn in there */
struct Q
{
    float x, y, z, w;
};
Q times(Q a, Q b)
{
    return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
             a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}
} // namespace

DogActor *Body::actor() const
{
    if (m_no < 0)
        return nullptr;
    DogActor &a = scene().m_actors[m_no];
    return a.isAlive() && a.getId() == m_id ? &a : nullptr;           /* a new chapter throws all figures away */
}

bool Body::there() const { return actor() != nullptr; }

bool Body::comes(const std::string &name, const float *at, float facing)
{
    goes();
    const int entry = scene().m_chara_loader.m_index.find(name.c_str());
    if (entry < 0)
        return false;
    m_id = scene().m_chara_loader.getId(entry);
    m_no = g_magSystem.loadModel(m_id, -1);
    if (m_no < 0)
        return false;
    m_name = name;
    m_at[3] = 1.0f;
    g_magSystem.setActorLightID(m_no, 1);                               /* lit as people are, not as furniture */
    scene().m_actors[m_no].setHide(0);
    unsigned &flags = scene().m_actor_flags[m_no];
    flags = (flags & ~SHADOWS) | BLOB;
    m_looks = false;
    stand(at, facing);
    m_foot = -1, m_steps = 0, m_slip = 0.0f, m_lowest = 100.0f;
    return true;
}

void Body::stand(const float *at, float facing)
{
    DogActor *a = actor();
    if (a == nullptr)
        return;
    std::copy_n(at, 3, m_at);
    std::copy_n(m_at, 4, a->m_trans);
    m_heading = wrapped(facing);
    m_does = TURNS;
    stands();
    const float none[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    a->addTransRotY(none, 0.0f, m_heading);
}

void Body::goes()
{
    if (m_no >= 0)
        s_gazes.erase(&scene().m_actors[m_no]);
    if (there())
        scene().releaseActor((u_int)m_no);
    m_no = -1;
    m_way.clear();
    m_does = STANDS;
}

void Body::hides(bool on)
{
    if (DogActor *a = actor(); a != nullptr)
        a->setHide(on ? 1 : 0);
}

/* loops: standing, walking and running go on and on; the others are over after once. */
void Body::moves(Does what, const char *name, float speed)
{
    DogActor *a = actor();
    m_since = 0;
    m_held = -1;
    m_does = what;
    if (a == nullptr)
        return;
    const int no = a->getMotionNoByName((m_name + "_" + name).c_str());
    if (no >= 0)
        a->changeMotion(speed * FRAME, no, what <= RUNS || what == PEEKS ? 1 : 0, -1, -1);
}

void Body::stands()
{
    if (m_does == STANDS)
        return;
    m_way.clear();
    moves(STANDS, "wait", 1.0f);
}

void Body::way(std::vector<std::array<float, 3>> points, bool run)
{
    if (points.empty())
        return stands();
    m_way = std::move(points);
    m_next = 0;
    if (const Does what = run ? RUNS : WALKS; what != m_does)
        moves(what, run ? "run__x" : "walk__x", run ? m_run : m_walk);
}

void Body::turns(float heading)
{
    m_way.clear();
    m_to = wrapped(heading);
    const float by = wrapped(m_to - m_heading);
    if (std::fabs(by) < 0.12f)
        return stands();
    const char *name = by > 0.0f ? "turn_l__y" : "turn_r__y";
    if (DogActor *a = actor(); a != nullptr)
        if (const int n = a->findMotionByName((m_name + "_" + name).c_str()); n >= 0 && a->m_motion_data[n].m_root != nullptr)
        {
            const DogMotionTrack *track = a->m_motion_data[n].m_root;
            if (a->getTrackKeyRotY(track, a->getTrackNumFrame(track) - 1) * by < 0.0f)     /* left and right are as somebody before it sees them, in some */
                name = by > 0.0f ? "turn_r__y" : "turn_l__y";
        }
    moves(TURNS, name, m_quick);
}

void Body::plays(Does what)
{
    m_way.clear();
    moves(what, what == LOOKS ? "look" : what == PEEKS ? "halfdoorwait" : what == CLOSES ? "halfdoorclose" : "shock", 1.0f);
}

void Body::looksAt(const float *place)
{
    m_looks = place != nullptr;
    if (m_looks)
        std::copy_n(place, 3, m_look);
}

float Body::faces()
{
    DogActor *who = actor();
    const int node = who != nullptr && who->getNodeMatrixPtr(0) != nullptr ? who->getNodeIndexByName("Bip01 Head") : -1;
    if (node < 0)
        return m_heading;
    sceVu0FMATRIX m;
    who->getNodeWorldMatrix(m, node);
    return std::atan2(m[1][0], m[1][2]);
}

void Body::gazes()
{
    Gaze &g = s_gazes[actor()];
    float yaw = 0.0f, pitch = 0.0f, eyes[4] = {};
    if (m_looks && head(eyes))
    {
        const float dx = m_look[0] - eyes[0], dz = m_look[2] - eyes[2];
        yaw = wrapped(std::atan2(dx, dz) - m_heading);
        pitch = std::clamp(std::atan2(eyes[1] - m_look[1], std::hypot(dx, dz)), -UPWARDS, UPWARDS);
        if (std::fabs(yaw) > 2.2f)                                      /* behind it: it doesn't twist its neck */
            yaw = pitch = 0.0f;
        yaw = std::clamp(yaw, -SIDEWAYS, SIDEWAYS);
    }
    if (m_does == PEEKS && m_looks)                                     /* the move looks about by itself, to one side and the other. When its look falls on her, it stays there */
    {
        const float way = std::atan2(m_look[0] - eyes[0], m_look[2] - eyes[2]);
        yaw = 0.0f;
        if (m_held < 0 && m_since > 20 && std::fabs(g.yaw) < 0.03f && std::fabs(wrapped(way - faces())) < 0.16f)
            m_held = 0;
        if (m_held >= 0)
        {
            m_held++;
            actor()->setMotionSpeed(FRAME * std::max(1.0f - (float)m_held / 6.0f, 0.0f));
            if (m_held == HELD)
                m_posed = faces();
            if (m_held >= HELD)
                yaw = wrapped(way - m_posed);
            if (std::fabs(yaw) > 0.7f)                                  /* she is somewhere else now: it searches again */
            {
                m_held = -1, yaw = 0.0f;
                actor()->setMotionSpeed(FRAME);
            }
        }
    }
    g.yaw += (yaw - g.yaw) * NECK;
    g.pitch += (pitch - g.pitch) * NECK;
    g.heading = m_heading;
}

float Body::left() const
{
    float far = 0.0f, x = m_at[0], z = m_at[2];
    for (std::size_t i = m_next; i < m_way.size(); i++)
    {
        far += std::hypot(m_way[i][0] - x, m_way[i][2] - z);
        x = m_way[i][0], z = m_way[i][2];
    }
    return far;
}

bool Body::head(float *out) const
{
    if (!there())
        return false;
    emyGetNodePos(m_no, "Bip01 Head", out);
    return true;
}

void Body::turn(float to, float most)
{
    m_heading = wrapped(m_heading + std::clamp(wrapped(to - m_heading), -most, most));
}

/* How far does the foot that carries it slide? The lower one of the two, as long as it is the same one and on the floor: running, both are in the air for a while. */
void Body::feet()
{
    float now[2][4] = {};
    emyGetNodePos(m_no, "Bip01 L Foot", now[0]);
    emyGetNodePos(m_no, "Bip01 R Foot", now[1]);
    const int low = now[0][1] > now[1][1] ? 0 : 1;                      /* down is plus */
    const float over = m_at[1] - now[low][1];
    m_lowest = std::min(m_lowest, over);
    if (low == m_foot && m_since > 8 && over < m_lowest + 2.5f)
    {
        m_slip += std::hypot(now[low][0] - m_was[low][0], now[low][2] - m_was[low][2]);
        m_steps++;
    }
    if (low != m_foot && m_since - m_trod > 4)                  /* the other one has come down */
        m_treads++, m_trod = m_since;
    m_foot = low;
    for (int i = 0; i < 2; i++)
        std::copy_n(now[i], 3, m_was[i]);
}

void Body::step()
{
    DogActor *a = actor();
    if (a == nullptr)
        return;
    m_since++;
    gazes();
    if (m_does == WALKS || m_does == RUNS)
        feet();
    const float frame = a->getMotionFrame120(), on = 2.0f * a->getMotionStep();
    float       move[4] = {}, rot[4] = {}, pos[4] = {};
    const bool  carried = frame >= 0.0f && a->getMotionMove(frame, frame + on, move, rot, pos) != 0;
    float       by[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    switch (m_does)
    {
    case WALKS:
    case RUNS:
    {
        while (m_next + 1 < m_way.size() && std::hypot(m_way[m_next][0] - m_at[0], m_way[m_next][2] - m_at[2]) < PASSES)
            m_next++;
        const std::array<float, 3> &to = m_way[m_next];
        const float                 dx = to[0] - m_at[0], dz = to[2] - m_at[2], far = std::hypot(dx, dz);
        if (m_next + 1 >= m_way.size() && far < THERE)
        {
            stands();
            break;
        }
        const float want = std::atan2(dx, dz), off = std::fabs(wrapped(want - m_heading));
        turn(want, m_does == RUNS ? CORNER_RUN : CORNER);
        if (carried)
        {
            const float ahead = std::hypot(move[0], move[2]) * (off > 1.2f ? 0.35f : 1.0f);            /* round a sharp corner on small steps */
            by[0] = std::sin(m_heading) * std::min(ahead, far), by[2] = std::cos(m_heading) * std::min(ahead, far);
        }
        break;
    }
    case TURNS:
    {
        turn(m_to, carried ? std::fabs(move[3]) : 0.06f * m_quick);
        if (std::fabs(wrapped(m_to - m_heading)) < 0.02f)
            stands();
        else if (!a->isModeSet())                                       /* its move is a quarter: once more */
            turns(m_to);
        break;
    }
    case LOOKS:
    case STARTLED:
        if (!a->isModeSet() || m_since > 90)
            stands();
        break;
    case STANDS:
    case PEEKS:
    case CLOSES:
        break;
    }
    for (int i = 0; i < 3; i += 2)
        m_at[i] += by[i];
    m_at[1] = g_gamMan.pickSectaCell(m_at, 0) != nullptr ? g_gamMan.getFloorY(m_at) : m_at[1];
    m_speed = std::hypot(by[0], by[2]) * 30.0f;
    by[1] = m_at[1] - a->m_trans[1];
    by[0] = m_at[0] - a->m_trans[0], by[2] = m_at[2] - a->m_trans[2];
    a->addTransRotY(by, carried ? pos[1] : 0.0f, m_heading);
}

void gaze(const DogActor *who, float yaw, float pitch, float heading) { s_gazes[who] = { yaw, pitch, heading }; }

void bend(DogActor *who, unsigned char *poses, int count)
{
    if (s_gazes.empty())
        return;
    const auto it = s_gazes.find(who);
    if (it == s_gazes.end() || std::fabs(it->second.yaw) + std::fabs(it->second.pitch) < 0.01f || who->getNodeMatrixPtr(0) == nullptr)
        return;
    const Gaze &g = it->second;
    const float way = g.heading + g.yaw;
    const float axes[2][3] = { { 0.0f, 1.0f, 0.0f }, { std::cos(way), 0.0f, -std::sin(way) } };      /* round, and up: straight ahead times up. Down is plus */
    for (const auto &b : BONES)
    {
        const int node = who->getNodeIndexByName(b.bone);
        int       pose = 0;                                             /* a move counts its bones in its own order */
        while (pose < count && who->m_assign_tbl[1 + pose] != node)
            pose++;
        if (node < 0 || pose >= count)
            continue;
        sceVu0FMATRIX m;
        who->getNodeWorldMatrix(m, node);
        for (int k = 0; k < 2; k++)
        {
            const float half = (k == 0 ? g.yaw : g.pitch) * b.part * 0.5f, s = std::sin(half);
            float       own[3];
            for (int i = 0; i < 3; i++)                                 /* the same axis, as the bone itself sees it */
                own[i] = (m[i][0] * axes[k][0] + m[i][1] * axes[k][1] + m[i][2] * axes[k][2]) / std::max(std::hypot(m[i][0], m[i][1], m[i][2]), 0.01f);
            Q &turn = *reinterpret_cast<Q *>(poses + pose * RECORD + TURN);
            turn = times(turn, Q{ own[0] * s, own[1] * s, own[2] * s, std::cos(half) });
        }
    }
}
} // namespace ror15::child
