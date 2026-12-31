/* Our own models: mods/ror15/models/NAME.mdl takes the place of the game's NAME, picture and shape. The moves stay the disc's own.
 * tools/models.py writes such a file from one that Blender saved. */
#include "ror15/home.h"
#include "ror15/ror15.h"

#include "bed/bedpfh.h"
#include "utl/utlmisc.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace ror15
{
namespace
{
/* In the project; without one, beside the file with the numbers. */
std::string folder()
{
    if (const char *project = home::setting("ROR15_PROJECT"); project != nullptr && *project != '\0')
        return std::string(project) + "/mods/ror15/models/";
    const char *feelFile = home::setting("ROR15_FEEL");
    if (feelFile == nullptr)
        return "";
    const std::string path = feelFile;
    const size_t      cut = path.find_last_of("/\\");
    return (cut == std::string::npos ? std::string(".") : path.substr(0, cut)) + "/models/";
}

std::vector<unsigned char> whole(const std::string &path)
{
    std::vector<unsigned char> data;
    if (std::FILE *file = std::fopen(path.c_str(), "rb"); file != nullptr)
    {
        unsigned char some[65536];
        for (size_t n; (n = std::fread(some, 1, sizeof(some), file)) > 0;)
            data.insert(data.end(), some, some + n);
        std::fclose(file);
    }
    return data;
}

} // namespace

std::vector<unsigned char> ownFile(const char *name)
{
    const std::string where = folder();                         /* .../models/: a folder that needn't be there */
    return where.empty() ? std::vector<unsigned char>() : whole(where.substr(0, where.size() - 7) + name);
}

namespace
{
/* A pack of a picture pack and a model, all inside the file? */
bool sound(const std::vector<unsigned char> &data)
{
    if (data.size() < 0x40 || std::memcmp(data.data(), "RTPK", 4) != 0)
        return false;
    const BedPfh pack(data.data());
    if (pack.getNumFile() < 2 || pack.m_size == nullptr || pack.m_offset == nullptr)
        return false;
    for (int i = 0; i < 2; i++)
        if (pack.m_offset[i] < 0x20 || pack.m_size[i] < 0x20 || (size_t)pack.m_offset[i] + (size_t)pack.m_size[i] > data.size())
            return false;
    return std::memcmp(data.data() + pack.m_offset[0], "RTPK", 4) == 0 && std::memcmp(data.data() + pack.m_offset[1], "I3D_BIN", 8) == 0;
}
std::set<std::string> s_taken;
} // namespace

bool ownModelTaken(const char *name)
{
    return s_taken.count(name) != 0;
}

void *ownModel(const char *name, void *disc)
{
    if (name != nullptr)
        s_taken.erase(name);
    static const std::string s_folder = folder();
    if (s_folder.empty() || name == nullptr || disc == nullptr)
        return disc;
    const std::vector<unsigned char> own = whole(s_folder + name + ".mdl");
    if (own.empty())
        return disc;
    if (!sound(own))
    {
        std::fprintf(stderr, "ror15model %s: our file is broken, the disc's own is used\n", name);
        return disc;
    }
    const BedPfh pack(disc);
    const void  *old = pack.getNumFile() > 1 ? pack.getFile(1) : nullptr;
    const bool   moves = old != nullptr && std::memcmp(old, "RTPK", 4) == 0;
    const int    rest = moves ? BedPfh(old).getTotalSize() : 0;                 /* the outer pack has no sizes; this one knows its own */
    const int    head = 0x40, middle = ((int)own.size() + 63) / 64 * 64;
    auto        *to = (unsigned char *)g_utlMemory.alloc(head + middle + (rest + 63) / 64 * 64, 1);
    if (to == nullptr)
    {
        std::fprintf(stderr, "ror15model %s: no room for our file, the disc's own is used\n", name);
        return disc;
    }
    std::memset(to, 0, (size_t)(head + middle));
    BedPfhHead top = {};
    top.m_id = 0x4b505452;                          /* "RTPK" */
    top.m_total_size = head + middle + rest;
    top.m_flags = (short)0x8003;                    /* sizes, places, names */
    top.m_num_file = moves ? 2 : 1;
    std::memcpy(to, &top, sizeof(top));
    const int count = top.m_num_file, table[4] = { (int)own.size(), moves ? rest : head, moves ? head : 0, head + middle };
    std::memcpy(to + 0x20, table, (size_t)(count * 8));
    std::memcpy(to + 0x20 + count * 8, "mdl\0MOT", 8);
    std::memcpy(to + head, own.data(), own.size());
    if (moves)
        std::memcpy(to + head + middle, old, (size_t)rest);
    g_utlMemory.free(disc);
    s_taken.insert(name);
    std::fprintf(stderr, "ror15model %s: our own, %d kB%s\n", name, (int)own.size() >> 10, moves ? "" : ", without moves");
    return to;
}

} // namespace ror15
