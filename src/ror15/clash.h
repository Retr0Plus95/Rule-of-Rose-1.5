#pragma once
/* A blow of hers that meets a wall or a shut door: it sounds, stops there and costs her a moment (clash.cpp; the numbers in clash.def). */
#include <string>

#include "ror15/bones.h"

struct DogModel;
struct MagLifePC;

namespace ror15::clash
{
void  begins();                                 /* a new blow */
void  step(MagLifePC *pc);                      /* each step of a blow, after everybody has been asked whether it touches him: has it met a wall? */
void  room(MagLifePC *pc, float *move);         /* right at a wall: she makes room for her hands */
int   goes(MagLifePC *pc);                      /* 0: no wall; 1: it swings back from one; 2: and that is over now */
bool  going(), free();                          /* the same, for what may follow a blow: only then */
void  before(DogModel *thing, const DogModel *holder, float (*world)[4]);      /* what she holds, where it is drawn: what is behind a wall is turned round her hand until it isn't */

/* For the watcher (witness.h): of what she holds, the three ends furthest from her. How far one of them is behind a wall that can be seen, cm, and where; 0: none is. It only looks. */
float behind(float *at, float *wall, bool *door);
bool  wall(const bones::V &from, const bones::V &to, bones::V *at, bones::V *normal, bool *door);     /* what stops her steps and the camera, or a shut door, between these two places, at one height; the normal looks back */

/* for the tests, since "mark" */
void        mark();
int         walls();                            /* blows that a wall has stopped */
float       in();                               /* cm that a part of the weapon was behind a wall in a blow, as it is drawn */
std::string last();                             /* "pipe on wood" */
int         lasted();                           /* steps from the wall to the end of it */
}
