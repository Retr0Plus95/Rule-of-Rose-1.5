/* The numbers and switches of 1.5: what they are now, and what they are in the two presets. The list itself is feel.def.
 *
 * Not in ror15.h on purpose: only what reads one of them is built again when the list grows. */
#ifndef _ROR15_FEEL_H
#define _ROR15_FEEL_H

#include <string>

namespace ror15
{
enum View { VIEW_ORIGINAL, VIEW_BEHIND, VIEW_EYES };

constexpr float TRIED = -1.0f;          /* in the list: no value of 1.5's own yet */

struct Feel                             /* as it stands here: the 2006 game */
{
#define SLIDER(name, old, now, low, high, label, help) float name = old;
#include "ror15/feel.def"
    int view = VIEW_ORIGINAL;
};

/* The values now; looks at the file once a second. */
const Feel &feel();

/* The same values, to change them, and then into the file. Its comments stay. */
Feel &editFeel();
void  saveFeel();

/* These numbers as 2006 or 1.5 has them; view and what is still being tried stay as they are in `now`. */
Feel presetFeel(bool modern, const Feel &now);
bool sameFeel(const Feel &a, const Feel &b);

/* All the numbers as they are, for testFeel: a mark takes them with it. */
std::string feelUnusual();                      /* "view_speed = 1.4, usually 1", a line each */
std::string feelNumbers();

/* For a test: "name = value; name = value" on top of the numbers of the file, which rests until endTestFeel. A name it doesn't
 * know or a value out of range is left out; the first of them comes back in words. */
std::string testFeel(const std::string &numbers);
void        endTestFeel();
} // namespace ror15

#endif
