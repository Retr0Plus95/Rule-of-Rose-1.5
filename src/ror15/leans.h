/* Her head and her shoulders never go into a wall, a shut door or furniture (mark 728): she straightens or leans away from it, and thrown down before one she comes to lie that much
 * further back (leans.cpp). Switch head_room. */
#pragma once

#include <map>
#include <string>

struct DogActor;
struct MagLifePC;

namespace ror15::leans
{
void shape(DogActor *she);                      /* after everything else that gives her a pose, before she is drawn */
void backs(const MagLifePC *pc, const float *move, float *out);       /* a step of hers, before it is asked whether it is free: falling before a wall she also goes back from it */

/* how deep she is in there, on the bones she is drawn with, in every step and every view, since mark() */
void look(const DogActor *she, const float *nodes);
void mark();
float now(int part);                            /* in the last step alone, cm: 0 her head, 1 her shoulders */
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::leans
