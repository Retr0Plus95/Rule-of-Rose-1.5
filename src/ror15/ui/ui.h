/* Inside ROR: what the project's files say, the helper that changes them, and the windows on the pages. */
#ifndef _ROR15_UI_UI_H
#define _ROR15_UI_UI_H

#include <imgui.h>

#include <ctime>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "ror15/ror15.h"

union SDL_Event;

namespace ror15::ui
{

struct Task
{
    int         line;
    std::string part, text;
    bool        done, now;
};

struct Room
{
    std::string loads, played, note;
};

using Rows = std::vector<std::vector<std::string>>;

/* What the tester does right now (tools/tester.py writes it down). */
struct Live
{
    std::string state = "closed";               // opening, walking, playing, waiting, closed
    std::string test;                           // the number of the one that plays
    std::string picked;                         // what it was told to play; empty: walk through the rooms
    std::string other;                          // the name of a test that runs beside it
    int         chapter = 0, room = 0, times = 0, pace = 0, low = 0, late = 0, own = 0;
    std::time_t since = 0, built = 0;
    Rows        log;                            // time, words; the newest is last
};

/* The project's files, read again when they change. */
struct Project
{
    std::string                         folder;
    std::vector<Task>                   tasks;
    std::map<std::pair<int, int>, Room> rooms;
    Rows                                problems, plays, comments, speeds;      // tests/*.tsv without their first line
    Rows                                quick;                          // the tests that are text files: name, how it went, seconds, what was wrong, when
    Rows                                work;                           // what got done, newest first
    std::string                         tester;                         // what the test window does
    Live                                live;
    std::string                         films;                          // where the films of what felt wrong are (tools/wrong.py)
    std::string                         home;                           // ROR's own files on this PC, beside the project
    const Task                         *now() const;
};
extern Project project;
void           look();

/* tools/ror.py --do ..., one after the other in the background. Its last line is the answer. The box the words were typed in
 * is emptied when they arrived; when they didn't, they stay there and are copied as well. */
int ask(std::vector<std::string> words, char *typed = nullptr);
enum Fate { WAITING, DONE, FAILED };
Fate        fate(int job);
void        hearAnswers();                      // once a frame, before the boxes are drawn
std::string answer(bool *failed);               // empty after a while
void        tell(const std::string &text, bool failed);     // the page itself has something to say there

/* Where she is; false between rooms or at the title. */
bool here(int *chapter, int *room);

/* The windows. */
float drawDrawer(ImVec2 a, ImVec2 b);           // the Play page: the paper drawer at the left of a to b; the picture begins at this x (page_play.cpp)
void openDrawer(const char *tab);               // Saves, Tests, Feel or View
struct Drawer
{
    int  tab = 0;
    int  sheet[12] = {};                        // of each tab the one on top
    bool open = true, folds = true;             // folds: away as soon as somebody plays
};
Drawer &drawer();
void drawTests();
void drawTestWindow();                          // page_live.cpp
void drawRoomsMap();                            // page_rooms.cpp
void drawRoomPhotos();
void  drawBuild();                              // page_build.cpp: the drawer
void  buildKeys(bool play);                     // F4, and what opening the tab does
float drawStrip(ImVec2 a, ImVec2 b);            // the photos of furniture under the game; how high they are, 0: not there
void  drawBuilding(ImVec2 a, ImVec2 b);         // the mouse in the picture
bool  buildTab();                               // it is the one on top (page_play.cpp)
void turnDrawer(int by);                        // the next one
void switchInDrawer(int by);                    // Page Up and Page Down
void drawFeel();
int  oneOf(std::initializer_list<const char *> all, int chosen);    /* a few buttons, one of them pressed: the number of the one just pressed, or -1 */
/* The launcher's drawer "Settings" (page_settings.cpp). */
void openSettings();                            /* that drawer lies open (page_play.cpp) */
void drawPicture();
void drawButtons();
void drawSoundAndSaves();
bool settingsCatch(const SDL_Event *e);         /* true: it was the new button that was waited for */
void settingsStep();                            /* once a picture */
void drawFeelFew();                             /* the launcher: a few things in words */
void drawNumbersBack();                         /* the launcher, over every number: all of them as 1.5 has them, after a question */
void drawHits();
/* What was marked as wrong while playing, and its films over the game's picture (page_reported.cpp). */
struct Report
{
    std::string              key, words, state, note;           // key: of the list; state: waiting, now, fixed, unrepeated, done; note: what was said to it
    std::vector<std::string> marks;             // the saves, the newest first: the same thing may have been seen more than once
    int                      chapter = 0, room = 0;
};
std::vector<Report> openReports(int chapter, int room, const std::string &but);        // of this room, not closed yet, without the mark that is just being made
std::string         reportWords(const Report &r);                                      // "Door", or the words in quotation marks
void                ringOn(ImDrawList *draw, ImVec2 a, ImVec2 b, ImTextureData *what, const std::string &id, float thick);     // the ring of the press, over a picture that fills a..b
void                drawTold();                 /* a player's marks (page_tell.cpp) */
void                drawReported();
void                drawFilms(ImVec2 a, ImVec2 b);
bool                filmsShown();                              // the game stands meanwhile
void                closeFilms();
void drawView();
void drawTester();
void drawGoingOn();
void drawSpeed();
void drawTestList();
void drawFeedback();
void drawReplay();
void drawClock();                               // pause, one step, slowly
void drawFight();
void drawInside();
void drawHappened();
void drawWeapons();
void drawModel();
void settleModels();                            // on every page: models saved in Blender change in her hand (page_models.cpp)
void debugKeys();                               // once a frame, also while the tools are away: F5 to F8, and what is drawn over the game
void drawRoadmap();
void drawVote();                                // page_vote.cpp
void drawGoal();                                // page_goal.cpp
void drawMap();
void drawRoom();
void drawWork();
/* Page Up and Page Down on the Test page. */
void switchTest(int by);
void switchLive(int by);                        // the same on the Live page
void keepWork();                                // the list of what got done stays fresh while somebody looks at it
/* Pictures from files: each place shows one at a time. */
/* How smoothly it runs (page_speed.cpp). */
struct Beat
{
    float gap, work;                            // ms: since the picture before, and the game's own work on it
};
enum Pace { UNMEASURED, STEADY, DROPS, SLOW };  // SLOW: by the game's own work
Pace  paceOf(int chapter, int room);
void  speedLines(int chapter, int room, const std::string &test);       // test: its number, or empty
void  drawBeats(ImVec2 a, ImVec2 b, const std::vector<Beat> &beats);
bool &counterShown();
void  drawCounter();                            // once a frame, also while the tools are away

enum PicturePlace { DIARY_PHOTO, ROOM_PHOTO, POINTED_PHOTO, FOUND_PHOTO, PICTURE_PLACES };
ImTextureData *pictureFile(PicturePlace place, const std::string &path);       // null when there is none
ImTextureData *photo(const std::string &path);                                  // one of many small ones
void           giveBack(ImTextureData *texture);                                // once no frame uses it any more
ImTextureData *textureOf(int width, int height);                                // for a picture of one's own: out of the stock or new
void           filled(ImTextureData *texture);                                  // its pixels are written
void           settlePictures();                                               // once a frame

/* Everything ROR can do, in one list: the Menu shows it in groups, Ctrl+K searches it. */
struct Action
{
    std::string           group, label;
    std::function<void()> run;
    bool                  enabled = true, ticked = false;
};
void openFind();
void drawFind(const std::vector<Action> &actions);      // the search over the windows, while it is open

/* What the menus share with the windows. */
void goTo(int chapter, int room, const std::string &name);
std::string roomTitle(int stage, int room);     // the game's own name for it, "Headmaster's Room"; empty when it has none (names.cpp)
std::string roomFloor(int stage, int room);     // "First Floor"
std::string roomWords(int stage, int room);     // "room 176, Headmaster's Room"
void showRoom(int chapter, int room);           // on the map
bool pickedRoom(int *chapter, int *room);       // there; false: none
void pickTest(const std::string &number);
void openTests();                               // the Test page and the Rooms page, from anywhere
void openRooms();
void openLive();
void openAbout();                               // whose work this is
void drawAbout();
void nextUnplayed();
void chapterStart();
bool testWindowShown(bool *shown);              // false: there is no test window here
void recordOrStop();

/* The whole window: bar, pages, windows, hill. */
void drawFrame(bool newVersion, void (*restart)());
void putAway();                                 // the tools are hidden: the picture gets the whole window
void placePicture(ImVec2 a, ImVec2 b);          // only this part of the window
/* The game's picture, in the menu layer's units. */
void picture(ImVec2 *a, ImVec2 *b);
void running(ImDrawList *draw, ImVec2 at, float size, double time);       // a child's drawing of her, running (hints.cpp)

/* Hidden tests: ROR15_HAND names a file with clicks and words (tools/uitest.py). */
void hand();
bool poses();                                   // the clock stands for a picture: no words about that in it

} // namespace ror15::ui

#endif
