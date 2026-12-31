/* The watcher's eyes (design/watcher.md; no ROM counterpart). In a hidden game that plays a test, a few numbers of every step are written down, small, and nothing
 * is judged here: the rules are rows of tests/rules.tsv, and tools/watcher.py reckons with them as often as anybody likes, without playing.
 *
 * A new number is one row in MEASURES (witness.cpp). Only an order switches it on ("watch begin"), so never in the game somebody plays. */
#pragma once

#include <string>

namespace ror15::witness
{
bool        on();
std::string begin(const std::string &file);             /* from here on every step goes into this file. The answer: what is wrong, or nothing */
std::string end();                                      /* what it cost, in words */
void        order(const std::string &words);            /* the next line of the test begins: a step is known by the number of its line and by the steps since then */
void        step(long steps, long clock);               /* before the game goes one step on: what was drawn last. clock: steps since the room began */
bool        later(int line, long steps, const std::string &what);          /* "watch at": this order at that very step */
std::string due(long steps);                            /* the next one that is for now, and it is off the list */
bool        spot(const std::string &part, float *at, float *out);           /* where that is now, in the room: the look is taken at this very step, and the nearest place outside of her. False: it isn't in her */
float       deepest();                                  /* an arm or what she holds, in her body, at the last dear look: cm. For a test of the watcher itself */
float       deep(const char *part);             /* of one part at the last dear look: right, left, held, across, sleeve_r, sleeve_l, leg, wall */
void        bonesToo(bool on);                          /* from now on also where her hands, feet and head are: for the moves that must stay as they are */
} // namespace ror15::witness
