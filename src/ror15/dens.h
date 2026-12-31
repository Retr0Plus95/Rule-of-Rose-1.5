/* Hiding places upstairs (design/chapter-one.md, no ROM counterpart). She goes down behind something, with the move she has for picking a thing off the floor, and
 * stays there. The picture is hers then: low and dark, and the steps are louder. Who hasn't seen her go in doesn't find her there; but a place that has worked once is
 * the first that is looked at the next time (dens.cpp; the places: "den" in mods/ror15/hide.txt; who looks for her: hide.cpp). */
#pragma once

#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ror15::dens
{
constexpr int USED = 3, MOST = 5;                               /* so many of them, and their words in the game's save: ajar::FLAGS, from this one on */
struct Den
{
    std::string name;
    int         room = 0;
    float       at[2] = {}, to[2] = {};                         /* where she sits, and what she looks at */
    float       leans[2] = {};                              /* and where her head is when she leans out; 0 0: a hand's breadth to the freer side */
};

void clears();                                                  /* the file is read anew */
bool reads(std::istringstream &in);                             /* the rest of a line "den ..." */
const std::vector<Den> &all();
bool used(int which);
void worked(int which);                                         /* this one has, from now on */
int  first();                                                   /* the one that worked first; -1: none has yet */
void step(bool active);                                         /* once a step. active: somebody up there looks for her */
void watches(const float *who);                                 /* he is in the room: her eyes go after him a little. nullptr: he isn't */
bool busy();                                                    /* on her way in, in it, or on her way out */
int  hidden();                                                  /* she is down in this one; -1: in none */
void works();                                                   /* he has given up while she was in it */
void rises();                                                   /* found: she gets up */
bool sees(float *at);                                          /* the nearest place in this room that can be used (notice.cpp) */
bool pad(unsigned char *six);                                   /* true: the buttons are for this */
bool view(float *eye, float *at, float *lens);
bool still();                                                   /* she holds her breath: whoever looks into a place that has worked before doesn't notice her */
bool leans(float *eye);                                         /* she has leaned out so far that she can be seen, and there her head is */
float gasps();                                                  /* once: she has let go of her breath too late, and so far off it is heard, cm; 0: she hasn't */
void ends();
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::dens
