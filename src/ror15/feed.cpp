/* The picture of a hidden game, for whoever wants to look at it from outside (tools/films.py).
 *
 * ROR15_FEED names a file in shared memory that whoever looks has made: a header and room for three pictures, 1280x720, four bytes a
 * pixel. He keeps writing the time into it while he watches; without that nothing is copied here. The three
 * places take turns, so the one that is being read is never written to. */
#include "ror15/ror15.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>

#if defined(__linux__)
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace ror15
{
#if defined(__linux__)
namespace
{
constexpr size_t PICTURE = (size_t)FEED_WIDTH * FEED_HEIGHT * 4, HEAD = 4096, PLACES = 3, WHOLE = HEAD + PLACES * PICTURE;
constexpr int64_t SECOND = 1000000000;

struct Head                                 /* tools/films.py knows this layout too */
{
    char                  magic[8];         /* "ROR15FD1" */
    std::atomic<int64_t>  wanted;           /* CLOCK_MONOTONIC, ns: when somebody last asked */
    std::atomic<uint64_t> count;            /* pictures so far; the newest is in place (count - 1) % 3 */
    std::atomic<int64_t>  drawn;            /* when the newest one came */
    std::atomic<int64_t>  owner;            /* the process that opened it last: two games at once would flicker */
    std::atomic<uint64_t> beats;            /* pictures of the game itself so far; the newest is beat[(beats - 1) % BEATS] */
    struct { float gap, work; } beat[FEED_BEATS];       /* ms: since the one before, and the game's own work on it */
    std::atomic<uint64_t> once;             /* somebody wants single pictures: until so many have come */
};
static_assert(offsetof(Head, beats) == 40 && sizeof(Head) <= HEAD && std::atomic<int64_t>::is_always_lock_free);

unsigned char *s_map;
int64_t        s_looked;

int64_t now()
{
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * SECOND + t.tv_nsec;
}

void open(const char *path)
{
    const int   file = ::open(path, O_RDWR | O_CLOEXEC | O_NOFOLLOW);
    struct stat is{};
    if (file < 0)
        return;
    if (fstat(file, &is) == 0 && S_ISREG(is.st_mode) && is.st_uid == getuid() && (size_t)is.st_size == WHOLE)
    {
        void *map = mmap(nullptr, WHOLE, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
        if (map != MAP_FAILED && std::memcmp(map, "ROR15FD1", 8) == 0)
        {
            s_map = (unsigned char *)map;
            ((Head *)s_map)->owner.store(getpid());
        }
        else if (map != MAP_FAILED)
            munmap(map, WHOLE);
    }
    close(file);
}
} // namespace

static bool asked(int64_t t)
{
    const Head &head = *(const Head *)s_map;
    return t - head.wanted.load() < 3 * SECOND || head.once.load() > head.count.load();
}

bool feedWanted()
{
    static const char *const path = std::getenv("ROR15_FEED");
    if (path == nullptr || path[0] == '\0')
        return false;
    const int64_t t = now();
    if (s_map != nullptr && ((Head *)s_map)->owner.load() != getpid() && ((Head *)s_map)->owner.load() != 0)
        return false;                       /* a newer game draws here now */
    if (s_map != nullptr && asked(t))
        return true;
    if (t - s_looked < SECOND)
        return false;
    s_looked = t;                           /* nobody watches, or somebody began again with a new file */
    if (s_map != nullptr)
        munmap(s_map, WHOLE);
    s_map = nullptr;
    open(path);
    return s_map != nullptr && asked(t);
}

void feedPicture(const void *pixels)
{
    if (s_map == nullptr || ((Head *)s_map)->owner.load() != getpid())
        return;
    Head          &head = *(Head *)s_map;
    const uint64_t count = head.count.load();
    std::memcpy(s_map + HEAD + (size_t)(count % PLACES) * PICTURE, pixels, PICTURE);
    head.drawn.store(now());
    head.count.store(count + 1);
    watchSeen(pixels);
}

void feedBeat(float gap, float work)
{
    if (s_map == nullptr || ((Head *)s_map)->owner.load() != getpid())
        return;
    Head          &head = *(Head *)s_map;
    const uint64_t n = head.beats.load();
    head.beat[n % FEED_BEATS] = { gap, work };
    head.beats.store(n + 1);
}
#else
bool feedWanted() { return false; }
void feedPicture(const void *) {}
void feedBeat(float, float) {}
#endif
} // namespace ror15
