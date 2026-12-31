/* Where something stands in her way, and where she goes then (edges.cpp). */
#pragma once

#include <array>
#include <string>
#include <vector>

struct MagLifePC;

namespace ror15::edges
{
/* A wall, a piece of furniture or a shut door that a round body touches: which way is off it, and how far it is, cm. */
struct Touch
{
    float off[2], far;
};
std::vector<Touch> touches(const float *at, float wide);        /* at: the middle of a body of this half width, at the height of her chest (sweepMove) */
/* The game's own test for a step of hers: may she go this way from here? */
bool free(MagLifePC &pc, const float *from, float x, float z);

/* A step of hers, MagLifePC::moveBy: `out` is what comes of it. Straight before a wall she stands; else she goes along what is in her way, at the pace the angle
 * leaves her, and round its end. false: the switch is off, and it goes as in 2006. */
bool along(MagLifePC *pc, const float *from, const float *move, float *out);

/* The way the stick or the keys mean when the one they say goes against a wall a little further on: so much beside it, radians. */
float finds(MagLifePC *pc, float to);
/* She goes along something and not where she faces: her legs go that way, her chest stays (flows, acts.cpp). */
bool slides();
void mark();
int  rubs();                            /* steps since "mark" in which she did so */
/* She only looks where she could go: a child in the way doesn't step back for that (GamMan::testPcHitAt). */
bool looks();
/* The stick is pushed, and there is no way at all where it points: she stands, and doesn't run on the spot. */
bool rests(MagLifePC *pc);

/* For tests: from every place of the room she is in, the stick is pushed every way there is something in the way, and what comes of it is looked at. */
std::string snags(float pace, int steps, bool places, std::string *more);
int counted(const char *what);          /* so many pushes ended so, the last time */
/* The same for one push at one place, step by step, with what is in her way there. */
std::string snag(float x, float z, float to, float pace, int steps, std::string *more);
} // namespace ror15::edges
