#pragma once
/* Panicked blows (panic.cpp; the numbers in panic.def). Everything here is 0, or 1 where it is a factor, while the switch panic_blows is off. */

struct MagLifePC;
struct DogActor;

namespace ror15::panic
{
void  begins(MagLifePC *pc, bool third, bool counters);                 /* a blow with what she holds, or with her hands */
void  stops();                                  /* a push, a shot: none of this */
void  hits();                                   /* it has touched somebody */
float later(bool over);                         /* steps longer until the next one may begin. over: it has counted, so a miss is known */
int   keeps();                                  /* steps longer a press is kept, so that none is lost */
float strong();                                 /* times the damage */
float pulls();                                  /* times the way what she holds pulls her */
void  goes(MagLifePC *pc, bool counted, float *move);                   /* each step of a blow: the stumble after a miss */
void  shape(DogActor *who);                     /* her body in it, and how she finds her balance */
void  even(bool on);                            /* for the tests: no two pauses differ */
float tired();                                  /* 0 to 1: she strikes on and on */
float sways();                                  /* degrees her body leans out of the motion now */
int   gap();                                    /* steps between the last two blows of a row */
bool  missed();
void  rested();
}
