/* The Sickroom, when she is kept in there (design/chapter-one.md, no ROM counterpart). On the medicine cabinet stand five bottles in the wrong order; on the wall by
 * the bed hangs a drawing of the right one, and of what one does when the door opens. In the right order something clicks, and a drawer of the cabinet comes open: the key
 * to the side door. A bottle that is put to a wrong place clinks, and that is heard outside. In the bed she pretends to sleep (sick.cpp; who looks in: kept.cpp, hide.cpp). */
#pragma once

#include "ror15/furnish.h"

#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ror15::sick
{
constexpr int ROOM = 196, FIRST_THING = 102000;                 /* the numbers of its things for furnish.cpp */
constexpr int ORDER = 10, KEY = 17, OPENED = 18;                /* bits of ajar::FLAGS: seven for the order of the bottles, 0: as they stood at first; she has the key; the drawer is open */

bool on();                                                      /* its switch, with hide and seek */
void clears();
bool reads(const std::string &kind, std::istringstream &in);
void step(bool active, bool kept);                              /* every step. active: she is in that room and it is chapter 1; kept: she can't get out */
bool clinked();                                                 /* once: a bottle came to a wrong place */
bool key();
void lies(bool now);                                            /* she wakes in the bed, from one moment to the next; or she is up at once */
bool sleeps();                                                  /* she lies there and doesn't move */
bool inBed();                                                   /* on her way in, in it, or on her way out */
bool busy();                                                    /* a picture of its own: nothing else gets the buttons */
void leaves();                                                  /* no picture of its own any more */
bool sees(float *at);                                           /* the nearest place that can be used (notice.cpp) */
bool pad(unsigned char *six);                                   /* true: the buttons are for this */
bool unseen();                                                  /* the bottles, the drawer or the drawing fill the picture: she isn't in it */
bool view(float *eye, float *at, float *lens);
std::vector<furnish::Thing> things(int room);
void moves(int id, float *matrix);
unsigned state();                                               /* another one: its things have changed */
void forgets();                                                 /* from the beginning */
void ends();                                                    /* a save or a chapter comes: nothing of it goes on */
void facts(std::map<std::string, std::string> *f);
bool order(std::istringstream &in, std::string *more);
} // namespace ror15::sick
