/* The world as it is now, whole: for tools/watcher.py saved (design/watcher.md, "Two ways, one result"; no ROM counterpart). Nothing is judged here. */
#pragma once

#include <map>
#include <string>

namespace ror15::world
{
/* On top of what a test can ask for: flags, numbers of the story, her bag and what she has put away, doors, everything that lies in the chapter, who is here, our switches. */
void facts(std::map<std::string, std::string> *f);
void saveComes();       /* a save has been read: only for the fault that is planted here */
} // namespace ror15::world
