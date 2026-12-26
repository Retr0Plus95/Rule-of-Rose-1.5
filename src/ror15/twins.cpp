/* A name of its own for every picture of its own (twins.h). The names stand several times in a room's file: with the pictures, in the model's list, and with every
 * layer of its materials. All of it is our own copy in the memory, so they are changed there, by one letter. */
#include "ror15/twins.h"

#include "ror15/feel.h"

#include "bed/bedpfh.h"
#include "dog/dogtexinfo.h"
#include "i3d/i3rmodel.h"
#include "i3d/i3rroot.h"
#include "utl/utltm2.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace ror15::twins
{
namespace
{
std::vector<float> s_nodes, s_spins;                            /* the last sky: how far its parts had turned, and how fast each does */
int        s_beside;
const bool s_log = std::getenv("ROR15_LOG") != nullptr;

/* In the model: in its list of names, and once more with every layer of every material. */
void namesIn(I3rRoot *model, const char *name, char letter)
{
    std::vector<char *> found;
    if (const int no = i3rGetTexIndexByName(model, name); no >= 0)
        found.push_back(const_cast<char *>(i3rGetTexName(model, no)));
    const I3rItem &mats = model->m_item.getChildren()[0];
    for (unsigned i = 0; i < mats.getNumChild(); i++)
    {
        const I3rItem &layers = mats.getChildren()[i].getChildren()[0];
        for (unsigned j = 0; j < layers.getNumChild(); j++)
            if (auto *its = const_cast<char *>(static_cast<const char *>(i3rPtr(&static_cast<const I3rLayerData *>(layers.getChildren()[j].getData())->m_tex_name))); its != nullptr && std::strcmp(its, name) == 0)
                found.push_back(its);
    }
    for (char *its : found)                                     /* the same letters may be meant several times */
        *its = letter;
}
} // namespace

Beside::Beside() { s_beside++; }
Beside::~Beside() { s_beside--; }

bool asks() { return s_beside > 0; }

void renames(const DogTexInfo &has, const BedPfh &textures, I3rRoot *model)
{
    const int   all = textures.getNumFile();
    const char *name = textures.m_name;
    int         own = 0;
    for (int i = 0; name != nullptr && i < all; i++, name += std::strlen(name) + 1)
    {
        const int there = has.find(name);
        if (there < 0 || name[0] == '\0')
            continue;
        const void *mine = const_cast<BedPfh &>(textures).getFile(i), *its = has.m_tex_data[there].m_tm2;
        const int   size = utlTm2GetSize(mine);
        if (mine == nullptr || its == nullptr || (size == utlTm2GetSize(its) && std::memcmp(mine, its, (std::size_t)size) == 0))
            continue;                                           /* the same picture: once is enough */
        char      *letter = const_cast<char *>(name);
        const char was = *letter;
        for (char other = '!'; other < '~'; other++)
        {
            *letter = other;
            if (has.find(name) < 0)
                break;
        }
        const char now = *letter;
        *letter = was;
        namesIn(model, name, now);
        *letter = now;
        own++;
        if (s_log && own <= 3)
            std::fprintf(stderr, "ror15twins %c%s is another picture here\n", was, name + 1);
    }
    if (s_log && own > 0)
        std::fprintf(stderr, "ror15twins %d of %d pictures have a name that stands for another one\n", own, all);
}

void skyGoes(const float (*nodes)[4][4], const float *spins, int count)
{
    if (nodes == nullptr || spins == nullptr || count <= 0)
        return;
    s_nodes.assign(&nodes[0][0][0], &nodes[0][0][0] + (std::size_t)count * 16);
    s_spins.assign(spins, spins + count);
}

void skyComes(float (*nodes)[4][4], const float *spins, int count)
{
    if (feel().door_view != 0.0f && nodes != nullptr && spins != nullptr && count == (int)s_spins.size() && std::equal(s_spins.begin(), s_spins.end(), spins))
        std::copy(s_nodes.begin(), s_nodes.end(), &nodes[0][0][0]);
}
} // namespace ror15::twins
