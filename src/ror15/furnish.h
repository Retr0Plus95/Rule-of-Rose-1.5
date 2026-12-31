/* Our own things in the rooms: furniture and decorations that stand there, block and are walked around, and the old furniture of 2006 that is
 * hidden or moved (no ROM counterpart). A room is one small text file, mods/ror15/rooms/CHAPTER-ROOM.txt; what is in it is only named, and
 * comes from the player's own disc. The tab Build on the Play page changes it (ui/page_build.cpp), orders in a test do too ("build ...").
 *
 * furnish.cpp: the file, the models, how things stand and block. oldthings.cpp: the furniture that is baked into the room. floorcut.cpp: the
 * floor map around them. reach.cpp: can she still get everywhere? */
#pragma once

#include <array>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

struct I3dLayer;
struct DogModel;
struct BedPfh;

namespace ror15::furnish
{
enum Blocks { BY_SIZE, BLOCKS, PASSES };        /* BY_SIZE: what lies flat or hangs high is no hindrance */

struct Thing
{
    int         id = 0;                         /* its number in this room, for good */
    std::string what;                           /* "chest": a model of the disc by its name; "o2_old/12": a piece of that room; "own/lamp": ours */
    std::string name;                           /* in the player's own words, or empty */
    float       at[3] = {};                     /* where the middle of its foot stands; y as the game has it, down */
    float       turn[3] = {};                   /* degrees: round, nodding, leaning */
    float       size = 1.0f, light = 1.0f;
    int         blocks = BY_SIZE;
    bool        views = false;                  /* only seen in the two new views: the cameras of 2006 look in from above it */
    bool        free = false;                   /* stands as it was put, not on the floor */
    int         old = -1;                       /* this is the moved piece of 2006 with that number */
};

struct Room
{
    std::vector<Thing> things;
    std::set<int>      hidden;                  /* old pieces that are not there; the moved ones too */
    std::string        name;                    /* of its own, or empty: what the game writes when she comes in */
    int                next = 1;
    bool               empty() const { return things.empty() && hidden.empty() && name.empty(); }
};

/* ---- the room she is in ---- */
void        tick();                             /* once a frame, also while the game stands */
void        leaves();                           /* before the room goes */
void        besideComes(int chapter, int room, DogModel &model, const BedPfh &files);       /* the room behind a door shows, with ours in it, and without what was taken away. Its model stands where it is seen from here */
void        besideStep();                       /* one thing more of it */
void        besideGoes();
void        besideDraw(I3dLayer *layer);
int         beside();                           /* so many of ours are in it */
int         besideGone();                       /* so many pieces of its furniture are hidden */
void        draw(I3dLayer **stages);
bool        ready();                            /* a room is there that can be furnished */
const Room &room();                             /* what stands in it now */
std::string unit();                             /* the room's name on the disc, "o2_old" */
bool        changed();                          /* since the file was read or written */
std::string text();                             /* the file as it would be written */
std::string file();                             /* where it belongs */
bool        read(const std::string &text, std::string *wrong);
void        saved();                            /* the file has it now */
bool        keep();                             /* writes the file; an emptied room's old file goes into "before" */
void        folder(const std::string &path);    /* rooms from another folder: a test */

/* ---- changing it: each one is a step that can be undone ---- */
int         add(const std::string &what, const float *at, float round);           /* its number; 0: there is no such thing */
bool        change(const Thing &thing);
bool        remove(int id);
bool        hideOld(int piece, bool hide);
int         moveOld(int piece);                 /* takes it out of the room and sets it down again on the same spot as a thing */
void        called(const std::string &name);    /* the room; empty: as in 2006 */
std::string nameOf(int number);                 /* a room's name of its own, also of one she isn't in; empty: it has none */
void        original();                         /* the room as it was in 2006 */
bool        undo();
bool        redo();
void        takeBack();                         /* undo, and not to be done again */
void        oneStep(bool on);
bool        canUndo();
bool        canRedo();

/* While the mouse drags it: only the picture follows; change() makes it true. */
void        shows(const Thing &thing);
Thing       settled(const Thing &thing, const float *normal);     /* on the floor, its back to a wall that is near; normal: of what lies under the mouse, or null */

/* ---- looking for things ---- */
struct Hit
{
    enum Kind { NOTHING, ROOM, THING, OLD } kind = NOTHING;
    int   number = 0;                           /* of the thing or the old piece */
    float far = 0.0f, at[3] = {}, normal[3] = {};
};
Hit         look(const float *eye, const float *way, int without = 0, int withoutOld = -1);       /* what is seen first along this way; without: that one doesn't count */
void        nearBy(const float *low, const float *high, std::vector<std::array<float, 9>> *out);        /* the triangles that are drawn in this box, the room's and our things' */
struct Outline
{
    std::array<std::array<float, 3>, 8> corners;       /* of a box round it, the lower four first */
    bool                                there = false;
};
Outline     outline(int id);
Outline     outlineOld(int piece);
bool        missing(int id);                    /* its model isn't there */
bool        stops(int id);                      /* she can't walk through it */
bool        hangs(int id);                      /* flat and not high: a picture, a calendar. On a wall it stays where the mouse is */
float       backTo(int id, float round);        /* how it is turned with its back that way, degrees */
const std::vector<std::string> &wanted();       /* models that are missing */
int         triangles();                        /* of all our things in this room */
int         within();                           /* steps in which somebody stood in one of our things, since she came in: 0 when all goes well */
double      cost();                             /* ms that they take in a picture */

/* A list that can be shown before anything is set down: one thing alone, on black (the small pictures). */
void        showcase(const std::string &what, float round);       /* empty: the room again */
bool        showcase(float *eye, float *at, float *lens);
bool        alone(I3dLayer **stages);           /* draws it; then nothing else is drawn */
Outline     shown();

/* ---- building (build.cpp) ---- */
void        build(bool on);                     /* the game stands and the camera is free; off: it goes on from the same moment */
bool        building();
bool        view(float *eye, float *at, float *lens);
void        fly(float ahead, float aside, float up);      /* cm */
void        turnView(float round, float up);              /* radians */
void        viewFrom(const float *eye, float round, float up);
const float *flyAt();                           /* where the camera is */
bool        rayAt(float a, float b, float *eye, float *way);       /* through a place in the picture, 0 to 1 */
bool        kept(std::string *why);             /* after a change: it is taken back when she can't get somewhere any more */
void        facts(std::map<std::string, std::string> *f);          /* "build.things" and the like, for a test's "expect" */
bool        order(const std::string &line, std::string *more);     /* "put chest 100 200": a test's orders; false: *more says why not */

/* ---- old furniture (oldthings.cpp) ---- */
struct Piece
{
    int         number = 0;
    std::string words;
    float       low[3] = {}, high[3] = {};
    std::string why;                            /* it has to stay, and this is the reason */
};
const std::vector<Piece> &pieces();
void        oldComes(), oldLeaves(bool stays);
void        oldHides(const std::set<int> &hidden);
void        oldNear(const float *low, const float *high, std::vector<std::array<float, 9>> *out);
bool        oldLook(const float *eye, const float *way, Hit *hit, int without = -1);
bool        oldGone(float x, float y, float z);         /* something hidden stood here: the disc has no floor there, but she can walk on */
void        wallsForget();                      /* map.cpp: the walls of this room have changed */

/* ---- can she still get everywhere? (reach.cpp) ---- */
struct Place
{
    std::string what;                           /* "the door to 199", "a thing that lies here", "a place of the story" */
    float       box[4] = {}, height = 0.0f;     /* x z, x z */
    bool        there = true;                   /* she can get there */
};
void        reachComes();                       /* the room as it is on the disc */
std::vector<Place> lost();                      /* places she got to before and doesn't now */
std::vector<std::array<float, 3>> everywhere();         /* every place she can walk to from here, 12 cm apart */
bool among(const std::vector<std::array<float, 3>> &feet, const float *at, float near = 12.0f);      /* is this one of them? A body doesn't come so near to a wall, so it is on this side of it */

extern float bright;                            /* of what is drawn now: rosepan_i3d.cpp keeps it with each mesh */
} // namespace ror15::furnish
