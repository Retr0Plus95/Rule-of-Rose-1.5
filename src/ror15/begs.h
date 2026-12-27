/* A sweet buys her free (design/chapter-one.md, no ROM counterpart). When the boy upstairs has reached her, he holds out his hand. A sweet out of the treasure, laid into it with Cross, and he
 * looks at it and lets her go: it doesn't count as caught, and for a while he leaves her alone. If she has none, or gives none, it goes on as ever (begs.cpp; his mind is in hide.cpp). */
#pragma once

#include "ror15/furnish.h"

#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ror15::child { class Body; }

namespace ror15::begs
{
constexpr int FIRST_THING = 107000;                             /* the numbers of its things for furnish.cpp */
enum Answer { WAITS, NOTHING, BOUGHT };

bool   on();                                                    /* its switch */
void   clears();
bool   reads(const std::string &kind, std::istringstream &in);  /* "begs ..." of mods/ror15/hide.txt */
void   begins(child::Body &him);                                /* he stands before her: his hand comes out */
Answer step(child::Body &him);                                  /* every step from then on. NOTHING: his patience is over; BOUGHT: he has it */
float  bought();                                                /* seconds for which he leaves her alone */
bool   sees(float *at);                                         /* his hand, as long as she has something for it (notice.cpp) */
bool   pad(unsigned char *six);                                 /* true: the buttons are for this */
bool   busy();                                                  /* she stands before him, and the picture is what she sees */
bool   view(float *eye, float *at, float *lens);
void   ends();
std::vector<furnish::Thing> things(int room);                   /* the sweet in his hand */
void   moves(int id, float *matrix);
unsigned state();
void   facts(std::map<std::string, std::string> *f);
} // namespace ror15::begs
