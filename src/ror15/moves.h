/* How she moves: stepping aside, leaping, her pace and what costs her breath (moves.cpp), and looking around with the mouse (look.cpp). */
#pragma once

#include <libvu0.h>

struct DogActor;
struct MagLifePC;
struct MagScene;
struct BedPad;
union SDL_Event;

namespace ror15
{
inline constexpr int TIRED = 300, FULL = 1000;              /* the game's own limits for her breath */
inline constexpr int PETAL = (FULL - TIRED) / 6;            /* one of the rose's six */

bool  doorKnown(const float *at);                              /* the door at this place in this room opens when she walks into it */
float nearestDoor(float x, float z, unsigned *oid);         /* cm (doorstand.cpp) */

namespace moves
{
/* Breath. An effort takes petals; false when she hadn't that many left: then it is only half an effort, but never none. */
bool  effort(MagLifePC *pc, float petals);
struct Tired
{
    bool winded;
    int  rested;
};
Tired tired();
void  tired(const Tired &as);                    /* as it was then: a mark is played again */
bool  winded();                                 /* spent it all, and hasn't a petal back yet */
float rests(MagLifePC *pc, bool effortNow);     /* how much comes back in this step */

/* The buttons. asks: what she is to do, asked now or a moment ago. One button gets her out of the way, L1, and the stick says how: running
 * straight on she leaps, any other way is a step. (With a gun to reload, standing or aiming, it reloads.) Only the dive has a button of its
 * own, Triangle while she sprints. taps: the turn button, let go quickly. corners: held. */
enum Wish { NOTHING, STEP, LEAP, JUMP, HOP, DIVE };     /* with own_moves: L1 with the sprint button leaps, running straight on it jumps, without the stick she jumps where she stands */
void  chosen(BedPad *pad);                      /* another button for sprinting: the two change places */
void  buttons(MagLifePC *pc, BedPad *pad, bool sprint);
Wish  asks(MagLifePC *pc);
void  answered();
bool  sprintPressed();                          /* the sprint button, also while she can't be moved */
bool  busy();                                   /* in the air, or on the floor after a dive */
bool  strikes(MagLifePC *pc);                   /* a blow asked for during a move: as soon as the weapon is up */
void  rested();                                 /* nothing is left of how she went before: a test begins */
void  keeps(MagLifePC *pc, float part);         /* the move is over: this much of her pace goes on */
bool  taps();
bool  corners();

/* The leap: true while it has her. over: how much higher her feet are for what stands in the way. */
bool  leap(MagLifePC *pc, bool asked, float to);
bool  leaping();
bool  dives();                           /* she throws herself down, rolls out of a sprint or trips, until she is up again */
bool throws();                                  /* the dive is the throw to the ground (sprawl.cpp) */
bool  rolls();                                  /* the dive is the roll over her shoulder */
float stickHeading(MagLifePC *pc);
bool  askedWay(MagLifePC *pc, float *way);      /* where the stick points, or pointed when the button was pressed; false: nowhere */
void  runsAt(float least, float most);          /* the pace the next run begins with; 1: a run */
bool  stumbles();                               /* a leap without the breath for it: only a step, and nearly a fall */
const float *pace();                            /* cm in the last step: x, z */
float over();
bool  dive(MagLifePC *pc, bool asked, float to);    /* far and low, then she lies there for a moment */
void  falls(MagLifePC *pc);                     /* she trips over her own feet */
bool  safe();                                   /* nothing touches her just now */
float lift();                                   /* how high she is off the ground, cm */

/* Her pace. eases: once a step, before the stick is read. run, walk: what the two motions are to be multiplied by. */
void  eases(MagLifePC *pc, bool sprint);
float run();
bool  otherCamera(bool pressed);                /* R2, pressed in this step or held: the game may change its camera */
bool  sprintDown();                             /* the sprint button is held */
float walk();
void  had(float x, float z);                    /* cm a step: with that she goes on */
void  step(MagLifePC *pc, float *move);         /* the way of this step: it grows and fades, and through her eyes it goes where the stick points */

/* The classic cameras: the stick keeps its direction through a cut until it points elsewhere. */
void  watchCuts(MagLifePC *pc);
float keptTurn();
bool  classic(MagScene *scene);                 /* this picture, softly; the caller puts the camera back */
float classicKeeps(const MagScene *scene);      /* what the camera that is on is worth more, just after a cut */

/* Through her eyes. */
void  lookAsShe();                              /* put somewhere else: the view starts where she looks */
void  listens(const MagLifePC *pc);             /* every step */
bool  heard(int whose);                         /* the stick has changed since this one of its three readers (0 free, 1 weapon up, 2 the rest) asked last: in 2006 a change during a blow or a step was lost, and she kept the old way */
bool  viewTurns();                              /* one of the two new views is on: the stick means another way whenever it has turned */
bool  freeEyes();                               /* she looks where the view looks, and steps where the stick points */
void  faces(MagLifePC *pc);
struct Sway
{
    float up, side, roll, tilt;                 /* cm, cm, radians, radians */
};
Sway  sway(MagLifePC *pc, float went, float sideways);      /* once a picture: how far she went since the last, and how much of it to her right */
sceVu0FMATRIX *headless(DogActor *who, sceVu0FMATRIX *nodes);   /* her body as she sees it herself; anyone else as they are */
} // namespace moves

namespace look
{
bool     event(const SDL_Event *e);             /* true: it was for the game, nobody else gets it */
void     tick();                                /* once a picture: does the mouse belong to the game now? */
void     turn(float right, float down);         /* radians, as if the mouse had done it: for tests */
void     take(float *right, float *down);       /* radians since the last time */
unsigned buttons();                             /* 1: left, 2: right */
void     walks(bool on);                        /* as a tap on Ctrl */
bool     walks();                               /* the keyboard: a tap on Ctrl changes between walking and running, held it is the other one meanwhile */
} // namespace look
} // namespace ror15
