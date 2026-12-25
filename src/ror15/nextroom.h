/* What belongs to the room behind an open door besides its walls: its own light and fog, its doors, and the light that falls on her
 * while she goes from one into the other (nextroom.cpp). */
#pragma once

struct BedPfh;
struct i3dContext;
struct I3dLayer;
struct I3dView;

namespace ror15::nextroom
{
void      comes(int room, const char *name, const BedPfh &files, const float *shift);    /* it is loaded; shift: a place of it counted from here */
void      goes();                                           /* it is thrown away */
I3dLayer *layer(i3dContext *ctx, I3dLayer *other, const I3dView *view);     /* to draw it in: with its light and its fog */
void      draw(I3dLayer *layer);                            /* its doors */
void      leaves();                                         /* the rooms change now */
void      arrives(const float *over);                       /* she goes on in the next room; over: a place of the old one counted from here */
void      step();                                           /* every step of the game: how this room looks */

/* Around the drawing of one picture: the light and the fog are still partly those of the room before. */
class Light
{
public:
    Light();
    ~Light();
    Light(const Light &) = delete;
    Light &operator=(const Light &) = delete;

private:
    bool m_on = false;
};
} // namespace ror15::nextroom
