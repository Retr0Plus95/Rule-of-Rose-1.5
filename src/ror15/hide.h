/* Hide and seek in chapter 1 (design/chapter-one.md, no ROM counterpart): a child walks its way through the shut rooms behind the hall's gallery, sees and
 * hears her, comes to look, runs after her, searches, gives up (hide.cpp; its body: child.cpp). It never strikes and nothing strikes it: it is a game.
 * Places, ways, distances and times are in a file, mods/ror15/hide.txt, that is read again while the game runs. */
#pragma once

#include <map>
#include <string>

struct DogActor;

namespace ror15::hide
{
bool on();                                                      /* its switch: the rooms upstairs are there */
void step();                                                    /* once a step, also while the game stands */
void leads();                                                   /* a script opens a door now: into the room behind it, if 2006 has none there */
void pad(unsigned char *six);                                   /* the controller, before the game gets it: with a child in the room she doesn't raise her hands or a weapon */
void stageComes();                                              /* a chapter is read from the disc */
void saveComes();                                               /* a save is read into the game */
void dies();                                                    /* she goes back to the door: what is open stays open */
bool order(const std::string &line, std::string *more);         /* "hide ..." in a test */
void facts(std::map<std::string, std::string> *f);
bool heard(int *room, float *at);                               /* where she last heard the one who seeks her: x z of that room. false: nowhere */
bool nears(float *at);                                          /* where the one who seeks her is, or the door he is behind when he is next door; false: he isn't near */
bool girlStays();                                               /* the game goes on, so the one who was comforted can stand there */
DogActor *doorLeafOf(unsigned oid);                             /* the figure of that door's leaf; nullptr: it has none now */
bool letIn();                                                   /* the door to its rooms has been opened for her */
const char *words(const char *text);                            /* a text of the disc; in English if it is one that nobody could come to before */
} // namespace ror15::hide
