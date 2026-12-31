/* An image of the disc, read as a folder: image.h.
 *
 * A DVD of the PlayStation 2 is an ISO 9660 one: sector 16 says where the first folder lies, and every folder is a list of names with place and size. All of it is read
 * once. A file is then a window on the image, opened anew for each reader, so that two threads never move the same place. */
#include "ror15/image.h"

#include <SDL3/SDL_iostream.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <system_error>
#include <vector>

namespace ror15::image
{
namespace
{
namespace fs = std::filesystem;
constexpr std::uint32_t SECTOR = 2048;
constexpr std::size_t   MOST_FILES = 100000;
constexpr std::uint32_t MOST_FOLDER = 16u << 20;

struct Piece
{
    std::uint64_t from = 0, size = 0;
};
struct Disc
{
    std::map<std::string, Piece> files;         /* "data/ch/chara.rpk" */
    std::set<std::string>        folders;       /* "data/ch" */
    std::string                  program;
    fs::file_time_type           when;
};

std::string small(std::string words)
{
    std::transform(words.begin(), words.end(), words.begin(), [](unsigned char c) { return c == '\\' ? '/' : (char)(c >= 'A' && c <= 'Z' ? c + 32 : c); });
    return words;
}

std::string without(std::string path)           /* no / at its end */
{
    while (path.size() > 1 && (path.back() == '/' || path.back() == '\\'))
        path.pop_back();
    return path;
}

std::uint32_t number(const unsigned char *b)
{
    return (std::uint32_t)b[0] | (std::uint32_t)b[1] << 8 | (std::uint32_t)b[2] << 16 | (std::uint32_t)b[3] << 24;
}

bool reads(SDL_IOStream *io, std::uint64_t from, void *to, std::size_t size)
{
    if (SDL_SeekIO(io, (Sint64)from, SDL_IO_SEEK_SET) < 0)
        return false;
    for (std::size_t got = 0; got < size;)
    {
        const std::size_t more = SDL_ReadIO(io, (char *)to + got, size - got);
        if (more == 0)
            return false;
        got += more;
    }
    return true;
}

/* One folder and all below it. A broken image may name itself as its own folder: each place is read once. */
void lists(SDL_IOStream *io, std::uint64_t whole, const std::string &name, std::uint32_t at, std::uint32_t size, std::set<std::uint32_t> *seen, Disc *disc)
{
    if (size == 0 || size > MOST_FOLDER || !seen->insert(at).second || (std::uint64_t)at * SECTOR + size > whole)
        return;
    std::vector<unsigned char> b(size);
    if (!reads(io, (std::uint64_t)at * SECTOR, b.data(), size))
        return;
    for (std::size_t p = 0; p + 34 <= size && disc->files.size() < MOST_FILES;)
    {
        const std::size_t length = b[p];
        if (length == 0)                        /* the rest of this sector is empty */
        {
            p = (p / SECTOR + 1) * SECTOR;
            continue;
        }
        const std::size_t letters = b[p + 32];
        if (length < 34 || p + length > size || 33 + letters > length)
            return;
        std::string         word(reinterpret_cast<const char *>(&b[p + 33]), letters);
        const std::uint32_t from = number(&b[p + 2]), bytes = number(&b[p + 10]);
        const bool          folder = (b[p + 25] & 2) != 0;
        p += length;
        if (letters == 1 && (word[0] == 0 || word[0] == 1))     /* itself, and the one above */
            continue;
        word = word.substr(0, word.find(';'));
        if (!word.empty() && word.back() == '.')
            word.pop_back();
        if (word.empty() || word.find('/') != std::string::npos)
            continue;
        const std::string path = name.empty() ? small(word) : name + "/" + small(word);
        if (folder)
        {
            disc->folders.insert(path);
            lists(io, whole, path, from, bytes, seen, disc);
        }
        else if (const std::uint64_t place = (std::uint64_t)from * SECTOR; place + bytes <= whole)
        {
            disc->files[path] = { place, bytes };
            if (name.empty() && word.size() == 11 && (word[0] == 'S' || word[0] == 's') && word[4] == '_' && word[8] == '.' && (disc->program.empty() || path == "slus_214.48"))
            {
                std::transform(word.begin(), word.end(), word.begin(), [](unsigned char c) { return (char)(c >= 'a' && c <= 'z' ? c - 32 : c); });
                disc->program = word;
            }
        }
    }
}

std::mutex                                   s_lock;
std::map<std::string, std::shared_ptr<Disc>> s_discs;           /* those that were asked for, by their path */

std::shared_ptr<const Disc> known(const std::string &file)
{
    std::error_code ec;
    if (!fs::is_regular_file(file, ec))
        return nullptr;
    const auto                        when = fs::last_write_time(file, ec);
    const std::lock_guard<std::mutex> guard(s_lock);
    if (const auto it = s_discs.find(file); it != s_discs.end() && it->second->when == when)
        return it->second;
    SDL_IOStream *io = SDL_IOFromFile(file.c_str(), "rb");
    if (io == nullptr)
        return nullptr;
    unsigned char       b[SECTOR];
    auto                disc = std::make_shared<Disc>();
    const std::uint64_t whole = (std::uint64_t)std::max<Sint64>(SDL_GetIOSize(io), 0);
    const bool          good = reads(io, 16u * SECTOR, b, sizeof(b)) && b[0] == 1 && std::memcmp(b + 1, "CD001", 5) == 0;
    disc->when = when;
    if (good)
    {
        std::set<std::uint32_t> seen;
        lists(io, whole, "", number(b + 156 + 2), number(b + 156 + 10), &seen, disc.get());
    }
    SDL_CloseIO(io);
    if (!good)
        return nullptr;
    s_discs[file] = disc;
    return disc;
}

/* "/games/Rose.iso/DATA/X" in two, when an image that was asked for before is the first part. */
std::shared_ptr<const Disc> splits(const std::string &path, std::string *file, std::string *rest)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    for (const auto &[name, disc] : s_discs)
        if (path.size() > name.size() && (path[name.size()] == '/' || path[name.size()] == '\\') && path.compare(0, name.size(), name) == 0)
        {
            std::string word;
            rest->clear();
            for (const char c : small(path.substr(name.size() + 1)) + "/")      /* no empty steps and no "." */
            {
                if (c != '/')
                {
                    word += c;
                    continue;
                }
                if (!word.empty() && word != ".")
                    *rest += (rest->empty() ? "" : "/") + word;
                word.clear();
            }
            *rest = rest->substr(0, rest->find(';'));
            *file = name;
            return disc;
        }
    return nullptr;
}

struct Window
{
    SDL_IOStream *io = nullptr;
    Sint64        from = 0, size = 0, at = 0;
};

Sint64 SDLCALL sizeOf(void *is)
{
    return static_cast<Window *>(is)->size;
}

Sint64 SDLCALL seeks(void *is, Sint64 by, SDL_IOWhence whence)
{
    Window      *w = static_cast<Window *>(is);
    const Sint64 to = (whence == SDL_IO_SEEK_CUR ? w->at : whence == SDL_IO_SEEK_END ? w->size : 0) + by;
    if (to < 0)
        return -1;
    return w->at = to;
}

std::size_t SDLCALL gives(void *is, void *to, std::size_t size, SDL_IOStatus *status)
{
    Window           *w = static_cast<Window *>(is);
    const Sint64      left = std::max<Sint64>(w->size - w->at, 0);
    const std::size_t most = (std::size_t)std::min<std::uint64_t>(size, (std::uint64_t)left);
    if (most == 0)
    {
        *status = SDL_IO_STATUS_EOF;
        return 0;
    }
    if (SDL_SeekIO(w->io, w->from + w->at, SDL_IO_SEEK_SET) < 0)
    {
        *status = SDL_IO_STATUS_ERROR;
        return 0;
    }
    const std::size_t got = SDL_ReadIO(w->io, to, most);
    if (got == 0)
        *status = SDL_IO_STATUS_ERROR;
    w->at += (Sint64)got;
    return got;
}

bool SDLCALL shuts(void *is)
{
    Window    *w = static_cast<Window *>(is);
    const bool good = SDL_CloseIO(w->io);
    delete w;
    return good;
}
} // namespace

Is looks(const std::string &file)
{
    const std::string path = without(file);
    if (known(path) != nullptr)
        return Is::DISC;
    std::error_code ec;
    if (!fs::is_regular_file(path, ec))
        return Is::NOTHING;
    if (SDL_IOStream *io = SDL_IOFromFile(path.c_str(), "rb"))
    {
        static constexpr unsigned char SYNC[12] = { 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0 };
        unsigned char                  b[12] = {};
        const bool                     raw = reads(io, 0, b, sizeof(b)) && std::memcmp(b, SYNC, sizeof(b)) == 0;
        SDL_CloseIO(io);
        if (raw)
            return Is::RAW;
        for (const char *begins : { "MComprHD", "CISO", "ZISO", "PK\3\4", "7z\xBC\xAF", "Rar!", "\x1f\x8b" })
            if (std::memcmp(b, begins, std::strlen(begins)) == 0)
                return Is::PACKED;
    }
    return Is::NOTHING;
}

bool has(const std::string &path)
{
    std::string file, rest;
    const auto  disc = splits(path, &file, &rest);
    return disc != nullptr && (rest.empty() || disc->folders.count(rest) != 0);
}

SDL_IOStream *open(const char *path, const char *mode)
{
    std::string file, rest;
    const auto  disc = splits(path, &file, &rest);
    if (disc == nullptr)
        return SDL_IOFromFile(path, mode);
    const auto it = disc->files.find(rest);
    if (it == disc->files.end() || std::strpbrk(mode, "wa+") != nullptr)
    {
        SDL_SetError("not in the image: %s", rest.c_str());
        return nullptr;
    }
    auto w = std::make_unique<Window>();
    w->io = SDL_IOFromFile(file.c_str(), "rb");
    if (w->io == nullptr)
        return nullptr;
    w->from = (Sint64)it->second.from;
    w->size = (Sint64)it->second.size;
    SDL_IOStreamInterface does;
    SDL_INIT_INTERFACE(&does);
    does.size = sizeOf;
    does.seek = seeks;
    does.read = gives;
    does.close = shuts;
    SDL_IOStream *out = SDL_OpenIO(&does, w.get());
    if (out == nullptr)
        SDL_CloseIO(w->io);
    else
        w.release();                            /* shuts() lets it go */
    return out;
}

std::string program(const std::string &file)
{
    const auto disc = known(without(file));
    return disc != nullptr ? disc->program : std::string();
}

std::string within(const std::string &folder)
{
    std::string     found;
    std::error_code ec;
    for (fs::directory_iterator it(folder, ec), none; !ec && it != none; it.increment(ec))
        if (small(it->path().extension().string()) == ".iso" && known(it->path().generic_string()) != nullptr)
        {
            if (!found.empty())
                return {};
            found = it->path().generic_string();
        }
    return found;
}

std::string part(const char *path, std::uint64_t from, std::size_t size)
{
    std::string   out;
    SDL_IOStream *io = open(path, "rb");
    if (io == nullptr)
        return out;
    const Sint64 whole = SDL_GetIOSize(io);
    if (whole > 0 && from < (std::uint64_t)whole)
    {
        out.resize((std::size_t)std::min<std::uint64_t>(size, (std::uint64_t)whole - from));
        if (!reads(io, from, out.data(), out.size()))
            out.clear();
    }
    SDL_CloseIO(io);
    return out;
}
} // namespace ror15::image
