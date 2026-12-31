/* The yards round the house as one place (no ROM counterpart). The path before the house (168), the one along its side (169) and the backyard (170) are three
 * rooms of the game with low fences between them, and each has a makeshift of the others in its own model: other posts, another tree, no house. One looks over the
 * fences, and the camera behind her goes over them: with every change of the room the makeshift became the real thing and the other way round. So all three stand there
 * as long as she is in one of them, and of each only what lies on its own ground is drawn, whichever of them the game is in (outdoors.cpp). */
#pragma once

#include "bed/bedpfh.h"

struct i3dContext;
struct I3dFog;
struct I3dLayer;
struct I3dView;

namespace ror15::outdoors
{
void step();                                                    /* every step of the game */
void arrives();                                                 /* the room has just changed: what is missing comes before the first picture */
void leaves();                                                  /* a chapter, a save, a jump: nothing of it is there any more */
bool joined(int here, int there);                               /* both are in the picture anyway: nothing has to come behind the gate between them */
void draw(i3dContext *ctx, I3dLayer *layer, const I3dView *view);
const I3dFog *fog(const I3dFog *its);                           /* the fog of this picture, where the room has this one */
int  side(const void *root);                                    /* whose ground counts for this model; 0: it is none of these */
/* A triangle of it, its corners in the room she is in. -1: left out. 0: drawn. Else so many planes it is clipped at; what is on their positive side stays. */
int  cut(int side, const float corner[3][3], float planes[2][4]);
int  changes();                                                 /* another number whenever other models stand there, or the line between them lies elsewhere */
bool keeps();                                                   /* what they look like is kept from one picture to the next, as nothing of them moves */
void worked(bool anew);                                         /* a piece of them was worked out anew, or was there from before */
int  kept();                                                    /* for tests: so many in a hundred, lately, were there from before */
int  count();                                                   /* for tests: how many of the others are there; how often one came or went; milliseconds a picture */
int  under(float x, float z);                                   /* whose ground is drawn at this place of the room she is in; 0: none of it */
int  loads();
float cost();
} // namespace ror15::outdoors
