/* The blows of 2006 as poses (poses.h). Her bare hands have three blows and a kick on the disc; knife and pipe have six more in four heights each,
 * all of them from the same stance. The game only knows those of the weapon in her hand, so the packs are read here once, beside it. */
#include "ror15/poses.h"

#include "bed/bedpfh.h"
#include "dog/dogactor.h"
#include "game/gamfile.h"
#include "i3d/i3mpose.h"
#include "i3d/i3mroot.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace ror15::poses
{
using namespace bones;

namespace
{
const char *const NAMES[BONES] = { "Bip01", "Bip01 Pelvis", "Bip01 Spine", "Bip01 Spine1", "Bip01 Neck", "Bip01 Head", "Bip01 R Clavicle", "Bip01 L Clavicle", "Bip01 R UpperArm", "Bip01 L UpperArm", "Bip01 R Forearm",
                                   "Bip01 L Forearm", "Bip01 R Hand", "Bip01 L Hand", "b_fg_r", "b_fg_l", "Bip01 R Thigh", "Bip01 L Thigh", "Bip01 R Calf", "Bip01 L Calf", "Bip01 R Foot", "Bip01 L Foot" };
const char *const SKIRT[CLOTH] = { "b_sk_fr1", "b_sk_fr2", "b_sk_fr3p", "b_sk_fl1", "b_sk_fl2", "b_sk_fl3p", "b_sk_sr1", "b_sk_sr2p", "b_sk_sl1", "b_sk_sl2p", "b_sk_br1", "b_sk_br2p", "b_sk_bl1", "b_sk_bl2p" };
constexpr int     ABOVE[BONES] = { -1, ROOT, ROOT, SPINE, CHEST, NECK, CHEST, CHEST, SHOULDER_R, SHOULDER_L, UPPER_R, UPPER_L, FORE_R, FORE_L, HAND_R, HAND_L, PELVIS, PELVIS, THIGH_R, THIGH_L, CALF_R, CALF_L };

const I3rRoot *s_root;
Tree           s_tree;
int            s_node[BONES], s_skirt[CLOTH];           /* -1: this dress has no such bone */
bool           s_knows;
V              s_signs[BONES], s_hems[CLOTH];   /* of a bone's three axes when it is seen in a mirror */
constexpr int  ACROSS[CLOTH] = { 3, 4, 5, 0, 1, 2, 8, 9, 6, 7, 12, 13, 10, 11 };       /* the same piece of her skirt on her other side */

struct Pack
{
    std::vector<unsigned char>    bytes;
    std::map<std::string, DogMotionData> has;      /* "ax_atk3_hi" */
} s_packs[5];                                   /* the pipe, the knife, and her bare hands for when she holds something; two of the story, in which she gets up from the floor */
bool s_read;

void learn(DogActor *she)
{
    if (s_root == she->m_i3r_root)
        return;
    s_root = she->m_i3r_root;
    const I3rItem &nodes = s_root->m_item.getChildren()[3];
    s_tree.parent.clear();
    for (int i = 0; i < (int)nodes.getNumChild(); i++)
        s_tree.parent.push_back(((const I3rNodeData *)nodes.getChildren()[i].getData())->m_parent);
    s_knows = true;
    for (int i = 0; i < BONES; i++)
        s_knows = (s_node[i] = she->getNodeIndexByName(NAMES[i])) >= 0 && s_knows;
    for (int i = 0; i < CLOTH; i++)
        s_skirt[i] = she->getNodeIndexByName(SKIRT[i]);
}

/* A turn as it is seen from another one. then(this, up) is the turn again. */
R from(const R &r, const R &up) { return { back(r.x, up), back(r.y, up), back(r.z, up) }; }

/* One file of the pack, as DogActor::loadPackMotion reads it, but into a place of our own and not into the actor. */
void read(Pack &pack, int file)
{
    alignas(64) unsigned char head[2048];
    FileReader                reader;
    FileReadReq               ask;
    ask.m_08 = 1;
    ask.m_name = "data/ch/pc/pc/MOTIONPK.RPK";
    ask.m_buf = head;
    ask.m_size = (int)sizeof(head);
    reader.read(&ask, 0);
    BedPfh all(head);
    if (file >= all.getNumFile() || all.getFileSize(file) < 1)
        return;
    const int size = (all.getFileSize(file) + 0x7ff) / 0x800 * 0x800;
    pack.bytes.assign((std::size_t)size + 64, 0);
    unsigned char *const to = pack.bytes.data() + (64 - (std::size_t)((uintptr_t)pack.bytes.data() & 63)) % 64;
    ask.m_offset = all.getFileOffset(file);
    ask.m_close = 1;
    ask.m_whence = 0;
    ask.m_buf = to;
    ask.m_size = size;
    reader.read(&ask, 0);
    BedPfh      in(to);
    const char *name = in.m_name;
    for (int i = 0; i < in.getNumFile() && name != nullptr; i++, name += std::strlen(name) + 1)
    {
        unsigned char *one = (unsigned char *)in.getFile(i);
        DogMotionData  is = {};
        is.m_i3m_root = std::memcmp(one, "RTPK", 4) == 0 ? (I3mRoot *)BedPfh(one).getFile(0) : (I3mRoot *)one;
        is.m_name = name;
        if (i3mRelocate(is.m_i3m_root) == 0)
            pack.has[std::strncmp(name, "pc_", 3) == 0 ? name + 3 : name] = is;
    }
}

/* What a mirror does to a bone: its three axes, each the same way round or the other. Read off a pose in which she stands evenly. */
void looksInTheMirror(DogActor *she)
{
    Body even;
    if (!of(she, "base", 0.0f, &even))
        return;
    const auto seen_ = [](V v) { return V{ -v.x, v.y, v.z }; };
    for (int i = 0; i < BONES; i++)
    {
        const int   other = i <= HEAD ? i : (i - SHOULDER_R) % 2 == 0 ? i + 1 : i - 1;
        const float x = dot(seen_(even.turn[other].x), even.turn[i].x), y = dot(seen_(even.turn[other].y), even.turn[i].y), z = dot(seen_(even.turn[other].z), even.turn[i].z);
        s_signs[i] = { x < 0.0f ? -1.0f : 1.0f, y < 0.0f ? -1.0f : 1.0f, z < 0.0f ? -1.0f : 1.0f };
        if (s_signs[i].x * s_signs[i].y * s_signs[i].z > 0.0f || std::min({ std::fabs(x), std::fabs(y), std::fabs(z) }) < 0.5f)       /* it isn't even enough: then the least sure one gives way */
        {
            std::fprintf(stderr, "ror15poses: %s in the mirror is %.2f %.2f %.2f\n", NAMES[i], (double)x, (double)y, (double)z);
            if (s_signs[i].x * s_signs[i].y * s_signs[i].z > 0.0f)
                (std::fabs(x) < std::fabs(y) && std::fabs(x) < std::fabs(z) ? s_signs[i].x : std::fabs(y) < std::fabs(z) ? s_signs[i].y : s_signs[i].z) *= -1.0f;
        }
    }
    for (int i = 0; i < CLOTH; i++)
    {
        const R    &r = even.cloth[i], &o = even.cloth[ACROSS[i]];
        const float x = dot(seen_(o.x), r.x), y = dot(seen_(o.y), r.y), z = dot(seen_(o.z), r.z);
        V          &s = s_hems[i] = { x < 0.0f ? -1.0f : 1.0f, y < 0.0f ? -1.0f : 1.0f, z < 0.0f ? -1.0f : 1.0f };
        if (s.x * s.y * s.z > 0.0f)
            (std::fabs(x) < std::fabs(y) && std::fabs(x) < std::fabs(z) ? s.x : std::fabs(y) < std::fabs(z) ? s.y : s.z) *= -1.0f;
    }
}
} // namespace

bool ready(DogActor *she)
{
    if (she == nullptr)
        return false;
    learn(she);
    if (!s_knows)
        return false;
    if (!s_read)
    {
        s_read = true;
        read(s_packs[0], 1);
        read(s_packs[1], 2);
        read(s_packs[2], 0);
        read(s_packs[3], 6);
        read(s_packs[4], 7);
        looksInTheMirror(she);
        std::fprintf(stderr, "ror15poses: %zu motions of the pipe, %zu of the knife, %zu of her hands\n", s_packs[0].has.size(), s_packs[1].has.size(), s_packs[2].has.size());
    }
    return !s_packs[0].has.empty() && !s_packs[1].has.empty();
}

bool of(DogActor *she, const char *motion, float at, Body *out)
{
    learn(she);
    if (!s_knows || she->m_mat_local == nullptr)
        return false;
    DogMotionData is = {};
    const auto    has = [&](const Pack &pack) {
        if (const auto found = pack.has.find(motion); found != pack.has.end())
            is = found->second;
    };
    has(s_packs[0]), has(s_packs[1]);
    if (is.m_i3m_root == nullptr)
        if (const int no = she->findMotionByName((std::string("pc_") + motion).c_str()); no >= 0)
            is = she->m_motion_data[no];
    if (is.m_i3m_root == nullptr)
        has(s_packs[2]);
    if (is.m_i3m_root == nullptr)
        has(s_packs[3]), has(s_packs[4]);
    if (is.m_i3m_root == nullptr || i3mGetNumNode(is.m_i3m_root) != she->m_num_posture_node)
        return false;
    DogMotionBlend one = she->m_motion;
    one.m_motion = &is;
    one.m_max_motion = 1;
    one.m_no = 0;
    one.m_frame = std::clamp(at / 60.0f, 0.0f, i3mGetLength(is.m_i3m_root));
    for (DogMotionBlendEntry &entry : one.m_blend)
        entry.m_no = -1;
    static std::vector<unsigned char> s_pose;
    static std::vector<M>             s_all;
    s_pose.assign((std::size_t)she->m_num_posture_node * sizeof(I3mPose) + 64, 0);
    one.getPose(s_pose.data());
    s_all.resize(s_tree.parent.size());
    std::memcpy(s_all.data(), she->m_mat_local, s_all.size() * sizeof(M));
    i3mPoseToMatrices(s_pose.data(), reinterpret_cast<sceVu0FMATRIX *>(s_all.data()), she->m_assign_tbl);
    for (std::size_t i = 0; i < s_all.size(); i++)
        if (const int above = s_tree.parent[i]; above >= 0)
        {
            const M &up = s_all[(std::size_t)above];
            const V  place = up.at() + by(s_all[i].at(), up.turn());
            s_all[i].turn(then(s_all[i].turn(), up.turn()));
            s_all[i].put(place);
        }
    *out = seen(she, s_all.data());
    return true;
}

Body seen(DogActor *she, const M *all)
{
    learn(she);
    Body b;
    for (int i = 0; i < BONES; i++)
        b.turn[i] = upright(all[s_node[i]].turn());
    for (int i = 0; i < CLOTH; i++)
        b.cloth[i] = s_skirt[i] < 0 ? NONE : upright(all[s_skirt[i]].turn());
    b.root = all[s_node[ROOT]].at();
    for (int side = 0; side < 2; side++)
        b.foot[side] = all[s_node[FOOT_R + side]].at();
    return b;
}

Body mixed(const Body &a, const Body &b, float t)
{
    Body c;
    c.root = mix(a.root, b.root, t);
    for (int side = 0; side < 2; side++)
        c.foot[side] = mix(a.foot[side], b.foot[side], t);
    for (int i = 0; i < BONES; i++)
        c.turn[i] = mix(a.turn[i], b.turn[i], t);
    for (int i = 0; i < CLOTH; i++)
        c.cloth[i] = mix(a.cloth[i], b.cloth[i], t);
    return c;
}

Body jointly(const Body &a, const Body &b, float t, const R &root)
{
    Body c;
    c.root = mix(a.root, b.root, t);
    c.turn[ROOT] = root;
    for (int i = 1; i < BONES; i++)
        c.turn[i] = then(mix(from(a.turn[i], a.turn[ABOVE[i]]), from(b.turn[i], b.turn[ABOVE[i]]), t), c.turn[ABOVE[i]]);
    for (int i = 0; i < CLOTH; i++)
        c.cloth[i] = then(mix(from(a.cloth[i], a.turn[PELVIS]), from(b.cloth[i], b.turn[PELVIS]), t), c.turn[PELVIS]);
    return c;
}

float lowest(DogActor *she, const M *all)
{
    learn(she);
    constexpr float FLESH[BONES] = { 11, 11, 10, 11, 7, 9, 6, 6, 6, 6, 4, 4, 3, 3, 2, 2, 8, 8, 5, 5, 6, 6 };       /* cm around the beginning of each bone */
    float           low = -1.0e6f;
    for (int i = 0; i < BONES; i++)
        low = std::max(low, all[s_node[i]].at().y + FLESH[i]);
    return low;
}

void fists(Body &body, const Body &rest)
{
    for (int side = 0; side < 2; side++)
        body.turn[FINGERS_R + side] = then(from(rest.turn[FINGERS_R + side], rest.turn[HAND_R + side]), body.turn[HAND_R + side]);
}

Body mirrored(const Body &body, const Body &rest)
{
    const auto one = [&](int i) {
        const int  other = i <= HEAD ? i : (i - SHOULDER_R) % 2 == 0 ? i + 1 : i - 1;
        const R   &r = body.turn[other];
        const V    s = s_signs[i];
        const auto seen_ = [](V v, float sign) { return V{ -v.x * sign, v.y * sign, v.z * sign }; };
        return R{ seen_(r.x, s.x), seen_(r.y, s.y), seen_(r.z, s.z) };
    };
    Body b = rest;
    for (int i = 0; i < THIGH_R; i++)
        b.turn[i] = one(i);
    /* her left foot stands ahead either way, so her hips go only half as far round */
    b.turn[ROOT] = mix(rest.turn[ROOT], b.turn[ROOT], 0.5f), b.turn[PELVIS] = mix(rest.turn[PELVIS], b.turn[PELVIS], 0.5f);
    fists(b, rest);
    b.root = { rest.root.x - (body.root.x - rest.root.x) * 0.5f, body.root.y, rest.root.z + (body.root.z - rest.root.z) * 0.5f };
    return b;
}

Body otherSide(const Body &body)
{
    const auto seen_ = [](const R &r, V s) { return R{ { -r.x.x * s.x, r.x.y * s.x, r.x.z * s.x }, { -r.y.x * s.y, r.y.y * s.y, r.y.z * s.y }, { -r.z.x * s.z, r.z.y * s.z, r.z.z * s.z } }; };
    Body       b;
    for (int i = 0; i < BONES; i++)
        b.turn[i] = seen_(body.turn[i <= HEAD ? i : (i - SHOULDER_R) % 2 == 0 ? i + 1 : i - 1], s_signs[i]);
    for (int i = 0; i < CLOTH; i++)
        b.cloth[i] = seen_(body.cloth[ACROSS[i]], s_hems[i]);
    b.root = { -body.root.x, body.root.y, body.root.z };
    for (int side = 0; side < 2; side++)
        b.foot[side] = { -body.foot[1 - side].x, body.foot[1 - side].y, body.foot[1 - side].z };
    return b;
}

void wears(DogActor *she, M *all, const Body &body)
{
    learn(she);
    s_tree.moves(all, s_node[ROOT], all[s_node[ROOT]].at(), NONE, body.root - all[s_node[ROOT]].at());
    for (int i = 0; i < THIGH_R; i++)
        s_tree.faces(all, s_node[i], body.turn[i]);
}

void walksOn(DogActor *she, M *all, const Body &body)
{
    learn(she);
    for (int i = THIGH_R; i < BONES; i++)
        s_tree.faces(all, s_node[i], body.turn[i]);
    for (int i = 0; i < CLOTH; i++)
        if (s_skirt[i] >= 0)
            s_tree.faces(all, s_skirt[i], body.cloth[i]);
}

void arm(Body &body, int side, const Body &like)
{
    for (const int i : ARM[side])
        body.turn[i] = then(from(like.turn[i], like.turn[CHEST]), body.turn[CHEST]);
}

void folds(Body &body, int side, const Body &like)
{
    const int up = ARM[side][1];
    for (int i = 2; i < 5; i++)
        body.turn[ARM[side][i]] = then(from(like.turn[ARM[side][i]], like.turn[up]), body.turn[up]);
}

void turns(Body &body, int first, const R &r)
{
    for (int i = 0; i < THIGH_R; i++)
    {
        int up = i;
        while (up > first)
            up = ABOVE[up];
        if (up == first)
            body.turn[i] = then(body.turn[i], r);
    }
}
} // namespace ror15::poses
