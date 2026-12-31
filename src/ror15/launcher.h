/* What a player gets (home::player()), and tools/try.py with ROR15_LAUNCHER=1; "0": off. Whoever builds has the bar with all pages instead. Start page, game and Workshop as one window that never closes. The last time is loaded at once and she
 * stands there behind the menu; "What is new" is a picture book over the game; F3, or Select held, lets the picture slide back and ROR's Play page slide in, with
 * fewer drawers. What is chosen and what it does is in launcher.cpp, how it looks in launcher_look.cpp, the title's letters in launcher_art.cpp. No ROM counterpart. */
#pragma once

#include <imgui.h>

#include <map>
#include <string>
#include <vector>

namespace ror15::launcher
{
bool  on();
bool  hasOurs();                                /* not a download: what we build with is there too */
void  ours(bool to);                            /* our bar with every page, or the Workshop again */
bool  oursShown();
void  draw();                                   /* once a picture, over the game and under every window */
void  key();                                    /* F3, or Select held: the Workshop, and back */
void  options2006();                            /* the options of the game itself, over whatever is there; afterwards the start page */
void  clothes();                                /* what they wear, over the game as it is */
void  gone();                                   /* a test sets her into a room: every page goes, as after Go on */
void  toStart();                                /* the start page once more, over the game as it is */
float slides();                                 /* 0 to 1: how far the Workshop has come in (ui/frame.cpp) */
void  pad(unsigned char *six);                  /* what the game is about to read: nothing of it while a page is there */
float warmth();                                 /* 0 to 1: the lamp on her while the start page is up (crosslight.cpp) */
bool  shows();                                  /* the start page is up: the camera of 2006 shows her, whatever the view */
bool  stands();                                 /* once a frame, before anything of a step: the game waits */

/* mnu/mnutitle.cpp, a step of the three lines of 2006: what was chosen, 0 New Game, 1 Load Game, 2 Option; -1 nothing yet. */
int  titleStep();
void facts(std::map<std::string, std::string> *f);

/* ---- what there is to choose, for the look ---- */
struct Entry
{
    std::string name, value, words;             /* what it is called, how it is set now, and what stands below it */
    bool        lit = true;                     /* What is new: it is switched on */
    const char *more = nullptr;                 /* What is new: how one comes to it */
    const char *film = nullptr;                 /* its film in the folder ROR15_BOOK, without the end */
    std::string picture, below;                 /* CHAPTERS and SAVES: a file, and a second line about it */
    std::string card;                           /* What is new: its drawing, by day as in 1.5 and by night as in 2006 (page/cards.py of the release) */
    bool        shut = false;                   /* a chapter she hasn't come to */
    int         number = 0;                     /* of the chapter */
};
enum Page { START, NEW_THINGS, LEAVE, WEARS, CHAPTERS, SAVES };        /* in the place of the menu: LEAVE, New Game while one is running; WEARS, the outfits */
struct Shown
{
    Page               page;
    std::vector<Entry> entries;
    int                chosen;
    float              there;                   /* 0 to 1: how far it has come in */
    ImVec2             a, b;                    /* the whole window */
    double             since;                   /* seconds since another one was chosen */
    bool               over;                    /* over the running game; else over the title of 2006 */
    bool               book;                    /* the book lies over it */
    std::string        asks, tells;             /* LEAVE and WEARS: the question, and what is to be known about it */
};
struct Box
{
    ImVec2 a, b;
};

/* ---- launcher_look.cpp: draws the page and says where its entries stand, for the mouse: a rectangle for each, in their order ---- */
constexpr int ACROSS = 3;                       /* so many photos beside each other */
constexpr int tail(Page page) { return page == CHAPTERS ? 1 : 2; }         /* lines below the photos */
std::vector<Box> look(ImDrawList *draw, const Shown &s);
void             waits(ImDrawList *draw, ImVec2 a, ImVec2 b, float there);         /* black, with the name, until the game stands */

/* ---- launcher_air.cpp: what lives around the words ---- */
void candle(ImDrawList *draw, ImVec2 at, float wide, float u, float there);
void dust(ImDrawList *draw, ImVec2 a, ImVec2 b, ImVec2 light, float u, float there);
void redString(ImDrawList *draw, ImVec2 a, float left, float y, float wide, float u, float drawn, float there, float swings);

/* ---- launcher_art.cpp: the hand of the title. at: where the line of writing begins ---- */
bool  lettersReady();
float titleWide(const std::string &words, float u);
void  titleHand(ImDrawList *draw, ImVec2 at, float u, const std::string &words, ImU32 color, bool lives = false);
void  bigName(ImDrawList *draw, ImVec2 at, float wide, ImU32 color);
} // namespace ror15::launcher
