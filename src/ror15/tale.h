/* Our own scenes and scripted events (design/scenes.md, no ROM counterpart). One scene is one small text file, mods/ror15/scenes/NAME.txt, in plain words: when it begins, what happens, what
 * it leaves behind. tale_read.cpp understands the file, tale.cpp plays it. All that a line can say stands in docs/11-ror.md, "A scene of our own".
 *
 * What always holds, whatever a file says: one scene at a time. It never writes a step or a flag of 2006, only words of its own (MARKS). It ends at once, and nothing of it stays, when the
 * story wants the room, when she leaves or dies, when a save is loaded, when the switch is off. While a menu or a text is open it stands. A file with a mistake isn't played at all. */
#pragma once

#include "ror15/furnish.h"

#include <istream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace ror15::tale
{
constexpr int FIRST_THING = 200000;                             /* the numbers of its things for furnish.cpp */
constexpr int MARKS = 6464, MOST_MARKS = 64;                    /* flags of the game's own save that no script of 2006 has; mods/ror15/scenes/marks.txt says which is which */

/* ---- what a file says ---- */
struct Spot                                                     /* "at window", "behind her 150" */
{
    enum Is { NOWHERE, THERE, HER, BEHIND, BEFORE, SOMEBODY, THING } is = NOWHERE;
    float x = 0.0f, z = 0.0f, high = -1.0f, away = 0.0f;        /* high: cm over the floor, less than 0: as high as it usually is for that */
    int   who = -1;
    std::string words;
};
struct Ask                                                      /* "she stands still for 2" */
{
    enum Is { NEAR, AWAY, LOOKS, TURNS, STILL, WALKS, RUNS, KNOCKS, HOLDS, HAS, READY, CLOSE, OVER, MARK } is = NEAR;
    bool        isnt = false;
    Spot        at;
    float       much = 0.0f;                                    /* cm or seconds */
    int         what = 0;                                       /* a thing of her bag, a person of the scene, a mark */
    std::string name;                                           /* of a sound */
};
using Asks = std::vector<Ask>;                                  /* all of them have to be so */
struct Line
{
    enum Does { SOUND, STOPS, VOICE, TEXT, COMES, WALKS, RUNS, TURNS, LOOKS, ACTS, STANDS, GOES, APPEARS, MOVES, VANISHES, LIGHT, HANDS, WAIT, IF, OTHERWISE, WHEN, LEAVES, LEAVES_THING, ENDS } does = ENDS;
    int               number = 0;                               /* in the file */
    float             at = -1.0f;                               /* seconds after the last "wait"; less than 0: together with the line before */
    int               who = -1, what = 0;                       /* a person or a thing of the scene; a voice of the disc or a mark */
    std::string       name, text, words;                        /* of a sound or a move; what stands on the screen; the line as it is written */
    Spot              spot;
    std::vector<Spot> way;
    float             loud = -1.0f, pitch = 1.0f, near = 200.0f, far = 1500.0f, again = 0.0f, seconds = 0.0f, part = 1.0f, most = 0.0f, turned = -1000.0f;
    bool              loops = false;
    Asks              asks;
    std::vector<Line> inside;
};
struct Left                                                     /* a thing that stays when the scene is over */
{
    int  thing = 0;
    Spot at;
    float turned = 0.0f;
};
struct Tale
{
    std::string       name;
    int               chapter = 0, room = -1, from = 0, until = 1 << 30, mark = -1;     /* mark: "once" is kept there */
    bool              once = false, asked = false;              /* asked: only when a test or tools/scene.py wants it */
    std::vector<std::pair<int, bool>> marks;                    /* and whether it has to be there */
    Asks              when;
    std::vector<std::pair<std::string, std::string>> people, things;      /* what it is called here, and what it is on the disc */
    std::vector<Line> lines;
    std::vector<Left> left;
    std::vector<int>  leaves;                                   /* all marks it can leave */
    std::vector<std::string> wrong;                             /* "line 7: ..." */
};
using Marks = std::vector<std::string>;                         /* by their number */
Marks       marks(std::istream &in, std::vector<std::string> *wrong);
Tale        read(const std::string &name, std::istream &in, const Marks &marks);
std::string itemName(int id);                                   /* as "her holds" of a test takes it */

/* ---- the game ---- */
void step();                                                    /* every step of the game */
void pad(unsigned char *six);                                   /* the controller, before the game gets it */
std::vector<furnish::Thing> things(int chapter, int room, bool beyond);
void moves(int id, float *matrix);
unsigned state();                                               /* another number whenever other things stand there */
bool sees(float *at);                                           /* a door she can knock at now (notice.cpp) */
float light();                                                  /* of the room: 1 as always */
bool handsTaken();                                              /* START is ours then, as in a scene of 2006 (scenes.cpp) */
void skips();                                                   /* to its end, unseen: what it leaves behind is left */
void stageComes();                                              /* a chapter is read from the disc */
void saveComes();                                               /* a save is read into the game */
void dies();
bool  runs();                                                   /* one is played now */
float seconds();                                                /* so far it is */
bool order(std::istringstream &in, std::string *more);          /* "tale ..." in a test */
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::tale
