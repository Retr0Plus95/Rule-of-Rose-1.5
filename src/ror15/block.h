#pragma once
/* The block, turning a blow aside, and who can be pushed (block.cpp; the numbers in block.def). */
struct MagLifePC;
struct BedPad;

namespace ror15::block
{
bool  ours(MagLifePC *pc);                      /* Circle with this in her hands is the block: not with a gun */
bool  pad(MagLifePC *pc, BedPad *pad, bool ready);      /* once a step. true: she blocks, nothing else happens. ready: she could begin now */
bool  meets(unsigned oid, int falls, int *damage);      /* a blow arrives. true: her weapon has taken it. falls: how she would take it */
void  press(MagLifePC *pc, BedPad *pad);        /* once a step during a blow */
bool  blocks();                                 /* she does right now */
bool  open(unsigned oid);                       /* she has turned its blow aside a moment ago */
bool  tooBig(unsigned oid);                     /* she can't push that one now */
bool  pushesBack(unsigned oid);                 /* she pushes that one. true: it is too big, and she will feel it */
void  slides(MagLifePC *pc);                    /* pushed, she slides back a little: once a step */
float pace(int item);
int   holds(int item);                          /* blows until it is a step more worn */
}
