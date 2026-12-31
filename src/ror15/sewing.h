/* The Sewing Room (design/sewing-room.md, no ROM counterpart): a machine that runs by itself, a doll half dressed, a red thread from stop to stop, and at each stop three pieces of
 * cloth. Which one is right is seen on Jennifer herself (sewing.cpp). Where everything stands and what it sounds like is written in mods/ror15/yard/places.txt, lines "sew_...";
 * what she has done are words of the yard. */
#pragma once

#include "ror15/furnish.h"

#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ror15::sewing
{
constexpr int ROOM = 200, HALLWAY = 199, STAIRS = 180, FIRST_THING = 106000;  /* the numbers of its things for furnish.cpp */

bool on();                                                      /* its switch, with the yard's */
void clears();
bool reads(const std::string &kind, std::istringstream &in);
void step(bool free);                                           /* every step in chapter 1. free: she can be moved, and nothing else is near */
void anywhere();                                                /* every step in every chapter: what she has on, and how long her breath is */
bool leads();                                                   /* the dress is done, and the thread lies there up to the door behind which the story goes on */
bool near();                                                    /* Cross would do something here */
void cross();
void presses(unsigned pressed);                                 /* a picture of its own is up: the buttons are for it */
bool busy();
bool unseen();                                                  /* what lies there is seen from where she stands: she herself isn't in the picture */
void leaves();
bool sees(float *at);                                           /* the nearest place that can be used (notice.cpp) */
bool view(float *eye, float *at, float *lens);
std::vector<furnish::Thing> things(int room);
void trembles(float *matrix);                                  /* a piece of the red thread, a line of the file */
void moves(int id, float *matrix);                              /* the wheel turns, the thread shakes, a piece is lifted */
unsigned state();                                               /* another one: its things have changed */
float breath();                                                 /* so much longer lasts her breath; 1: as always */
void forgets();
void facts(std::map<std::string, std::string> *f);
bool order(std::istringstream &in, std::string *more);
} // namespace ror15::sewing
