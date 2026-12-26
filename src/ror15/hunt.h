/* The treasure hunt of chapter 1 (design/treasure-hunt.md, no ROM counterpart): what calls her to the next place, a giggle or three knocks or a chain; and the map that changes while it is
 * folded (hunt.cpp). Its lines stand in the backyard's file, mods/ror15/yard/places.txt; what she has done, the papers, the drawers and the hand are in yard.cpp, papers.cpp and seize.cpp. */
#pragma once

#include "ror15/yard.h"

#include <imgui.h>

#include <functional>
#include <map>
#include <sstream>
#include <string>

namespace ror15::hunt
{
bool on();                                                      /* the switch "The backyard of chapter 1" */
void clears();                                                  /* the file is read anew */
bool reads(const std::string &kind, std::istringstream &in);    /* one line of it. false: it isn't one of these, or it can't be understood */
void step();                                                    /* every step of the game */
void folds();                                                   /* the papers are put away: until they are taken out again nobody sees the map */
void onPaper(ImDrawList *draw, const std::string &picture, const std::function<ImVec2(float, float)> &at, float high, float alpha);      /* what stands on this paper today; at: a place of it, 0 to 1 */
void forgets();                                                 /* the chapter begins anew: what was counted for tests as well */
float inHere();                                                 /* seconds since she came into this room, as long as nothing kept her */
void leaves();                                                  /* another room, a save, a chapter */
bool order(std::istringstream &in, std::string *more);          /* "yard hunt ..." in a test */
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::hunt
