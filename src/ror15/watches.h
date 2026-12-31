/* The mended rabbit watches (design/sewing-room.md, "The rabbit watches"; no ROM counterpart). When it has both eyes, its picture among her papers looks towards whoever is nearest: a child, an
 * enemy, the boy behind the next door. Nobody near: straight at her. */
#pragma once

#include <map>
#include <string>

namespace ror15::watches
{
void step();                                                    /* every step of the game, in every chapter in which she can have it */
std::string picture(const std::string &name);                   /* what is drawn for that picture now: itself, or the rabbit as it looks somewhere */
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::watches
