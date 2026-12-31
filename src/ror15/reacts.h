#pragma once
/* How somebody takes a blow of hers: the part that was touched bends, he stumbles the way he was struck (reacts.cpp, the numbers in reacts.def). */
struct DogActor;

namespace ror15::reacts
{
void struck(unsigned oid);                                              /* her blow has landed on him */
float pace();                                   /* of a stumble: quicker when she pushed him */
int  stumbles(unsigned oid, bool behind);                               /* -1: as in 2006. 0: he only jerks. 5000 to 5003: a step to the front, back, left, right.
                                                                           20 or 30: into a wall, he falls on his back or on his face */
bool roomFor(unsigned oid, const float *from, float way, float far);       /* from there so many cm that way: a floor, no wall, and nobody in the way */
int  turned(unsigned oid);                                              /* degrees, so far the part that was struck really turned in this step: for tests */
int  bent(unsigned oid);                                                /* degrees, the part that bends most just now: for tests */
void bend(DogActor *who, unsigned char *poses, int count);              /* his pose of this step, before it becomes matrices */
}
