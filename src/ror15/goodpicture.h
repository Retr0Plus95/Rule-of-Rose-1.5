/* A good picture by itself, once, at a player's first start: the whole screen and smooth edges; and when this PC is too slow for that, less, a step at a time. Whoever chooses something in the
 * Workshop's Settings has the last word (goodpicture.cpp). */
#pragma once

#include <map>
#include <string>

namespace ror15::goodpicture
{
void takes(double gap, bool counts);            /* once a picture: the ms since the last one, and whether it says something (not while a room is loaded) */
void step();                                    /* once a picture, where the settings may be changed */
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::goodpicture
