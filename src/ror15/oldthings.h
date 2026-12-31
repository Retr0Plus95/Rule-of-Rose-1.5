/* The furniture of 2006 that is baked into a room: taken apart, hidden, and cut out as things of their own (oldthings.cpp, no ROM counterpart). */
#pragma once

#include "ror15/furnish.h"

#include <array>
#include <string>
#include <vector>

struct I3rRoot;
struct BedPfh;
struct DogModel;

namespace ror15::furnish
{
/* A room model in its pieces. A piece has the number of its first triangle in the order they are drawn, so it stays the same when the rules get better. */
struct Apart
{
    enum { SHELL = -1, SHADOW = -2 };           /* walls, floor, sky; shadows and rays of light that are painted on */
    std::vector<std::array<float, 9>> at;       /* each triangle, in the room */
    std::vector<int>                  of;       /* the piece it belongs to: its number, or one of the two above */
    std::vector<int>                  under;    /* of a painted shadow: the piece it lies under, or SHELL */
    std::vector<Piece>                pieces;
};
Apart takeApart(const I3rRoot *root, const float *nodes, const float *floor);        /* floor: x0 z0 x1 z1 where people walk, or null */

/* The pack of a piece alone: only its pictures, and only its triangles are drawn. No file: there is no such piece. */
struct Cut
{
    std::vector<long long>   file;
    std::vector<std::size_t> idle;              /* parts of the model with nothing left in them, from its start: they needn't be looked at */
};
std::vector<Piece>     piecesOf(const std::string &unit);      /* of a room she isn't in */
Cut                    cutOut(const std::string &unit, int number);
void                   storyHolds(std::vector<Piece> *pieces);         /* which ones the story needs, and why (reach.cpp) */
int                    oldHidesNext(DogModel &next, const BedPfh &files, const std::set<int> &hidden);         /* the same in the room behind a door, before it is drawn: how many pieces went */
void                   oldNextGoes();                                 /* its model is gone */
u_char                *packStart(std::vector<long long> &file);
bool inBox(const float *t, const float *low, const float *high);        /* does the box round this triangle touch that one */
void meets(const float *a, const float *b, const float *c, const float *eye, const float *way, Hit::Kind kind, int number, Hit *hit);
} // namespace ror15::furnish
