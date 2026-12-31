#pragma once
/* The end of an enemy as the story sees it (dead.cpp). Its scripts don't look at anybody's life: they wait until he is in the state of a dead one. */
class EmyMain;

namespace ror15
{
bool storyKnows(const EmyMain *emy);
void killed(unsigned oid);      /* TskDamage::kill: every death goes through here, whoever dealt the last blow */
int  sinceDead();               /* so many steps ago it was so with the last one */
int  dying();                   /* for tests: killed, and the story doesn't know it yet */
int  nowhere();                 /* for tests: the most steps in a row somebody who lives has stood on no floor: nobody could end that fight */
int  deadLate();                /* for tests: so many steps after the blow it knew of the last one */
} // namespace ror15
