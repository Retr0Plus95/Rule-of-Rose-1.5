/* Enemies walk between rooms (roams.cpp; the numbers in roams.def). */
#pragma once

#include <string>

namespace ror15::roams
{
void step();                                    /* once a step of play */
std::string soon();                             /* for tests: the next one comes now. What it says is why not */

/* after.cpp: this one comes in through this door of the room, first the handle, then the door. at: where he will stand, to: where he goes then */
struct Guest
{
    int            kind, type;
    unsigned short life;
    std::string    key;
};
bool comesThrough(const Guest &who, unsigned door, const float *at, const float *to, int steps);
} // namespace ror15::roams
