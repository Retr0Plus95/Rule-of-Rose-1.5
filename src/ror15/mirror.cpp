/* In a mirror she is a picture, nothing more (mirror.h). */
#include "ror15/mirror.h"
#include "ror15/feel.h"

#include <cstring>
#include <vector>

#include "dog/dogactor.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"
#include "mag/magsystem.h"

namespace ror15::mirror
{
namespace
{
bool               s_on;
std::vector<float> s_pose;
} // namespace

bool on() { return s_on; }

Guard::Guard() { s_on = true; }
Guard::~Guard() { s_on = false; }

void keeps(DogActor *who)
{
    s_pose.clear();
    if (!s_on || feel().own_moves == 0.0f || who != g_magSystem.m_scene.m_pc.m_actor || who->getModelMatrix() == nullptr)
        return;
    const float *pose = &who->getModelMatrix()[0][0][0];
    s_pose.assign(pose, pose + (std::size_t)who->m_i3r_root->m_item.getChildren()[3].getNumChild() * 16);
}

void gives(DogActor *who)
{
    if (!s_pose.empty())
        std::memcpy(&who->getModelMatrix()[0][0][0], s_pose.data(), s_pose.size() * sizeof(float));
    s_pose.clear();
}
} // namespace ror15::mirror
