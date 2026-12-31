/* Moves of her own (acts.cpp): the step aside, the leap, the jump out of a run and the one on the spot. The disc has no motion for them.
 * Switch own_moves. */
#pragma once

struct MagLifePC;
struct DogActor;

namespace ror15::acts
{
enum Kind { ASIDE, LEAP, RUNS, SPOT };          /* RUNS: a jump out of her run; SPOT: one where she stands */

/* strong: 1, or how much of it her breath and her health leave. stance: her weapon is up and stays there. False: there is no room. */
bool start(MagLifePC *pc, Kind kind, float to, float strong, bool stance, bool small = false);
bool go(MagLifePC *pc);                         /* one step of it; false: something else took her */
bool on();
Kind kind();
int  step();                                    /* the step she is in, from 1 */
int  length();                                  /* and the one after which it is over */
bool frees();                                   /* a step with her weapon up: she stands already, a blow may take over */
bool airy();                                    /* off the ground */
bool small();                                   /* she is in the small leap of the dive's button */
bool untouched();                               /* nothing hits her */
bool passes(const float *from, const float *to, unsigned oid);     /* in a leap she goes over and between them; and out of one she stands in */
float lift();                                   /* of her feet, cm */
void lands();                                   /* back at once into standing or running: it has done what it is for */

void stops();                                   /* something else took her in the middle of a step aside: its pose ends too. It used to stay until the next step */
void        ends();                 /* whatever she is at, a jump too: she is somewhere else now */

/* Weapon up, switch light_feet: she walks with steps of her own instead of the motions of 2006. */
bool light(MagLifePC *pc);                      /* it is so: the motion under it is the one she stands in */
bool walks(MagLifePC *pc, float way);           /* one step of that way; false: the game's own */
bool goesOn(MagLifePC *pc);                     /* the weapon is let go, or sinks for a sprint, while she walks with it: she goes on, and turns into her way as she goes */
bool unwinds();                                 /* she does that now */
float unwinds(MagLifePC *pc, float off);        /* one step of it: how far she turns, of so much that is left */
float grips();                                  /* weapon up, both hands on a short handle: so much is her left one held to it, 0 to 1 */
float low();                                    /* nobody is near, and what she holds has sunk: 0 to 1 */
void eager(float much);                         /* of that pace from now on, 0 to 1 */
void rounds(int step, int lasts, float by, float left);     /* she turns round on the spot (about.cpp): this step of it, of so many, how far in all, what is still to go. Her feet do it in two steps */
float turnsTo(const DogActor *she);             /* 1: to the right, -1: to the left. Her legs don't cross that way */
void stays(MagLifePC *pc, const float *place, int steps);   /* and she doesn't leave the place: what she had of a pace runs out within 4.5 cm of it */
void shifts(MagLifePC *pc, int steps);          /* her body goes with it over the foot that has landed, in so many steps */
void glides(MagLifePC *pc, float *move);        /* she stops: what is left of her pace */
bool flows(const void *who);                    /* walking and running, her feet are where acts.cpp has them (gait_flow): the steps in the motion aren't hers */
void sounded(const void *who);                  /* a step of somebody was heard */
int  sounds();                                  /* so many of hers since mark() */
bool echo(const void *who, bool foot);          /* that foot was heard a moment ago already */
bool trod(const void *who);                     /* one of those steps has just come down, once: for the sound of it */

/* On her way through a door: her hand leads it, her arm pushes it, her shoulder hits it, both hands and her weight push it (no breath left);
 * towards her: her hand draws it, swings it open with her weight, tears it, both hands haul at it. */
enum Door { QUIET, PUSH, SHOULDER, WEIGHT, DRAW, PULL, TEAR, HAUL };
void door(DogActor *she, Door how, int since, int leaf, DogActor *who);        /* every step of it; leaf: the step in which it gives way */
void steps(DogActor *she, bool goes);                   /* every step in which a door has her and she isn't yet where its move wants her: on her own feet. goes: still on her way */
float inLeaf(DogActor *she, DogActor *who, const char **part);  /* for the tests: cm that her body is in the leaf of this door, or a hand through it; and what of her */
bool leafLine(DogActor *who, float hinge[2], float along[2], float shut[2]);     /* from its hinge along the leaf, and along the shut one; WIDE cm */
constexpr float LEAF_WIDE = 84.0f;
void leafTurns(DogActor *who, float more);      /* its figure, once it has its pose: the leaf and what hangs on it turn that much further round the hinge */
bool leafAt(DogActor *who, float hinge[2], float along[2]);     /* where the leaf of this door is now: its bone, and which way it lies */
DogActor *figure();                             /* she, on her way through a door; the scene has no player then */

void shape(DogActor *who);                      /* her pose, after the motion and before anything is drawn or asked of it */
float stride(DogActor *who, int motion);        /* the second of this walk or run in which her feet are as they are now */
float ground(float x, float z, float near);     /* how high the ground she walks on is there (y points down); near: about where it is */
float wide();                                   /* and the furthest her two ankles were from each other, seen from above, cm */
int   stood();                                  /* and the most steps in a row in which she hardly went */
int   falls();                                  /* for tests: footfalls with the weapon up since mark() */
bool  somebody();                               /* an enemy near her, or one she keeps her eye on */
float skates();                                 /* how much of her way the foot she stands on goes along, percent */
float trembles();                               /* the furthest her hands trembled since mark(), cm */
float looksBack();                              /* how far her head is turned over her shoulder, degrees; to her left it is below 0 */
float foot();                                   /* how high the lower one of her feet is over the ground now, cm */
float hips();                                   /* the lowest her hips were since mark(), cm over the ground */
float leans();                                  /* degrees her back leans forward at most */
float chestWent();                              /* and how many degrees her chest went to and fro against where she faces */
float slides();                                 /* for tests: the most a standing foot slid during a move since mark(), cm; sum of one stand */
bool  stands(int side);                         /* 0 her right foot, 1 her left one: is it on the ground, as she was drawn last? */
float slipsNow(), twitchesNow();                /* for the watcher: a foot on the ground, and the jerk of a knee or an ankle, in the last step alone, cm */
float slips();                                  /* the most such a foot went in one single step, whatever she did, cm: turning, stopping, walking too */
const char *slipped();                          /* which foot that was, the step since mark(), and what she did */
int   lifts();                                  /* how often a foot that stood has stepped somewhere else, with the weapon up or as she comes to a stop */
float jerks(int *at);                        /* the greatest jerk of a knee or an ankle against her hips, cm: more in one step than in the one before and the one after; and which step */
float leaf();                                   /* how near her hand or her shoulder came to a door she went through, cm */
void unseen();
void rested();                                           /* nothing is left of how she went before: a test begins */
void mark();
} // namespace ror15::acts
