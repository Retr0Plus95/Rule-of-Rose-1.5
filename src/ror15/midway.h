/* Scripts that are under way: who began them, what they have changed in the story already, and which doors they hold shut (midway.cpp). */
#pragma once

#include <map>
#include <memory>
#include <string>

struct SeqThread;

namespace ror15::midway
{
/* What the scripts' own machine tells (sequence.cpp, seqvm.cpp, seqcall.cpp). */
void starts(const SeqThread &script);                   /* it goes on, or begins, now */
void rests(bool over);                                  /* and waits again, or is over */
void queued(unsigned id, int arg);                      /* the one that runs has begun another, which goes on in its place */
void roomBegins(unsigned id);                                 /* the main one of a room or a chapter begins: she has just come there */
void doorShut(unsigned oid, int marks);
void doorOpen(unsigned oid, int marks);

void loaded(int chapter, int room);                     /* right after a save was read */

/* The last save from before any of it, one a second. */
void calm(std::shared_ptr<const void> save);
std::shared_ptr<const void> before();                   /* a save of now would shut her in: this one instead; null: now is as good as any */
bool shutIn();                                          /* a place has begun a script that holds the ways out, and only it opens them */

void        step();                                     /* once a step, before the scripts */
std::string told();
std::string flags();
void        leaves(unsigned oid);                       /* for tests: that door is shut, and nobody comes to open it */
void        facts(std::map<std::string, std::string> *f);
} // namespace ror15::midway
