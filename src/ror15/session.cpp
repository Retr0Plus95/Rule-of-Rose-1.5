/* Sessions (no ROM counterpart). One folder for each time the game is open, with one file that only ever grows:
 *
 *     p <read> <pad>*<times>              the buttons, from this read on: as in tests/plays.tsv
 *     m <read> <right> <down>             the mouse turned the view so far in that step, radians
 *     e <read> <seconds> <what> <words> <x> <z>
 *
 * and beside it a start for every room she comes into: the game's own save image with her place, as moments.cpp makes them. A thread of its own writes,
 * every three seconds: when the game ends in the middle, no more than that is missing, and no step waits for the disk. */
#include "ror15/home.h"
#include "ror15/session.h"
#include "ror15/ask.h"
#include "ror15/feel.h"
#include "ror15/eyes.h"
#include "ror15/moments.h"
#include "ror15/ror15.h"

#include "game/gamman.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>

namespace ror15::session
{
namespace
{
namespace fs = std::filesystem;
constexpr int BYTES = 6;

/* The thread and what it has to write. It ends with the program, and writes the rest then. */
class Writer
{
public:
    void put(const std::string &line)
    {
        const std::lock_guard guard(m_lock);
        m_text += line;
        if (!m_thread.joinable())
            m_thread = std::thread([this] { run(); });
    }
    const fs::path &folder()
    {
        if (m_folder.empty())
        {
            const char       *own = std::getenv("ROR15_SESSIONS"), *last = home::setting("ROR15_LAST");
            const std::time_t now = std::time(nullptr);
            char              name[40];
            std::strftime(name, sizeof(name), "%Y-%m-%d %H-%M-%S", std::localtime(&now));
            m_folder = (own != nullptr ? fs::path(own) : fs::path(last != nullptr ? last : "").parent_path().parent_path() / "sessions") / name;
        }
        return m_folder;
    }
    ~Writer()
    {
        {
            const std::lock_guard guard(m_lock);
            m_ends = true;
        }
        m_wake.notify_all();
        if (m_thread.joinable())
            m_thread.join();
    }

private:
    void run()
    {
        std::error_code ec;
        fs::create_directories(m_folder, ec);
        std::ofstream out(m_folder / "session.txt", std::ios::app);
        for (bool ends = false; !ends;)
        {
            std::string text;
            {
                std::unique_lock guard(m_lock);
                m_wake.wait_for(guard, std::chrono::seconds(3), [this] { return m_ends; });
                ends = m_ends;
                text.swap(m_text);
            }
            out << text << std::flush;
        }
    }
    std::mutex              m_lock;
    std::condition_variable m_wake;
    std::thread             m_thread;
    std::string             m_text;
    fs::path                m_folder;
    bool                    m_ends = false;
};

Writer &writer()
{
    static Writer s_writer;
    return s_writer;
}

unsigned char s_pad[BYTES];
long          s_from = -1, s_reads;             /* since which read these buttons are down; how many there were */
int           s_flushed;
std::deque<std::string> s_lately;

void padLine()
{
    if (s_from < 0 || s_reads == s_from)
        return;
    char line[80];
    std::snprintf(line, sizeof(line), "p\t%ld\t%02x%02x%02x%02x%02x%02x*%ld\n", s_from, s_pad[0], s_pad[1], s_pad[2], s_pad[3], s_pad[4], s_pad[5], s_reads - s_from);
    writer().put(line);
    s_from = s_reads;
}
} // namespace

bool records()
{
    static const bool s_played = std::getenv("ROR15_SESSIONS") != nullptr || (home::setting("ROR15_LAST") != nullptr && std::getenv("ROR15_TESTER") == nullptr && std::getenv("ROR15_ASK") == nullptr);
    return s_played && feel().record_sessions != 0.0f;
}

void event(const char *what, const std::string &words)
{
    if (!records())
        return;
    const DogActor *her = g_gamMan.m_pcPtr != NULL ? g_magSystem.m_scene.m_pc.m_actor : nullptr;
    char            head[64], tail[48];
    std::snprintf(head, sizeof(head), "e\t%ld\t%.1f\t", moments::padReads(), (double)moments::padReads() / 30.0);
    std::snprintf(tail, sizeof(tail), "\t%.0f\t%.0f\n", her != nullptr ? her->m_trans[0] : 0.0f, her != nullptr ? her->m_trans[2] : 0.0f);
    writer().folder();
    writer().put(head + std::string(what) + "\t" + words + tail);
    s_lately.push_back(what + (words.empty() ? std::string() : " " + words));
    if (s_lately.size() > 12)
        s_lately.pop_front();
}

std::string lately()
{
    std::string all;
    for (const std::string &one : s_lately)
        all += (all.empty() ? "" : ", ") + one;
    return all.empty() ? "none" : all;
}

void pad(const unsigned char *report)
{
    if (!records())
    {
        s_from = -1;
        return;
    }
    writer().folder();
    s_reads = moments::padReads();
    if (s_from < 0)
    {
        std::memcpy(s_pad, report, BYTES);
        s_from = s_reads;
#if defined(__linux__)
        std::error_code ec;
        const auto      built = fs::last_write_time("/proc/self/exe", ec);
        event("begins", ec ? "" : std::to_string(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::file_clock::to_sys(built).time_since_epoch()).count()));
#else
        event("begins", "");
#endif
    }
    else if (std::memcmp(s_pad, report, BYTES) != 0 || ++s_flushed >= 90)        /* also when nothing changes: a game that ends has said how long it stood */
    {
        padLine();
        std::memcpy(s_pad, report, BYTES);
        s_from = s_reads;
        s_flushed = 0;
    }
}

void turned(float right, float down)
{
    if (!records() || s_from < 0)
        return;
    char line[64];
    std::snprintf(line, sizeof(line), "m\t%ld\t%.9g %.9g\n", s_reads, (double)right, (double)down);
    writer().put(line);
}

std::string here(long ago)
{
    if (!records() || s_from < 0)
        return "";
    char minute[24];
    std::snprintf(minute, sizeof(minute), " %.1f", (double)std::max(s_reads - ago, 0L) / 1800.0);
    return writer().folder().filename().string() + minute;
}

void took(int item)
{
    char words[16];
    std::snprintf(words, sizeof(words), "%x", item & 0xffff);
    event("took", words);
}

void step()
{
    if (!records() || moments::padReads() == 0)
        return;
    static int  s_chapter = -1, s_room = -1, s_life = -1;
    static bool s_wants, s_onPad;
    if (g_gamMan.m_wrdNo >= 0 && g_gamMan.m_chapter < 90 && (g_gamMan.m_chapter != s_chapter || g_gamMan.m_wrdNo != s_room))     /* 99: no chapter yet */
    {
        s_chapter = g_gamMan.m_chapter;
        s_room = g_gamMan.m_wrdNo;
        s_wants = true;
        s_life = -1;
        event("room", std::to_string(s_chapter) + ":" + std::to_string(s_room));
    }
    if (s_wants && moments::can())                      /* she stands in it and listens */
    {
        s_wants = false;
        const std::string id = "start-" + std::to_string(moments::padReads());
        if (moments::startPoint(writer().folder().string(), id))
            event("start", id);
    }
    u_short life = 0;
    if (g_gamMan.m_pcPtr != NULL)
    {
        g_gamMan.getPcParam(0x1b, &life);
        if (s_life > 0 && life < s_life)
            event(life == 0 ? "dies" : "hit", std::to_string(s_life - life) + " of " + std::to_string(s_life));
        s_life = life;
    }
    if (const bool on = look::withPad(); on != s_onPad)
    {
        s_onPad = on;
        event("uses", on ? "the controller" : "the keyboard");
    }
}
} // namespace ror15::session
