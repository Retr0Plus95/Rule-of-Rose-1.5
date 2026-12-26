/* A line in, an answer out: tools/game.py talks to the running game (no ROM counterpart). What can be said is in ask.cpp. */
#ifndef _ROR15_ASK_H
#define _ROR15_ASK_H

#include <map>
#include <string>
#include <vector>

struct DogActor;

namespace ror15
{
bool askTick();             // once a frame, also while the game stands; true: it stands, because nobody asks for anything
bool askHolds();                                       // a film of every step waits for its picture: the same step is drawn again, and nothing may go on in it
std::map<std::string, std::string> askFacts();         // everything a test can ask for, as it is now
void askFromInside(const std::string &order);      // the same from the hand of a click test; ROR15_ASK must be set
bool askInsideDone(bool *good, std::string *answer);
double askClock();          // seconds of the game, for what a person times with a real clock; below 0: nobody asks here
void unseenTick();          // scenes.cpp: once a frame, before anything of it is drawn
bool unseen();              // nobody will see this frame: it needn't be drawn
bool sceneAsks();           // scenes.cpp: something is to be chosen
bool sceneHerTurn();        // scenes.cpp: a script waits for a direction from the player
bool askHurries();          // "fast": as many steps as the PC can do
bool askPad(unsigned char *stick_x, unsigned char *stick_y, unsigned *buttons);     // what a test presses; false: nothing is asked here
void askRight(unsigned char *stick_x, unsigned char *stick_y);                      // the same for the right stick
unsigned askLeadNumber();   // another one each time: it begins from nothing
const std::string &askLeads();                                                      // "lead fight": the puppet of testroom.cpp has her

void sceneCutOff();         // scenes.cpp: a scene that stands or whose pages turn does so no longer: a jump comes

void        profileStart();     // profile.cpp: where the time goes, from now on
std::string profileEnd();
bool closeTexts();          // watch.cpp: whatever text waits for Cross; false: none

/* goes.cpp: "go to X Z", "door to ROOM", "touch ADDRESS": what to push for it in this step */
enum class GoHow { ON, THERE, FAILED };
struct GoStep
{
    GoHow       how = GoHow::ON;
    float       way = 0.0f, push = 0.0f;        /* the way in the room, and how far the stick goes */
    unsigned    buttons = 0;
    std::string words;
};
bool        askStage(float *eye, float *at);        /* "stage DEGREES [AWAY] [UP] [AHEAD] [ASIDE] [follow]": a camera that stands still beside the place where she is, or goes along */
bool        askClose(DogActor *she, float *eye, float *at);        /* "close NODE ...": from where a test looks at that piece of her */
GoStep      goStep(const std::string &order, long steps);
std::string goScents(int only);                 /* where Brown is led by what she carries, or by one thing */
std::string goThings();                         /* what lies in this room for her to pick up */
std::string goAllThings();                          /* in every room of the chapter */
std::string goTriggers();                       /* what the scripts of this room wait for, line by line */
struct GoPlace { std::string what; float box[4], height; bool any; };          /* x z, x z; what: empty when it asks for no button and is no door; any: its height isn't known */
std::vector<GoPlace> goPlaces();                /* everything in this room that waits for her: doors, what she can touch, what lies there */
const float *viewAt();          /* where the camera stood for the last picture: ours, not the one the game keeps (signs.cpp) */
void        viewLast(float *eye, float *at, float *lens);       /* the last picture: from where, a place it looked at two metres off, and how wide. A camera of our own begins there and goes back there */
} // namespace ror15

#endif
