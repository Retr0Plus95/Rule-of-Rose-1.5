/* What belongs to the room behind an open door besides its walls: its own light and fog, its doors, and the light that falls on her
 * while she goes from one into the other (nextroom.cpp). */
#pragma once

#include "i3d/i3denv.h"

#include <functional>
#include <vector>

struct BedPfh;
struct DogModel;
struct i3dContext;
struct I3dLayer;
struct I3dView;

namespace ror15::nextroom
{
/* The room that has the same door at the same place of the world, -1: none. Some doors don't name what is behind them. moved: how far the places of a room lie from this one's; false: it isn't there. */
int sameDoor(int here, const float *at, int model, const std::function<bool(int, float *)> &moved);
/* A loose thing of a room: its figure, where it stands, how it is turned, and the moment of its motion it is held in (pose -1: it has none). */
struct Lying
{
    short model;
    float at[3], turn[3];
    int   pose = -1;
    float moment = 0.0f;
};
std::vector<Lying> looseNow();                             /* of the room she is in */
void      comes(int room, DogModel &model, const BedPfh &files);      /* it is loaded, and stands where it is seen from here */
void      goes();                                           /* it is thrown away */
int       figures();                                        /* its doors and loose things that are there now */
void      forgets();                                        /* another game was loaded: how she left the rooms isn't true any more */
I3dLayer *layer(i3dContext *ctx, I3dLayer *other, const I3dView *view);     /* to draw it in: with its light and its fog */
struct Look                                                 /* a room's light and its fog */
{
    float  ambient[3];
    I3dFog fog;
};
bool      looks(int room, const BedPfh &files, Look *look);  /* as she left it, or as its file has it */
I3dLayer *layer(i3dContext *ctx, I3dLayer *other, const I3dView *view, const Look &look);
void      draw(I3dLayer *layer);                            /* its doors, its loose things and ours */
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
