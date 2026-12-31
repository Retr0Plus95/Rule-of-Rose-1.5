/* What she has on paper (papers.cpp, no ROM counterpart): the poster of the treasure hunt with the map on its back, its torn corner, the children's drawings, the small things out of the
 * drawers. They lie in her bag, the poster first; one button leafs, one turns a paper round, always the same and always written at the same place. Which there are and when she has them is
 * written in mods/ror15/yard/places.txt, lines "paper". */
#pragma once

#include "ror15/yard.h"

#include <imgui.h>

namespace ror15::papers
{
enum Pressed : unsigned { UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8, CROSS = 16, CIRCLE = 32, SQUARE = 64, TRIANGLE = 128, SELECT = 256 };

struct Paper
{
    std::string front, back, name, says;                        /* pictures; back: empty when nothing is on it. name and one line below it: for what she took */
    yard::When  when;
    bool        keeps = false;                                  /* she has it in every chapter */
    std::string thing;                                          /* one of the lost things: it can be laid down again */
};

void clears();
void forgets();                                                 /* she has just taken the first one, also in a new game: each shows its front first */
bool reads(std::istringstream &in);                             /* paper PICTURE [back PICTURE] [name WORDS_WITH_LINES] [says ...] [if ...] */
bool fields(std::istringstream &in);                            /* where the twelve fields lie on the poster */

std::vector<const Paper *> hers();                              /* what she has now, in the order of the file */
void shows(const std::vector<std::string> &pages);              /* at a place or in a drawer: one after the other */
void opens();                                                   /* all she has, the first one first */
bool leafs(unsigned pressed);                                   /* a page is open and gets the buttons. true: it was closed now */
void folds();
bool open();
bool leafing();                                                 /* through what she has, not at a place */
std::string throwing();                                         /* one line at a thing of hers that can be thrown: with which button of the player's, so it changes when they change it */
std::string shown();                                            /* the picture that is up now, or "nothing" */
const Paper *now();

void marks(int across, int down);                               /* she has opened this drawer: a mark is drawn on the poster, seen the next time it is looked at */
void draw(ImDrawList *draw, ImVec2 a, ImVec2 b);                /* the page that is open */
void fan(ImDrawList *draw, ImVec2 a, ImVec2 b);                 /* at the edge of the bag */
void beside(ImDrawList *draw, ImVec2 a, ImVec2 b, float part);  /* at the drawers: the last drawing, and the poster with its marks */

ImVec2 paint(ImDrawList *draw, const std::string &name, ImVec2 c, float high, float alpha, float turn = 0.0f, float most = 1e9f, float narrow = 1.0f);
void   sign(ImDrawList *draw, ImVec2 right, float u, int button, const char *words, float alpha);     /* a button and what it does, in the bag's letters; right: its right end, in the middle of the line */
} // namespace ror15::papers
