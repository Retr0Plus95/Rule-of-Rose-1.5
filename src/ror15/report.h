/* What is written down with a mark, without anybody being asked: the page of facts, the ring round the spot and what lies in it (report.cpp).
 * tools/wrong.py prints it. */
#pragma once

#include <string>

namespace ror15::report
{
struct Ring                                     /* as numbers of the picture, 0 to 1 from its upper left corner: the middle, and half as wide and as high as it is */
{
    float x = 0.5f, y = 0.5f, wide = 0.0f, high = 0.0f;
};

void        write(const std::string &id);       /* everything that is known now, beside the save of that name */
const std::string &version();                  /* "b925bc81, nothing changed since", or "unknown: ..." */
void        ring(const std::string &id, const Ring &r);         /* added to it */

struct Spot                                     /* what the page says about where and when the fault is to be seen: at the press, or so many seconds before it */
{
    Ring  ring, there;                          /* there: drawn into the film at that moment. Nothing drawn: wide is 0 */
    float before = 0.0f;
    int   chapter = -1, room = -1;              /* in which it was pressed: the save may begin in the one before. -1: an old mark doesn't say */
};
const Spot &spot(const std::string &id);        /* read again only when the page has changed */
std::string under(float x, float y, float *place = nullptr);       /* place: also of the bare room; what lies there: "her right arm", "Door to room 171", "the room" */
} // namespace ror15::report
