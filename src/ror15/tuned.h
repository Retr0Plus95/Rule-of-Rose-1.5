/* A number that can be tried without building: write TUNED float FAR = 74.0f; where constexpr float FAR = 74.0f; would do.
 *
 * The program keeps a place for it, so "python3 tools/game.py try doorrun.FAR=60,74,90 door-touch" can put other numbers there while a hidden game
 * runs. Nobody else changes it: for everybody who plays it is the number that stands here. */
#ifndef _ROR15_TUNED_H
#define _ROR15_TUNED_H

#ifdef _MSC_VER
#define TUNED static
#else
#define TUNED [[gnu::used]] static
#endif

#endif
