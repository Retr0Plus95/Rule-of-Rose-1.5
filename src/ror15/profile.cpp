/* Where the time goes (no ROM counterpart): a thousand times a second of its own work, the game's thread notes the way it is on.
 * "profile on" and "profile" in ask.cpp; tools/game.py turns the addresses into names. */
#include "ror15/ask.h"

#if defined(__linux__)
#include <csignal>
#include <cstdlib>
#include <cstdio>
#include <ctime>
#include <execinfo.h>
#include <map>
#include <sys/syscall.h>
#include <unistd.h>
#include <vector>

namespace ror15
{
namespace
{
constexpr int DEEP = 24, MOST = 20000;
struct Way
{
    void *steps[DEEP];
    int   count;
};
std::vector<Way> s_ways;
volatile int     s_taken;
timer_t          s_timer;
bool             s_runs;

void take(int)
{
    if (s_taken < MOST)
    {
        Way &w = s_ways[(std::size_t)s_taken];
        w.count = backtrace(w.steps, DEEP);
        s_taken = s_taken + 1;
    }
}
} // namespace

void profileStart()
{
    void *first[1];
    backtrace(first, 1);                /* loads what it needs now */
    s_ways.assign(MOST, Way());
    s_taken = 0;
    if (!s_runs)
    {
        struct sigaction act = {};
        act.sa_handler = take;
        act.sa_flags = SA_RESTART;
        sigaction(SIGPROF, &act, nullptr);
        sigset_t mine;                      /* SDL's threads start with this one closed */
        sigemptyset(&mine);
        sigaddset(&mine, SIGPROF);
        pthread_sigmask(SIG_UNBLOCK, &mine, nullptr);
        sigevent event = {};
        event.sigev_notify = SIGEV_THREAD_ID;
        event.sigev_signo = SIGPROF;
#ifdef sigev_notify_thread_id
        event.sigev_notify_thread_id = (pid_t)syscall(SYS_gettid);
#else
        event._sigev_un._tid = (pid_t)syscall(SYS_gettid);
#endif
        if (timer_create(CLOCK_THREAD_CPUTIME_ID, &event, &s_timer) != 0)
            return;
        s_runs = true;
    }
    itimerspec each = {};
    each.it_interval.tv_nsec = each.it_value.tv_nsec = 1000000;
    timer_settime(s_timer, 0, &each, nullptr);
}

/* "  at PROGRAM(+0x...)..." for every way taken, the innermost first, one line each. */
std::string profileEnd()
{
    if (s_runs)
    {
        const itimerspec never = {};
        timer_settime(s_timer, 0, &never, nullptr);
    }
    std::string out;
    std::map<void *, std::string> known;
    for (int i = 0; i < s_taken; i++)
    {
        const Way &w = s_ways[(std::size_t)i];
        out += "  way";
        for (int k = 2; k < w.count; k++)           /* not this one, and not the signal's own step */
        {
            std::string &name = known[w.steps[k]];
            if (name.empty())
            {
                char **words = backtrace_symbols(&w.steps[k], 1);
                name = words != nullptr ? words[0] : "?";
                free(words);
                const std::size_t a = name.find('('), b = name.find(')');
                const bool        ours = name.find("/RosePan(") != name.npos;
                name = a != name.npos && b != name.npos ? (ours ? name.substr(a + 1, b - a - 1) : name.substr(name.rfind('/', a) + 1, a - name.rfind('/', a) - 1)) : name;
            }
            out += " " + name;
        }
        out += "\n";
    }
    s_taken = 0;
    return out;
}
} // namespace ror15
#else
namespace ror15
{
void        profileStart() {}
std::string profileEnd() { return ""; }
} // namespace ror15
#endif
