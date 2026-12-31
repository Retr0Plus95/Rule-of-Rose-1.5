/* The crying girl upstairs can be comforted (design/chapter-one.md, "Four more pieces"; no ROM counterpart). Close to her Cross lays something into her lap: the ribbon, or a sweet. Her sobs stop, she
 * gets up, and from then on she stands there while they play and looks to where the boy is. She has the ribbon meanwhile, and gives it back when it is over (soothes.cpp; who stands where: hide.cpp).
 * Here is also the second word of the save that hide and seek uses. */
#pragma once

#include "ror15/child.h"
#include "ror15/furnish.h"

#include <map>
#include <string>
#include <vector>

namespace ror15::soothes
{
constexpr int WORD = 6688, COMFORTED = 0, LAMP_OUT = 1, THREAD_FOLLOWED = 2, HID_FIRST = 3, LUCK = 6, LAMP_READ = 10;      /* bits of it; HID_FIRST: three, the hiding place that worked first, counted from 1 (dens.cpp); LUCK: four (luck.h); LAMP_OUT, LAMP_READ: lamp.h. 6688 to 6719: no script of any chapter has a number between 6433 and 6913 */
constexpr int FIRST_THING = 108000;

bool flag(int n);
void flag(int n, bool so);
unsigned word();
void     word(unsigned all);
void watch();                                                   /* every step: does anybody but us write these words? Then the log says so, and a test is wrong */
void trusts();                                                  /* a save or a new chapter: whatever is in them now is right */

bool on();
bool done();                                                    /* she has been comforted */
void step(const child::Body *girl);                             /* the one who cries, when she is in the picture and can be comforted; nullptr: there is none */
bool sees(float *at);
bool pad(unsigned char *six);
bool lands(const float *at);                                    /* the ribbon has come to lie there: is that before her? Then she takes it */
void holds(const child::Body *girl);                            /* she stands there and has the ribbon in her hand; nullptr: nobody does */
std::vector<furnish::Thing> things(int room);
void moves(int id, float *matrix);
unsigned state();
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::soothes
