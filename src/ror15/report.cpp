/* The page of facts of a mark (no ROM counterpart): ID.facts beside ID.sav. A line is "name<tab>words"; tools/wrong.py makes one readable page of it.
 *
 * It costs something only at the press, while the game stands. Everything the quick tests can ask for is in it (askFacts), so whoever looks for the
 * cause later has the numbers of that very step and not those of a run that is only like it. */
#include "ror15/report.h"
#include "ror15/ask.h"
#include "ror15/debug.h"
#include "ror15/feel.h"
#include "ror15/furnish.h"
#include "ror15/hits.h"
#include "ror15/home.h"
#include "ror15/moments.h"
#include "ror15/ror15.h"
#include "ror15/ui/ui.h"

#include "game/gamman.h"

#include "rosepan/rendering/rosepan_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#if defined(__linux__)
#include <sys/stat.h>
#else
#include <SDL3/SDL_filesystem.h>
#endif

namespace ror15::report
{
namespace fs = std::filesystem;

/* tools/build.py writes it beside the program: the commit, how many files were changed since, and when the program was built. It is read once, at
 * the start of the game: a newer build may lie there by the time something is marked. */
const std::string &version()
{
    static const std::string s_words = [] {
#if defined(__linux__)
        std::error_code ec;
        const fs::path  program = fs::read_symlink("/proc/self/exe", ec);
        std::ifstream   in(program.parent_path() / "version.txt");
        std::string     commit;
        long long       changed = 0, built = 0;
        struct stat     is = {};
        if (!(in >> commit >> changed >> built) || stat(program.c_str(), &is) != 0 || (!home::player() && std::llabs((long long)is.st_mtime - built) > 2))     /* in a download its times say nothing */
            return std::string("unknown: it wasn't built by tools/build.py");
#else                                                       /* a download: the file came with the program, its times say nothing */
        const char     *beside = SDL_GetBasePath();
        std::ifstream   in(fs::path(beside != nullptr ? beside : "") / "version.txt");
        std::string     commit;
        long long       changed = 0;
        if (!(in >> commit >> changed))
            return std::string("unknown: no version.txt beside the program");
#endif
        return commit + (changed > 0 ? ", " + std::to_string(changed) + " files changed since" : ", nothing changed since");
    }();
    return s_words;
}

namespace
{
/* The end of the game's own log, when it goes into a file. What is written at every step says nothing here and would be all of it. */
std::deque<std::string> logEnds(std::size_t many)
{
    std::deque<std::string> last;
    std::error_code         ec;
    if (!fs::is_regular_file("/proc/self/fd/2", ec))
        return last;
    std::fflush(stderr);
    std::ifstream in("/proc/self/fd/2");
    in.seekg(0, std::ios::end);
    in.seekg(std::max<long long>(0, (long long)in.tellg() - 400000));
    for (std::string line; std::getline(in, line);)
    {
        static constexpr const char *OFTEN[] = { "ror15limbs", "ror15looks", "ror15cam ", "ror15pic", "ror15move ", "ror15dice", "ror15step", "ror15film", "ror15ask" };
        const bool                   each = std::any_of(std::begin(OFTEN), std::end(OFTEN), [&](const char *name) { return line.rfind(name, 0) == 0; });
        if (each || line.empty())
            continue;
        const auto same = [&](const std::string &other) { return other.compare(0, other.find(' '), line, 0, line.find(' ')) == 0; };
        if (last.size() >= 3 && std::all_of(last.end() - 3, last.end(), same))         /* a row of one kind: its last three are enough */
            last.erase(last.end() - 3);
        last.push_back(line.substr(0, 220));
        if (last.size() > many)
            last.pop_front();
    }
    return last;
}

float apart(ImVec2 p, ImVec2 a, ImVec2 b)
{
    const float x = b.x - a.x, y = b.y - a.y, all = x * x + y * y, t = all > 0.0f ? std::clamp(((p.x - a.x) * x + (p.y - a.y) * y) / all, 0.0f, 1.0f) : 0.0f;
    return std::hypot(p.x - a.x - x * t, p.y - a.y - y * t);
}
} // namespace

std::string under(float x, float y, float *place)
{
    ImVec2 a, b;
    ui::picture(&a, &b);
    const ImVec2 p(a.x + x * (b.x - a.x), a.y + y * (b.y - a.y));
    const float *eye = viewAt();
    std::string  best = "the room";
    float        nearest = 1e9f;
    /* a round piece from one point to the other, so thick: does the point lie on it, and is it before what was found? */
    const auto on = [&](const float *from, const float *to, float thick, const std::string &words) {
        ImVec2      c, d, side;
        const float up[3] = { from[0], from[1] - thick, from[2] };
        const float far = std::hypot((from[0] + to[0]) * 0.5f - eye[0], (from[1] + to[1]) * 0.5f - eye[1], (from[2] + to[2]) * 0.5f - eye[2]);
        if (far >= nearest || !debug::onScreen(from, a, b, &c) || !debug::onScreen(to, a, b, &d) || !debug::onScreen(up, a, b, &side) ||
            apart(p, c, d) > std::hypot(side.x - c.x, side.y - c.y) + (b.y - a.y) * 0.006f)
            return;
        nearest = far;
        best = words;
        for (int i = 0; place != nullptr && i < 3; i++)
            place[i] = (from[i] + to[i]) * 0.5f;
    };
    for (const debug::Thing &t : debug::things())
    {
        if (t.kind == debug::Thing::SHE || t.kind == debug::Thing::ENEMY)
        {
            const std::string whose = t.kind == debug::Thing::SHE ? "her " : t.name + ", its ";
            for (const hits::Bone &bone : hits::body(g_gamMan.getActorNo(t.oid), 1.0f))
                on(bone.a, bone.b, bone.radius, whose + hits::partOf(t.oid, bone.node));
            continue;
        }
        const bool  door = t.kind == debug::Thing::DOOR;
        const float low[3] = { t.at[0], t.at[1] - (door ? 45.0f : 8.0f), t.at[2] }, high[3] = { t.at[0], t.at[1] - (door ? 165.0f : 9.0f), t.at[2] };
        on(low, high, door ? 48.0f : 18.0f, t.name);
    }
    if (place != nullptr && best == "the room")
    {
        float at[4], way[3];
        fromClip((x - 0.5f) * 2.0f, (y - 0.5f) * 2.0f, at);
        for (int i = 0; i < 3; i++)
            way[i] = at[i] - eye[i];
        const float far = std::hypot(way[0], way[1], way[2]);
        for (float &v : way)
            v /= std::max(far, 0.01f);
        const furnish::Hit hit = furnish::look(eye, way);
        for (int i = 0; i < 3; i++)
            place[i] = hit.kind != furnish::Hit::NOTHING ? hit.at[i] : eye[i] + way[i] * 200.0f;
    }
    return best;
}

void write(const std::string &id)
{
    if (id.empty())
        return;
    std::ofstream out(moments::fileOf(id, ".facts"));
    int           wide = 0, high = 0;
    RosePan_RendererGetRenderSize(&wide, &high);
    out << "game\t" << version() << "\npicture\t" << wide << " x " << high << "\npace\t" << paceLately(10.0) << '\n';
    for (const auto &[name, words] : askFacts())
        out << "fact\t" << name << '\t' << words << '\n';
    for (const debug::Thing &t : debug::things())
    {
        static constexpr const char *KINDS[] = { "she", "enemy", "door", "thing" };
        out << KINDS[t.kind] << '\t' << t.name;
        for (const auto &[name, words] : t.facts)
            out << '\t' << name << ": " << words;
        out << '\n';
    }
    std::istringstream unusual(feelUnusual());
    for (std::string line; std::getline(unusual, line);)
        out << "switch\t" << line << '\n';
    for (const std::string &line : logEnds(40))
        out << "log\t" << line << '\n';
}

void ring(const std::string &id, const Ring &r)
{
    if (id.empty())
        return;
    char words[96];
    std::snprintf(words, sizeof(words), "ring\t%.4f %.4f %.4f %.4f\n", (double)r.x, (double)r.y, (double)r.wide, (double)r.high);
    std::ofstream(moments::fileOf(id, ".facts"), std::ios::app) << words << "under\t" << under(r.x, r.y) << '\n';
}

const Spot &spot(const std::string &id)
{
    static std::map<std::string, std::pair<fs::file_time_type, Spot>> s_known;
    std::error_code    ec;
    const std::string  file = moments::fileOf(id, ".facts");
    const auto         when = fs::last_write_time(file, ec);
    auto              &[time, spot] = s_known[id];
    if (ec || when == time)
        return spot;
    time = when;
    spot = Spot();
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);)
    {
        if (line.rfind("ring\t", 0) == 0)
            std::istringstream(line.substr(5)) >> spot.ring.x >> spot.ring.y >> spot.ring.wide >> spot.ring.high;
        else if (line.rfind("fact\troom\t", 0) == 0)
            spot.room = std::atoi(line.c_str() + 10);
        else if (line.rfind("fact\tchapter\t", 0) == 0)
            spot.chapter = std::atoi(line.c_str() + 13);
        else if (line.rfind("here\t", 0) == 0)          /* tools/wrong.py writes it */
        {
            spot.there = Ring();
            std::istringstream(line.substr(5)) >> spot.before >> spot.there.x >> spot.there.y >> spot.there.wide >> spot.there.high;
        }
    }
    return spot;
}
} // namespace ror15::report
