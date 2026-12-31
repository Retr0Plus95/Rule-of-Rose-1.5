/* Her skirt lies on her legs (skirt.cpp). The cloth has fourteen bones, and in every motion of 2006 somebody moved each of them by hand, so no leg comes
 * through it there. Where a part of ours puts a leg somewhere else (a stair, a step aside, setting off, a foot that stands), nobody has moved the cloth. */
#pragma once

#include <string>

struct DogActor;
struct RosePan_I3dTriangle;

namespace ror15::skirt
{
void shape(DogActor *she);                      /* after all the others have placed her bones: the cloth hangs as it did, and what a leg is in the way of lies on it */

/* The same for the bones of the picture through her eyes, when a leg is somewhere else there. */
void inHerEyes(DogActor *she, float *nodes);

/* For tests, since mark(), after "her measured on": the points of her model as they are drawn, in every step and every view. */
void        measure(bool on);
void        look(DogActor *her, const float *nodes);
void        mark();
float       through();                          /* how far a leg came through the cloth at most, cm */
float       thighs();                           /* and how far a thigh did */
int         steps();                            /* steps in which that was more than SEEN */
int         seen();                             /* steps that were measured */
float       goes();                             /* how far a place of the cloth went in one step at most, beside her hips, cm */
float       jerks();                            /* and how much more or less that was than in the step before and in the one after */
float       lift();                             /* how far a strip of it is lifted now, degrees */
std::string where();                            /* the worst step: how far, which leg, where in her, which state */

/* For the watcher (witness.h), without "her measured on": how far a leg comes through the cloth of her dress now, cm, and where, in the space of her model,
 * out of the triangles of one look at her: begins, takes each of them, then through. The cloth's own memory isn't touched. */
void        begins(DogActor *her);
void        takes(const RosePan_I3dTriangle &t);
float       through(const float *nodes, float *at);

/* Every step of her bones as they are drawn goes into this file, after her model with the share each bone has in each corner. "+NAME": the same file
 * goes on, and what comes now is called that. "": no more. For tools/skirt.py. */
void records(const std::string &file);
} // namespace ror15::skirt
