/* Her bare hands: which blow comes, when it counts, and how she looks while she deals it, in every view (brawl.cpp; the numbers in brawl.def).
 * Switch fist_rows: they grow out of each other, and out of a step and a sprint. Switch own_blows; off: punch, swipe and kick as they were before, or as in 2006. */
#pragma once

struct MagLifePC;
struct DogActor;
struct UtlEnemyInfo;

namespace ror15::fists
{
struct Place;
}

namespace ror15::brawl
{
bool on(const MagLifePC &pc);                   /* the switch is on, and her hands are empty */
bool falls(unsigned oid);                       /* he falls, or lies there */
bool lying(unsigned oid, float floor);          /* his back is on the floor, also when the game doesn't say so yet */
int  begins(MagLifePC *pc, int combo, int height);      /* a blow begins: which one, and the height the game is to think of */
bool doing();
bool kicks();                                   /* it is the kick */
bool kicks_();                                  /* the same, asked while it begins */
bool leg();                                     /* she strikes with a leg */
bool weak();                                    /* a kick without breath: nobody falls */
float times();                                  /* what this place in the row does, times the usual */

bool runsIn();                                  /* the blow that begins now is a kick out of a sprint */
float heavy();                                  /* how hard it looks on him, 0 to 1: the kick bends him double, the end of a row sends him stumbling. Not what it costs him */
void flies(unsigned oid, float cm);              /* he slides so far away from her */
void lands(unsigned oid);                       /* it has just hurt him */

/* its beats */
void steps(MagLifePC *pc);                      /* once a step, before anything is asked */
bool counts();
bool drawn();                                   /* drawn back: a held button keeps her here */
void holds(bool still);
void asked(bool more);                          /* the next one is asked for already: she doesn't go back into her guard between the two */
bool next();                                    /* the next one may begin */
bool drawing();                                 /* it hasn't swung forward yet */
bool spent();                                   /* it has counted: block and step may begin */
bool ends();                                    /* the one under way is the last of a row */
bool walks();                                   /* with the stick she may walk out of it */
bool over();
bool touches(const UtlEnemyInfo &e);
const char *meets(float *way);                  /* the bone of his that it meets, and which way it goes, cm a step in the world, 3 numbers */

/* For the doors: true in the one step in which her foot is out. foot: where, way: which way it goes, both in the world, 3 numbers. */
bool kickLands(float *foot, float *way);

/* how it looks */
void shape(DogActor *who);                      /* her pose, before anything is drawn or asked of it */
int  which();                                   /* counts up with every blow */
void eyes(const fists::Place *from, const fists::Place &rest, fists::Place *to, float *out, float *foot);      /* through her own eyes; both for a right hand */
void aims(int side, const float *face, float *hand);    /* his face and her hand, right, down and ahead of her eye: the hand goes to his face */
bool face(float *at);                           /* where his face is, in the world, while a hand strikes at him */
float bleeds();                                 /* how much blood this blow draws, 1: as a weapon does */
float eyeFoot(float *at);                       /* where her foot is held before her eyes, and how much of that is left: a stomp goes down to where it really is */
bool left();                                    /* it is her left foot: she stamps with it, as in 2006 */
float lower();                                  /* over the shoulder: the picture goes down to a small one before her, or to one who lies there, radians */
float nods();                                   /* and how far the picture goes down with it, degrees */

/* for tests */
void        only(const char *look, int side = -1);             /* this look and no other, where it fits; "": all of them */
const char *look();                             /* the one now, or the last one */
int         side();                             /* 0: her right */
int         step();
float       fist();                             /* how high over the floor the hand is that strikes, or her knee, cm */
int         same();                             /* how often one look came twice running: never */
} // namespace ror15::brawl
