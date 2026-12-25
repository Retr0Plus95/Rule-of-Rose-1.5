/* When the game crashes, its log says where: the room, and the way there through the code. tools/crash.py turns it into names. */
#if defined(__linux__)
#include "game/gamman.h"

#include <csignal>
#include <cstdio>
#include <execinfo.h>
#include <initializer_list>
#include <unistd.h>

namespace
{
void onCrash(int number)
{
    char      line[96];
    const int length = std::snprintf(line, sizeof(line), "\nror15crash signal %d chapter %d room %d\n", number, (int)g_gamMan.m_chapter, (int)g_gamMan.m_wrdNo);
    void     *way[40];
    const int steps = backtrace(way, 40);
    if (write(STDERR_FILENO, line, (size_t)length) > 0)
        backtrace_symbols_fd(way, steps, STDERR_FILENO);
    std::signal(number, SIG_DFL);           /* and then it ends as it would have */
    std::raise(number);
}

struct Watch
{
    Watch()
    {
        void *first[1];
        backtrace(first, 1);                /* loads what it needs now, not in the middle of a crash */
        for (const int number : { SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL })
            std::signal(number, onCrash);
    }
} s_watch;
} // namespace
#endif
