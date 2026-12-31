/* Locking on (lockon.cpp). While her weapon is up she keeps facing one of them, and so do the two new views. Does nothing while the
 * switch lock_on is off. A header of its own: who asks here is built again, nobody else. */
#pragma once

struct MagLifePC;
struct BedPad;
struct UtlEnemyInfoBuf;

namespace ror15::lockon
{
unsigned who();                                 /* the one she is locked on, as the game numbers its things; 0: nobody */
bool     at(float *trunk);                      /* where the middle of him is; false: nobody */

void     tick(MagLifePC *pc, BedPad *pad);      /* once a step she listens: whom, and she turns to him */
void     pushed(float right, float down);       /* the mouse, in radians since the last picture */
void     turnsAway();                           /* she turns right around on purpose: from now on only whoever stands in front of her */
unsigned behind(MagLifePC *pc, float *to);      /* the one behind her back, where she could go over to him now; to: that way. 0: nobody */
bool     toward(unsigned oid, float *to);       /* the way to him, as he stands now */
void     over(unsigned oid);                    /* it is him from now on */
float    round(float heading, bool walks = false);     /* the way of a step: one to his side goes round him and keeps its distance */
int      pick(const UtlEnemyInfoBuf &all, int nearest);         /* whom her blow is for, when the game would take this one */
void     draw();                                /* the mark on him, once a picture */
} // namespace ror15::lockon
