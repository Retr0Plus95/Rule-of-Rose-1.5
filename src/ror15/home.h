/* Where the files of 1.5 lie (design/launcher.md, "What the download needs"; no ROM counterpart). The tools say it at the start with settings, and what they say goes first. A player has no tools: in the
 * download our files lie beside the program, and what the player changes lies with the saves. */
#pragma once

#include <string>

namespace ror15::home
{
const char *setting(const char *name);                          /* what was given at the start; else, in a download, its own place; else nullptr, as std::getenv */
bool        player();                                           /* a download, started by itself: mods/ror15 lies beside the program and nobody gave ROR15_PROJECT or ROR15_FEEL */
bool        discThere();                                        /* false: the game can't start, and the player was told why (a window, never in a hidden test) */
std::string discWrong(const std::string &chosen);               /* an image or a folder the player has chosen: what is wrong with it, "" when it is right */
} // namespace ror15::home
