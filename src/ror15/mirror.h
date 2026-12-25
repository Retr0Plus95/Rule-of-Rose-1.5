/* A room with a surface that mirrors (1:174 at 96 cm, 1:178 at 205 cm). The game draws everybody twice there: first turned over in it, with
 * her place and size changed for that moment, then as they are (MagScene::drawActorMirror). What 1.5 does to her pose reckons with where she
 * stands and counts its steps, so it leaves the first one alone: there she is drawn as the step before left her, whole, also when the view is
 * through her own eyes. */
#pragma once

struct DogActor;

namespace ror15::mirror
{
bool on();                              /* now she is drawn in the mirror */

struct Guard                            /* as long as that lasts */
{
    Guard();
    ~Guard();
    Guard(const Guard &) = delete;
    Guard &operator=(const Guard &) = delete;
};

/* Around the game's own work on a pose: her pose of the last step is kept, and given back for the picture in the mirror. */
void keeps(DogActor *who);
void gives(DogActor *who);
} // namespace ror15::mirror
