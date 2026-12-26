/* Something takes her hand (seize.h). */
#include "ror15/seize.h"

#include "ror15/ask.h"
#include "ror15/child.h"
#include "ror15/ears.h"
#include "ror15/feel.h"
#include "ror15/figure.h"
#include "ror15/fights.h"
#include "ror15/mirror.h"
#include "ror15/ror15.h"
#include "ror15/scare.h"

#include "bed/bedpad.h"
#include "dog/dogactor.h"
#include "game/gamman.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"
#include "mag/maglifepc.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace ror15::seize
{
namespace
{
using namespace bones;
constexpr float SECOND = 30.0f, GRABBED = 2.0f;                  /* so much more light falls on the two when it has her: dark on dark nobody saw what it was */
const bool      s_log = std::getenv("ROR15_LOG") != nullptr;

struct Place
{
    int   room = 0;
    float her[2] = {}, lens = 0.8f, seconds = 2.5f, waits = 6.0f;               /* where she stands; so long she reaches; so long it holds her when she does nothing */
    V     gap = {}, deep = {}, arm = {}, eye = {}, look = {};                   /* her hand goes through the gap and gets as far as deep; the arm comes from there; the camera */
};
std::vector<Place> s_places;
const Place       *s_place;

enum States { NOT, REACHES, HELD, LOOSE };
const char *const NAMES[] = { "no", "reaches", "held", "loose" };
States      s_state = NOT;
int         s_steps, s_times, s_quads, s_tugs;                          /* in this state; how often it has taken her; the stick wriggles; her tugs */
float       s_part, s_yank, s_from[3], s_turned;                /* how far in her hand is, 0 to 1; a tug of hers, sinking; where she stood and how she was turned */
bool        s_holds, s_free;                                    /* the button is down; she tore herself loose, or it let go */
unsigned    s_down, s_fresh;                                    /* buttons, and those pressed since the last step */
child::Body s_arm;
V           s_hand, s_grip, s_along = { 0.0f, 0.5f, -1.0f };    /* where her hand and the other one are to be, in the room; and which way that one lies on her sleeve */
float       s_arms, s_grips;                                    /* how much of that already */
float       s_near;                                             /* the camera: 0 to 1 */
V           s_eyeWas, s_lookWas;                                /* where the picture was seen from before; it goes back there */
float       s_lensWas, s_began[2];
float       s_pull;                                             /* a tug of hers that is still to come: it takes some steps */

DogActor *her() { return g_magSystem.m_scene.m_pc.m_actor; }

void turnTo(States state)
{
    if (s_log)
        std::fprintf(stderr, "ror15seize %d %s > %s, her hand is in by %.2f\n", gameStep(), NAMES[s_state], NAMES[state], (double)s_part);
    s_state = state;
    s_steps = 0;
}

void sound(const char *names, V at, float loud, float pitch = 1.0f)
{
    const float place[3] = { at.x, at.y, at.z };
    ears::How   how;
    how.loud = loud, how.pitch = pitch, how.far = 1200.0f, how.sides = 6.0f;
    ears::plays(names, place, how);
}

/* The arm: from within the sacks to that place, its shoulder so far away from it. Nobody hangs on it. */
void comesOut(const Place &p, float far, V to)
{
    DogActor *arm = s_arm.actor();
    if (arm == nullptr)
        return;
    const V     from = to + whole(p.arm - p.gap) * far;
    const float at[4] = { from.x, from.y, from.z, 1.0f };
    arm->setTransRotY(at, arm->m_trans_ofs[1], std::atan2(to.x - from.x, to.z - from.z) + 1.5707963f);
    s_grip = to;
}

/* A move of hers that stands still at this moment of it. */
void poses(const char *name, float seconds)
{
    DogActor *she = her();
    const int no = she->findMotionByName(name);
    if (no < 0)
        return;
    if (she->getMotionNo() != no)
        she->changeMotion(0.0f, no, 0, -1, 10);
    she->setMotionTime(std::min(seconds, she->getMotionLength(no) - 0.02f));
}

bool any(V v) { return length(v) > 0.0f; }
} // namespace

void clears()
{
    s_places.clear();
    s_place = nullptr;
    if (s_state != NOT)
        ends();
}

bool reads(std::istringstream &in)
{
    Place p;
    in >> p.room;
    const auto place = [&](V *out) {
        float high = 0.0f;
        in >> out->x >> out->z >> high;
        out->y = -high;
    };
    for (std::string word; in >> word;)
    {
        if (word == "her")
            in >> p.her[0] >> p.her[1];
        else if (word == "gap")
            place(&p.gap);
        else if (word == "deep")
            place(&p.deep);
        else if (word == "arm")
            place(&p.arm);
        else if (word == "eye")
            place(&p.eye);
        else if (word == "look")
            place(&p.look);
        else if (word == "lens")
            in >> p.lens;
        else if (word == "seconds")
            in >> p.seconds >> p.waits;
        else
            return false;
        if (!in && !in.eof())
            return false;
    }
    s_places.push_back(p);
    return p.room > 0 && any(p.gap) && any(p.deep) && any(p.arm);
}

bool busy() { return s_state != NOT; }

bool begins(int room)
{
    const auto p = std::find_if(s_places.begin(), s_places.end(), [&](const Place &one) { return one.room == room; });
    if (p == s_places.end() || her() == nullptr || figure::of(her()) == nullptr)
        return false;
    s_place = &*p;
    s_part = s_yank = s_arms = s_grips = 0.0f;
    s_holds = true;
    s_fresh = 0;
    std::copy_n(her()->m_trans, 3, s_from);
    s_turned = her()->m_rotate[1];
    float eye[3], at[3];
    viewLast(eye, at, &s_lensWas);
    s_eyeWas = { eye[0], eye[1], eye[2] }, s_lookWas = { at[0], at[1], at[2] };
    s_began[0] = s_from[0], s_began[1] = s_from[2];
    s_pull = 0.0f;
    turnTo(REACHES);
    return true;
}

void ends()
{
    if (DogActor *she = her(); she != nullptr && (s_state == REACHES || s_state == HELD))              /* she stands there with her hand out */
        if (const int no = she->findMotionByName("pc_wait"); no >= 0)
            she->changeMotion(1.0f / 60.0f, no, 1, -1, 12);
    s_arm.goes();
    scare::dims(1.0f);
    s_state = NOT;
    s_place = nullptr;
    s_arms = s_grips = s_near = 0.0f;
}

bool lit() { return (s_state == HELD && s_steps != 3 && s_steps != 4 && s_steps != 7) || (s_state == LOOSE && s_steps < 24); }

bool step()
{
    static int s_last = -1;
    if (gameStep() == s_last)
        return false;
    s_last = gameStep();
    if (s_state == NOT)
        return false;
    DogActor *she = her();
    if (she == nullptr || s_place == nullptr || g_gamMan.getWrdNo() != s_place->room)
        return ends(), false;
    const Place   &p = *s_place;
    const unsigned fresh = s_fresh;
    s_fresh = 0;
    s_steps++;
    s_yank = s_yank * 0.80f + s_pull * 0.45f;                    /* it swells and sinks again, never from one step to the next */
    s_pull *= 0.55f;
    const float comes = ease(std::min((float)s_steps / 9.0f, 1.0f)), facing = std::atan2(p.gap.x - p.her[0], p.gap.z - p.her[1]);
    bool        has = false;
    s_near = std::clamp(s_near + (s_state == LOOSE && s_steps > 3 ? -1.0f : 1.0f) / 14.0f, 0.0f, 1.0f);
    switch (s_state)
    {
    case REACHES:
    {
        /* a step to the place, and then the hand goes in, as long as the button is held; drawn back it is quicker */
        const float at[4] = { s_from[0] + (p.her[0] - s_from[0]) * comes, s_from[1], s_from[2] + (p.her[1] - s_from[2]) * comes, 1.0f };
        she->setTransRotY(at, she->m_trans_ofs[1], s_turned + std::remainder(facing - s_turned, 6.2831853f) * comes);
        s_part = std::clamp(s_part + (s_holds ? 1.0f : -2.2f) / (p.seconds * SECOND), 0.0f, 1.0f);
        if (!s_holds && s_part <= 0.0f)
        {
            ends();
            return false;
        }
        poses("pc_hole_in", 0.72f * ease(s_part * 2.2f) + 0.02f * std::sin((float)s_steps * 0.2f));
        s_arms = share(s_part, 0.0f, 0.25f);
        s_hand = s_part < 0.5f ? mix(p.gap + V{ 0.0f, 6.0f, -26.0f }, p.gap, share(s_part, 0.15f, 0.5f)) : mix(p.gap, p.deep, share(s_part, 0.5f, 1.0f));
        s_hand = s_hand + V{ std::sin((float)s_steps * 0.31f), std::sin((float)s_steps * 0.23f), 0.0f } * 0.7f;       /* it isn't steady */
        scare::dims(1.0f - 0.2f * share(s_part, 0.25f, 0.95f));
        if (s_steps == 12)
            sound("ev2_cloth_s", p.gap, 60.0f);
        if (s_holds && s_part >= 0.52f && s_part < 0.52f + 1.0f / (p.seconds * SECOND))
            sound("ev2_cloth_l", p.deep, 70.0f, 0.8f);
        if (s_holds && s_part >= 0.72f && s_part < 0.72f + 1.0f / (p.seconds * SECOND))                                /* something in there breathes out */
            sound("emy_i_voice15", p.deep, 80.0f, 0.7f);
        if (s_part < 1.0f)
            break;
        const float where[3] = { p.arm.x, p.arm.y, p.arm.z };
        s_arm.comes("arm02", where, std::atan2(p.gap.x - p.arm.x, p.gap.z - p.arm.z) + 1.5707963f);
        s_grips = 0.0f;
        s_tugs = 0;
        s_times++;
        sound("ev2_kick_wall", p.gap, 127.0f);
        sound("pc_damge_3", p.gap, 110.0f);
        jolts(2.0f);
        turnTo(HELD);
        break;
    }
    case HELD:
    {
        alignas(BedPad) static unsigned char s_room[sizeof(BedPad)];                /* only the two numbers in it are asked for. A real one would shut the controller when it goes */
        BedPad &tugs = *reinterpret_cast<BedPad *>(s_room);
        tugs.m_trig = (unsigned short)(fresh & 0xfc00u);
        tugs.m_quad_flips = s_quads;
        if (tugs.m_trig != 0)
        {
            s_tugs++;
            s_pull = std::min(s_pull + 0.9f, 1.3f);
            jolts(0.7f);
            sound(s_steps % 2 != 0 ? "ev2_cloth_l" : "ev2_cloth_s", p.gap, 80.0f);
        }
        const float t = (float)s_steps, pulls = (0.5f + 0.5f * std::sin(t * 0.55f)) * share(t, 0.0f, 8.0f);
        s_grips = share(t, 0.0f, 4.0f);
        comesOut(p, 35.0f + 45.0f * (1.0f - s_grips), s_hand + V{ 4.5f, -5.0f, -2.0f });
        poses("pc_hole_in", 0.74f + 0.10f * pulls - 0.16f * std::min(s_yank, 1.0f));
        s_arms = 1.0f;
        /* its hand comes out with hers: at the gap one sees who holds whom */
        s_hand = mix(p.deep, p.gap + V{ 1.5f * std::sin(t * 0.9f), 1.5f * std::sin(t * 1.3f), 7.0f * pulls - 20.0f * s_yank - 4.0f }, share(t, 2.0f, 9.0f));
        const float at[4] = { p.her[0], s_from[1], p.her[1] + 5.0f * share(t, 0.0f, 5.0f) - 5.0f * std::min(s_yank, 1.0f), 1.0f };
        she->setTransRotY(at, she->m_trans_ofs[1], facing);
        if (s_steps % 9 == 0)
            jolts(0.45f);
        scare::dims(0.8f + (GRABBED - 0.8f) * share(t, 0.0f, 4.0f) + 0.15f * std::sin(t * 1.7f));
        /* the first time in the game, and nothing says so: five tugs are enough. The stick counts as in every hold */
        s_free = struggle(&g_magSystem.m_scene.m_pc, &tugs) || (s_tugs >= 5 && t > 20.0f) || s_quads >= 8;
        if (!s_free && t < p.waits * SECOND)
            break;
        has = true;
        sound(s_free ? "pc_shake_off" : "pc_sigh", p.gap, 110.0f);
        if (s_free)
        {
            sound("ev2_hit_wall", p.gap, 110.0f), jolts(1.4f);
            she->changeMotion(1.0f / 60.0f, she->findMotionByName("pc_hold_break"), 0, she->findMotionByName("pc_wait"), 9);
        }
        std::copy_n(she->m_trans, 3, s_from);
        turnTo(LOOSE);
        break;
    }
    case LOOSE:
    {
        comesOut(p, 35.0f + 60.0f * share((float)s_steps, 0.0f, 6.0f), s_grip);
        const float t = (float)s_steps, back = s_free ? 34.0f * share(t, 0.0f, 9.0f) : 0.0f;
        s_arms = 1.0f - share(t, 0.0f, s_free ? 6.0f : 20.0f);
        s_grips = 1.0f;
        if (!s_free)                                            /* it has opened its hand: she draws hers back, slowly */
        {
            poses("pc_hole_in", 0.74f * (1.0f - share(t, 2.0f, 26.0f)));
            if (s_steps == 27)
                she->changeMotion(1.0f / 60.0f, she->findMotionByName("pc_wait"), 1, -1, 12);
        }
        const float at[4] = { s_from[0] - std::sin(facing) * back, s_from[1], s_from[2] - std::cos(facing) * back, 1.0f };
        she->setTransRotY(at, she->m_trans_ofs[1], facing);
        scare::dims(GRABBED + (1.0f - GRABBED) * share(t, 6.0f, 28.0f));
        if (s_steps == 7)
            s_arm.goes();
        if (s_steps == 14)
            sound("ev2_cloth_s", p.deep, 50.0f, 0.8f);
        if (t >= 32.0f)
            ends();
        break;
    }
    case NOT:
        break;
    }
    return has;
}

void pad(unsigned char *six)
{
    if (s_state == NOT)
        return;
    static const struct { int at; unsigned char bit; unsigned means; } BUTTONS[] = { { 1, 0x10, 0x1000 }, { 1, 0x20, 0x2000 }, { 1, 0x40, 0x4000 }, { 1, 0x80, 0x8000 }, { 1, 0x04, 0x0400 }, { 1, 0x08, 0x0800 } };
    unsigned now = 0;
    for (const auto &b : BUTTONS)
        if ((six[b.at] & b.bit) == 0)
            now |= b.means;
    s_fresh |= now & ~s_down;
    s_down = now;
    s_holds = (now & 0x4000u) != 0;
    static int s_quad = -1, s_quadAt;
    const int  x = six[4] - 127, y = six[5] - 127, quad = std::hypot((float)x, (float)y) < 60.0f ? s_quad : (x > 0) * 2 + (y > 0);
    if (s_state != HELD || gameStep() - s_quadAt > 15)
        s_quads = 0;
    if (quad != s_quad)
        s_quad = quad, s_quads++, s_quadAt = gameStep();
    six[0] = six[1] = 0xff;
    for (int i = 2; i < 6; i++)
        six[i] = 0x7f;
}

bool view(float *eye, float *at, float *lens)
{
    if (s_state == NOT || s_place == nullptr || feel().view == VIEW_EYES || !any(s_place->eye))
        return false;
    const float near = ease(s_near);
    V           gone = {};
    if (feel().view == VIEW_BEHIND && her() != nullptr)             /* back to where it will be behind her now */
        gone = { her()->m_trans[0] - s_began[0], 0.0f, her()->m_trans[2] - s_began[1] };
    const V     e = mix(s_eyeWas + gone, s_place->eye, near), a = mix(s_lookWas + gone, s_place->look, near);
    eye[0] = e.x, eye[1] = e.y, eye[2] = e.z;
    at[0] = a.x, at[1] = a.y, at[2] = a.z;
    *lens = s_lensWas + (s_place->lens - s_lensWas) * near;
    return true;
}

/* The arm of the disc has five bones in a row: arm1 the shoulder, arm2 the elbow, arm3 the wrist, arm4 and arm5 the fingers. */
static void shapeArm(DogActor *arm)
{
    static const char *const BONE[] = { "arm1", "arm2", "arm3", "arm4", "arm5" };
    int                      node[5];
    for (int i = 0; i < 5; i++)
        if ((node[i] = arm->getNodeIndexByName(BONE[i])) < 0)
            return;
    Tree           tree;
    const I3rItem &nodes = arm->m_i3r_root->m_item.getChildren()[3];
    for (int i = 0; i < (int)nodes.getNumChild(); i++)
        tree.parent.push_back(((const I3rNodeData *)nodes.getChildren()[i].getData())->m_parent);
    M      *all = reinterpret_cast<M *>(arm->getNodeMatrixPtr(0));
    const R  turn = figure::heads(arm);
    static V s_to;                                              /* the room has a mirror, and in it everything is drawn first, from another place: with this same pose. Her matrix is still that one's */
    if (!mirror::on())
        s_to = back(s_grip - V{ arm->m_trans[0], arm->m_trans[1] + arm->m_trans_ofs[1], arm->m_trans[2] }, turn);
    const V to = s_to;
    tree.bends(all, node[0], node[1], node[2], mix(all[node[2]].at(), to, s_grips), back({ 0.0f, 1.0f, 0.2f }, turn));
    const V hinge = back({ 1.0f, 0.0f, 0.0f }, turn), wrist = all[node[2]].at();        /* and it closes round her sleeve */
    tree.moves(all, node[2], wrist, mix(R{}, arc(all[node[3]].at() - wrist, back(s_along, turn)), s_grips));
    tree.moves(all, node[3], all[node[3]].at(), around(hinge, 0.3f * s_grips));
    tree.moves(all, node[4], all[node[4]].at(), around(hinge, 0.5f * s_grips));
}

void shape(DogActor *who)
{
    if (s_state == NOT || who == nullptr)
        return;
    if (who == s_arm.actor())
        return shapeArm(who);
    if (who != her() || s_arms <= 0.0f || mirror::on())
        return;
    const figure::Figure *f = figure::of(who);
    if (f == nullptr)
        return;
    M                  *all = reinterpret_cast<M *>(who->getNodeMatrixPtr(0));
    const figure::Limb &arm = f->arm[0];
    const V             to = figure::toHer(who, s_hand), was = all[arm.end].at();
    /* what the arm can't reach by itself her back does */
    const float full = length(all[arm.lower].at() - all[arm.upper].at()) + length(all[arm.end].at() - all[arm.lower].at()), left = length(to - all[arm.upper].at()) - full;
    if (left > 0.0f)
    {
        const V chest = all[f->spine].at(), shoulder = all[arm.upper].at(), goes = shoulder + whole(to - shoulder) * std::min(left + 1.0f, 16.0f) * s_arms;
        f->tree.moves(all, f->spine, chest, arc(shoulder - chest, goes - chest));
    }
    f->tree.bends(all, arm.upper, arm.lower, arm.end, mix(was, to, s_arms), { 0.5f, 1.0f, -0.3f });
    s_along = figure::toWorld(who, all[arm.lower].at()) - figure::toWorld(who, all[arm.end].at());
    const V fingers = whole({ -0.05f, 0.10f, 1.0f }), palm = beside({ 0.0f, 1.0f, 0.0f }, fingers);
    const R open = { fingers, palm, cross(fingers, palm) }, is = upright(all[arm.end].turn());
    f->tree.faces(all, arm.end, mix(is, open, s_arms));
}

void facts(std::map<std::string, std::string> *f)
{
    (*f)["seize.is"] = NAMES[s_state];
    (*f)["seize.part"] = std::to_string((int)std::lround(s_part * 100.0f));
    (*f)["seize.times"] = std::to_string(s_times);
    (*f)["seize.arm"] = s_arm.there() ? "yes" : "no";
}
} // namespace ror15::seize
