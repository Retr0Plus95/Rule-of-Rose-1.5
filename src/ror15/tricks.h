/* What the children of the second half do to her (design/chapter-one.md, "Hide and seek, the next pieces"; no ROM counterpart). Once she has been caught or lost they cheat: the door between
 * the two sickrooms is bolted, on the side of the Sickroom, where she can draw the bolt again. She can always hear it when it is shut, and see it. Here is also what the save keeps of the game:
 * whether the rehearsal is over, and how often he has given up (tricks.cpp; who does it all: hide.cpp). */
#pragma once

#include "ror15/furnish.h"

#include <array>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ror15::tricks
{
constexpr int REHEARSED = 19, BOLTED = 20, LOST = 21;           /* bits of ajar::FLAGS: she has been past the one who cries; the bolt is shut; two bits: how often he has given up, 3 for more */
constexpr int FIRST_THING = 103000, FIRST_BOARD = 103100, FIRST_PRINT = 104000;       /* the numbers of its things for furnish.cpp */

bool on();                                                      /* the switch: more than one child */
bool rehearsed();                                               /* also in a save from before: whoever was caught or has hidden there knows the game */
void rehearsed(bool so);
bool half();                                                    /* the second half: caught once, or lost once */
int  lost();
void lost(int n);
void loses();                                                   /* he has given up once more */
bool bolted();
void bolts(bool so);
bool pad(unsigned char *six);                                   /* true: the buttons are for this */
bool sees(float *at);                                           /* the bolt, when it can be drawn (notice.cpp) */
/* The first boy waters the pots on the balcony, and far too much. His shoes are wet afterwards, and for a while everybody can see where he has gone. */
bool traces();                                                  /* the switch */
void wets();                                                    /* he stands in it */
bool wet();                                                     /* his next step will be heard and seen */
void dries();                                                   /* all of it, at once: another save, the chapter from its beginning */
void treads(int room, float x, float z, float heading, bool left);        /* one foot of his has come down there */
void trail(int room, const std::vector<std::array<float, 3>> &way, int dry);     /* he has gone along there a while ago: all of it at once. dry: 0 to 2 */
/* Loose boards. The game knows its floors by kind, for the sound of her steps (ways::ground), but the rooms of hide and seek are all of one kind, wood, without a carpet. */
void clears();
bool reads(const std::string &kind, std::istringstream &in);    /* creak ROOM X Z TURN [or X Z TURN] ...; creak_loud; creak_heard */
int  board(int room, float x, float z);                         /* the loose board somebody stands on there; -1: none */
void trod(int board);                                           /* one of the boys has: for the tests */
const float *creaks();                                          /* how loud, and how far one hears it, cm */
void step();                                                    /* hers: every step of the game */
std::vector<furnish::Thing> things(int room);
void moves(int id, float *matrix);                              /* a print lies where he trod, as long as it isn't dry */
unsigned state();                                               /* another one: its things have changed */
void forgets();                                                 /* from the beginning */
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::tricks
