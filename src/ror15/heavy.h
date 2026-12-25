#pragma once
/* The weight of her blows, and how they are broken off (heavy.cpp; the numbers in heavy.def). */

class MagLifePC;

namespace ror15::heavy
{
bool  breaksOff(MagLifePC *pc);                 /* she is still drawing back: block and step aside may begin now */
void  pulls(MagLifePC *pc, float *move);        /* each step of a blow: the weapon pulls her along, added to her way */
int   stands(bool kills, float charged);        /* steps the world stands still when what she holds lands */
float jolts();                                  /* what the camera feels of it */
void  sounds(bool kills, float charged);        /* a hit landed: the deep part of its sound, under the one of 2006 */
int   buzzes();                                 /* the controller */
}
