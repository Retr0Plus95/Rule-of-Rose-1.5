/* What she sees of herself through her own eyes, and the view from there, picture by picture. */
#pragma once

#include <cstdint>

struct DogActor;

namespace ror15::eyes
{
enum Kind { NOT_HERS, ARMS, BODY, WEAPON };     /* WEAPON: what she holds, it goes with her arms. NOT_HERS: her head, never drawn */

/* One step of the game as the view through her eyes left it. */
struct Step
{
    float yaw, pitch;
    float body;                                 /* where she herself is turned */
    float axis[3];                              /* what she turns around */
    float eye[3];
    float trail[2];                             /* the eye comes a little after her */
    float mouse[2];                             /* turned by the mouse in this step: yaw, pitch */
    float guard;                                /* 0..1: her weapon is up */
    float own;                                  /* 0..1: she turns with the view */
    bool  free;                                 /* the mouse turns it */
};

void step(const Step &now, bool jump);
void leaves();                                  /* another view, or none */
bool on();
bool away();                                    /* the eye isn't in her head yet, it comes after her through a door: nothing of her is drawn */
extern float spins;                             /* how far the view turned in this step, radians: also in the view from behind */

/* One of the pictures of a step. t: the share of the way from the last step to this one; geometry: the same for the models. The
 * mouse is newer than the step: view is turned by the rest of it. */
void picture(float t, float geometry, float *view);
float        before(int kind);                  /* how far ahead a wall is that her arms and what she holds have to be drawn before, cm; 0: none is near */
const float *body(int kind);                    /* and her arms with it: a matrix after the model's own */
bool placed();                   /* body() belongs to this step: a hidden game in a hurry doesn't draw each one */

/* Her model: which bones belong to what. nullptr: these aren't her bones, or all of her is drawn. hasBones may move her arms. */
void        hasBones(DogActor *her, float *nodes);
const char *parts(const float *nodes, unsigned count);
bool        apart();                            /* her arms are drawn by themselves, not joined to her body */
float       cuff();                             /* how far her right hand stands over the edge of its sleeve as she sees it, degrees: below 0 the sleeve hides it */
bool        noBody();                           /* only her arms */

/* For tests, since mark(). */
void  mark();
int   openEnds();                               /* steps in which her neck or a shoulder stood open in the picture */
float weaponSeen();                             /* of what she holds, from her hand to its tip, so much was in the picture in her blows, percent; -1: no blow */
int   leftOver();                               /* steps of a blow in which her left arm lay over the middle of the picture */
float offHandle();                              /* how far her left palm was from the handle in one, at most, cm; as it is drawn */
float jolt();                                   /* the greatest change of the eye's speed from one step to the next, cm */

extern int recording, drawing;                  /* a whole model that is hers: while its order is written, while it is carried out */
int        kindOf(const DogActor *who);

float tune(const char *name, float value);      /* a number to try, out of a file */
} // namespace ror15::eyes

namespace ror15::look
{
bool     withPad();                             // the controller was used last, not the keys
uint64_t playedAt();                            // when a key or the controller was last used to play: SDL's milliseconds
void waits(float *right, float *down);          /* what the mouse did since the last step took it, radians */
}
