/* Out of a sprint she throws herself out of the way (sprawl.cpp; the numbers in sprawl.def; switch dive_roll). No roll: she is a girl who has never learned one. */
#pragma once

struct MagLifePC;
struct DogActor;

namespace ror15::sprawl
{
bool  begins(MagLifePC *pc, float to, bool weak);       /* she faces that way from now on. False: she can't, her model lacks the motions */
bool  goes(MagLifePC *pc);                              /* one step of it; false: that was the last one, she stands */
bool  on();
bool  lands();                                          /* in this step her arms and her chest come down */
bool  safe();                                           /* nothing touches her */
float view();                                           /* cm the camera behind her goes down with her */
float holds();                                          /* 1..0: how much of her arms and of what she holds is this move's */
void  shape(DogActor *who);                             /* her pose, before anything is drawn or asked of it */
void  rested();                                         /* a test begins: the first way of landing again */
/* for tests */
const char *does();                                     /* no, flies, slides, lies, up */
const char *how();                                      /* the last one: on which side she came down, "left" or "right" */
int         lasted();                                   /* steps of the last one, until she stood */
}
