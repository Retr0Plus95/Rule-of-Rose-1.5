/* Her figure for poses of our own: which bone is which, and the way from her model into the world and back (figure.cpp). Used by the push
 * (fists.cpp) and by her blows (brawl.cpp). */
#pragma once

#include "ror15/bones.h"

struct DogActor;

namespace ror15::figure
{
struct Limb
{
    int upper, lower, end;
};
struct Figure
{
    bones::Tree tree;
    Limb        arm[2], leg[2];                 /* 0: right */
    int         finger[2], pelvis = -1, spine, chest, neck, head;
    int         coat[6];                        /* its cloth: front right and left, back, sides. Below each hangs the hem. -1: none */
};
const Figure *of(DogActor *she);                /* nullptr: this model has not all of them */
bones::R heads(const DogActor *she);            /* from her model into the world */
bones::V where(const DogActor *she);            /* her model begins at her hips */
bones::V toWorld(const DogActor *she, bones::V p);
bones::V toHer(const DogActor *she, bones::V p);
bool     partOf(unsigned oid, const char *node, bones::V *out);         /* where this bone of somebody is, in the world */
/* The coat goes along with her legs. was, is: the way of each thigh before and now, in her model. */
void     coat(const Figure &f, bones::M *all, const bones::V *was, const bones::V *is);
bool     chestOf(unsigned oid, bones::V *out);
} // namespace ror15::figure
