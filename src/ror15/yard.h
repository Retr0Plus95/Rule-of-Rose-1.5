/* The backyard of chapter 1 and the way into it (design/backyard.md, no ROM counterpart): a door that is bolted from inside, one that wants a key, the
 * puzzle that leads to it, and what is buried out there (yard.cpp). What stands where, what it shows and what comes of it is written in a file,
 * mods/ror15/yard/places.txt. Everything she has done there is kept in flags of the game's own save that no script of 2006 uses. */
#pragma once

#include "ror15/furnish.h"

#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace ror15::yard
{
/* The end of a line in the file: "if WORD" or "unless WORD", as often as wanted; and whether it is so now. For hunt.cpp, whose lines stand in there too. */
struct When
{
    std::vector<std::pair<int, bool>> all;                      /* a word and whether it must be so */
};
bool        when(std::istringstream &in, When *out);
bool        later();                                            /* a chapter after the first one: there is nothing of the yard any more but what she keeps in her bag */
bool        holds(const When &when);
int         wordNumber(const std::string &word);                /* of a word that she can have; less than 0: there is none */
void        has(int word, bool so = true);
bool        hasWord(int word);
void        read();                                              /* the file, if it isn't read yet or has changed: for what is asked in other chapters too */
bool        place(std::istringstream &in, float *p);            /* X Z HIGH */
std::string folder();                                           /* the file and the pictures */

constexpr int ACROSS = 3, DOWN = 4;                             /* the drawers of the cabinet, and the fields of the poster */
int           opened(int across, int down);                     /* 0: not yet, 1: and there was nothing for the hunt in it, 2: there was */

constexpr int FIRST_THING = 100000;                             /* their numbers: far from those of the Build tab */
std::vector<furnish::Thing> things(int chapter, int room, bool beyond = false);      /* what stands in a room now, for furnish.cpp; beyond: seen from the next one */
std::set<int> gone(int chapter, int room);                      /* pieces of its old furniture that aren't where they were in 2006 */
void     moves(int id, float *matrix);                         /* one of them isn't quite still: a paper in a draught */
unsigned state();                                               /* another number whenever that may have changed */
void     step();                                                /* every step of the game */
void     leads();                                               /* a script opens a door now: into the room behind it, if 2006 has none there */
void     pad(unsigned char *six);                               /* the controller, before the game gets it */
bool     view(float *eye, float *at, float *lens);              /* the camera looks at the drawers */
void     draw();                                                /* papers, drawers, the ring of chalk */
bool     unseen();                                              /* a puzzle fills the picture, the drawers or something in the Sewing Room: she herself isn't in it, in none of the three views */
bool     looks();                                               /* a paper or the drawers are before her: she stands still */
bool     sees(float *at);                                          /* the nearest place in this room that can be used (notice.cpp) */
bool     paid(int item);                                        /* she had found it since the save she woke in, and has got it back: what falling costs doesn't take that */
void     stageComes();                                          /* a chapter is read from the disc */
void     saveComes(const void *image);                          /* a save is read into the game */
void     dies();                                                /* she goes back to the door: what she has done here stays done */
bool     order(const std::string &line, std::string *more);     /* "yard ..." in a test */
void     facts(std::map<std::string, std::string> *f);
} // namespace ror15::yard
