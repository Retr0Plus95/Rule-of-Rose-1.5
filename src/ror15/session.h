/* What the player does, for later: the buttons as the game gets them, and what came of it, with the time (session.cpp). Only on this PC: nothing of
 * it goes anywhere. tools/session.py lists the sessions and plays any minute of one again. */
#pragma once

#include <string>

namespace ror15::session
{
bool records();                                                 /* the switch is on, and it is the game somebody plays, not a test */
void pad(const unsigned char *report);                          /* the six bytes of the controller, once for every time the game reads them */
void turned(float right, float down);                           /* so far the mouse turned the view after that */
std::string here(long ago);                                     /* this session and the minute of it, so many reads ago: "DAY TIME MINUTE" */
void step();                                                    /* once a step: rooms, her life, her death */
void event(const char *what, const std::string &words = "");    /* something that happened just now */
void took(int item);
std::string lately();                                           /* the last events, for the tests */
} // namespace ror15::session
