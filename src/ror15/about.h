/* The turn button (about.cpp): half a turn on the spot in two quick steps. With the weapon up over to whoever is behind her (switch armed_turn), and with her hands down out of a walk or a run
 * as well (switch turn_here). */
#pragma once

struct MagLifePC;
struct BedPad;

namespace ror15
{
namespace about
{
bool tick(MagLifePC *pc, BedPad *pad, bool stands);     /* once a step; stands: no step aside has her. True: she turns, and nothing else has her */
bool ours(const MagLifePC *pc);                         /* her weapon is up and the switch on: the turns of before don't count here */
bool on();                                              /* she turns now */
bool low();                                             /* and her hands are down */
bool mayHere(const MagLifePC *pc);                      /* hands down, and nothing else has her: she can turn where she stands */
void here(MagLifePC *pc, BedPad *pad, float by);        /* and now she does: so far, radians, above 0 is to her right */
bool byStick();                                        /* the turn that goes on now is one of those: */
bool thrown(MagLifePC *pc, BedPad *pad);                /* the stick alone points far away from where she faces: she turns there on the spot */
void rested();                                          /* nothing is left of a turn or of the stick before: a test begins, or a mark is played */
} // namespace about

/* Her view in the two new views, for it (ror15.cpp). */
bool  viewNow(float *yaw);                              /* false: the fixed cameras */
float viewAlong(float now, float end);                  /* it looks there now, and there in the end; what the player's hand has turned it by meanwhile */
void  viewAlone();                                      /* she has turned, or something else has her: the view goes the rest of the way by itself */
} // namespace ror15
