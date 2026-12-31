/* The art of her bag, for everything we draw: the slate, the chalk, the handwriting, the plain letters and the small drawings of things (no ROM
 * counterpart). Nothing of it lies in the project: the pictures are read from the player's disc while the game runs, only once and beside the
 * game, and this kit cuts out of them what it needs. What the disc doesn't have (a j, a Z, a line of another length) is drawn here with a stroke of
 * the same chalk. All numbers were measured, design/art-style.md has them.
 *
 *   const float u = slate::unit(a, b);                     one pixel of 2006 in the picture a..b: every size below is counted in these
 *   if (!slate::ready()) return;                           the first call begins to read; a moment later it is true
 *   slate::board(draw, a, b, u);                           the worn slate
 *   slate::frame(draw, a, b, u, slate::CHALK, 7);          four lines that cross at the corners; 7: which hand drew it
 *   slate::hand(draw, at, u, "Sewing Room", slate::CHALK); handwriting, at: left and top of the line
 *   slate::text(draw, at, u, "It is locked.", slate::PLAIN, 200 * u);     the letters of the long texts, broken at that width
 *   slate::thing(draw, at, u, item, slate::PENCIL);        the drawing of an item of the game, 40 x 47 pixels of 2006
 *   slate::stroke(draw, points, u, slate::RED, 3);         chalk along a way: drawings of our own
 *
 * How it moves in 2006: only what is chosen lives, everything else stands still. lives = true: four drawings one after the other, each for five
 * steps. New pages fade in within ten steps (comes()), things a little later. What can't be done shakes (shakes()). A step is 1/30 s. */
#pragma once

#include <imgui.h>

#include <string>
#include <vector>

namespace ror15::slate
{
constexpr ImU32 CHALK = IM_COL32(168, 168, 168, 255), BRIGHT = IM_COL32(211, 211, 211, 255), PENCIL = IM_COL32(136, 136, 136, 255), PLAIN = IM_COL32(255, 255, 255, 255),
                RED = IM_COL32(146, 74, 72, 255), GROUND = IM_COL32(18, 18, 18, 255);
constexpr float DIM = 40.0f / 128.0f;           /* what can't be chosen now */
constexpr float WIDER = 7.0f / 6.0f;            /* 512 x 448 pixels on a picture of 4 to 3: each is wider than high */
constexpr float LINE = 19.0f;                   /* from one line of handwriting to the next, in pixels of 2006 */

bool  ready();
float unit(ImVec2 a, ImVec2 b);                 /* of the picture a..b */
ImU32 faded(ImU32 color, float alpha);

/* A picture of the menus as it is on the player's disc, for signs that are painted in the game's own layer (keysigns.cpp); w is 0 when it can't be read. */
struct Pixels
{
    int                        w = 0, h = 0;
    std::vector<unsigned char> rgba;
};
Pixels fromDisc(const char *pack, const char *name);

/* ---- grounds and lines ---- */
void board(ImDrawList *draw, ImVec2 a, ImVec2 b, float u, float alpha = 1.0f);
void frame(ImDrawList *draw, ImVec2 a, ImVec2 b, float u, ImU32 color, int seed, bool lives = false);
void line(ImDrawList *draw, ImVec2 a, ImVec2 b, float u, ImU32 color, int seed, bool lives = false);
void dots(ImDrawList *draw, ImVec2 a, float wide, float u, ImU32 color);        /* the dotted line between two rows */
void stroke(ImDrawList *draw, const std::vector<ImVec2> &way, float u, ImU32 color, int seed, bool lives = false, float thick = 1.0f);

/* For drawings that were made with crayon.h: the same line in chalk of that width in pixels, and its colour among those of 2006. Without the disc's pictures the crayon draws. */
void  mark(ImDrawList *draw, ImVec2 a, ImVec2 b, ImU32 crayon, float width, int seed);
ImU32 like(ImU32 crayon);
bool  marks();                                  /* her breath and the marks are drawn so: a switch, both ways can be compared */

/* ---- letters ---- */
float  handWide(const std::string &words, float u);
void   hand(ImDrawList *draw, ImVec2 at, float u, const std::string &words, ImU32 color, bool lives = false, int letters = -1);    /* letters: only the first ones, it is being written */
ImVec2 textSize(const std::string &words, float u, float wrap = 0.0f);
void   text(ImDrawList *draw, ImVec2 at, float u, const std::string &words, ImU32 color, float wrap = 0.0f);

/* ---- drawings of things ---- */
void thing(ImDrawList *draw, ImVec2 at, float u, int item, ImU32 color, bool lives = false);       /* item: its number in the game, 0xa23 */
void drawing(ImDrawList *draw, ImVec2 at, float u, int number, ImU32 color, bool lives = false);   /* by its place in the game's list of drawings, from 0 */

/* ---- how things move ---- */
double now();                                   /* seconds; in a test they are the game's own */
int    version(int seed);                       /* 0 to 3: which of the four drawings is the turn */
float  comes(double since, float later = 0.0f, float takes = 10.0f);      /* 0 to 1; later and takes in steps */
ImVec2 shakes(double since, float u);           /* added to its place */

enum Sound { MOVES = 1, BACK = 2, CANT = 3, CHOSEN = 4, TURNS = 5 };
void sound(Sound what);                         /* the bag's own */

/* ---- in a window of ROR: with ImGui's cursor ---- */
void  title(const char *words, float u = 1.25f);                                       /* handwriting on a strip of slate over the whole width */
bool  button(const char *label, bool chosen, float u = 1.25f);                         /* on slate: a word that lives when it is chosen or pointed at */
bool  knows(const std::string &words);          /* are all signs in the plain letters? A name may have an umlaut: then take another font */

/* Everything on one page over the picture, to hold it beside the bag ("build slate on" in a test, tests/album/slate.txt). */
bool &sampled();
bool &hidden();                                 /* as if the disc had no pictures: the crayon draws. "build slate never", for a picture of before and now */
void  sample();
} // namespace ror15::slate
