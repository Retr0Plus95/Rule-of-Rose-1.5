#pragma once
/* Everything the game knows about the enemies that are here, for tools/enemy.py (scan.cpp). */
#include <string>

class EmyMain;

namespace ror15::scan
{
std::string enemies();                          /* who they are, all their numbers, and every move: length, way, turn */
void        begins(EmyMain *emy, int motion);   /* a move is shown (the order "enemy plays N"): it is measured on the model from here on */
void        step(EmyMain *emy);                 /* once a step of it: which limb is how far out, and how fast */
}
