/* The tools for testing and finding out why (no ROM counterpart): the clock that stops, a fight at the press of a button, what
 * really happened in a blow, and what can't be seen drawn over the game. The windows are in ui/page_debug.cpp. */
#ifndef _ROR15_DEBUG_H
#define _ROR15_DEBUG_H

#include <imgui.h>
#include <array>
#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>

struct MagLifePC;
struct UtlEnemyInfoBuf;

namespace ror15::debug
{

/* ---- the clock ---- */
bool still();                   // the game's loop asks once a frame; true: no step, only the same picture again
bool stands();                  // the answer it got this frame
bool standsForTest();                /* only because a test looks at this step, or asks nothing now */
void pause(bool on);
bool paused();
void step(int frames);          // so many frames on, then it stands again
void slow(int times);           // 1: as always, 2: half as fast, 4, 8. A jump, a load and "That was wrong" end it
int  slowness();
long frame();                   // steps the game has made

/* Something that changes the game, done between two of its steps, also while it stands. */
void later(std::function<void()> what);

/* ---- what the game tells ---- */
void tick();                    // before every step
void blowBegins(MagLifePC *pc); // hers
void swing(const float (*points)[4], const float *radius, const UtlEnemyInfoBuf &all, int count);     // her blow is tested against everyone
void reach(unsigned oid, const char *const *nodes, int count, float range, bool flat, unsigned target, int touches = -1);   // an enemy's blow is tested

enum What { SHE_HITS, SHE_MISSES, SHE_IS_HIT, THEY_MISS, SENSES, OTHER };
struct Happened
{
    long        frame;
    What        what;
    std::string text;
    int         times = 1;
};
void tell(const std::string &words);            // something worth knowing that fits none of the above
const std::deque<Happened> &happened();         // oldest first; only the last 400 are kept
std::size_t happenedEver();                     // how many there have been: the last one kept has the number happenedEver() - 1
void                        forget();

/* A blow from its first frame to its last, in frames of its move: from..to is when it can hit. */
struct Blow
{
    bool        hers;
    unsigned    oid;
    std::string who, move;
    int         motion;
    float       length, now, from, to;
    float       gap;                            // the nearest it came, in cm; below 0: it touched
    std::string nearest;
    float       hit;                            // the frame it hit in; below 0: it didn't
    bool        over;
    long        born;
};
const std::deque<Blow> &blows();                // oldest first

/* ---- a fight ---- */
struct Fight
{
    int         chapter = 0, room = 0;          // 0: right here
    std::string who = "imp";                    // imp, pig, goat, any
    int         count = 2, weapon = 0xa00, life = 100;
    bool        guard = false;                  // they stand with their backs to her
};
Fight                                          &fight();
void                                            start();
bool                                            starting();
int                                             fights();
const std::vector<std::pair<int, std::string>> &weapons();
int  inHand();                                  // which of them she holds; 0: she isn't there
void give(int weapon);                          // into her hand; what she holds already is put away first and loaded anew
extern bool                                     unhurt;         // she loses no life

/* ---- looking inside ---- */
struct Look
{
    bool hits = false, walls = false, areas = false, sight = false, names = false;
};
Look &looks();
void  drawLook();

struct Thing
{
    enum Kind { SHE, ENEMY, DOOR, THING } kind;
    unsigned                                         oid;
    std::string                                      name;
    float                                            at[3];
    std::vector<std::pair<std::string, std::string>> facts;
};
std::vector<Thing> things();
extern unsigned    chosen;                      // the thing marked in the picture
bool               putHer(float x, float z);    // on the floor there; false: there is none

bool onScreen(const float *p, ImVec2 a, ImVec2 b, ImVec2 *out);        /* a place in the room, in the picture between a and b */
} // namespace ror15::debug

#endif
