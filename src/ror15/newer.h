/* Is there a newer version than this one? A download asks GitHub once at the start, and only for the name of the newest release; nothing about the player or the PC is told. Off: the switch "ask_newer". */
#pragma once

#include <string>

namespace ror15::newer
{
const std::string &mine();                      /* "0.1" out of mods/ror15/release.txt; empty: not a release */
const std::string &there();                     /* the newer one's name; empty: none, or nobody knows yet. Asked once a picture */
void               opens();                     /* its page, in the browser */
bool               later(const std::string &a, const std::string &b);          /* is a later than b? "v0.10" is later than "0.9" */
} // namespace ror15::newer
