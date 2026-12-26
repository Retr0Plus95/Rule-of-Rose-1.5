/* Something takes her hand (design/treasure-hunt.md, no ROM counterpart). She holds the button and reaches slowly into the dark behind some boards; letting go draws the hand
 * back. At the end an arm is there. No enemy: nobody is in the room, only an arm of the disc, from the scenes in which something behind a wall takes what is given
 * to it. Any button tears her loose; whoever does nothing is let go after a while. It costs no life (seize.cpp; the places: "reach" in mods/ror15/yard/places.txt). */
#pragma once

#include <map>
#include <sstream>
#include <string>

struct DogActor;

namespace ror15::seize
{
void clears();                                                  /* the file is read anew */
bool reads(std::istringstream &in);                             /* the rest of a line "reach ..." */
bool begins(int room);                                          /* she puts her hand in there; false: there is no such place in this room */
bool busy();                                                    /* she stands there, and the buttons are for this */
bool step();                                                    /* every step. true, once: she has it, and it is over */
void pad(unsigned char *six);                                   /* the controller, as it is, before the game gets it */
bool view(float *eye, float *at, float *lens);                  /* the picture comes nearer; not through her own eyes */
void shape(DogActor *who);                                      /* her arm, and the other one: when a figure has its pose of this step */
bool lit();                                                     /* it has her: light falls on the boards, with a flicker at first */
void ends();
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::seize
