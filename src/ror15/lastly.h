/* The end of hide and seek (design/chapter-one.md, improvements 9 and 11; no ROM counterpart). Now he hides, where she has hidden, and she seeks him by his giggle. Found he gets up and gives
 * back what he has picked up, and the key to the Sewing Room. Then every sound stops, the children stand there and look at her, and one door later they are gone (lastly.cpp). Every way leads
 * there: he has given up often enough, or has had her often enough, or she has been in all four rooms without being hunted. Who does it all: hide.cpp. */
#pragma once

#include "ror15/child.h"

#include <map>
#include <sstream>
#include <string>

namespace ror15::lastly
{
constexpr int TURNED = 23, FOUND = 24, GONE = 25, SEEN = 26;    /* bits of ajar::FLAGS: he hides now; she has found him; they are gone; and four: the rooms she has been in since he hunted her last */

void clears();
bool reads(const std::string &kind, std::istringstream &in);    /* he_turns, he_giggles, he_waits, stare, gives_key */
bool on();                                                      /* the switch */
bool now();                                                     /* he hides, or has been found, or they are all gone: nobody seeks her any more */
bool found();                                                   /* and not gone yet */
bool gone();
bool leavesKey();                                               /* he was found in a save from before the key could be given: it lies in the hallway up there */
void rooms(int room, bool hunted);                              /* she is in this one, for one more step */
bool due();
void turns();                                                   /* from now on */

int  den();                                                     /* where he hides: the first place that has worked for her, else the first one there is; with another luck than the first game's (luck.h) one of all those */
struct Giggle
{
    std::string name = "ev1_xavier_laught";
    float       pitch = 1.16f, loud = 84.0f, first = 9.0f, later = 5.5f;        /* 0 to 127; seconds until the next one, and until the next one when she is in his room */
};
const Giggle &giggle();

void step(child::Body *him);                                    /* every step while he is hidden. him: with her in his room, else nullptr */
bool busy();                                                    /* she has found him, and nothing else happens */
bool ups();                                                     /* he has taken his hands from his face */
bool stares(int room, int which, float *at);                    /* the others stand there now and look at her: this one there, x z */
void leaves();                                                  /* she goes through a door */
bool sees(float *at);                                          /* the nearest place in this room that can be used (notice.cpp) */
bool pad(unsigned char *six);                                   /* true: the buttons are for this */
bool view(float *eye, float *at, float *lens);
void ends();
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::lastly
