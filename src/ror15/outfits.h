/* The outfits the disc has for her: whole bodies with the same bones, in the game of 2006 only for those who had finished it. The game itself remembers in its saves which one she wears. */
#pragma once

#include <map>
#include <string>
#include <vector>

struct I3rRoot;

namespace ror15::outfits
{
/* Everything that can be chosen, a row of the page each. DRESS is the whole body; HAIR, SLEEVES and SHOES come from any of the four that are cut alike. */
enum Piece { DRESS, HAIR, SLEEVES, SHOES, BROWN, PIECES };
int         count(Piece p);
const char *name(Piece p);
const char *worn(Piece p);                      /* what is on now, in words */
bool        change(Piece p, int by);            /* the next one or the one before, here and now; a new dress brings its own pieces. False: not possible now */
void        begins();                           /* what is on now is for the game that begins next */
void        step();                             /* once a step: what was chosen comes on as soon as no scene has her, and again when a chapter brought the usual body back */

/* Four of her bodies are cut into the same pieces with the same bones: so a piece of one goes on another. The pieces are materials of the model. */
struct Part
{
    const I3rRoot   *from = nullptr;            /* the body it comes from: it stands hidden in the room */
    std::vector<int> put;                       /* of that body, drawn */
};
struct Mix
{
    const I3rRoot   *on = nullptr;              /* her body */
    int              turn = 0;                  /* another number for every other mix: a body may come to lie where the last one lay */
    std::vector<int> off;                       /* of hers, not drawn */
    std::vector<Part> parts;                    /* drawn in their place */
};
const Mix  *mix();                              /* null: nothing is mixed. Asked by rosepan_i3d.cpp for every piece */
extern const std::vector<int> *only, *without;  /* while one is drawn (rosepan_i3dmesh.cpp): these materials, and all but these */
extern bool left;                               /* one of "without" would have been drawn now */
void        facts(std::map<std::string, std::string> *f);
} // namespace ror15::outfits
