/* Moments: the game's own save image, and with it exactly where she stood, where she looked and who was in the room. Out of them are made
 * the album of saves, going back some seconds, "Continue" and the starts of the chapters (ui/page_play.cpp shows them all). */
#pragma once

#include "ror15/marks.h"
#include "ror15/ror15.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ror15::moments
{
struct Card                                     // one save as the album shows it
{
    std::string id, name, said, picture;        // said: the last line she heard; picture: a file, or empty
    int         chapter = 0, room = 0, step = 0, minutes = 0, life = 0;        // life: of a hundred
    int64_t     when = 0;                       // seconds since 1970
    bool        pinned = false, itself = false; // itself: the game wrote it, and writes over it
    bool        plays = false;                  // it knows which buttons came after it: startPlay(playOf(id))
};

void              tick();                       // once a step (saves.cpp)
void              photos();                     // and while it stands: pictures that wait for one before them
bool              arriving();                   // a moment is being loaded: this door has its save already
void              arrived();                    // she stands in the room that was loaded: now to the very place
void              enters();                     // she hears for the first time in this room
bool              beforeIt(unsigned char *image, int *chapter, int *room);      // a script holds the doors: the save from before it (midway.h); false: now is as good
bool              taking();                     // only for memory: the files beside the saves stay as they are
bool              can();                        // one can be made right now
std::string       keep(const std::string &name);        // here and now, into the album: its id; empty when it can't be
bool              go(const std::string &id);
bool              rewind(int seconds);          // false: there is nothing so far back
int               behind();                     // how many seconds one can go back
bool              startPoint(const std::string &into, const std::string &id);      // here and now, into a folder: for a session
float             cost();                       // thousandths of a second for one save, on the whole: so long a step takes longer
std::string       keepWrong(const std::string &name);        // the last seconds in which something was pressed (marks.h); empty: nothing was yet
std::string       keepNow(const std::string &name);          // the same while she is being played, nothing changes; when nothing was pressed, a save of here and now
bool              replay(const std::string &id);        // go, for a test: no page, no sound of it
uint32_t          chance();                             // the random numbers as they were at the last replay
void              leave();                      // she is about to be taken somewhere else
bool              canReturn();                  // something was loaded: back to where she was before it
bool              goBack();
std::vector<Card> album();                      // the newest first; read again only when something changed
std::vector<Card> starts();                     // clean ones, in the order of the story: chapters and bosses (tools/starts.py makes them)
void              elsewhere();                  // a test has put her somewhere
bool              lastTime(Card *out);          // for "Continue": the newest one from before this program was started; on the title screen the newest of all
void              anotherGame();                // a game begins on the title screen: where the last one stood stays in the album
void              rename(const std::string &id, const std::string &name);
void              pin(const std::string &id, bool on);
void              remove(const std::string &id);        // never a pinned one
std::string       fileOf(const std::string &id, const char *end);     // beside the save: ".facts"
int               plays(const std::string &id);             // so many seconds of buttons it knows
Play              playOf(const std::string &id);        // what was pressed after it, as a test (startPlay); its script is empty when it doesn't know
const marks::Lines &beside();                   // what belongs to those buttons, of the one that was loaded for it (marks.h)
long              padReads();                   // plays.cpp: how often the pad was read so far
} // namespace ror15::moments
