/* One world at a door: she goes over the doorstep on her own feet, and the rooms change around her (doorway.cpp). */
#pragma once

#include <string>

struct DogActor;
struct MagLifePC;

namespace ror15::doorway
{
/* A door starts to move: it leads from this room to that one, `over` counts a place of this room over into that one. */
void  begins(int from, int to, const float *at, const float *way, const float *over);
void  noWay();                                      /* the two rooms don't meet: a lift, a ladder, a scene */
bool  otherSide(const float *spot);                 /* the script stands her behind the door she wants to open, and shows it from there (1:179, 1:181): then all is as in 2006 */
bool  joined();                                     /* the door that is opened now leads straight into the next room */
int   opens(int steps);                             /* the script waits so long for the opening; the last steps of it are hers to walk */
int   walksOn(DogActor *she);                       /* the script would let the picture go dark: she walks instead; the steps until she is over the doorstep */
int   waits();                                      /* so long the script has to wait now; 0: as it says */
bool  walking(bool still = false);                  /* still: and the rooms haven't changed yet */
void  step();                                       /* every step of the game, before the scripts */
void  leaves();                                     /* the rooms change now */
void  arrives();                                    /* the script has set her down in the next room */
void  placed();                                     /* every step, after the scripts: her place is the one she had, counted from the other room */
void  goesOn(MagLifePC *pc);                        /* the first step in which she can be moved again */
bool  leafStands(const DogActor *who);              /* the door she came through: it is open, she sees it shut behind her */
bool  leafStands();                                 /* and it is still open */
void  shape(DogActor *who);                         /* its figure, once it has its pose: she has pushed it further open */
bool  pushes(float hinge[2], float along[2]);       /* she does it right now: where the leaf is, from its hinge along it */
bool  leafWall(float a[2], float b[2]);             /* it can't be pushed any further: from its hinge to its edge it is a wall for her (edges.cpp) */
void  leafSlams(int steps);                         /* she pushes it shut, though she stands in its way */
float leafOpen();                                   /* how far it stands open now, degrees; 0: there is none */
bool  hides();                                      /* no black picture now */

/* for the tests: what the picture showed on the way through */
void  measures();
void  seen(const float *eye, const float *her);
struct Shown
{
    float body = 0.0f, eye = 0.0f, off = 0.0f;      /* cm between two pictures, of her and of the camera; and how far the camera was from her */
    float stood = 0.0f;                             /* ms the longest picture stood */
    int   melts = 0;                                /* pictures with the one before still in them */
    int   steps = 0;                                /* from the button until she can be moved again */
    float in = 0.0f;                                /* cm that her body was in the leaf at most */
    const char *part = "nothing";                    /* and what of her */
    float swing = 0.0f;                             /* how far the leaf turned between two pictures, degrees */
};
const Shown &shown();
const char  *told();                                /* how the last door went: one place, or why not */
bool  standsOpen(unsigned oid);                     /* this door of the room stands open now, as if she had just come through it, and she behind it */
std::string leafWays();                             /* which ways from there lead across its leaf, to the other doors and the roomy places */
void  melted();
void  roomGone();                                   /* the room she was in is not there any more */
void  mark();
} // namespace ror15::doorway
