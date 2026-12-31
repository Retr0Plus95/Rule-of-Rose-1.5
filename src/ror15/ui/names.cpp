/* What the game itself calls its rooms: "Headmaster's Room", "First Floor". Its table of all chapters (data/wrd/WRD.BIN, see
 * wrd/wrdsrv.h) is read once from the disc's files; the game keeps only the chapter that runs. */
#include "ror15/image.h"
#include "ror15/launcher.h"
#include "ror15/ui/ui.h"

#include "rosepan/io/rosepan_paths.h"
#include "wrd/wrdsrv.h"

#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>

namespace ror15::ui
{
namespace
{
struct Names
{
    std::string room, floor;
};
using Table = std::map<std::pair<int, int>, Names>;

template <typename T> T at(const std::string &b, size_t place)
{
    T value{};
    if (place + sizeof(T) <= b.size())
        std::memcpy(&value, b.data() + place, sizeof(T));
    return value;
}

std::string words(const std::string &b, size_t from, u_int place)
{
    if (place == 0 || from + place >= b.size())
        return "";
    const std::string all = b.c_str() + from + place;
    for (const char c : all)
        if ((unsigned char)c >= 0x80)           /* Japanese: this page's letters can't write it */
            return "";
    return all;
}

/* One chapter: its head, an index of the rooms, the rooms (0x40 bytes each). */
void readChapter(const std::string &b, size_t from, int stage, Table *out)
{
    const int index = at<int>(b, from + 8), rooms = at<int>(b, from + 12);
    if (index < 0 || index > 4096 || rooms < 0 || rooms > 4096)
        return;
    for (int i = 0; i < rooms; i++)
    {
        const size_t r = from + 0x10 + (size_t)((index + 3) / 4) * 0x10 + (size_t)i * 0x40;
        (*out)[{ stage, at<int>(b, r) }] = { words(b, from, at<u_int>(b, r + 0x10)), words(b, from, at<u_int>(b, r + 0x0c)) };
    }
}

/* The file: a pack of one entry for each chapter, named by its number. */
Table readAll()
{
    Table             out;
    char              file[1024];
    if (!RosePan_PathResolveData("data/wrd/WRD.BIN", file, sizeof(file)))
        return out;
    if (const std::string b = image::part(file, 0, 64u << 20); !b.empty())
    {
        const u_int       flags = at<u_short>(b, 10), count = at<u_short>(b, 14);
        if (b.compare(0, 4, "RTPK") != 0 || (flags & 0x8002) != 0x8002)
            return out;
        const size_t offsets = 0x20 + ((flags & 1) != 0 ? 4 * count : 0);
        size_t       names = offsets + 4 * count;
        for (u_int bit = 0x10; bit <= 0x200; bit <<= 1)
            names += (flags & bit) != 0 ? 2 * count : 0;
        for (u_int i = 0; i < count && names < b.size(); i++)
        {
            const std::string chapter = b.c_str() + names;
            names += chapter.size() + 1;
            if (!chapter.empty() && chapter.find_first_not_of("0123456789") == std::string::npos)
                readChapter(b, at<u_int>(b, offsets + 4 * i), std::atoi(chapter.c_str()), &out);
        }
    }
    return out;
}

const Names &names(int stage, int room)
{
    static const Table all = readAll();
    static const Names none;
    const auto         found = all.find({ stage, room });
    return found != all.end() ? found->second : none;
}
} // namespace

std::string roomTitle(int stage, int room)
{
    return names(stage, room).room;
}

std::string roomFloor(int stage, int room)
{
    return names(stage, room).floor;
}

std::string roomWords(int stage, int room)
{
    const std::string title = roomTitle(stage, room);
    if (launcher::on())                         /* who plays knows no numbers */
        return title.empty() ? "a place without a name" : title;
    return "room " + std::to_string(room) + (title.empty() ? "" : ", " + title);
}
} // namespace ror15::ui
