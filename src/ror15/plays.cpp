/* Tests that can be played again: the buttons of a short piece of play, from the moment she stands in a room.
 *
 * ROR records and plays them in its own window. The test window gets them through a small file (ROR15_PLAY), one after the
 * other, and wanders in between. The list itself is tests/plays.tsv; tools/plays.py looks after it. */
#include "ror15/ror15.h"
#include "ror15/session.h"
#include "ror15/controls.h"
#include "ror15/feel.h"
#include "ror15/marks.h"
#include "ror15/moments.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <mutex>
#include <sstream>
#include <utility>

#include "rosepan/rosepan_eventtest.h"
#include "utl/utlrand.h"

namespace ror15
{
namespace
{

constexpr int  BYTES = 6;               /* the pad: two of buttons (a pressed one is 0), right stick x y, left stick x y */
constexpr unsigned char REST[BYTES] = { 0xff, 0xff, 0x7f, 0x7f, 0x7f, 0x7f };
constexpr int  LONGEST = 30 * 180;      /* three minutes */

struct Step
{
    unsigned char pad[BYTES];
    int           reads;
};

enum Doing { IDLE, GOING, PLAYING, RECORD_GOING, RECORDING };

std::mutex        s_lock;               /* the window asks from another thread */
Play              s_play, s_wanted;
bool              s_new, s_stop, s_wantRecord;
Doing             s_doing = IDLE;
std::vector<Step> s_steps;
std::size_t       s_at;
int               s_left, s_wait, s_seen, s_calm, s_reads;
std::string       s_later;                      /* numbers for the last part of the play, and how many reads that is */
int               s_laterReads;
bool              s_had;                /* a test had the pad */
std::vector<Step> s_trace;
bool              s_tracing;
std::atomic<long>   s_everReads;        /* read without the lock: a moment that is played again asks from inside playPad */
std::string         s_moment;           /* the test begins at this one of the album, not at the start of a room */

std::vector<Step> readScript(const std::string &script)
{
    std::vector<Step>  out;
    std::istringstream in(script);
    for (std::string word; std::getline(in, word, ',');)
    {
        unsigned b[BYTES];
        int      n = 0;
        if (std::sscanf(word.c_str(), "%2x%2x%2x%2x%2x%2x*%d", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &n) != 7 || n < 1)
            continue;
        Step step = { {}, n };
        for (int i = 0; i < BYTES; i++)
            step.pad[i] = (unsigned char)b[i];
        out.push_back(step);
    }
    return out;
}

std::string writeScript(const std::vector<Step> &steps)
{
    std::string out;
    for (const Step &s : steps)
    {
        char word[40];
        std::snprintf(word, sizeof(word), "%s%02x%02x%02x%02x%02x%02x*%d", out.empty() ? "" : ",", s.pad[0], s.pad[1], s.pad[2], s.pad[3],
                      s.pad[4], s.pad[5], s.reads);
        out += word;
    }
    return out;
}

void go(int chapter, int room, const std::string &name)
{
    s_wait = s_calm = 0;
    s_seen = controlFrame();
    if (!s_moment.empty() && moments::replay(s_moment))
        return;
    RosePanEventJump jump;
    jump.stage = chapter;
    jump.room = room;
    jump.label = name;
    RosePanEventTest_Request(jump);
    s_wait = s_calm = 0;
    s_seen = controlFrame();
}

/* She stands in the room and listens: for ten reads, so the fade is over too. */
bool arrived()
{
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    if (++s_wait < 15 || status.busy || moments::arriving() || controlFrame() == s_seen)
    {
        s_calm = 0;
        s_seen = controlFrame();
        return false;
    }
    s_seen = controlFrame();
    return ++s_calm > 10;
}

void append(std::vector<Step> &steps, const unsigned char *pad)
{
    if (!steps.empty() && std::memcmp(steps.back().pad, pad, BYTES) == 0)
    {
        steps.back().reads++;
        return;
    }
    Step step = { {}, 1 };
    std::memcpy(step.pad, pad, BYTES);
    steps.push_back(step);
}

/* The test window's orders: a number that makes each one new, "wander" or "play", then the test. */
void lookForOrders()
{
    static const char *const s_file = std::getenv("ROR15_PLAY");
    static std::string       s_last;
    static int               s_count;
    if (s_file == nullptr || ++s_count % 10 != 0 || controlFrame() == 0)     /* not before the game has begun */
        return;
    std::ifstream in(s_file);
    std::string   line;
    if (!std::getline(in, line) || line == s_last || line.empty() || line.back() != ';')      /* ';': written to its end */
        return;
    s_last = line;
    line.pop_back();
    std::vector<std::string> cell;
    std::istringstream       cells(line);
    for (std::string c; std::getline(cells, c, '\t');)
        cell.push_back(c);
    if (cell.size() >= 2 && cell[1] == "wander")
        return stopPlay();
    if (cell.size() < 8)
        return;
    Play p;
    p.id = cell[2];
    p.name = cell[3];
    p.chapter = std::atoi(cell[4].c_str());
    p.room = std::atoi(cell[5].c_str());
    p.feel = cell[6];
    p.script = cell[7];
    p.repeat = true;            /* until the next order */
    startPlay(p);
}

void end(bool whole)
{
    marks::ends(s_play.id);
    endTestFeel();
    std::fprintf(stderr, "ror15play %s %s\n", whole ? "end" : "stop", s_play.id.c_str());
}

} // namespace

void startPlay(const Play &play)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    s_wanted = play;
    s_new = true;
    s_stop = false;
}

void stopPlay()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    s_stop = true;
    s_new = false;
}

void startRecording()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    s_wantRecord = true;
}

Play stopRecording()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    Play                              out = s_play;
    if (s_doing == RECORDING && !s_steps.empty())
    {
        Step &last = s_steps.back();            /* the way to the button is no part of it */
        if (std::memcmp(last.pad, REST, BYTES) == 0)
            last.reads = std::min(last.reads, 30);
        if (std::memcmp(s_steps[0].pad, REST, BYTES) == 0)
            s_steps[0].reads = std::min(s_steps[0].reads, 15);
        if (s_steps.size() > 1)
            out.script = writeScript(s_steps);
    }
    s_doing = IDLE;
    return out;
}

bool playOver()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    return s_doing == PLAYING && s_at >= s_steps.size() && s_wait > 0;
}

void playSwitches(double seconds, const std::string &numbers)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    s_later = numbers;
    s_laterReads = (int)(seconds * 30.0);
}

std::string playStatus()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    char                              words[160];
    switch (s_doing)
    {
    case GOING:        std::snprintf(words, sizeof(words), "Going to the start of \"%s\"", s_play.name.c_str()); break;
    case PLAYING:      std::snprintf(words, sizeof(words), "Playing \"%s\", %d s", s_play.name.c_str(), s_reads / 30); break;
    case RECORD_GOING: return "Back to the start of this room, then play";
    case RECORDING:    std::snprintf(words, sizeof(words), "Recording, %d s", s_reads / 30); break;
    default:           return "";
    }
    return words;
}

bool recording()
{
    return s_doing == RECORD_GOING || s_doing == RECORDING;
}

bool playPad(unsigned char *pad)
{
    lookForOrders();
    const std::lock_guard<std::mutex> guard(s_lock);
    if (s_stop || s_new || s_wantRecord)
    {
        if (s_doing == PLAYING || s_doing == GOING)
            end(false);
        s_doing = IDLE;
        s_stop = false;
        if (s_wantRecord)
        {
            RosePanEventStatus status;
            RosePanEventTest_GetStatus(&status);
            s_wantRecord = s_new = false;
            s_moment.clear();
            s_play = Play();
            s_play.chapter = status.stage;
            s_play.room = status.room;
            s_play.feel = feel().view == VIEW_BEHIND ? "view = behind" : feel().view == VIEW_EYES ? "view = eyes" : "view = original";
            s_steps.clear();
            s_reads = 0;
            s_doing = RECORD_GOING;
            go(s_play.chapter, s_play.room, "recording");
        }
        else if (s_new)
        {
            s_new = false;
            s_play = s_wanted;
            s_steps = readScript(s_play.script);
            s_moment.clear();
            if (const std::size_t at = s_play.feel.find("moment = "); at != std::string::npos)
            {
                s_moment = s_play.feel.substr(at + 9, s_play.feel.find(';', at) - at - 9);
                s_play.feel.erase(at, s_play.feel.find(';', at) - at);
            }
            testFeel(s_play.feel);
            s_doing = GOING;
            go(s_play.chapter, s_play.room, s_play.name);
        }
    }

    s_had = s_had || s_doing != IDLE;
    switch (s_doing)
    {
    case GOING:
    case RECORD_GOING:
        std::memcpy(pad, REST, BYTES);
        if (s_wait > 90 && s_calm == 0 && s_wait % 45 < 3)      /* somebody talks first: "go on" */
            pad[1] = (unsigned char)(pad[1] & ~0x40);
        if (arrived())
        {
            s_at = 0;
            s_left = s_steps.empty() ? 0 : s_steps[0].reads;
            s_reads = 0;
            if (s_doing == GOING)
            {
                std::fprintf(stderr, "ror15play start %s\n", s_play.id.c_str());
                watchTest(s_play.id.c_str());
            }
            s_doing = s_doing == GOING ? PLAYING : RECORDING;
            if (!s_moment.empty())
            {
                utlRandSeed(moments::chance());
                marks::plays(moments::beside());
            }
        }
        else if (s_wait > 30 * 40)
        {
            if (s_doing == GOING)
                end(false);
            s_doing = IDLE;
        }
        return true;
    case PLAYING:
        s_reads++;
        if (!s_later.empty())
        {
            int left = s_left;
            for (std::size_t i = s_at + 1; i < s_steps.size(); i++)
                left += s_steps[i].reads;
            if (left <= s_laterReads)
            {
                testFeel(s_play.feel + "; " + s_later);
                s_later.clear();
            }
        }
        if (s_at < s_steps.size())
        {
            const auto on = [] { if (--s_left <= 0 && ++s_at < s_steps.size()) s_left = s_steps[s_at].reads; };
            const int  by = marks::next();      /* 0: the room behind a door isn't there yet, and more than one: it is there sooner than it was then */
            for (int i = 1; i < by && s_at + 1 < s_steps.size(); i++)
                on();
            std::memcpy(pad, s_steps[s_at].pad, BYTES);
            if (by > 0)
                on();
            s_wait = 0;
            return true;
        }
        std::memcpy(pad, REST, BYTES);
        if (s_wait == 0)                        /* the read before was the last one: with a mark, the moment of the press */
            std::fprintf(stderr, "ror15play over %s\n", s_play.id.c_str());
        if (++s_wait < 45)                      /* a second and a half to see how it ended */
            return true;
        if (!s_play.repeat)
        {
            end(true);
            s_doing = IDLE;
            return true;
        }
        std::fprintf(stderr, "ror15play end %s\n", s_play.id.c_str());
        watchTest(nullptr);
        s_doing = GOING;
        go(s_play.chapter, s_play.room, s_play.name);
        return true;
    default:
        return false;
    }
}

bool playedSince()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    return std::exchange(s_had, false);
}

void startTrace()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    s_trace.clear();
    s_tracing = true;
}

std::string trace()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    return writeScript(s_trace);
}

void recordPad(const unsigned char *pad)
{
    controls::pad(pad);
    const std::lock_guard<std::mutex> guard(s_lock);
    if (s_tracing && s_trace.size() < 2000)
        append(s_trace, pad);
    if (s_doing != PLAYING && s_doing != GOING)
    {
        session::pad(pad);
        s_everReads++;
        marks::read(pad);
    }
    if (s_doing != RECORDING || s_reads >= LONGEST)
        return;
    s_reads++;
    unsigned char now[BYTES];
    std::memcpy(now, pad, BYTES);
    for (int i = 2; i < BYTES; i++)             /* a stick at rest trembles a little */
        if (now[i] > 0x67 && now[i] < 0x97)
            now[i] = 0x7f;
    append(s_steps, now);
}

long moments::padReads()
{
    return s_everReads;
}

} // namespace ror15
