/* Do her limbs look right? Measured on the bones she is drawn with, in every step and every view: their lengths beside those of the
 * first step, and whether an elbow or a knee bends the wrong way. For tests, since mark(); with ROR15_LOG every step is written down. */
#pragma once

#include <string>

struct DogActor;

namespace ror15::limbs
{
void        look(DogActor *her, const float *nodes);
void        mark();
float       off();                              /* the bone that was furthest off its length, percent */
int         wrong();                            /* steps in which a joint bent the wrong way */
float       wrist();                            /* the furthest a hand was bent off its forearm, degrees */
float       spread();                           /* how far out to the sides both her hands were at once, percent of an arm's length: 68 in the pose of a body that has no move yet */
float       swing();                            /* how far an upper arm turned from one step to the next, at most, degrees: 12 in her run */
float       knee();                             /* how high a knee came, at most, over her hip, cm: -40 standing, -17 in a kick */
float       crosses();                          /* how far her ankles were on the wrong sides of each other, seen from above across her hips, at most, cm; 0: never */
float       twists();                           /* how far a foot on the ground pointed away from her hips, at most, degrees */
float       whirls();                           /* how far her hips turned from one step to the next, at most, degrees */
float       turned();                           /* how far her hips have turned, degrees; */
float       headFirst();                        /* and how far ahead of them her head was on the way, at most */
float       chestFirst();                       /* and her chest */
/* The same of the last step alone, for the watcher (witness.h): nothing is added up. */
struct Now
{
    float off = 0.0f, wrist = 0.0f, crosses = 0.0f, twists = 0.0f, swing = 0.0f;
    bool  wrong = false;
};
const Now  &now();
std::string worst();                            /* where that was */
} // namespace ror15::limbs
