/* What "That was wrong" keeps: the last thirty seconds in which somebody did something, up to the moment they stopped, with a save that fits to it.
 * Standing still and writing is left out. And the same again: the buttons are plays.cpp's, here is what belongs to them, the view, the mouse, the doors. */
#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ror15::marks
{
using Lines = std::vector<std::pair<std::string, std::string>>;         /* as they stand in the file of the save: name, words */

/* While somebody plays. */
void read(const unsigned char *pad);                    /* the pad's six bytes, once for every time the game reads them */
void turned(float right, float down);                   /* so far the mouse turned the view after that */
void stands(std::shared_ptr<const void> save);          /* once a second, and when it wants one: a save of this very step */
bool wants();                                           /* she has just come to rest: a save of now is worth more than one out of a run */
void breaks();                                          /* a save is loaded, she is put somewhere: nothing before leads to what comes now */

struct Kept
{
    std::shared_ptr<const void> save;
    std::string                 pad;                    /* as in tests/plays.tsv */
    Lines                       more;
    std::vector<long>           reads;                  /* their numbers since the game was started: what was drawn then goes by them (truth.h) */
};
int  lasts();                                           /* how many seconds would be kept now; 0: nothing */
bool kept(Kept *out, bool toNow = false);                /* toNow: also the standing after the last press, as far as it is known */

/* Played again. */
bool belongs(const std::string &name);                  /* a line of ours */
void plays(const Lines &lines);                         /* she stands there, the next read is the first */
bool playing();
bool blends(bool now);                                  /* did her last motion still go over into this one then? now: does it now */
int  next();                                            /* once a read: so many reads of the script go by. 0: the same one again, she isn't through the door yet */
void turns(float *right, float *down);                  /* what the mouse did then */
void ends(const std::string &id);                       /* says how near she came to where she was then */

struct Again                                            /* the last time something was played again */
{
    bool  known = false;
    float most = 0.0f, last = 0.0f;                     /* cm beside the place she was in then: at the worst, at the end */
    float parts = -1.0f;                                /* seconds, from there on she went another way; -1: never */
};
Again again();

float cost();                                           /* millionths of a second for each read, on the whole */
int   size();                                           /* KB */
} // namespace ror15::marks
