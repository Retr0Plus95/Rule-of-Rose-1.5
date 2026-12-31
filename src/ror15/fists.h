/* Her bare hands in her own picture, and the push in every view (fists.cpp; the numbers in fists.def). */
#pragma once

struct MagLifePC;
struct DogActor;

namespace ror15::fists
{
/* the push */
float away(unsigned oid, const float *base);    /* cm from her to him: to his middle or his chest, whichever is nearer */
bool  reaches(unsigned oid, const float *base); /* her hands get as far as him */
unsigned before(bool alsoBig = false);          /* who stands right in front of her and would go back from a push now; 0: nobody. The drawn button shows on him */
bool  isAnOrder();                              /* Triangle, Circle or Square: is it meant for Brown? A script asks. false: she fights with it */
bool  asks(MagLifePC *pc, unsigned short *trig, bool ready);    /* Triangle, and somebody is there: she pushes. It is taken off the buttons then */
void  begins(MagLifePC *pc);                    /* a blow begins, and it is a push */
bool  pushing();
bool  kicks();                                  /* the same, but a weapon is up: her foot does it, and both hands stay where they are */
bool  kicksNext();                              /* asked while it begins */
bool  touches();                                /* in this step her hands are on him */
float flies();                                  /* cm he slides back from it, on top of his own steps */
bool  free();                                   /* she can do the next thing */
bool  over();
void  carries(MagLifePC *pc, float *move);      /* one step of it: her step in */
const char *stance(const MagLifePC *pc);        /* the motion under it */
void  shape(DogActor *who);                     /* her pose, before anything is drawn or asked of it */

/* through her own eyes */
struct Place
{
    float at[3];                                /* the wrist: right, down, ahead of the eye */
    float palm, bent;                           /* as in fists.def */
};
bool  sees(int side, Place *out);               /* side 0: right. false: that hand stays where the motion has it */
bool  real();                                   /* her hands get all their joints for it: the disc's one bone for four fingers makes no fist */
float foot(float *at);                          /* a kick: where her right foot is in the picture, and how much of it already, 0 to 1 */
void  view(float *pitch, float *yaw, float *roll);      /* the picture goes with a blow, radians */
void  shown(int side, const float *wrist);      /* where it was drawn, in the world */
void  picture(int side, float *right, float *down);     /* for the tests: 0 is the middle of the picture, 100 its edge */
} // namespace ror15::fists
