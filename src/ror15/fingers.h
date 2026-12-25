/* Our own hands for her: a finer shape with all fifteen finger joints, in place of the disc's mittens. The disc has one bone for all
 * four fingers; how far it is bent tells how far she closes her hand, so every one of her old moves still works. */
#pragma once

#include <vector>

namespace ror15::fingers
{
struct Hand                                             // one hand as it is right now, in the space of her body
{
    std::vector<float> place, facing, colour;           // three numbers a point; colour is room for whoever draws it
    const float       *uv = nullptr;                    // two numbers a point
    const unsigned short *corner = nullptr;             // three points a triangle, in the disc's own order
    int                points = 0, triangles = 0;
    const void        *skin = nullptr;                  // the picture on the graphics card
};

int   step();                                           // of the game
bool  own();                                            // switched on, and our file is there
Hand &hand(int side, const float *wrist, const float *finger);   // side 0 right, 1 left; both matrices as the disc's own points use them
} // namespace ror15::fingers
