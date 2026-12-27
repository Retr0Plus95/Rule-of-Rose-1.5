/* What she wears (dress.h). Her body of 2006 stays as it is; only the light on its cloth has another colour. So nothing of the disc is copied or changed. */
#include "ror15/dress.h"

#include "ror15/feel.h"
#include "ror15/ror15.h"

#include "dog/dogactor.h"
#include "mag/magsystem.h"

#include <algorithm>
#include <vector>

namespace ror15::dress
{
const void *drawing;

namespace
{
struct Row
{
    std::string      name;
    int              body = 0;                                  /* only her usual one so far: another body needs its own bones for every move she has */
    float            colour[3] = { 1.0f, 1.0f, 1.0f };
    std::vector<int> cloth;
};
std::vector<Row> s_rows;
std::string      s_name;
Row              s_worn;                                        /* a copy: the picture is drawn while the file may be read anew */
} // namespace

void clears() { s_rows.clear(); }

bool reads(std::istringstream &in)
{
    Row r;
    if (!(in >> r.name >> r.body >> r.colour[0] >> r.colour[1] >> r.colour[2]) || r.body != 0)
        return false;
    for (int one; in >> one;)
        r.cloth.push_back(one);
    s_rows.push_back(r);
    return !r.cloth.empty();
}

void wears(const std::string &name)
{
    const auto known = std::find_if(s_rows.begin(), s_rows.end(), [&](const Row &r) { return r.name == name; });
    s_name = known != s_rows.end() ? name : "";
    if (known != s_rows.end())
        s_worn = *known;
}

std::string now() { return s_name.empty() || feel().own_dress == 0.0f || sceneRuns() ? "usual" : s_name; }

const void *of(const void *root)
{
    const DogActor *her = g_magSystem.m_scene.m_pc.m_actor;
    return !s_name.empty() && her != nullptr && root == her->m_i3r_root && feel().own_dress != 0.0f && !sceneRuns() ? &s_worn : nullptr;
}

const float *dyes(int material)
{
    const Row *r = (const Row *)drawing;
    return r != nullptr && std::find(r->cloth.begin(), r->cloth.end(), material) != r->cloth.end() ? r->colour : nullptr;
}
} // namespace ror15::dress
