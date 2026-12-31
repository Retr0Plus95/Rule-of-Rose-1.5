/* How her blows answer the buttons (swing.cpp). Every one of these does nothing while quick_blows is off. */
#pragma once

struct MagLifePC;
struct BedPad;

namespace ror15::swing
{
float pace(MagLifePC *pc);                              /* how fast she swings what she holds; 1 as in 2006 */
bool over(MagLifePC *pc);                               /* block and step may begin now: the blow has counted, or the weapon hasn't swung forward yet (heavy.h) */
void pad(MagLifePC *pc, BedPad *pad, int *wants);       /* every step of a blow: a press is kept, a step ends the rest */
bool nextNow(MagLifePC *pc, int combo, int wants);      /* the next one of the row starts, although the last hasn't played out */
bool again();                                           /* pressed late in the last one of a row: a new row */
bool turnsBefore(MagLifePC *pc);                /* Cross with the weapon up: true when she has to turn round first, the blow follows */
bool spent(MagLifePC *pc);                      /* this blow has counted: the next thing may begin */
void aims();                                    /* the first blow of a row: she turns to the one she fights while she draws back */
bool raised(MagLifePC *pc, BedPad *pad);               /* Cross in the same instant as the raise: she strikes */
bool dodges(MagLifePC *pc, BedPad *pad, float *to);     /* Circle, now or a moment ago while the blow still counted; to: where, NAN is back */
void inDodge(BedPad *pad);                              /* Cross during a dodge is kept until she stands */
bool steps(float *back);                                /* she is in a dodge; back: from where she is to where it began, x and z */
float offOf(MagLifePC *pc);                             /* how far the one she fights is from where she looks, radians; 0 when nobody is near */
void facing(MagLifePC *pc);                             /* one step of turning to the one she fights */
bool strikes(MagLifePC *pc);                            /* and then she strikes */
}
