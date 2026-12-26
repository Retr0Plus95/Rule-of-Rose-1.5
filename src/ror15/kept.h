/* Caught upstairs (design/chapter-one.md, no ROM counterpart). It gets dark, a door falls shut, and she wakes on the floor of the Sickroom. It costs no life and nothing of hers.
 * Every time she gets out by herself, and every time in another way: first a child stands guard before the door and looks away now and then; then nobody comes, but the
 * other door has a bolt on her side; the third time the door simply stands open. After a while every door is open in any case. The lock itself is in no save (kept.cpp). */
#pragma once

#include <map>
#include <sstream>
#include <string>

namespace ror15::kept
{
constexpr int CAUGHT = 8;                                       /* two bits of ajar::FLAGS: how often, 3 for more */
constexpr int ROOM = 196, HALL_DOOR = 3038, SIDE_DOOR = 3110;

void clears();
bool reads(const std::string &kind, std::istringstream &in);    /* "wakes ...", "wakes_seen ...", "kept_for ..." */
int  times();
void times(int n);
void begins();                                                  /* he has looked at her long enough */
void step(bool active);                                         /* every step. active: the switch, and the steps of the story */
bool busy();                                                    /* dark, or she wakes: nothing else happens */
int  way();                                                     /* how she gets out: 1 guard, 2 bolt, 3 open; 0: she isn't kept */
void away(bool so);                                             /* the guard is far enough from the door, or he is back */
bool shuts(int door);
int  leaf(int *door);                                           /* a door that stands ajar (1) or wide (2) for it; 0: none */
bool sees(float *at);                                          /* the nearest place in this room that can be used (notice.cpp) */
bool pad(unsigned char *six);                                   /* true: the buttons are for this */
bool view(float *eye, float *at, float *lens);
void ends();
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::kept
