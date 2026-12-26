/* The light on her when she goes through a door (no ROM counterpart). Every room has lamps of its own for the figures in it, and in 2006 the picture was black while they changed.
 * Now she walks through, and in one step she and the leaf beside her stood in another light. In the views that go with her it goes over from one to the other. */
#pragma once

struct DogActor;
struct I3dLayer;
struct I3dLight;
struct I3dView;
struct i3dContext;

namespace ror15::crosslight
{
void      begins(int from, const float over[3], unsigned door);  /* she has just come out of that room; what was at X there is at X + over here; the leaf she came past */
void      frame(i3dContext *ctx, I3dLight *const figures[], const I3dView *view, void *fog);     /* once a picture: the eight sets of lamps of this room */
I3dLayer *layerOf(DogActor *who, I3dLayer *own);                 /* where this figure is drawn */
float     share();                                               /* for tests: how much of the new light it is, 1 when it is over */
} // namespace ror15::crosslight
