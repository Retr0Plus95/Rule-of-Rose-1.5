/* Rule of Rose 1.5: what the mod changes in the game (no ROM counterpart).
 *
 * The numbers live in a text file (ROR15_FEEL names it), read again whenever it changes, so they can be tuned while the
 * game runs. Without the file every value is the 2006 game's and nothing here does anything. */
#ifndef _ROR15_ROR15_H
#define _ROR15_ROR15_H

struct BedPad;
struct MagLifeControlChara;
struct DogActor;
struct GamArea;
struct GamAreaTrg;
struct MagLifePC;
struct MagScene;
struct I3dLayer;
struct i3dContext;
struct I3dView;

#include <array>
#include <array>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

class EmyMain;
struct _tagEnemyParam;
struct _tagEnemyTransition;

namespace ror15
{

/* The numbers and switches: feel.def is the list, feel.h what reads them needs. */
struct Feel;

/* The next of the three views, for the button. */
void nextView();

/* The modding station: a window in the game's own menu layer. */
void toggleStation();
bool stationOpen();
void openStation(bool open);
void drawStation();

/* What a motion's speed is multiplied by, by its name ("run_in", "walk_turn_r180a"); 1 for anyone but Jennifer. */
float motionSpeed(const MagLifeControlChara *who, const char *name);

/* Once a frame, before the stick is read: sprinting, breath and fear. */
void breathe(MagLifePC *pc, BedPad *pad);

/* Fear carries her: she runs though she is badly hurt. */
bool afraid();

/* The turn-around, asked every frame like the dodge: true while it has her. */
bool turnAround(MagLifePC *pc, BedPad *pad);

/* How far she may turn in one frame with d still to go: quick at first, soft at the end. */
float turnLimit(float original, float d);
float runsFrom(bool running);            /* the same, and a little less once she runs: no falling in and out of it */
void  turnStep(float *move);             /* her step this frame: shorter in a sharp turn */
void  leanTick();                        /* once a frame, whoever moves her */

/* What is left of her breath for sprinting, 0..1; -1 when there is nobody to ask. */
float breathLeft();
void  freshBreath();             /* for tests: as if she had rested */
std::string breathKept();        /* how tired she is, for a mark, and back to that */
void        breathGive(const std::string &words);

/* The tester that walks through the rooms by itself (tools/wander.py): is it on, and is it pressing this button now?
 * Buttons 0..15 in libpad's order, then the left stick up, down, left, right. */
bool wandering();
bool wanderHeld(int button, unsigned read);

/* Tests that can be played again (plays.cpp): the buttons of a short piece of play, from standing in a room. */
struct Play
{
    std::string id, name;
    int         chapter = 0, room = 0;
    std::string feel;           // numbers that only count for this test, as in the feel file
    std::string script;         // six bytes of the pad in hex, * how many reads, and so on
    bool        repeat = false;
};
void        startPlay(const Play &play);
void        stopPlay();
bool        playOver();             // its last button is read: with a mark that is the moment of the press. A second and a half later it is gone
void        playSwitches(double seconds, const std::string &numbers);       // of the next play: from so long before its end these numbers count too, "door_view = 0; turn_lean = 0"
void        startRecording();       // goes back to the start of this room first
Play        stopRecording();        // the script is empty when nothing was recorded
bool        recording();
std::string playStatus();           // what it is doing; empty: nothing
/* The pad's six bytes, asked for and shown once a read: true when a test presses them instead of the player. */
bool playPad(unsigned char *pad);
void recordPad(const unsigned char *pad);
/* Did a test have the pad since the last time this was asked? */
bool playedSince();
/* The tester's own presses from here on, so a problem can be played again. */
void        startTrace();
std::string trace();

/* Right before a picture goes out: waits a few milliseconds when it is early, so all come at the same distance. */
void keepTime();
/* The renderer says so after every picture that went to the screen. */
void presented();
/* Did the camera jump between two steps of the game? Then there is no picture halfway: it would fly through the walls. */
bool cameraCut(const float *view, const float *next, const float *projection, const float *next_projection);
/* "60 pictures a second, longest wait 18 ms", over the last five seconds. */
std::string pace();
std::string paceLately(double seconds);         /* the same over so many of the last seconds, at most twenty, and how many pictures came late */

/* The last frame she listened to the buttons. */
int controlFrame();

/* What happened last, for the test window. */
std::vector<std::string> lastNotes();

/* The dodge, asked every frame before anything else reads the pad: true while the step has her. */
bool dodge(MagLifePC *pc, BedPad *pad);

/* A hit arrives: true when the dodge makes it miss. */
bool dodged(const char *what);

/* Doors. A motion starts: if it opens a door, its speed. While one runs: a button takes it to its end. How many frames
 * the fades around it last, and how long the script that opened it waits: a script counts frames, it doesn't look. */
float doorMotion(DogActor *who, int motion, float speed);
float doorObject(unsigned oid, int motion, float speed);      /* the door's own motion: as fast as hers */
void  doorSkip(DogActor *who);
/* doorrun.cpp: she comes running, and goes on running. */
void  doorRan(const MagLifePC *pc, bool sprint);
bool  keepsSprint();
void  doorRunLeaf(unsigned oid, int motion);
int   doorRuns(DogActor *she, int motion);                    /* the move to play instead */
bool  doorWalking();                                          /* the same at a walk */
DogActor *doorLeaf();
void  doorLeafQuicker(float times);                           /* the leaf of the door she opens now */
bool  doorRunning();                                          /* she runs through right now, there is no door move */
bool  doorHurried();                                          /* she came running, whatever the door */
void  doorRanTest();                                          /* for the test of all doors: as if she were running where she stands */
float doorRunSpeed();
int   gameStep();                       /* MagSystem::m_frame goes on while a test makes the game stand between two steps, to film each of them; this doesn't */
void  drawnAgain();                     /* the picture was the same step once more */
int   sinceBegin();                     /* gameStep, counted from the last stepsBegin: for whatever trembles or sways, so that the same fight goes the same way */
void  stepsBegin();                     /* a test, or a fight of the Debug page, begins here */
void  viewBegins(int pictures); /* for tests: the view looks where she looks for so many pictures, as in a new room */
void  viewRests();              /* and nothing in it is still on its way: whatever only fades, fades for ever */
void  stepRests();              /* she is put somewhere else, by a save, a jump to a room or a test: no step, leap or roll goes on there, and none has come before */
struct Forgets                          /* what a file still knows of the steps before goes at each stepsBegin, one line in it: const Forgets s_forgets([] { ... }); */
{
    explicit Forgets(void (*what)());
};
void  stepsRound();                     /* for tests: on to a round number. Much is only looked at every fourth, tenth or thirtieth step */
void  sameLuck();                       /* the game has two dice */
float doorLoud();                       /* times the volume of a sound, while she opens a door */
void  doorHeard(int se, int left, int right);       /* that sound begins, so loud: for the tests */
int   doorLoudest();                                /* the loudest one at the last door */
void  doorBangs();                      /* her shoulder: impact.cpp */
int   doorRunWait(int frames);
int           doorLate();                                        /* steps longer: she is still on her way to its handle */
void  doorRunStep(DogActor *she);
int   doorFade(int frames, bool in);
int   doorWait(const void *thread, int frames, bool fresh);

/* The heading "up" on the stick means: the drawn view's, when it isn't the game's own camera. */
bool viewRotY(float *rot);
int  viewGone(bool again = false);             /* the view from behind: steps in which it didn't show her, since "mark"; again: count from here */
int  viewHides();                              /* of seven places on her, how many something painted hides from it now */
int  viewShows();                              /* of nine places on her, how many are in the picture now, whichever view or close look it is; 0: she isn't drawn */
bool behindHer(const float *at);                /* the view from behind: she stands between the picture and this place, so nobody sees it */
void viewHears(float *eye, float *rot);         /* in the two new views: where the picture is seen from, for sounds with a place */
void viewLooks(float *yaw, float *pitch);       /* where the two new views look, radians */
void lookFrom(float yaw, float pitch);
int  viewOther(MagScene *scene, int view);      /* for one picture of a film: it is seen from there, and the game goes on with its own. The answer belongs into viewOwn() */
void viewOwn(int was);
std::string viewKept();         /* how it is turning on by itself just now, for a mark, and back to that */
void        viewGive(const std::string &words);

/* Is a wall between two points on the floor, at the height of a chest? */
bool wallBetween(const float *a, const float *b);
bool seenOver(const float *a, const float *b, float highA, float highB);      /* that wall is only furniture (what one bumps into is 2 m high for a bed, too), and from this height there one sees that height here (switch crouch) */
/* From this point towards that one: how far before a wall or a piece of furniture, 0 to 1. */
float freeShare(const float *from, const float *to);

/* Sneaking (stealth.cpp). thinks: once a frame for each enemy; true: it hasn't noticed her, and its own behaviour rests.
 * notices: what isTargetInSight answers. makeNoise: something heard there from so many cm away, next frame. */
enum Mood { CALM, CURIOUS, HUNTING, SEARCHING };
struct EnemySign
{
    float    head[4];
    Mood     mood;
    float    alert;     // 0..1
    unsigned oid;
    bool     seen = false;      // right now
    float    heard = 0.0f;
};
bool  thinks(int slot);
void  knowsOfHer(unsigned oid, bool knows);             /* somebody who has just come: is he after her, or does he have to notice her first */
const char *moodOf(unsigned oid, float *alert, int *head);      /* for tests; head: degrees his head is turned */
void  lightHer(float how);                             /* for tests, until the next room */
float lightOnHer();                                     /* 0 black, 1 as she is painted */
float headOf(const DogActor *who);                      /* radians his head is turned to what he has seen or heard */

/* It leaves the room. What 1.5 remembers of it goes too: the next one often gets its number and its place in memory. */
void enemyGone(const EmyMain *who);
void forgetMind(const EmyMain *who);                    /* stealth.cpp's part of it */
bool  notices(const EmyMain *emy, bool original);
void  makeNoise(const float *at, float reach);
void  logMinds();

/* Our own enemies in the room she is in (testroom.cpp): "imp", "pig", "goat" or "any". How many came. */
unsigned bringOne(int kind, const float *at, float facing);         /* one of this kind of the disc's tables, right there; 0: it can't */
int  bringEnemies(int count, const std::string &who, bool guard = false, const float *at = nullptr, const float *facing = nullptr); /* at: x z, there and beside it */
       // guard: for tests, standing with their backs to her
int         apartNow();                                                 /* so many of them stand where she couldn't walk to */
std::string wouldStand(int count, int times, std::string *more, int *here, int *bad);        /* for tools/spots.py: how many of so many she couldn't walk to */
void standGuard(bool on);
bool  enemiesHeld();
void  holdEnemies(bool on);     /* for tests: they come and do nothing yet */
void testRoomTick();
bool puppet(unsigned char *stick_x, unsigned char *stick_y, unsigned *buttons);

void  logSpawn(int type, int kind, const _tagEnemyParam *prm, const _tagEnemyTransition *moves, const float *at, int group);
std::vector<EnemySign> enemySigns();

/* dead.cpp: who is killed stays dead, also when she comes back or loads. deadTick: once a frame for each enemy that is out. */
void born(unsigned oid, int type, int kind, int group, const float *at);
bool wasKilled(unsigned oid);
bool isDead(const std::string &key);
void saveAndLoad();                     /* for tests: here and now */
void toTitle();                         /* the game's own title screen, as after dying in 2006 */
bool atTitle();
void deadTick(int slot);
bool deadNone();
void deadForget();
void deadWrite(std::ostream &out);
void deadRead(std::istream &in);

/* left.cpp: with a full bag, one thing for another on the spot. leftWants: she wants it; true: no room, she is asked. leftSwap:
 * the same button again. leftOther: something else to leave. leftTakeUp: one of the things she left. */
bool leftWants(MagLifePC *pc, int item);
void leftTells();
void leftSwap(MagLifePC *pc);
bool leftOther(MagLifePC *pc);
int  leftRoom(int item, bool make);     /* a full bag, and the story has a thing for her: the slot of one she has finished with, -1: none. make: it goes to the chest */
bool leftTakeUp(MagLifePC *pc);
bool leftLies(const float *her, float *at);
std::vector<std::array<float, 3>> leftLying();         /* all of them in this room */
float leftLong();                                      /* the first of them, from one end to the other as it is drawn, cm; for tests */
void leftPut(int item, const float *at);
void leftInTheRoom();
void leftLeaves();
bool leftNone();
void leftForget();
void leftWrite(std::ostream &out);
void leftRead(std::istream &in);

bool        sprints();                          /* she runs as fast as she can */
std::string padName(int button); /* buttons.cpp */                       /* an SDL_GamepadButton: "Cross", "A"... */
std::string placeShown();                   /* beyond.cpp, for tests: the name of the area that stands in the picture, or "none" */

/* scenes.cpp: a scene that waits, and one that is played to its end unseen. sceneTick: once a frame; true: it stands still. */
bool sceneTick();
bool sceneOurs();
void scenePad(BedPad *pad);
bool sceneRuns();
bool sceneOfStory();            // not a thing she picks up, which takes her over too; to be asked at every step
void sceneFilePlays();
bool sceneFile();               // a scene file moves the figures in this step
bool sceneStands();
void sceneFreezes(bool on);     /* a mark stops the game: a scene stops with it, its voice and sound as well */
bool sceneHurries();
void sceneTurnPages();          /* as START held: what runs is played to its end, unseen */
void filmFits(float wide, float high, float *x0, float *y0, float *x1, float *y1);            /* a film fills a wide picture */
bool hurries();                 /* as many steps as the PC can do: a scene skipped, a test, the change of rooms at a door */
void sceneButtons(unsigned *buttons);
void drawScene();

/* fair.cpp: they take turns, she gets a moment after a hit, and the ones outside the picture are announced.
 * waits: this one circles her until it is its turn. mustWait: it wants to attack now; true: not yet. */
struct Threat
{
    float    at[3];
    float    near;      // 0 far .. 1 at arm's length
    unsigned oid;
};
bool                waits(int slot);
bool                mustWait(int slot);
void                letGo(int slot);                    /* something else decides for it from here on */
bool                hunted();                           /* one of them hunts her, or she has her eye on a boss */
int                 huntersAllowed();                   /* how many may know of her at once; a large number: all */
void                fairTick();
std::vector<Threat> threats();
struct Ring
{
    int   count = 0, strike = 0;        /* those that fight her or wait for it; those that are at it */
    float far = 0.0f, gap = 0.0f, past = 0.0f;
};
Ring ringNow();
void                nextWeapon(MagLifePC *pc, BedPad *pad);

/* signs.cpp: the camera of this frame, and the marks over their heads. */
void sceneView(const float (*clip)[4]);
void fromClip(float x, float y, float *point);  // the other way round, a metre from the camera: x and y from -1 to 1, right and down
void toClip(const float *point, float *out);    // a point of the room as the camera has it: four numbers, the last one is how far
void drawSigns();

/* Left Ctrl on the keyboard is a softly held stick: she walks. A stick does that by itself. */
/* Her body without the head is what she sees of herself now (eyes_body). */
bool throughHerEyes(const DogActor *who);

void softStick(unsigned char *x, unsigned char *y);
float stickRound(unsigned char x, unsigned char y, int which, float old);       /* the stick's way across (0) or down (1), heard all round; old: as the game of 2006 hears it */

/* What just happened, in the test window. */
void note(const char *what);

/* The grab (hands.cpp), every frame she is held: true once she tears loose. thrownOff, liesThere: the one she threw off. */
bool struggle(MagLifePC *pc, BedPad *pad);
void thrownOff(unsigned oid);
bool liesThere(unsigned oid);

/* Floor under her feet (floor.cpp). standOnFloor: after a jump, off the floor or walled in: to the nearest place she can walk
 * from; true when she was moved. unstick: every frame she listens; wedged with no way free, she is put a few centimetres away. */
bool standOnFloor();
/* Of eight small steps from here, how many the game allows. 0: wedged into something. */
int freeSteps(const float *at);

/* Good standing places of the room, the roomiest first, then spread over it (places.cpp). Empty: it has no floor map. */
struct Place
{
    float at[3];
    float space;                    /* about how far she can go from here to nearly every side, cm */
};
const std::vector<Place> &places();
const Place *placeNear(const float *at);
void unstick(MagLifePC *pc);                    /* wedged in and pushing: a hand's breadth out of it */

/* What dying costs (cost.cpp). costSaved, costLoaded: with every save image the game writes or reads. costOfDying: the moment
 * she dies; costAtTheDoor: once she stands at the door again, before that is saved; costInTheRoom, costLeaves: what lies there
 * comes and goes. costTakeUp: true when she took it up. costPetals: gone from her rose; costWear: times a weapon's damage. */
void        costSaved(const void *image);
std::string costKept();                                                        /* what a save of this moment has beside its image */
void        costRemember(const void *image, const std::string &words);          /* it belongs to this image */
void        costLoaded(const void *image);
void        costTick();                  /* once a frame */
void        costOfDying();
void        costAtTheDoor();
void        costInTheRoom();
void        costLeaves();
void        costForget();
bool        costTakeUp(MagLifePC *pc);
void        costLay(int id, int room, const float *at);     /* for tests: that lies there, as if she had died; -1: nothing does */
bool        crossTakes(MagLifePC *pc, bool pressed, bool stands);   /* early.cpp: Cross in every step without a raised weapon; true: it did something */
void        crossTook();
bool        crossLingers();         /* pressed a moment ago, and it did nothing yet */
void        crossDone();
bool        costLies(float *at);         /* where; false when nothing lies in this room */
int         costPetals();
float       costWear(int item);
std::string costName(int item);          /* "iron pipe" */
void        costSay(const std::string &words, int frames = 60);
bool        costDroppable(int item);        /* a weapon the story doesn't need */
const char *costWords();                 /* what the player should read now; null: nothing */
/* Brown (mag/maglifebwnctrl.cpp): scentTake at the order "Go": he follows her own scent to what she dropped, true when there is
 * something in this chapter. scentRoom: the room it lies in and where, while he follows it; -1: he doesn't. scentDrop: another order. */
bool        scentTake();
int         scentRoom(float *at);
void        scentDrop();
std::string costLost();                  /* "I dropped my iron pipe...", for the page after loading; empty: nothing lies anywhere */

/* "Where was I?" (where.cpp): whereHeard with every line the game shows, whereSaved and whereLoaded with every save image,
 * whereNot after dying, whereTick once a step, drawWhere once a picture. */
void whereHeard(const char *text);
void whereSaved(const void *image);
struct WhereWas                         /* what a moment of the album knows by itself */
{
    int         chapter = 0, step = 0;
    long long   when = 0;
    std::string said, picture;
};
void whereGive(const WhereWas &w);      /* for the save that is loaded next */
bool whereStands();                     /* the picture book lies open: the game waits */
std::string whereLast();                /* the last line she heard */
void whereLoaded(const void *image);
void whereNot();
void whereTick();
void drawWhere();

/* Autosave (saves.cpp). saveTick: once a frame, before the scripts run. backToTheDoor: she died and the screen is black;
 * true: this takes over from the film and the title. loadAutosave: 1 the newest file, 2 and 3 older ones, 0 the door of
 * this room; false when there is none. loads: how many times one was loaded. */
struct Autosave
{
    int     chapter, room, minutes;     // minutes played
    int64_t when;                       // seconds since 1970
};
void     saveTick();
bool     backToTheDoor();
void     dieNow();                       // for tests
bool     loadAutosave(int number);
void     loadImage(const unsigned char *image, int chapter, int room);           // 0x3000 bytes, as soon as the game can
bool     autosave(int number, Autosave *out);
unsigned loads();

/* Watching the game while it runs (watch.cpp): how smoothly, and whether what is seen can be right. watchPicture: once a picture,
 * with the ms since the last one; watchStep: once a step; watchSeen: the picture itself. reportProblem: for the tester. */
struct Smooth
{
    float now = 60.0f, average = 0.0f, low = 0.0f, worst = 0.0f;      // pictures a second in this room; the longest wait in ms
    int   late = 0, own = 0;                                        // late pictures, and those the game itself was too slow for
};
/* Our own models (models.cpp): the pack from the disc, or a new one with our picture and shape in it. */
void *ownModel(const char *name, void *disc);
bool  ownModelTaken(const char *name);                       /* ours was the last one that was loaded under this name */
std::vector<unsigned char> ownFile(const char *name);        /* a file of ours in mods/ror15; empty when there is none */

/* Doors without the black picture (beyond.cpp). */
void          doorOpens(unsigned oid);                              /* loads the room behind it */
float         doorChild();                                          /* for tests: a child stood behind a leaf, and so many seconds they were apart; -1: none */
void          leafOpens(const char *hers);                          /* the leaf that was told to open: her own move says whether it is locked */
void          leaveBeyond();
void          roomLeaves();                                         /* before another room is loaded */
bool          doorAhead(float *yaw);                                /* the way through the door that opens now */
void          beforeDoor(float *from);                              /* a place before the open door, for what the walls would stop */
bool          crossDoor(const float *her, float *over);             /* once, when she is in the new room: how far its places are from the old ones */
bool          doorBetween(const DogActor *who);                     /* leave it out of the picture */
bool          crossing();                                           /* she is through the door, the camera still in the room before */
bool          doorwayTight();                                       /* it should come through now */
bool          throughDoorway(const float *her, float *eye);         /* keeps the camera's look at her inside the doorway; false: it is through */
void          drawBeyond(i3dContext *ctx, I3dLayer *layer, const I3dView *view);
void          beyondBehind(int from, const float *at, const float *way);    /* the room she comes from shows behind her, while its door stands open */
void          beyondShut();
bool          beyondOpens(unsigned oid);                            /* somebody else opens this door from the other side: the room he comes from shows behind it, until beyondShut. false: it can't */
int           beyondSide(const void *root);                         /* 0: draw this model as it is; 3: it is the next room's sky */
bool          skyPlanes(float planes[4][4]);                        /* where that one ends; false: nowhere */
bool          beyondCut(int side, const float corner[3][3], float *keep);
bool          beyondReaches(const float *from, const float *to);     /* a box of her own room: may beyondCut leave anything of it out? */
void          beyondDrawn(int side, const float corner[3][3]);      /* for the tests: this one is drawn */
float         beyondOver();                                         /* how far a piece that begins at the wall with the door reached into the other room, cm, since beyondMark */
void          beyondMark();
const char   *skyShows();                                           /* for the tests */
bool          beyondSky();                                          /* the sky of the next room, in a room without one */
std::string   glassShows();                                         /* "170 seen": the room behind the glass of a shut door; "none" */
int           beyondLoads();                                        /* for tests: how often a room was put behind a door, or taken away */
const char   *beyondName();                                         /* the room that shows, or why none does */
bool          doorReaches(const GamArea &area, const GamAreaTrg &trg, const float *pos, const float *rot);
bool          doorGives(const GamAreaTrg &trg);                     /* one she knows: walking into it is enough */
bool          doorNoNews();
bool          doorGave();                                           /* that was just now */
void          doorLearned(int room, const float *at);
void          triggersStep(GamArea &area);                          /* doorstand.cpp: where she may stand to open a door */
bool          doorTesting();                                        /* the door test (doortest.cpp) */
bool          doorTest(bool listens, bool *press);
void          meltKeeps();
void          meltHold(bool kept = false);                                           /* the picture stays... */
bool          meltHeld();                                           /* right now it stands */
void          meltDrop();                                           /* no longer: the next picture is there at once */
void          doorsForget();                                        /* she knows no door any more: a test begins */
void          meltForget();                                         /* gone at once: a test jumps elsewhere */
void          meltAway();                                           /* ...and melts into what is there now */
bool          melting();
bool          doorHurries();                                        /* the picture stands: nobody needs to wait for the steps behind it */
/* ahead.cpp: the rooms next door are made ready while she walks about. */
void          aheadStep();
void          aheadStops();
bool          aheadReads();                                         /* one of them is being made ready right now */
int           roomsWaiting();
/* after.cpp: some come after her through a door. */
void          afterStep();
bool          someoneComes();
std::string   beyondShows();                          /* for the tests: the room that shows behind an open door, none: none does */
bool          walksIn(int slot);                      /* this enemy is still on his way in through the door: his own mind rests */
float         walkedIn();                             /* for the tests: how far he is on it, cm; -1: he waits behind the opening door; -2: nobody */
float         comesLeaf();                            /* and how far it does now, while somebody comes or has just come through it */
float         cameThrough();                          /* for the tests: how far the door stood open when the last one came in, degrees; -1: no leaf that turns */
bool          doorSlams(bool pressed);                                          /* this press slams the door: it doesn't open */
std::string   keyOfDead(unsigned oid);                              /* dead.cpp: who it is in its own room */
void          isTheOne(unsigned oid, const std::string &key);       /* killed here, it is dead there */
DogActor     *doorOpener();                                      /* she, while a door has her; else none */
bool          atDoor();                                             /* one is opening, or its fade runs */
bool          doorName(int room);                                   /* true: its name is shown once she is there */
void          doorNameEnds();                                       /* gone at once: another chapter begins */
void          doorStep();
void          drawMelt();

const Smooth &smooth();
int           lacks();                         // so much of what hangs on her isn't drawn, her brooch, a weapon: 0, or something has hidden her with setHide
bool          leavesMenu();                    // before a jump to a room: closes the menu that is open; true until it is gone
int           sceneListTask();                 // the task of the list that is open (the gift door), or -1 (scenes.cpp)
void          watchPicture(double gap);
void          watchStep();
struct Watched                                      /* for how many steps in a row now: no floor under her, sunk or in the air, not in the picture; and cuts of the camera in the last second */
{
    int out = 0, sunk = 0, unseen = 0, cuts = 0;
    bool sure = false;                              /* a fault made on purpose: nobody asks the picture of the room whether it is so */
};
const Watched &watched();
void          watchSeen(const void *pixels);
void          watchCut();
void          watchFile(const char *name);
void          watchTest(const char *id);        // null: none
void          reportProblem(const char *what);

/* The picture for tools/live.py (feed.cpp): does somebody watch, and here is one, FEED_WIDTH x FEED_HEIGHT, RGBA. */
constexpr int FEED_WIDTH = 1280, FEED_HEIGHT = 720, FEED_BEATS = 480;
bool feedWanted();
void feedPicture(const void *pixels);
void feedBeat(float gap, float work);           // ms: one picture, for the line under the test window

/* While one lives, the scene is drawn from the chosen view; the game's own camera comes back afterwards, so the camera
 * logic never sees the difference. */
class ViewGuard
{
public:
    explicit ViewGuard(MagScene *scene);
    ~ViewGuard();
    ViewGuard(const ViewGuard &) = delete;
    ViewGuard &operator=(const ViewGuard &) = delete;

private:
    MagScene *m_scene = nullptr;    // set only while the view is changed
    float     m_trans[4], m_rotate[4], m_angle;
    bool      m_hidden = false;
};

/* The map (map.cpp): writes down every room it meets, for ROR's Rooms page and the stream. Who is where right now, seen
 * from above: she comes first, then the enemies. */
struct MapFigure
{
    float x, z, height, facing;
    bool  her;
};
void                   mapTick();
std::vector<MapFigure> mapFigures();
const std::vector<std::array<float, 6>> &wallsHere();    // of the rooms that are loaded: x z, x z, top, bottom (up is minus)

} // namespace ror15

#endif
