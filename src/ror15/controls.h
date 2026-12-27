/* The list of controls: what every button does right now, which one is pressed, and whether the game has done it (controls.cpp, controls.def). */
#pragma once

#include <imgui.h>

#include <string>

namespace ror15::controls
{
/* As rosepan_input.h counts them, and then what isn't one button. */
enum Button { UP, DOWN, LEFT, RIGHT, TRIANGLE, CROSS, SQUARE, CIRCLE, L1, L2, R1, R2, START, SELECT, L3, R3, LS, RS, ANY, HOLD, MARK, BUTTONS };
enum When { WALK, FIGHT, HELD, SCENE, READS, MENU, HIDES, WHENS };
enum Control
{
#define CONTROL(name, when, keys, move, counts, words) name##_DOES,
#include "ror15/controls.def"
#undef CONTROL
    CONTROLS
};

void pad(const unsigned char *report);          /* what the game gets, whoever presses it: the six bytes of the controller */
void step();                                    /* once a step: what is she doing? */
void did(Control which);                        /* the game has carried it out */
void sound();                                   /* a menu made a sound: it took the press */

/* Its name on the controller that is plugged in, or on the keyboard, as the settings have it: "L1", "LB", "Shift". */
std::string buttonName(int button, bool onPad);
std::string buttonName(int button);             /* on what is being used */

int   size();                                   /* 0 off, 1 what works right now, 2 all */
void  next();                                   /* F9 */
void  draw();                                   /* over the game */
float drawAll(ImDrawList *draw, ImVec2 at, float wide);     /* on a page of ROR; how high it is comes back */

/* For tests. */
std::string lit();                              /* the controls that are pressed now, by their names in the list */
std::string done();                             /* the last ones the game has carried out */
std::string nothing();                          /* pressed, and nothing happened */
void        holds(int scancode, bool down);     /* as if that key were down */
} // namespace ror15::controls
