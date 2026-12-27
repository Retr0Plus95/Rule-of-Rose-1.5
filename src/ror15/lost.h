/* What the children lost (design/treasure-hunt.md, no ROM counterpart): a button, a shell, a tooth, a moth, a ribbon. They lie in the wrong drawers of the cabinet; she can take each of
 * them, look at it among her papers, lay it down or throw it, and pick it up again: nothing of it is ever lost. Where a thing is stands in the save. What clinks is heard by everybody who
 * listens, and the child upstairs puts what it finds into its pocket (lost.cpp). The kennel in the yard is where they belong. */
#pragma once

#include "ror15/furnish.h"

#include <imgui.h>

#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ror15::lost
{
constexpr int THINGS = 5;
extern const char *const NAMES[THINGS];                         /* button shell tooth moth ribbon */
constexpr int RIBBON = 4;                                       /* its place among them */
constexpr int FIRST_THING = 101000;                             /* their numbers for furnish.cpp */
constexpr int HERS = -100, OUT = -110, GIVEN = -120;            /* and as words of the file, less their place in the list: she has it; it is out of its drawer; it lies at the kennel */

void clears();
bool reads(const std::string &kind, std::istringstream &in);    /* lost NAME ...; kennel ROOM X Z ... */
int  word(const std::string &name);                             /* button, button-out, button-given; 0: none of these */
bool holds(int word);
void takes(int which);                                          /* out of the drawer, or from the floor: she has it */

struct Lies
{
    int   which;
    float at[3];
};
std::vector<Lies> lying(int room);                              /* on the floor there, what is in the air as well */
std::vector<furnish::Thing> things(int room);
void moves(int id, float *matrix);                              /* it flies */
unsigned state();

void inHand(int which);                                         /* she has taken it out to throw it. -1: back into her pocket */
int  hand();
void step(bool free);                                           /* free: she can be moved. Every step of the game */
bool pad(unsigned pressed, unsigned held);                      /* true: these buttons are for the thing in her hand */
bool pockets(int room, const float *me, float reach);                     /* the child upstairs has come to it, and now it has it. Each works once */
std::vector<int> givesBack();                                   /* all it has: she has them again. Which it was */
void toGirl(bool so);                                           /* the ribbon: the girl upstairs has it now, or Jennifer has it back (soothes.cpp) */
bool withGirl();
std::string picture(int which);
bool busy();                                                    /* her arm is at it */
bool allGiven();                                                /* all that the kennel wants lies there (the line "kennel" of the file says what) */
void sewn();                                                     /* the rabbit is mended: the button and the ribbon are on it */
void accepted();                                                /* and somebody has taken them */
void homewards(bool all);                                       /* nobody gets upstairs any more: what lies there or in the child's pocket is at the kennel, or hers if the kennel doesn't want it.
                                                                 * all: the yard is shut as well, and what the kennel doesn't want is hers wherever it lies */
int  his();                                                     /* so many */
int  hisLoud();                                                 /* and so many of them that clink */
void draw(ImDrawList *draw, ImVec2 a, ImVec2 b);
void forgets();
void facts(std::map<std::string, std::string> *f);
bool order(std::istringstream &in, std::string *more);
} // namespace ror15::lost
