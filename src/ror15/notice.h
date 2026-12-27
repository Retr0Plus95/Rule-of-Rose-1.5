#pragma once

#include <map>
#include <string>

struct GamAreaTrg;
class Eff0;

/* What she notices (notice.cpp): she turns her head to what she can use, what can be picked up flickers as in 2006, and through her own eyes a place glints. */
namespace ror15::notice
{
/* gamtrg.cpp. asks: true when this place is only asked whether it would work, with *pos moved to its edge when she is near: Cross isn't pressed, so nothing can come of it. */
bool  asks(const GamAreaTrg &trg, const float **pos);
void  works(const GamAreaTrg &trg);                             /* all but the press is there */
float counts(float x, float z);                                 /* how far it is for her, and further when she doesn't look that way: the least one is what she notices */
void  tick();                                                   /* once a step */
float head();                                                   /* how far her head is turned to it, radians */
float faint(const Eff0 *eff);                                   /* effman.cpp: how strong this flicker is drawn, 1: as in 2006 */
void  facts(std::map<std::string, std::string> *f);
} // namespace ror15::notice
