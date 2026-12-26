/* How she gets behind the gallery's shut door in chapter 1 (design/chapter-one.md, no ROM counterpart). The door stands ajar, and a child looks out at her. Has
 * she seen it, it shuts the door. Then there is a knocking from inside, three times, slowly. If she goes there and knocks back, the lock turns. If she
 * doesn't, it knocks more and more seldom, and nothing else happens (ajar.cpp; what is behind the door: hide.cpp). */
#pragma once

#include <map>
#include <string>

namespace ror15::ajar
{
constexpr int FLAGS = 6656, OPEN = 0, SEEN = 1, HEARD = 2, STAMP = 31;         /* in the game's own save, where no script has any: the door is open; the child has shut it
                                                                   before her eyes; she has heard it knock; (hide.cpp) the doors are as we want them */
bool flag(int n);
void flag(int n, bool so);

/* In mods/ror15/hide.txt under these names. Seconds, centimetres, degrees. */
struct Numbers
{
    float peeks_after = 3.0f, peek_x = -142.0f, peek_z = -606.0f, peek_turn = -16.0f, stays = 1.6f;
    float notices_from = 1100.0f, notices_in = 0.25f, notices_after = 0.7f, comes_near = 420.0f, clears = 38.0f;
    float knocks_after = 7.0f, knocks_near = 2.5f, knock_apart = 1.15f, knock_again = 30.0f, knock_rarer = 1.7f, knock_loud = 70.0f, knock_far = 2600.0f;
    float at_door = 130.0f, answers = 1.6f;
};

void step(const Numbers &all, const std::string &child, bool active, bool still);       /* once a step of the game, chapter 1 only. active: the switch, the steps of the story;
                                                                   still: for tests, it goes on looking */
bool peeks(float *at, float *clears);                           /* it looks out now: where its head is, and how far beside her middle one has to see it */
void ends();                                                    /* a chapter or a save comes, or she goes: the child isn't at the door */
void pad(unsigned char *six);                                   /* the controller, before the game gets it */
bool sees(float *at);                                          /* the nearest place in this room that can be used (notice.cpp) */
void facts(std::map<std::string, std::string> *f);
} // namespace ror15::ajar
