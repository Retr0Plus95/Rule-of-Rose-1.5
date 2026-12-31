/* The blows of 2006 as poses: her back, her shoulders, her head and both arms at any moment of any motion of hers, also of those that belong to a
 * weapon she doesn't carry. Read from the player's own disc while the game runs (poses.cpp). brawl.cpp makes her bare hands out of them. */
#pragma once

#include "ror15/bones.h"

struct DogActor;

namespace ror15::poses
{
enum Bone { ROOT, PELVIS, SPINE, CHEST, NECK, HEAD, SHOULDER_R, SHOULDER_L, UPPER_R, UPPER_L, FORE_R, FORE_L, HAND_R, HAND_L, FINGERS_R, FINGERS_L, THIGH_R, THIGH_L, CALF_R, CALF_L, FOOT_R, FOOT_L, BONES };
constexpr int CLOTH = 14;                        /* the bones of her skirt: every motion of the disc moves them by hand, so that the cloth lies on her legs */
constexpr int ARM[2][5] = { { SHOULDER_R, UPPER_R, FORE_R, HAND_R, FINGERS_R }, { SHOULDER_L, UPPER_L, FORE_L, HAND_L, FINGERS_L } };

struct Body                                     /* which way each bone goes, seen from her, and where her middle is */
{
    bones::V root = { 0, 0, 0 }, foot[2] = {};
    bones::R turn[BONES] = {}, cloth[CLOTH] = {};
};

bool ready(DogActor *she);                      /* her model has these bones, and the motions of the weapons are read (the first call does it) */
bool of(DogActor *she, const char *motion, float at, Body *out);        /* "sude_atk_hi", at so many 1/60 of a second */
Body seen(DogActor *she, const bones::M *all);  /* as she stands there now */
Body mixed(const Body &a, const Body &b, float t);                      /* below 0: away from b, over 1: beyond it */
/* The other way round, above her hips: what her right arm did her left one does. Her legs stay as they are. */
Body mirrored(const Body &body, const Body &rest);
Body otherSide(const Body &body);                /* all of her, her legs and her skirt too: what lay to her right lies to her left */
/* The same joint by joint, each bone as it hangs on the one above it: for two poses that lie or stand quite differently. root: how her middle lies then */
Body jointly(const Body &a, const Body &b, float t, const bones::R &root);
float lowest(DogActor *she, const bones::M *all);                       /* how low she reaches, with the flesh on her bones: y of her model, down is more */
void wears(DogActor *she, bones::M *all, const Body &body);             /* all of her above the hips; her legs go along */
void walksOn(DogActor *she, bones::M *all, const Body &body);           /* and her legs with the cloth over them */
void arm(Body &body, int side, const Body &from);                       /* this arm as "from" has it, seen from her chest */
void fists(Body &body, const Body &rest);                                /* both hands closed as in her stance: on the disc they hang half open in a blow */
void folds(Body &body, int side, const Body &from);                     /* and from the elbow on, seen from her upper arm */
void turns(Body &body, int first, const bones::R &r);                   /* everything above this bone goes along: SPINE, CHEST or NECK */
} // namespace ror15::poses
