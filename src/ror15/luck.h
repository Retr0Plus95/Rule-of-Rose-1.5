/* Different the second time (design/chapter-one.md; no ROM counterpart). Whoever plays chapter 1 again knows where the boards creak, which piece of the dress is right and where the boy sits at the
 * end. So every new game after the first one lies a little differently: the loose boards, the pieces in the Sewing Room, his hiding place, what is in the wrong drawers. It stays so for the whole
 * game and stands in its save. An old save, a test and the first game have the number 0: all of it as the files say. */
#pragma once

#include <map>
#include <sstream>
#include <string>

namespace ror15::luck
{
constexpr int MOST = 15;

int  number();                                                  /* of this game; 0: as the files say, and whenever the switch is off */
int  of(int places, int which = 0);                             /* one of so many, counted from 0. Two games in a row never have the same one; which: things that shouldn't all move together have another number */
bool swaps(int which);                                          /* yes or no, the same for a whole game */
void begins();                                                  /* a chapter from its beginning, not out of a save: a new game gets its luck, when somebody plays it */
void step();                                                    /* every step: has it got as far as the hunt? Then the next new game gets another one */
bool order(std::istringstream &in, std::string *more);          /* yard luck N | begins | counts */
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::luck
