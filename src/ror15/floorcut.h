/* The floor map with our own things on it: its cells are cut around them (floorcut.cpp, no ROM counterpart). */
#pragma once

#include <array>
#include <vector>

class SctLayer;
struct SctPathReq;

namespace ror15::floorcut
{
struct Shape
{
    std::vector<std::array<float, 2>> points;   /* x z, round it, no dents; already as much wider as a body needs */
    float                             height;   /* of the floor under it: another storey is left alone */
};

void cut(const std::vector<Shape> &shapes);     /* from the disc's own map each time; none: that map itself is back */
void leaves();                                  /* before the room goes: what is freed then has to be its own */
bool ours();                                    /* a map of ours is in use */
bool path(SctLayer *layer, SctPathReq *req);    /* the way over our map; the game's own search counts on few cells. false: there is none */
bool extent(float *box);                        /* x0 z0 x1 z1 of the disc's own map; false: this room has none */
bool old();                                     /* the floor map belongs to a room that is gone already: never right */
void watches();                                 /* once a frame: counts them */
int  oldSteps();
int  cells();                                   /* of the map that is in use, layer 0 */
} // namespace ror15::floorcut
