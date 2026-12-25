/* Turning round with the weapon up (about.cpp): half a turn on the spot in two quick steps, over to whoever is behind her. Switch armed_turn. */
#pragma once

class MagLifePC;
struct BedPad;

namespace ror15
{
namespace about
{
bool tick(MagLifePC *pc, BedPad *pad, bool stands);     /* once a step; stands: no step aside has her. True: she turns, and nothing else has her */
bool ours(const MagLifePC *pc);                         /* her weapon is up and the switch on: the turns of before don't count here */
bool on();                                              /* she turns now */
} // namespace about

/* Her view in the two new views, for it (ror15.cpp). */
bool  viewNow(float *yaw);                              /* false: the fixed cameras */
float viewAlong(float now, float end);                  /* it looks there now, and there in the end; what the player's hand has turned it by meanwhile */
void  viewAlone();                                      /* she has turned, or something else has her: the view goes the rest of the way by itself */
} // namespace ror15
