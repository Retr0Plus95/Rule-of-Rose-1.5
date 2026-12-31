/* Whoever has got off the enemies' own floor map (strays.cpp, no ROM counterpart). */
#pragma once

class EmyMain;
struct GamSecta;

namespace ror15::strays
{
bool on(const float *at);                       /* is that place on their map? A room without one: yes */
bool mayGo(const float *from, const float *to); /* a blow or a leap of ours takes him there: never off his map. Whoever is off it already goes where he can */
bool way(const float *from, const float *to);   /* does he get there on his own feet? */
bool lost(const float *at);                     /* so far off it that the game's own search finds no cell there: 2006 has no way for him, for good */
GamSecta *home(const float *from, float *to);   /* lost: the nearest cell of his map, and the nearest place on that; nullptr: he isn't, or there is none near */
void tick(const EmyMain *emy);                  /* once a step for each that is out: the fact enemies.stray */
int  most();                                    /* for tests: the most steps in a row somebody who lives has been off it */
void squeezed(unsigned oid);                    /* on his way he finds both sides taken, in this step */
bool past(unsigned oid, unsigned other);        /* is the other one in his way Brown, and has he hung there for a second? Then he pushes past him */
} // namespace ror15::strays
