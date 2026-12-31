/* One key for what felt wrong, without leaving the game: F12, or Select with R1 on the controller. The game stops at that very step, and the last
 * thirty seconds and a picture are kept (marks.h, moments.h). A slate asks what it was: the keys 1 to 6, words of one's own and Enter, or left, right
 * and the cross. A ring can be drawn round the spot, with the mouse or the right stick. With the answer the game goes on; the same key once more goes on without one (markkey.cpp). */
#pragma once

#include "ror15/report.h"

#include <string>

union SDL_Event;

namespace ror15::markkey
{
void mark();                                    /* this moment, and the game stands */
bool says(int kind);                            /* 0 to 5: what it was, 6: words come later, 7 to 9: the same as one from before. The game goes on. False: it doesn't stand */
bool rings(const report::Ring &r);              /* a ring round the spot. False: it doesn't stand */
bool writes(const std::string &words);          /* into the line, as if typed */
void goesOn();                                  /* without a kind; words that were written are kept */
bool frozen();
bool hasKeys();                                 /* it stands, or did until just now: what is held then must still be seen, also while somebody types */
bool stands();                                  /* once a frame, before anything of a step (debug.cpp): is there none now? */
void pad(unsigned char *six);                   /* what the game is about to read: what was pressed while it stood is taken out */
bool takes(const SDL_Event *e);                 /* while it stands: keys that would do something else, and what is still typed by a key held since before */
bool r3IsPad();                                 /* R3 is down, and on the controller: not the key that does the same */
bool nextView();                                /* Select and R3 were pressed together: told once */
void draw();                                    /* over the game, once a picture: the keys, the slate */
void closes();                                  /* the program ends: what was marked just now is told */

/* For tests. */
std::string told();                             /* the last one as it stands in the queue */
std::string ringed();                           /* "0.50 0.48 0.08 0.11", the ring that is set; "none" */
std::string last();                             /* the save it belongs to; empty: nothing was pressed before it */
int         count();
int         same();                             /* so many from before are shown to choose from */
} // namespace ror15::markkey

namespace ror15
{
void padNow(unsigned char *six);                /* sdk/libpad.cpp: the controller's six bytes as they are now, while nobody reads them */
}
