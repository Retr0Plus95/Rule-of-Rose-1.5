/* She crouches and gets up again with a tap (crouch.cpp; how she looks doing it: acts.cpp, squats). Switch crouch. */
#pragma once

struct MagLifePC;

namespace ror15::crouch
{
void  tap();                                    /* the button: down, or up again */
void  step(MagLifePC *pc, bool r3, bool key);   /* once in every step she can be moved: R3 or V has just been pressed; key: it was V */
void  sinks();                                  /* once in every step she is drawn: her body follows */
bool  on();                                     /* down, or on her way there */
float deep();                                   /* 0 she stands, 1 she is down; a little more as she comes down hard */
float slow(float stick);                        /* the pace of her crouched walk, a part of the walk of 2006; stick: 0 to 1 */
float seen();                                   /* times the way from which somebody sees her */
float quiet();                                  /* times the way from which she is heard */
float chest();                                  /* cm over the floor: what of her has to be seen */
float eyes();                                   /* cm her own view is lower */
void  rested();                                 /* a test begins */
} // namespace ror15::crouch
