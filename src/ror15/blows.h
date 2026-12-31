/* What kind of blow it is (blows.cpp): narrow or wide, charged, and what she was doing just before. All of it does nothing while the
 * switch new_blows is off. */
#pragma once

struct MagLifePC;
struct BedPad;
struct UtlEnemyInfo;

namespace ror15::blows
{
/* A move of hers is over. The next blow within a third of a second grows out of it. */
enum From { NOTHING, SPRINT, STEP, DIVE, TURN, DODGED, PUSH };  /* PUSH: Triangle, or Cross out of the block. STEP: to the side. DODGED: a blow of theirs went past her while she stepped */
void comes(From from);

bool asksWide();                                        /* and it was Square */
bool asks(MagLifePC *pc, BedPad *pad);                  /* a blow is asked for in this step: Cross, narrow, or Square, wide. It remembers which */
bool heldNow(MagLifePC *pc, BedPad *pad);               /* the same for a button that is already down */
int  first(MagLifePC *pc);                              /* bare hands: which of their blows a row begins with */
int  swings(MagLifePC *pc, int height, int combo);      /* one begins: which of the weapon's three swings it is to be */
int  row();                                             /* the how manieth of its row, from 0 */
const char *motion(const char *usual);                  /* a shove has its own */
float pace();
void window(float *from, float *to);
void pad(MagLifePC *pc, BedPad *pad);                   /* every step of a blow */
bool charges(MagLifePC *pc);                            /* true: she holds it back, nothing hits yet */
void carries(MagLifePC *pc, float *move);               /* a shove goes on in the way she ran */
bool shoves();
From growsFrom();                                       /* what a blow that began right now would grow out of */
bool shoveComes();                                      /* the blow that begins now is going to be a push */
bool  pushComes();                              /* the one on Triangle: whoever lies there, it is no stamp */
bool runsIn();                                          /* and she comes running */
bool shoveTouches(const UtlEnemyInfo &e);
bool mayHit(unsigned oid);                              /* a narrow blow is for one of them */
int  does(unsigned oid, int damage);                    /* and what it does then */
int  strength(unsigned oid, int usual);                 /* 2 puts it on the floor */
bool  heldBack();                                       /* the button is held, the weapon is drawn back */
float charge();                                         /* 0 to 1: how far the blow under way was drawn back */
float weight();                                         /* 0 to 1: how much of somebody's balance the last blow broke */
bool goesIn();                                          /* it grows out of a step or a dodge: she comes back in with it */
bool counters();                                        /* this blow answers one of theirs that she dodged at the last moment */
}
