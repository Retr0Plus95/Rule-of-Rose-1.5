/* A sound that comes from somewhere, for whoever plays (no ROM counterpart). 2006 reckons how loud each ear hears it once, when it begins, from the camera of the
 * room. This one goes along with the picture while it sounds: turn round, and it moves to the other side. How loud it is follows how far away SHE is, in every view:
 * the camera of 2006 stands somewhere in the room, and going nearer would change nothing (ears.cpp). */
#pragma once

#include <map>
#include <string>

namespace ror15::ears
{
struct How
{
    float loud = 70.0f, near = 200.0f, far = 1500.0f;           /* 0 to 127; cm: as loud as that up to there, and gone from there on */
    float sides = 14.0f, behind = 5.0f;                         /* decibels: so much less in the ear that is turned away from it, and so much less in both when it is behind her */
    float pitch = 1.0f;
    int   lasts = 0;                                            /* steps, then it is stopped: some sounds of the disc begin again by themselves, for ever. 0: as long as it is */
};
bool loaded(int id);                                            /* the pack it lies in is the one the game has in its memory now. The game itself only asks whether there is any pack in that place, and then plays whatever has the same number in it */
void begins(int left, int right);                                /* the next one the game plays begins so loud. Nobody hears one that begins with 0, so its pack doesn't matter */
void outOf(const char *name, int pack, int bank, int there);     /* the game plays this one, which belongs to that pack, out of the one that lies in the bank now */
int  called(const std::string &name);                           /* its number: a name of the disc, or one of the game's own list, "SE_GET_ITEM". 0: nothing is called that */
int  plays(const std::string &names, const float *at, const How &how);         /* the first of these names (with | between them) that can be had, also out of another chapter's pack. -1: none */
int  says(int line, const float *at, const How &how);           /* a voice of the disc by its number (its name there: "A0284_00_AMA" is 253), whatever chapter it belongs to. -1: there is none, or the story speaks just now */
bool voice(int line);                                           /* the disc has one with this number */
void goes(int which, const float *at);                          /* it comes from there now */
void waits(bool on);                                            /* every voice of ours stands, or goes on */
bool sounds(int which);
bool any();
void step();                                                    /* every step of the game */
void ends(int which);                                           /* that one, now: for what sounds on and on by itself */
void quiet();                                                   /* all of ours, at once */
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::ears
