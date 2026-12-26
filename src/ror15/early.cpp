/* Cross takes things up while she walks or runs as well, and a press a moment before she is there still counts. In 2006 only a press
 * while she stood quite still did anything: pressed in the step in which she stops, it was lost (no ROM counterpart). */
#include "ror15/controls.h"
#include "ror15/feel.h"
#include "ror15/ror15.h"

#include "mag/maglifepc.h"

namespace ror15
{
namespace
{
constexpr int REMEMBERS = 10;               /* steps: a third of a second */
int           s_left;
bool          s_took;
} // namespace

void crossTook()
{
    controls::did(controls::USE_DOES);
    s_took = true;
}

/* A door, a person, a thing to look at: the press a moment ago counts there too, until it did something. */
bool crossLingers()
{
    return s_left > 0 && feel().early_press != 0.0f;
}

void crossDone()
{
    controls::did(controls::USE_DOES);
    s_left = 0;
}

/* Asked in every step she stands, walks or runs without a raised weapon. True: Cross did something, the step is over. */
bool crossTakes(MagLifePC *pc, bool pressed, bool stands)
{
    if (feel().early_press == 0.0f)
    {
        if (!pressed || !stands)
            return false;
        pc->pickUpNearItem();
        return true;
    }
    if (pressed)
        s_left = REMEMBERS;
    if (s_left == 0)
        return false;
    s_left--;
    s_took = false;
    pc->pickUpNearItem();
    if (s_took)
        s_left = 0;
    return s_took || (pressed && stands);
}
} // namespace ror15
