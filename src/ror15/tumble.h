/* The blow that knocks her down tears her out of the hands of the one who holds her, and she rolls away from there (tumble.cpp; the numbers in
 * tumble.def). Switch fall_frees; off: he goes down with her and is still there when she stands, as in 2006. */
#pragma once

struct MagLifePC;
struct DogActor;

namespace ror15::tumble
{
/* the blow, and her */
void  knocked(unsigned by, bool onBack);        /* this blow of his throws her down, on her back or on her face */
void  hurt(int how);                             /* she takes a blow, any of them: 4 and 5 are those that throw her down */
bool  goes(MagLifePC *pc);                      /* one step on the floor; true: she rolls or gets up out of it, the game's own move does nothing */
bool  lies();                                   /* she is on the floor and may roll as soon as she wants to */
bool  passes(unsigned oid);                     /* while she rolls: between the legs of this one */
bool  rolls();
/* The roll out of a sprint: moves.cpp takes her along, this is how she looks */
void  over(MagLifePC *pc, bool weak);
bool  overSteps();                              /* one step of it; false: it is done, or something else took her */
bool  overs();
float overView();           /* cm the camera behind her goes down with her */
float overHolds();          /* 1..0: how much of her arms and of what she holds is the roll's; then the run has them again */
bool  overSafe();                               /* nothing touches her */
float overPace(float comes, float leaves);      /* cm in this step */
void  shape(DogActor *who);                     /* her pose, before anything is drawn or asked of it */

/* those who hold her */
bool  tears(unsigned oid);                      /* asked by him in every step: true once, and he has to let go */
int   stumbles(unsigned oid, bool behind);      /* he has let go and stands on the floor: which way, and the number of that move */
int   stumblesOn(unsigned oid);                 /* and once more, from where he is then; 0: he stands */
bool  mayGrab(unsigned oid);                    /* she has stood free for a moment, and it isn't the one she was torn away from just now */

void  tick();                                   /* once a step */
void  rested();                                 /* a test begins */

/* for tests */
const char *does();                             /* "no", "falls", "rolls", "rises" */
int   held();                                   /* so many hold her now */
int   falls();                                  /* so often she was knocked down in somebody's hands since rested() */
int   acts();                                   /* steps from the last of these blows until she could do something again, free; 0: not yet */
int   next();                                   /* from then on until somebody held her again; 0: nobody has */
int   again();                                  /* and so many times somebody held her again within five seconds of it */
float far();                                    /* cm she got away with the last roll */
} // namespace ror15::tumble
