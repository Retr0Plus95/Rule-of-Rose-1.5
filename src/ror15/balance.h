#pragma once
/* Everybody's hidden balance, and the one blow that finishes who has lost it (balance.cpp; the numbers in balance.def). */

namespace ror15::balance
{
void  comes(unsigned oid);                      /* somebody new, maybe with the number of one from before */
void  dies(unsigned oid);                       /* he is killed: that is the end of it */
bool  reels(int slot);                          /* once a step for each enemy; true: he is down and does nothing else */
int   struck(unsigned oid, int damage);         /* her blow lands: what it does to him now, more when it is the finishing one */
void  thrown(unsigned oid, float much);         /* he stumbles against something */
void  aside(unsigned oid);                      /* she turned his blow aside */
void  blocked(unsigned oid);                    /* she held it off */
bool  broken(unsigned oid);                     /* open for the finishing blow */
bool  near();                                   /* somebody like that is right before her: the next blow is that one */
float now(unsigned oid);                        /* 0 to 1, for the tests */
float weighs();                                 /* what the blow under way does to somebody who holds 1 */
void  shows(unsigned oid, float lost, int calm); /* near the end he sways and breathes hard. calm: steps since something last shook him */
float bossLoses();                              /* what her weapon costs a boss */
float bossBack(int calm);                       /* and what he finds again in this step */
int   finishStands();                           /* steps the world stands still longer for the blow that has just landed */
}
