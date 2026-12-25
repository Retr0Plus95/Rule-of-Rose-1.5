/* Her figure for poses of our own (figure.h). */
#include "ror15/figure.h"

#include "dog/dogactor.h"
#include "game/gamman.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <cmath>

namespace ror15::figure
{
using namespace bones;

const Figure *of(DogActor *she)
{
    static const I3rRoot *s_root;
    static Figure         f;
    if (she == nullptr)
        return nullptr;
    if (s_root == she->m_i3r_root)
        return f.pelvis >= 0 ? &f : nullptr;
    s_root = she->m_i3r_root;
    const I3rItem &nodes = she->m_i3r_root->m_item.getChildren()[3];
    f.tree.parent.clear();
    for (int i = 0; i < (int)nodes.getNumChild(); i++)
        f.tree.parent.push_back(((const I3rNodeData *)nodes.getChildren()[i].getData())->m_parent);
    const auto node = [&](const char *name) { return she->getNodeIndexByName(name); };
    f.arm[0] = { node("Bip01 R UpperArm"), node("Bip01 R Forearm"), node("Bip01 R Hand") };
    f.arm[1] = { node("Bip01 L UpperArm"), node("Bip01 L Forearm"), node("Bip01 L Hand") };
    f.leg[0] = { node("Bip01 R Thigh"), node("Bip01 R Calf"), node("Bip01 R Foot") };
    f.leg[1] = { node("Bip01 L Thigh"), node("Bip01 L Calf"), node("Bip01 L Foot") };
    f.finger[0] = node("b_fg_r"), f.finger[1] = node("b_fg_l");
    f.spine = node("Bip01 Spine"), f.chest = node("Bip01 Spine1"), f.neck = node("Bip01 Neck"), f.head = node("Bip01 Head");
    f.pelvis = node("Bip01 Pelvis");
    static const char *const COAT[6] = { "b_sk_fr1", "b_sk_fl1", "b_sk_br1", "b_sk_bl1", "b_sk_sr1", "b_sk_sl1" };
    for (int i = 0; i < 6; i++)
        f.coat[i] = node(COAT[i]);
    for (const int one : { f.arm[0].end, f.arm[1].end, f.leg[0].end, f.leg[1].end, f.finger[0], f.finger[1], f.spine, f.chest, f.neck, f.head })
        if (one < 0)
            f.pelvis = -1;
    return f.pelvis >= 0 ? &f : nullptr;
}

R heads(const DogActor *she)
{
    const float a = she->m_rotate[1];
    return { { std::cos(a), 0.0f, -std::sin(a) }, { 0.0f, 1.0f, 0.0f }, { std::sin(a), 0.0f, std::cos(a) } };
}
V where(const DogActor *she) { return { she->m_trans[0], she->m_matrix[3][1], she->m_trans[2] }; }
V toWorld(const DogActor *she, V p) { return where(she) + by(p, heads(she)); }
V toHer(const DogActor *she, V p) { return back(p - where(she), heads(she)); }

bool partOf(unsigned oid, const char *name, V *out)
{
    const int no = oid != 0 && g_gamMan.getAchr(oid) != nullptr ? g_gamMan.getActorNo(oid) : -1;
    if (no < 0)
        return false;
    DogActor &he = g_magSystem.m_scene.m_actors[no];
    const int node = he.getNodeIndexByName(name);
    if (node < 0)
        return false;
    float at[4];
    he.getNodeWorldPos(at, node);
    *out = { at[0], at[1], at[2] };
    return true;
}
/* The bone of the cloth that hangs on this one. */
static int below(const Figure &f, int at)
{
    for (int i = at + 1; at >= 0 && i < (int)f.tree.parent.size(); i++)
        if (f.tree.parent[(std::size_t)i] == at)
            return i;
    return -1;
}

/* The front of her skirt lies on her thighs: two strips of three bones each. No joint of a strip comes nearer to the middle of the thigh under it than
 * on the disc in her kick, where the cloth was moved by hand: 9 to 11 cm. What is too near is lifted, from the hip down to the hem. */
static void lies(const Figure &f, M *all)
{
    constexpr float NEAR[3] = { 9.0f, 10.5f, 10.5f }, HEM = 11.0f;
    for (int side = 0; side < 2; side++)
    {
        const int top = f.coat[side], middle = below(f, top), end = below(f, middle);
        if (end < 0)
            continue;
        const V    hip = all[f.leg[side].upper].at(), way = whole(all[f.leg[side].lower].at() - hip), over = whole(cross({ 1.0f, 0.0f, 0.0f }, way));       /* over: away from the thigh to the front, or up when it is raised */
        const int  bone[3] = { top, middle, end };
        for (int i = 0; i < 3; i++)
        {
            const V at = all[bone[i]].at(), next = i < 2 ? all[bone[i + 1]].at() : at + whole(at - all[middle].at()) * HEM, d = next - at;
            const float high = dot(next - hip, over), far = length(d);
            if (far < 1.0f || high >= NEAR[i] || dot(next - hip, way) < 0.0f)
                continue;
            const float up = std::clamp(NEAR[i] - dot(at - hip, over), -0.97f * far, 0.97f * far);
            const V     along = d - over * dot(d, over);                                /* as before beside it and along it, only higher */
            f.tree.moves(all, bone[i], at, arc(d, over * up + whole(length(along) > 0.1f ? along : way) * std::sqrt(far * far - up * up)));
        }
    }
}

/* The cloth goes with the leg: before it, beside it, behind it. */
void coat(const Figure &f, M *all, const V *was, const V *is)
{
    for (int i = 0; i < 6; i++)
    {
        const int side = i % 2, at = f.coat[i];
        if (at < 0)
            continue;
        const auto turned = [&](int leg, float fore, float aft) { return arc(was[leg], is[leg], is[leg].z > was[leg].z ? fore : aft); };
        const R own = i < 2 ? turned(side, 0.95f, 0.15f) : i < 4 ? turned(side, 0.10f, 0.9f) : turned(side, 0.62f, 0.5f);
        f.tree.moves(all, at, all[at].at(), own);
        if (const int hem = below(f, at); hem >= 0)                             /* and hangs down again */
            f.tree.moves(all, hem, all[hem].at(), arc(is[side], was[side], 0.25f));
    }
    lies(f, all);
}

bool chestOf(unsigned oid, V *out) { return partOf(oid, "Bip01 Spine1", out); }
} // namespace ror15::figure
