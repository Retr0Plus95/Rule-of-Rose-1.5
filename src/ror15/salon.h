/* Where she waits while the start page is up and nobody plays yet: the Salon of the airship, by the gramophone, with Brown. It is nobody's game: nothing of it is saved. No ROM counterpart. */
#pragma once

#include <map>
#include <string>

namespace ror15::salon
{
void  enter();                                  /* she is to be put there; from the title as well */
bool  comes();                                  /* asked for, and not there yet */
bool  failed();                                 /* she was asked for and never came: then the title of 2006 stays */
bool  there();                                  /* she stands there */
bool  waits();                                  /* either of them: what goes on is nobody's game, and must not be written down */
void  step();                                   /* once a step of the game */
void  leaves();                                 /* another game is asked for: the music goes */
bool  view(float *eye, float *at, float *lens);
void  facts(std::map<std::string, std::string> *f);
} // namespace ror15::salon
