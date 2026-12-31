/* The running game takes orders and answers questions, line by line, through a socket (ROR15_ASK names it). Nothing is built
 * anew for a test, and no test waits for the game to start: tools/game.py keeps one open and sends it tests/play/NAME.txt.
 *
 * Between two orders the game stands still. So a test is the same every time: time passes only in "room", "wait", "until",
 * "walk", "press" and the like, counted in the game's own steps (30 a second), and every room begins with the same chance.
 *
 *   click 1 168            as a click on that room in ROR: from whatever is going on, and without waiting
 *   room 1 168             go there: the chapter from its start, her as the chapter gives her. Waits until she can move
 *   room 3 36 step 3023     the same at this point of the story. ROR15_STEPS=1 logs all steps
 *   room 3 36 step 3023 run aeec     and runs this function of the room's script: aeec brings Hoffman, the first boss
 *   scene 1 168 ev104       until this scene plays. "hold START" turns its pages, "until scene is 0" waits for its end
 *   fast on|off            as quick as the PC can; off: at the pace of play
 *   set dodge = 1          numbers of feel.def, for this test. After "room": that sets them all back
 *   key CROSS J            that button is on this key now, as if the player had changed it. After "room"
 *   her at X Z [facing X Z] | her life 50 | her holds iron pipe [for 20: it takes 20 steps, 15 without] | her unhurt on|off | her unseen | her even on|off (all pauses between her blows alike) | her slow 2 (slow motion: a test plays as ever)
 *   her recorded FILE|off       every step of her bones as they are drawn, for tools/skirt.py
 *   her measured on|off          what she holds, beside her body: the facts weapon.in, weapon.steps, weapon.arm, weapon.hand (carry.h); her legs under her
 *                              skirt: skirt.through, skirt.steps, skirt.jerks (skirt.h). Slow
 *   her down back|face           a blow throws her down, though nobody is there: "hold LSLEFT" after it, and she rolls
 *   brown here | brown at X Z | brown go|stay|come
 *   brown find 2671              he gets the scent of that thing, as from her bag, and leads the way
 *   enemy 2 imp [guard | at X Z]     imp, pig, goat, any. guard: with their backs to her
 *   enemy 1 imp at X Z calm [facing X Z]     he hasn't noticed her, and stands there; without "calm" he has. The facts enemy.mood, enemy.alert, enemy.head, her.light
 *   her lit 0.6              as if she stood in the dark (1: in the light), until the next room
 *   enemy life 1
 *   enemy dies [but 1]           all of them, or all but so many, the ones furthest from her first: a last blow of hers, from wherever she is
 *   enemy holds a2e              the first of them gets it into his hand; the facts enemy.holds, enemy.long
 *   enemy off balance            all of them lose it now, as after several heavy blows: they sit there
 *   enemy plays 28 [type 2] | enemy plays on      shows this one of its moves, and it goes on fighting
 *   enemy part 3                 a boss goes on from there (1 to 4), with the life he has then
 *   moves her|enemy|brown       every move: number, name, steps
 *   lay a39 at X Z [in ROOM]     as if she had dropped it when she died. "lay a39 beside her" too
 *   flag NUMBER on|off           or only "flag NUMBER": the fact "flag" then says whether it is set, 0 or 1
 *   choose THING                 in the open bag: the cursor goes to that thing, one press after another
 *   press CROSS+UP [STEPS] | hold R1 | let go          the stick: LSUP LSDOWN LSLEFT LSRIGHT (LSUP*0.6: not all the way), for "press" the right one too: RSLEFT ...
 *   hold [R1] toward X Z [sneak|walk|run|sprint]     the way from her to there, kept until "let go", also in the next room
 *                          X Z can be "place 1" everywhere: the room's good standing places, the roomiest first, the next ones far apart
 *   walk to X Z|brown|enemy|lost [sneak|walk|run|sprint]
 *   chapter 2                    the chapter from its own beginning
 *   build put chest X Z [TURNED] | move 1 X Z | turn 1 90 | away 1 | hide PIECE | undo | text ...     our own things in the room (build.cpp)
 *   build try ...                the same, but it may be refused: the fact "build.said" is then the reason, else "yes"
 *   build slate on|off|never     the drawing kit's page over the picture (ui/slate.h); never: our drawings in the crayon of before
 *   yard new | has key glass | hasn't bolt     what she has done for the backyard of chapter 1 (yard.cpp): its words are in mods/ror15/yard/places.txt
 *   yard hunt giggle            the treasure hunt (hunt.cpp): somebody giggles now
 *   hide open | shut | new | at ROOM X Z [facing X Z] | stop N | still on|off | blind on|off     the child upstairs in chapter 1 (hide.cpp): the door to its rooms, where it is,
 *                          which place of its round comes next; still: it only looks at her; blind: it notices nothing
 *   tale list | wrong | ask NAME | play NAME | lines NAME | told | how [LINE] | skip | story on|off | mark NAME on|off | folder PATH | read     our own scenes (tale.cpp).
 *                          ask: it may begin as its file says; play: it begins now; told: its line of time; how: what she would do now so that it goes on, as orders
 *   tale begins | goes [SECONDS] [when LINE]     and she does that, until it begins; until it is over, or has come to that second. when: she also does what the "when" of that line waits for
 *   where                        one line: chapter, room, step, where she stands, what she has, what is going on
 *   go to X Z [walk]             on foot along the floor, round what stands in the way
 *   door to ROOM [walk|run|sprint [left|right]]     on foot to the door that leads there, through it, until she can move behind it. With a
 *                                pace she comes straight at it as a player does, or on a slant from one side, and presses on the way
 *   snags [CM] [list]            from every place she can walk to, the stick pushed every way something is in the way, so many cm a step: where she hangs, trembles
 *                                or stands at an edge, in this room. tools/snags.py goes through the rooms
 *   snag X Z DEGREES [STEPS]     one push at one place, step by step, and what is in her way there
 *   scan                         every enemy here with all its numbers and moves, for tools/enemy.py
 *   scripts                      which scripts are under way: image, function, who began it, for how long, how often it has changed the story, which doors it holds. The facts doors.open,
 *                                doors.shut (number:marks), doors.held (she can't leave before one is over), doors.saves (and she could be saved now), doors.wait. scripts flags: every flag of the story that is on.
 *                                scripts left 5 2: these doors are shut, as if one had been that shut them and is no more
 *   triggers                     what this room's scripts wait for: the function's address, where, and what else it wants
 *   touch ADDRESS                on foot to there, and Cross when it asks for that; until it begins
 *   touch scent NUMBER           the same, there where Brown would be led by that thing: the right one of many doors
 *   doors                        the doors of this room: number, model, place, turn, the room behind. For tools/doors.py leaves
 *   leaf open NUMBER | leaf ways     that door stands open as if she had just come through it, and she behind it; ways: which ways from there lead across its leaf. For
 *                                tools/doors.py across
 *   loose                        its loose things: figure, place, turn. For tools/doors.py loose
 *   things                       what lies in this room, the nearest first
 *   save                         at a save place, after "touch": reads on, saves once, leaves the page; was she hurt meanwhile?
 *   list 5                       after "touch": reads on to the question, leaves it open for five seconds, takes the fifth answer, closes the chest
 *                                when that opens it; was she hurt meanwhile?
 *   bag                          what she carries, and what of it she could put away
 *   scents [NUMBER]              where Brown is led by each thing she carries, or by this one
 *   take NUMBER                  on foot to that thing, and Cross; 0: the nearest one
 *   on [skip] [ANSWER]           reads texts and answers questions until she can move; skip: scenes too, as START held
 *   lead caught [EVERY]          she stands there, pulls when somebody holds her, once every so many steps (5), and on the floor pushes the stick away from the nearest one
 *   lead fight|fists|sneak|run|sprint|struggle|boss|people|off       boss: she plays him as he is meant to be played; people: anybody against imps. Both can have
 *                                errs 20 blocks 25 seed 3 food 33 food 10: percent of the blows answered wrongly and blocked, and what she eats when little is left
 *   die | reload           reload: saved and loaded here and now
 *   wait 2.5               seconds of the game
 *   until FACT < 5 [within 20]
 *   free                   until she can move again: after a door, a scene, dying, loading
 *   expect FACT is WORDS   also: < > <= >= isn't has hasn't. Facts: "facts" lists them; "said" has what the game told
 *   mark                   her.moved and brown.moved count from here. "expect her.life is marked": as it was then
 *   picture NAME [of WHO]       the game stands still for it. of brown, enemy, lost, her: wrong when it doesn't show them
 *   show hits|walls|areas|sight [off]     drawn over the game, as on the Debug page
 *   strip NAME COUNT EVERY      COUNT pictures, one every EVERY steps, while the game goes on: to see it as it is played
 *   moment keep NAME | go NAME | back SECONDS      a save of exactly now; to it; so many seconds back
 *   moment wrong NAME | play NAME      what "That was wrong" keeps; the same again. The facts again.most, again.last and again.parts say how near she came to it
 *   moment shows VIEW NAME     played again for its film: everybody stands in every picture as it was written down then. VIEW: own, original, behind, eyes
 *   moment upto NAME | done           played again, and the game stands at the step of the press; what is asked then must be done within a second and a half. done: it is over
 *   moment without SWITCH NAME        that mark as one from before there was this switch
 *   moment switches SECONDS a = 0; b = 1      of the next play: from so long before its end on
 *   moment spot X Y                    what lies there in the picture, 0 to 1, and where in the room: for "close at"
 *   moment ring X Y WIDE HIGH          a ring round a spot while it stands for a mark, 0 to 1 of the picture; the answer is what lies there. mark.ring
 *   moment same 1                      while it stands for a mark: it is the same as one from before. mark.same says how many there are
 *   moment key NAME | kind 1 to 6, or else | write WORDS      as F12, which goes on as well, as the key after it, and into its line. mark.stands, mark.count, mark.told and mark.plays are what came of it
 *   seams on | off             measure how far the parts of a figure come apart between two steps (fact: seams); it has to be drawn: film it
 *   film NAME EVERY [sound] | off      from here on a picture every EVERY steps, whatever is asked meanwhile; no order takes longer by it. sound: NAME.raw is what one
 *                               would hear meanwhile (s16, both ears, 48000 a second), 1600 of them for each step. tools/clip.py makes a film of it
 *   whole on|off                pictures and films with what is drawn over the game: papers, signs, words
 *   floors                       what the floor of this room is made of, as the game knows it for her steps, and which parts of it are something else
 *   floors maps X Z CM           the floor maps round a place: her cells and the enemies' own, how big each is, whether it is shut, and its neighbours
 *   world                        all facts, and with them everything else that makes up the world (world.h): flags, bag, doors, what lies where, who is here, our switches. For tools/watcher.py saved
 *   who | facts [BEGINS] | told | places [HOW MANY] | places wall     two places with a wall between, to test what goes through it
 *   spots [COUNT [TIMES]]        where a fight would put so many enemies, so many times over: how many of them she couldn't get to. Nobody comes. tools/spots.py goes through the rooms
 *   close r_hand DEGREES UP CM | close off     a piece of her from close by, view behind: from so many degrees round her (0: before her), so
 *                               many cm higher, so far away. head, chest, r_hand, l_hand, feet, hip
 *   close watch PART DEGREES CM         where the watcher sees it deepest in her now: right, left, held (what she holds), across (that in her own arms), sleeve_r, sleeve_l, leg, wall
 *   close at X Y Z DEGREES UP CM        the same of a place in the room; 0 degrees: from where the camera is now
 *   keys walk|run                what the keyboard does from now on; keys caps: Caps Lock itself is pressed
 *   look RIGHT [DOWN]           turns the new views by so many degrees, as the mouse does
 *   act dan_up_lo [SPEED]       she does that move once, to look at it
 *   moves [PART]                what she can do: number, name, frames
 *   memory FILE [STEPS]          every variable with a fixed place, as it is now, and how everybody stands: tools/memory.py says which ones differ between two such files.
 *                               With a number, FILE.000 now and one more after each of so many steps
 *   litter | litter off          from here on memory is given out full of rubbish, as after hours of play: who counts on clean memory is found out. Until the next test; with ROR15_LITTER in all of them
 *   twice first | twice off | twice second | twice off      the same fight two times: where she and her hands are, where all of them are, and every life, step by step. The facts
 *                               twice.parts (the step from which it went another way, -1: none) and twice.most (cm); twice.bones: the
 *                               step from which any bone of anybody was elsewhere, by however little. Such a hair is how another fight begins
 *   disc late STEPS         a weapon ("her holds") and enemies come so many steps later, as when the PC is busy: the same test has to go the same way. Until the next test
 *   sounds missing         one is asked for that its bank doesn't have, as a cry of somebody whose sounds aren't loaded
 *   sounds lost SEED|off   half of all sounds find no free place, other ones with another seed, as happens in a test that goes faster than its sound: the play must not hang on it
 *   trace on|off           every step, what changed among the facts, into the log: for "game.py compare"
 *   watch begin FILE | end      the watcher's numbers of every step from here on, small (witness.h); tools/game.py says it before and after each test. end: what it cost
 *   watch at LINE STEPS ORDER   when the LINEth order after "watch begin" has gone so many steps: this one first, which takes no time (set, picture, close). For tools/watcher.py
 *   bones on | off             the watcher writes down where her hands, feet and head and the tip of what she holds are too: for the moves that must stay as they are
 *   profile on | profile   where the time went in between
 */
#include "ror15/outfits.h"
#include "ror15/crouch.h"
#include "ror15/goodpicture.h"
#include "ror15/launcher.h"
#include "ror15/witness.h"
#include "ror15/world.h"
#include "ror15/tumble.h"
#include "ror15/sprawl.h"
#include "ror15/crosslight.h"
#include "ror15/markkey.h"
#include "ror15/marks.h"
#include "ror15/moments.h"
#include "ror15/midway.h"
#include "ror15/named.h"
#include "ror15/controls.h"
#include "ror15/keysigns.h"
#include "ror15/session.h"
#ifdef ROR15_TOUCH
extern "C" void __gcov_reset();
extern "C" void __gcov_dump();
#endif
#ifdef __linux__
extern char __executable_start, __data_start, _end;         /* the linker's: where the program lies */
#endif
#include "ror15/about.h"
#include "ror15/ask.h"
#include "ror15/balance.h"
#include "ror15/dead.h"
#include "ror15/block.h"

#include "dog/dogactor.h"
#include "emy/emy_main.h"
#include "emy/emy_manager.h"
#include "task/tsk_chr.h"
#include "game/gamman.h"
#include "game/gamstat.h"
#include "mag/maglifebwn.h"
#include "mag/maglifepc.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "task/tsk_scene.h"
#include "ror15/boss.h"
#include "ror15/brawl.h"
#include "ror15/debug.h"
#include "ror15/edges.h"
#include "ror15/feel.h"
#include "ror15/fingers.h"
#include "ror15/holds.h"
#include "ror15/nextroom.h"
#include "ror15/outdoors.h"
#include "ror15/floorcut.h"
#include "ror15/furnish.h"
#include "ror15/roams.h"
#include "ror15/fists.h"
#include "ror15/fights.h"
#include "ror15/hits.h"
#include "ror15/lockon.h"
#include "ror15/camera.h"
#include "ror15/eyes.h"
#include "ror15/acts.h"
#include "ror15/carry.h"
#include "ror15/clash.h"
#include "ror15/deep.h"
#include "ror15/skirt.h"
#include "ror15/strays.h"
#include "ror15/leans.h"
#include "ror15/limbs.h"
#include "ror15/moves.h"
#include "ror15/panic.h"
#include "ror15/reacts.h"
#include "ror15/notice.h"
#include "ror15/ror15.h"
#include "ror15/storybook.h"
#include "ror15/truth.h"
#include "ror15/doorway.h"
#include "ror15/scan.h"
#include "ror15/hide.h"
#include "ror15/tale.h"
#include "ror15/ways.h"
#include "ror15/yard.h"
#include "rosepan/io/rosepan_input.h"
#include "rosepan/rendering/rosepan_renderer.h"
#include "rosepan/rosepan_eventtest.h"
#include "sdk/iop_voice.h"
#include "sequence/sequence.h"
#include "task/tsk_man.h"
#include "utl/utlrand.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_timer.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>

#if defined(__linux__)
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace ror15
{
namespace
{
using Clock = std::chrono::steady_clock;

struct Line
{
    std::string text;
    int         client;
};
std::mutex       s_lock;
/* An order has come: a game that rests wakes up. Never torn down: at the end of the program somebody may still wait on it. */
std::condition_variable &s_came = *new std::condition_variable;
bool             s_insideDone = true, s_insideGood = true;      /* the last order from inside */
std::string      s_insideAnswer;
std::deque<Line> s_lines;           /* in: written by the socket's thread */
int              s_left = -1;       /* this client is gone: what it still wanted is dropped */
bool             s_open;            /* somebody can ask at all */

std::string s_leads;
bool        s_menuDark;             /* a menu is open, and the picture has been dark for it */
bool        s_litter;
unsigned    s_leadNumber;
std::map<int, RosePan_InputButtonBinding> s_keys;   /* what a test has put on other keys, as it was before */
bool        s_fast, s_busy, s_looks, s_trace;
std::string s_film;                         /* film: the first part of its pictures' names; empty: off */
int         s_filmEvery;
bool        s_holds;
long        s_filmBegan, s_filmLast;
unsigned    s_held, s_pressed;
float       s_right[2];              /* the right stick, during "press" */
float       s_push[2], s_hold[2];   /* the stick, to the right and down, -1..1: for this order, and until "let go" */
float       s_way, s_wayPush;       /* "hold toward": the way in the room, as an angle, and how far the stick goes; 0: not */
std::string s_numbers;              /* everything "set" since the room began */
long        s_clock;                /* the game's frames, also while a scene waits; not while nobody asks */
long        s_began, s_roomBegan, s_roomStep;   /* steps: this order, this room */
int         s_stepBegan;            /* the same, as the game counts */
float       s_length;               /* of the scene, seconds */
unsigned    s_loadsBefore;          /* what was loaded before this room isn't this test's */
std::size_t s_toldBefore;           /* of debug::happenedEver, before this room */
int         s_phase, s_calm, s_seen, s_waited;
std::string s_answer;
int         s_flag = -1;            /* the story's flag that was asked about last */
float       s_turned;               /* degrees the view has turned since "mark", there and back added up */
bool flagSet() { return RosePanEventTest_GetFlag(s_flag) != 0; }
float       s_mark[2][2];           /* where she and Brown were at "mark", or when the room began */

int s_spots[2];                             /* "spots": so many came, and so many of them stood where she can't get to */

/* The same fight twice: where everybody is, and her hands, for each step of the first time, and how far beside it the second one goes. */
struct
{
    bool                            on = false, second = false;
    std::vector<std::vector<float>> steps;
    std::size_t                     at = 0;
    int                             parts = -1;             /* the step in which they part; -1: they don't */
    float                           most = 0.0f;            /* cm, or points of a life */
    std::string                     what;                   /* what went another way first, and by how much */
    std::vector<std::vector<float>> inside;                 /* for each step what one doesn't see: the dice, and of each enemy his move, its time and the step of his walk */
    int                             insideParts = -1;
    std::string                     insideWhat;
    std::vector<std::vector<float>> bones;                  /* and where each bone of hers and of theirs is, and how it is turned: he walks to her spine, not to where she stands, so a hair there sends him off a step sooner */
    int                             bonesPart = -1;
    std::string                     bonesWhat;
} s_twice;

struct { std::string what; float degrees = 0.0f, up = 0.0f, away = 60.0f, at[3] = {}, from = 0.0f; } s_close;

const char *const BUTTONS[] = { "UP", "DOWN", "LEFT", "RIGHT", "TRIANGLE", "CROSS", "SQUARE", "CIRCLE",
                                "L1", "L2", "R1", "R2", "START", "SELECT", "L3", "R3" };         /* the order of libpad.cpp */

std::string text(const char *format, ...)
{
    char    out[400];
    va_list args;
    va_start(args, format);
    std::vsnprintf(out, sizeof(out), format, args);
    va_end(args);
    return out;
}

MagLifePC &her()
{
    return g_magSystem.m_scene.m_pc;
}

bool alive()
{
    return her().m_actor != nullptr && her().m_actor->isAlive() && g_gamMan.m_pcPtr != NULL;
}

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

std::string trimmed(const std::string &s)
{
    const std::size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == s.npos ? "" : s.substr(a, b - a + 1);
}

int itemCalled(const std::string &words)            /* "iron pipe" or "a39"; -1: nothing */
{
    for (const auto &[id, name] : debug::weapons())
        if (lower(name) == lower(words))
            return id;
    char      *end = nullptr;
    const long id = std::strtol(words.c_str(), &end, 16);
    return !words.empty() && *end == '\0' && g_gamMan.m_sysData.getRec((short)id) != nullptr ? (int)id : -1;
}

std::string itemName(int id)
{
    for (const auto &[known, name] : debug::weapons())
        if (known == id)
            return lower(name);
    char name[33] = "";
    if (const void *rec = id > 0 ? g_gamMan.m_sysData.getRec((short)id) : nullptr)
        std::memcpy(name, ((const GamSysRec *)rec)->m_name_eng, 32);
    return name[0] != '\0' ? lower(name) : "nothing";
}

std::string bagWords()
{
    std::string bag;
    for (GamItemSlot *slot = g_gamMan.m_itemHave.m_begin; slot != g_gamMan.m_itemHave.m_end; slot++)
        if (slot->m_id != 0xa00)
            bag += (bag.empty() ? "" : ", ") + itemName(slot->m_id);
    return bag;
}

float s_faced;                                                  /* where she faced at the mark */

void mark()
{
    s_faced = her().m_actor != nullptr ? her().m_actor->m_rotate[1] : 0.0f;
    eyes::mark();
    edges::mark();
    limbs::mark();
    leans::mark();
    carry::mark(), clash::mark(), deep::mark();
    skirt::mark();
    acts::mark();
    doorway::mark();
    beyondMark();
    camera::mark();
    viewGone(true);
    float at[4] = {};
    if (her().m_actor != nullptr)
        std::copy(her().m_actor->m_trans, her().m_actor->m_trans + 3, at);
    s_turned = 0.0f;
    s_mark[0][0] = at[0];
    s_mark[0][1] = at[2];
    if (MagLifeBwn *dog = g_magSystem.m_scene.m_bwn_ctrl.m_bwn)
        dog->getPosition(at);
    s_mark[1][0] = at[0];
    s_mark[1][1] = at[2];
}

/* A text waits for Cross, a script's or "she found ...". */
bool textOpen()
{
    return g_gamMan.isMsgBusy() != 0 || g_magSystem.m_scene.m_sub_mode.m_mode == 5;
}

/* ---- facts ---- */

/* What he is doing, in words. */
std::string brownDoes(const MagLifeBwnCtrl &dog)
{
    static const char *const STATES[] = { "nothing", "waits", "follows her", "stays", "looks for something", "brings it", "goes somewhere", "is there",
                                          "turns", "has turned", "is hurt", "barks", "is held by her", "lies wounded" };
    if (dog.m_state == 4 && (dog.m_08 == 12 || dog.m_08 == 13))
        return "gives up";
    if (dog.m_state == 4 && dog.m_08 == 16)
        return "waits beside it";
    return dog.m_state >= 0 && dog.m_state < (int)std::size(STATES) ? STATES[dog.m_state] : text("state %d", dog.m_state);
}

std::string moveOf(DogActor &actor)
{
    const int no = actor.getMotionNo();
    return no >= 0 && actor.m_motion_data != nullptr && actor.m_motion_data[no].m_name != nullptr ? actor.m_motion_data[no].m_name : "none";
}

using Facts = std::map<std::string, std::string>;
Facts s_marked;                     /* as they were at "mark" */
double s_pace;                      /* how far she went in the last step, cm */
Facts s_traced;                     /* "trace on": the facts as they were a step ago */

/* Is this point, so far above the floor, in the picture and not behind a wall? */
bool inPicture(const float *p, float up)
{
    const float at[4] = { p[0], p[1] - up, p[2], 1.0f };
    float       c[4];
    toClip(at, c);
    const float eye[3] = { viewAt()[0], viewAt()[1] + 90.0f, viewAt()[2] }, to[3] = { at[0], at[1] + 90.0f, at[2] };    /* wallBetween takes feet */
    return c[3] > 1.0f && std::fabs(c[0]) < c[3] && std::fabs(c[1]) < c[3] && !wallBetween(eye, to);
}

Facts facts()
{
    Facts      f;
    const auto number = [&](const char *name, double v) { f[name] = text(std::fabs(v - std::round(v)) < 1e-6 ? "%.0f" : "%.2f", v); };
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    number("chapter", g_gamMan.m_chapter);
    number("room", g_gamMan.m_wrdNo);
    number("step", status.step);
    number("slow", debug::slowness());              /* 1: full speed */
    number("busy", status.busy);
    number("time", (double)(s_clock - s_roomBegan) / 30.0);
    number("scene", sceneRuns());
    notice::headFacts(&f);
    leans::facts(&f);
    number("turning", sceneHurries());
    number("pages", storybook::pages());
    number("waits", sceneStands());
    number("paused", (g_gamMan.m_flags & 0x10000) != 0 && g_gamMan.canOpenItemMenu() == 0);
    number("loads", loads() - s_loadsBefore);
    number("names.without", named::without());           /* weapons to try whose name is still Japanese */
    furnish::facts(&f);
    midway::facts(&f);
    yard::facts(&f);
    hide::facts(&f);
    keysigns::facts(&f);
    f["controls.list"] = controls::size() == 0 ? "hidden" : controls::size() == 1 ? "what works now" : "all";
    f["controls.lit"] = controls::lit();                        /* controls.def: pressed; done by the game; pressed for nothing */
    f["controls.done"] = controls::done();
    f["controls.nothing"] = controls::nothing();
    launcher::facts(&f);
    goodpicture::facts(&f);
    f["session"] = session::lately();                           /* what the session has written down lately */
    number("asks", sceneAsks());
    f["options"] = text("light %d noise %d of %d, music %d, sounds %d, sound %d, shakes %d, now light %d noise %s", g_gamMan.m_optBrightLevel, g_gamMan.m_optMasterLevel, g_gamMan.m_masterVolume,
                        g_gamMan.m_optStrLevel, g_gamMan.m_optSeLevel, g_gamMan.m_optOutput, g_gamMan.m_optVibration, g_bss_780d04, g_gamMan.chkNoise() ? "off" : "on");      /* as chosen; and what the picture has */
    const SprSprite &ornament = g_magSystem.m_scene.m_mes.m_spr.m_sprite[1];        /* the frame round a story text */
    number("frame", (ornament.m_state != 0 && ornament.m_disp != 0 && ornament.m_color[3] > 8 && (ornament.m_flags & 2) == 0) ? ornament.m_state : 0);
    number("reads", textOpen());
    f["view"] = feel().view == VIEW_BEHIND ? "behind" : feel().view == VIEW_EYES ? "eyes" : "original";
    f["menu"] = g_magSystem.m_scene.m_menu_id == -1 ? "none" : text("%x", (unsigned)g_magSystem.m_scene.m_menu_id);       /* 10000 the bag, 10003 saving */
    f["menu.seen"] = s_menuDark && g_magSystem.m_scene.getFadeState() == 5 ? "yes" : "no";           /* its page has come from the disc, however long that took, and the picture is light again */
    const auto &windows = g_magSystem.m_scene.m_window;
    number("windows", (double)std::count_if(std::begin(windows), std::end(windows), [](const MagLifeWindow *w) { return w != nullptr; }));  /* of text, open: four at most */
    number("ahead", (gameStep() - s_stepBegan) - (int)(s_clock - s_roomBegan));    /* what counts by the step of the game, against the steps a test has let pass */
    number("modes", g_magSystem.m_scene.m_sub_mode.m_depth);      /* kept while a system text or a film stands before the game: 0 when she can move */
    number("filmed", s_film.empty() ? -1.0 : (double)(s_clock - s_filmBegan));            /* steps since "film NAME" */
    number("film", g_taskMan.getTask(g_gamMan.m_movieTaskId) != 0);
    f["bag"] = bagWords();
    f["words"] = costWords() != nullptr ? costWords() : "";      /* what stands on the screen about her bag, her weapon, her food */
    number("moves", controlFrame() == gameStep() || controlFrame() + 2 >= gameStep());
    std::string said;
    const auto &all = debug::happened();
    for (std::size_t gone = debug::happenedEver() - all.size(), i = s_toldBefore > gone ? std::min(s_toldBefore - gone, all.size()) : 0; i < all.size(); i++)
        said += (said.empty() ? "" : "; ") + all[i].text;
    f["said"] = said;
    f["door.child"] = doorChild() < 0.0f ? "none" : text("%.2f", (double)doorChild());      /* a child looked out at her: seconds between its move and the leaf's */
    f["door.light"] = text("%.2f", (double)crosslight::share());        /* after a passage: so much of the new room's light is on her */
    number("door.loads", beyondLoads());            /* how often a room was put behind a door, or taken away */
    number("yards", outdoors::count());             /* how many of the other yards stand in the picture; how often one came or went; ms a picture */
    number("yards.loads", outdoors::loads());
    number("yards.ms", outdoors::cost());
    number("yards.kept", outdoors::kept());        /* so many in a hundred of their pieces were kept from the picture before, not lit and cut anew */
    if (her().m_actor != nullptr)
        number("yards.under", outdoors::under(her().m_actor->m_trans[0], her().m_actor->m_trans[2]));       /* whose ground is in the picture where she stands */
    number("door.things", nextroom::figures());     /* doors and loose things of the room behind the door; ours in it; furniture that is gone there */
    number("door.ours", furnish::beside());
    number("door.gone", furnish::besideGone());
    const doorway::Shown &way = doorway::shown();       /* what the picture showed on the last way through a door */
    number("door.body", way.body);                 /* cm she went between two pictures at most, both rooms counted as one */
    number("door.eye", way.eye);                   /* and the camera */
    number("door.off", way.off);                   /* cm the camera was away from her at most */
    number("door.stood", way.stood);               /* ms the longest picture stood; at the pace of play */
    number("door.melts", way.melts);               /* pictures with another one in them */
    number("door.in", way.in);                     /* cm that her body was in the leaf at most */
    f["door.part"] = way.part;
    number("door.swing", way.swing);               /* how far the leaf turned in one step, degrees */
    number("door.loud", doorLoudest());            /* the loudest sound of it, 100 at most in 2006 */
    number("body.off", limbs::off());               /* her bones beside their lengths at rest, percent */
    number("body.wrong", limbs::wrong());
    number("body.wrist", limbs::wrist());
    number("body.spread", limbs::spread());
    number("body.swing", limbs::swing());
    number("body.knee", limbs::knee());
    f["body.worst"] = limbs::worst();
    number("body.crosses", limbs::crosses());       /* her ankles on the wrong sides of each other, seen from above, cm */
    number("body.twists", limbs::twists());         /* a foot on the ground pointed so far away from her hips, degrees */
    number("body.whirls", limbs::whirls());         /* her hips turned so far in one step of the game, at most, degrees */
    number("body.turned", limbs::turned());         /* her hips have turned so far since "mark", degrees */
    number("body.headfirst", limbs::headFirst());   /* and her head was so far ahead of them on the way, at most */
    number("body.chestfirst", limbs::chestFirst());
    number("weapon.in", carry::in());               /* what she holds, in her body: how deep at most, in how many steps, and where. After "her measured on" */
    number("weapon.steps", carry::steps());
    number("weapon.arm", carry::arm());             /* in her own arms */
    number("weapon.armsteps", carry::armSteps());
    number("wall.blows", clash::walls());           /* blows of hers that a wall has stopped, since "mark" */
    number("wall.in", clash::in());                 /* how deep her weapon was in a wall in a blow, as it is drawn, cm */
    number("wall.steps", clash::lasted());          /* so many steps that has cost her */
    deep::facts(&f);                                /* the deep sounds under her hits since "mark": hits, owns, unders, and the last of each with loudness and pitch */
    f["wall.last"] = clash::last();                 /* "iron pipe on wood" */
    number("weapon.hand", carry::hand());           /* her left palm from a weapon for both hands */
    number("weapon.handsteps", carry::handSteps());
    number("weapon.seen", carry::seen());           /* steps measured */
    f["weapon.where"] = carry::where();
    number("hand.right", fingers::bent(0));         /* how far her fingers are bent, all three joints together, degrees: a fist is 208, round a handle 160, a hand that hangs 38. New hands only */
    number("hand.left", fingers::bent(1));
    number("hand.right.disc", fingers::disc(0));    /* how far the motion bends the one finger of 2006 */
    number("hand.left.disc", fingers::disc(1));
    f["weapon.lies"] = carry::lieWay();
    number("weapon.long", carry::longest());        /* from one end of it to the other, as it is drawn, cm; and of what she has left here, and what the nearest enemy holds */
    number("left.long", leftLong());
    number("weapon.strikes", carry::strikes());
    number("weapon.strikes.turn", carry::strikesTurn());
    number("arm.in", carry::limb());                /* the middle of one of her arms, in her body: how deep at most, in how many steps, and which one. With empty hands too */
    number("arm.steps", carry::limbSteps());
    f["arm.where"] = carry::limbWhere();
    number("skin.in", carry::skin());               /* the skin of her own hands (switch own_hands) in her body: how deep at most, and which finger */
    f["skin.where"] = carry::skinWhere();
    number("skirt.thighs", skirt::thighs());        /* and of that the thighs alone */
    number("skirt.through", skirt::through());      /* how far a leg came through the cloth, cm, and in how many steps. After "her measured on" too */
    number("skirt.steps", skirt::steps());
    number("skirt.seen", skirt::seen());
    number("skirt.goes", skirt::goes());            /* the cloth beside her hips: the most in one step, and the hardest jerk, cm */
    number("skirt.jerks", skirt::jerks());
    number("skirt.lift", skirt::lift());            /* now, degrees; 0: it hangs as the motion has it */
    f["skirt.where"] = skirt::where();
    number("watch.deep", witness::deepest());       /* what the watcher saw last: an arm of hers, or what she holds, in her body, cm */
    for (const char *part : { "sleeve_r", "sleeve_l", "leg", "wall" })
        number((std::string("watch.") + part).c_str(), witness::deep(part));
    if (!alive())                                   /* a door or a scene has her */
        return f;
    const float *at = her().m_actor->m_trans;
    const auto   away = [&](const float *to) { return std::hypot(to[0] - at[0], to[2] - at[2]); };
    const auto   place = [&](const std::string &who, const float *p) {
        number((who + ".x").c_str(), std::round(p[0]));
        number((who + ".y").c_str(), std::round(p[1]));
        number((who + ".z").c_str(), std::round(p[2]));
        f[who + ".seen"] = inPicture(p, who == "lost" ? 10.0f : who == "brown" ? 40.0f : 100.0f) ? "yes" : "no";
    };
    u_short v = 0;
    g_gamMan.getPcParam(0x1b, &v);
    number("her.life", v);
    g_gamMan.getPcParam(0x1c, &v);
    number("her.most", v);
    number("her.breath", breathLeft());
    number("her.light", std::round(lightOnHer() * 100.0f));
    for (const auto &[name, what] : { std::pair{ "snags.hangs", "hangs" }, { "snags.edge", "stands at an edge" }, { "snags.trembles", "trembles" }, { "snags.aside", "runs aside before a wall" },
                                      { "snags.through", "goes through a wall" }, { "snags.jumps", "jumps" }, { "snags.shut", "goes a way that is shut" } })
        number(name, edges::counted(what));     /* pushes that ended so, the last time "snags" was asked */
    number("her.pace", s_pace);                 /* centimetres in this step */
    number("her.lift", moves::lift());
    number("her.state", her().m_state);
    number("flag", flagSet());
    number("view.turned", std::round(s_turned));
    if (float yaw; viewNow(&yaw))
        number("view.way", std::round(std::remainder(yaw, 6.2831853f) * 57.2958f));      /* the two new views: which way they look, as her.turn has it */
    number("her.turn", std::round(her().m_actor->getRotY() * 57.2958f));
    f["her.move"] = moveOf(*her().m_actor);
    f["her.fallen"] = f["her.move"].find("dmgb_") != std::string::npos || f["her.move"].find("dmgf_") != std::string::npos ? "yes" : "no";    /* on her back or on her face */
    f["her.rolls"] = tumble::overs() ? "yes" : "no";            /* out of a sprint, over her shoulder */
    f["her.throws"] = sprawl::does();                           /* out of a sprint, to the ground: no, flies, slides, lies, up */
    f["throw.how"] = sprawl::how();                             /* how she came down in the last one: left or right */
    number("throw.lasted", sprawl::lasted());                   /* steps of the last one, until she stood */
    f["her.dodges"] = moves::safe() ? "yes" : "no";            /* in a roll or a dive: a blow or a grab goes past her now */
    f["her.tumbles"] = tumble::does();                          /* no, falls, rolls, rises */
    number("her.held", tumble::held());                         /* so many hold her */
    number("fall.held", tumble::falls());                       /* since the room began: so often she was knocked down in somebody's hands, */
    number("fall.acts", tumble::acts());                        /* steps from the last such blow until she was free and on her feet, */
    number("fall.next", tumble::next());                        /* steps from then until somebody held her again, */
    number("fall.again", tumble::again());                      /* and how often somebody held her again within five seconds of that */
    number("fall.rolled", tumble::far());                       /* cm of the last roll */
    number("her.safe", safeLeft());
    f["her.part"] = hits::partName(hits::touched(g_gamMan.m_pcPtr->m_oid).part);        /* where a blow touched her last */
    number("camera.cuts", camera::cuts());
    number("camera.hidden", camera::hidden());     /* steps in which one beside her was outside of the classic picture */
    number("seams", RosePan_RendererSeams() * 1000.0f);         /* since "seams on": the widest gap between two parts of a figure, thousandths of the picture's height */
    number("eyes.open", eyes::openEnds());
    number("eyes.wall", eyes::before(eyes::ARMS));              /* a wall so near that her arms are drawn before it, cm; 0: none */
    number("eyes.weapon", eyes::weaponSeen());                  /* of what she holds so much was in the picture in her blows, percent */
    number("eyes.left", eyes::leftOver());                      /* steps of a blow in which her left arm lay over the middle of the picture */
    number("eyes.handle", eyes::offHandle());                   /* and how far her left palm was from the handle, cm */
    number("eyes.cuff", eyes::cuff());                          /* her right hand over the edge of its sleeve, degrees: below 0 it is hidden */
    for (int side = 0; side < 2; side++)        /* where her hands are in the picture through her eyes: 0 its middle, 100 its edge */
    {
        float right, down;
        fists::picture(side, &right, &down);
        number(side == 0 ? "fist.right.x" : "fist.left.x", right);
        number(side == 0 ? "fist.right.y" : "fist.left.y", down);
    }
    f["her.pushes"] = fists::pushing() ? "yes" : "no";
    f["her.kicks"] = fists::kicks() ? "yes" : "no";                /* with a weapon in her hands */
    f["her.blow"] = brawl::look();
    number("blow.gap", panic::gap());                           /* steps from the blow before to this one */
    f["blow.missed"] = panic::missed() ? "yes" : "no";          /* it went into the air, and she stumbles after it */
    number("her.tired", panic::tired() * 100.0f);               /* percent: she has struck on and on without a pause */
    number("her.sways", panic::sways());                        /* degrees a blow has thrown her out of her stance */
    number("her.beat", brawl::step());
    number("her.same", brawl::same());
    number("her.fist", brawl::fist());       /* cm over the floor: the hand that strikes */
    {   /* cm that the camera is behind a wall, looked for at the height of her head */
        const float *at = her().m_actor != nullptr ? her().m_actor->m_trans : viewAt(), from[3] = { at[0], at[1] - 150.0f, at[2] }, to[3] = { viewAt()[0], from[1], viewAt()[2] };
        number("eye.behind", (1.0f - freeShare(from, to)) * std::hypot(to[0] - from[0], to[2] - from[2]));
    }
    number("eye.gone", viewGone());             /* from behind: steps since "mark" in which she wasn't in the picture */
    number("eye.lens", std::round(g_magSystem.m_scene.m_camera_entity.m_angle * 573.0f) / 10.0f);      /* the game's own camera: how wide it looks, degrees */
    number("eye.hides", viewHides());           /* from behind: of seven places on her, how many something painted hides */
    number("eye.her", viewShows());             /* in every view and close look: of nine places on her, how many are in the picture */
    number("door.over", beyondOver());             /* cm that the floor or a wall of one room was drawn into the other one, while the door stood open */
    f["sky"] = skyShows();                      /* own, behind the door, none */
    f["door.glass"] = glassShows();             /* the room behind the panes of a shut door */
    f["door.open"] = doorway::leafStands() ? "yes" : "no";      /* the one she came through, behind her */
    number("door.wide", std::round(doorway::leafOpen()));       /* how far it stands open, degrees; 0: there is none */
    f["door.behind"] = beyondShows();
    number("door.walks", std::round(walkedIn()));               /* how far somebody is on his way in through it, cm; -1: he waits behind it, -2: nobody */
    number("door.came", std::round(cameThrough()));             /* and the one an enemy came through, when he did; -1: none */
    number("door.leaf", std::round(comesLeaf()));               /* and that one now, 0: it is shut */
    number("door.steps", way.steps);               /* from the button until she can be moved */
    number("her.leaf", acts::leaf());              /* her hand or shoulder from the door she went through last, cm */
    number("her.slid", acts::slides());             /* a foot that stood on the ground, during a move of her own, cm */
    number("her.slips", acts::slips());            /* the most a foot on the ground went in one step, whatever she did, cm */
    f["her.slipped"] = acts::slipped();            /* which foot, how many steps after "mark", and what she did */
    number("her.lifts", acts::lifts());            /* weapon up, or coming to a stop: how often a foot that stood stepped somewhere else */
    int jerk = 0;
    number("her.jerk", acts::jerks(&jerk));  /* the greatest jerk of a knee or an ankle in one step, cm; her.jerked: the step after "mark" */
    number("her.jerked", jerk);
    number("her.wide", acts::wide());              /* the furthest her ankles were from each other, cm, seen from above */
    number("her.falls", acts::falls());
    number("her.sounds", acts::sounds());           /* steps of hers that were heard */
    number("her.rubs", edges::rubs());              /* steps in which she went along a wall and not where she was sent */
    number("her.skates", acts::skates());
    number("her.leans", acts::leans());
    number("her.foot", acts::foot());               /* the lower one of her feet over the ground, cm */
    f["her.crouches"] = crouch::on() ? "yes" : "no";
    number("her.deep", crouch::deep());             /* 0 she stands, 1 she is down */
    number("her.hips", acts::hips());               /* the lowest her hips were since "mark", cm over the ground */
    number("her.trembles", acts::trembles());
    number("her.looks", std::round(acts::looksBack()));
    number("her.chest", acts::chestWent());
    number("her.low", acts::low());                /* what she holds hangs down before her: 0 held up, 1 low */
    number("her.stood", acts::stood());            /* the longest she went less than 0.6 cm a step, in steps */
    f["her.blocks"] = block::blocks() ? "yes" : "no";
    f["her.lacks"] = std::to_string(lacks());
    f["her.act"] = about::on() ? "turn" : !acts::on() ? "no" : acts::kind() == acts::ASIDE ? "step" : acts::kind() == acts::LEAP ? "leap" : acts::kind() == acts::RUNS ? "jump" : "hop";
    number("eyes.jolt", eyes::jolt());
    number("camera.asked", camera::asked());       /* cuts the game wanted */
    f["camera.leans"] = camera::leans() ? "yes" : "no";
    if (float at[3]; lockon::at(at))            /* lock: whom; lock.off: how many degrees she looks beside him */
    {
        const float dx = at[0] - her().m_actor->m_trans[0], dz = at[2] - her().m_actor->m_trans[2];
        f["lock"] = text("%x", lockon::who());
        number("lock.away", std::round(std::hypot(dx, dz)));
        number("lock.off", std::round(std::fabs(std::remainder(std::atan2(dx, dz) - her().m_actor->m_rotate[1], 6.2831853f)) * 57.2958f));
    }
    else
        f["lock"] = "nobody";
    number("stops", impactStops());
    MagScene &scene = g_magSystem.m_scene;            /* who holds the camera: "2, held" is a scene's or a room's, moved by something else */
    f["camera"] = text("%d%s, %.0f %.0f %.0f", scene.m_camera_mode, scene.m_camera_entity.getParent() != nullptr ? ", held" : "",
                       scene.m_camera_entity.m_trans[0], scene.m_camera_entity.m_trans[1], scene.m_camera_entity.m_trans[2]);
    f["her.hidden"] = her().m_actor != nullptr && her().m_actor->isHide() ? "yes" : "no";      /* a scene shows a figure of its own instead of her */
    f["lens"] = text("%.3f, scale %.2f %.2f %.2f, turned %.2f %.2f %.2f", scene.m_camera_entity.m_angle, scene.m_camera_entity.m_scale[0], scene.m_camera_entity.m_scale[1],
                     scene.m_camera_entity.m_scale[2], scene.m_camera_entity.m_rotate[0], scene.m_camera_entity.m_rotate[1], scene.m_camera_entity.m_rotate[2]);
    const float *fog = reinterpret_cast<const float *>(&scene.m_fog[0]);
    f["fog"] = text("%d: %.3g %.3g %.3g %.3g", (int)scene.m_2aa84, fog[0], fog[1], fog[2], fog[3]);
    f["flags"] = text("%08x %08x, drawn %x", g_gamMan.m_flags, g_gamMan.m_flags2, g_magSystem.m_scene.getDrawFlags());
    f["dark"] = g_magSystem.m_scene.getFadeState() == 6 ? "yes" : "no";      /* gone to black, and nobody has brought the light back */
    f["her.ground"] = ways::GROUND[ways::ground(at)];
    f["her.floor"] = g_gamMan.pickSectaCell(at, 0) != nullptr ? "yes" : "no";
    notice::facts(&f);
    f["place"] = placeShown();
    f["her.holds"] = itemName((u_short)g_gamMan.m_equipItem);
    if (const DogActor *she = her().m_actor; she != nullptr)            /* the same body stands twice in the scene and shares one model; and the number of the move she is in is one she has */
    {
        const int no = she->m_motion.m_no;
        f["her.shared"] = she->m_original != nullptr ? "yes" : "no";
        f["her.move.known"] = no >= 0 && no < she->m_max_motion && she->m_motion_data != nullptr && she->m_motion_data[no].m_i3m_root != nullptr ? "yes" : "no";
    }
    place("her", at);
    if (her().m_actor != nullptr)
    {
        number("her.faces", std::round(her().m_actor->m_rotate[1] * 57.29578f));
        number("her.turned", std::round(std::fabs(std::remainder(her().m_actor->m_rotate[1] - s_faced, 6.2831853f)) * 57.29578f));
    }
    number("her.moved", std::round(std::hypot(at[0] - s_mark[0][0], at[2] - s_mark[0][1])));
    if (const marks::Again again = marks::again(); again.known)       /* a mark was played: cm beside the way of then */
    {
        number("again.most", std::round(again.most));
        number("again.last", std::round(again.last));
        number("again.parts", again.parts);
    }
    number("mark.seconds", marks::lasts());
    if (const truth::Told t = truth::told(); true)                    /* what was drawn is written down for a mark: steps and KB now, millionths of a second for each step; and the last film of one */
    {
        number("truth.steps", t.steps);
        number("truth.size", t.size);
        number("truth.cost", t.cost);
        number("truth.worst", t.worst);
        number("truth.rounds", t.rounds);
        number("truth.shown", t.shown);
        number("truth.lacks", t.lacks);
        number("truth.misses", t.misses);
        number("truth.beside", t.beside);
    }
    number("mark.count", markkey::count());         /* by F12 or by the two buttons of the controller */
    number("mark.stands", markkey::frozen());
    number("mark.same", markkey::same());           /* open ones of this room beside its kinds */
    f["mark.ring"] = markkey::ringed();
    number("mark.plays", moments::plays(markkey::last()));        /* seconds of buttons in the last one's file */
    f["mark.told"] = markkey::told();
    number("mark.save", std::round(moments::cost() * 1000.0f) / 1000.0f);       /* thousandths of a second for the save of every second */
    number("mark.size", marks::size());             /* KB */
    number("mark.cost", std::round(marks::cost() * 100.0f) / 100.0f);      /* millionths of a second a read */
    number("her.went", std::round(std::atan2(at[0] - s_mark[0][0], at[2] - s_mark[0][1]) * 57.2958f));      /* that way, as her.turn has it */
    const MagLifeBwnCtrl &dog = g_magSystem.m_scene.m_bwn_ctrl;
    number("brown.here", dog.m_bwn != nullptr && g_gamMan.m_inuMode != 0);
    if (dog.m_bwn != nullptr)
    {
        float p[4] = {};
        dog.m_bwn->getPosition(p);
        place("brown", p);
        number("brown.away", std::round(away(p)));
        number("brown.moved", std::round(std::hypot(p[0] - s_mark[1][0], p[2] - s_mark[1][1])));
        number("brown.state", dog.m_state);
        number("brown.phase", dog.m_08);
        f["brown.does"] = brownDoes(dog);
        static const char *const WHY[] = { "nothing to look for", "no route to that room", "no door on the way", "no path to it", "neither side of the door can be reached",
                                           "he stands on no floor", "he is stuck" };       /* ERR_... */
        if (brownDoes(dog) == "gives up")
        {
            f["brown.why"] = dog.m_0c >= 0 && dog.m_0c < (int)std::size(WHY) ? WHY[dog.m_0c] : text("%d", dog.m_0c);
        }
    }
    int   living = 0, count = 0;
    float nearest = 1e9f, furthest = 0.0f;
    for (EmyMain *emy : g_emyManager.m_emy)
    {
        if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr || g_gamMan.getActorNo(emy->GetOid()) < 0)
            continue;
        const unsigned oid = emy->GetOid();
        float          p[4] = {};
        u_short        life = 0;
        count++;
        g_gamMan.getObjParam(oid, 0x1b, &life);
        living += life > 0;
        emy->getBasePos(p);
        if (life > 0)
            furthest = std::max(furthest, away(p));
        if (life == 0 || away(p) >= nearest)
            continue;
        nearest = away(p);
        number("enemy.away", std::round(nearest));
        number("enemy.life", life);
        number("enemy.state", emy->GetState());
        place("enemy", p);
        number("enemy.balance", std::round(balance::now(oid) * 100.0f) / 100.0f);       /* 1: he is down */
        f["enemy.part"] = hits::partName(hits::touched(oid).part);       /* where her weapon touched it last */
        u_int its = 0;
        g_gamMan.getObjParam(oid, 0x67, &its);
        number("enemy.long", its != 0 ? carry::longest(g_gamMan.getActorNo(its)) : 0.0f);      /* what he holds, cm */
        f["enemy.holds"] = itemName(its != 0 ? g_gamMan.getObjKind(its) : 0);
        number("enemy.bends", reacts::bent(oid));                        /* degrees, from a blow that has just landed */
        number("enemy.turned", reacts::turned(oid));                     /* and so far that part of it has really gone, as it is drawn */
        f["enemy.move"] = moveOf(g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(oid)]);
        float alert = 0.0f;
        int   head = 0;
        f["enemy.mood"] = moodOf(oid, &alert, &head);                    /* calm, calm sits, curious, hunting, searching */
        number("enemy.alert", std::round(alert * 100.0f) / 100.0f);      /* 0 to 1: how sure he is */
        number("enemy.head", head);                                      /* degrees his head is turned to it */
    }
    if (const boss::Sign b = boss::sign(); b.part > 0)
    {
        number("boss.part", b.part);
        number("boss.balance", b.balance);
        number("boss.breath", b.breath);
        f["boss.does"] = b.does;
    }
    number("spots.came", s_spots[0]);
    number("spots.bad", s_spots[1]);
    number("twice.parts", s_twice.parts);                       /* the second time it went another way from this step on; -1: the same way */
    number("twice.most", std::round(s_twice.most * 100.0f) / 100.0f);
    number("twice.bones", s_twice.bonesPart);                   /* a bone of hers or of theirs was elsewhere from this step on, by however little */
    number("enemies", living);
    number("enemies.fallen", count - living);
    number("enemies.nowhere", nowhere());                       /* so many steps in a row somebody who lives has stood on no floor */
    number("floor.old", floorcut::oldSteps());                  /* so many steps since the game began the floor map was that of a room already gone: 0, or it can crash */
    number("enemies.stray", strays::most());                    /* the same off their own floor map: he finds no way to anybody */
    number("enemies.dying", dying());                           /* killed, and the story doesn't know it yet */
    number("enemies.late", deadLate());                         /* so many steps after the last blow it knew */
    number("enemies.far", std::round(furthest));                /* the furthest living one from her, whatever it does just now */
    const Ring ring = ringNow();                                /* those that fight her or wait for it (fair.cpp) */
    number("ring", ring.count);
    number("ring.strike", ring.strike);
    number("ring.far", std::round(ring.far));                   /* the furthest, cm */
    number("ring.gap", std::round(ring.gap));                   /* the widest gap between two of them, degrees */
    number("ring.past", std::round(ring.past));                 /* whoever stands and waits looks past her by so many degrees at most */
    float lies[4];
    if (costLies(lies))
    {
        place("lost", lies);
        number("lost.away", std::round(away(lies)));
    }
    number("lost", costLies(lies));
    return f;
}

/* ---- the orders ---- */

/* Each is asked once a frame until it says YES or NO; s_answer has the words. */
enum Done { NOT_YET, YES, NO };

Done no(const std::string &why)
{
    s_answer = why;
    return NO;
}

Done yes(const std::string &words = "")
{
    s_answer = words;
    return YES;
}

int         s_discLate;                     /* disc late STEPS */
std::string s_memoryFile;                   /* memory FILE STEPS */
int         s_memoryAt, s_memorySteps;

/* Everything a test before this one may have left. */
/* The same test, the same luck. */
void seed()
{
    sameLuck();
}

void clean()
{
    holdEnemies(false);
    standEnemies(false);
    stepRests();
    acts::rested();
    crouch::rested();
    boss::show(-1, -1);                     /* they fight on */
    s_leads.clear();
    s_litter = std::getenv("ROR15_LITTER") != nullptr;
    s_held = s_pressed = 0;
    s_push[0] = s_push[1] = s_hold[0] = s_hold[1] = s_wayPush = s_right[0] = s_right[1] = 0.0f;
    s_numbers.clear();
    endTestFeel();
    debug::unhurt = false;
    loseSounds(0);
    s_discLate = 0;
    panic::even(false);
    brawl::only("");                        /* any blow again, and none has come twice */
    debug::pause(false);
    debug::slow(1);
    costForget();                           /* what lay where, who was dead */
    doorsForget();                          /* a door she knows opens when she only walks at it */
    meltForget();
    g_bss_7a3d48 = 1;                       /* the bag opens at its first place: it keeps the one where it was shut */
}

/* She stands there as if she had done so all the time, with what she holds in her hands. A room, a weapon and enemies come from the disc in more or fewer steps, and
 * meanwhile she breathed, her hand closed round it and the view came to rest: a fight began with her hands 2 mm elsewhere, and half a minute later it was another one (696). */
void sheBegins(bool room = false)
{
    if (!alive() || (!room && g_magSystem.m_scene.m_pc.m_state != 1))
        return;                             /* on her way, or her weapon is up: a test wants that */
    acts::rested();
    her().m_actor->setMotionTime(0.0f);
    viewRests();
}

/* Loading takes longer or shorter, and everybody blinks by a count since then. When the next time comes is drawn with the same dice as a blow. */
void eyesBegin()
{
    for (DogActor &someone : g_magSystem.m_scene.m_actors)
    {
        someone.m_eye_count = 0;
        someone.m_eye_period = 60;
    }
}

/* All of them begin at the same place of the move they stand in, and with the same luck. */
void enemiesBegin()
{
    standEnemies(false);
    eyesBegin();
    for (EmyMain *emy : g_emyManager.m_emy)
        if (const int no = emy != nullptr && g_gamMan.getAchr(emy->GetOid()) != nullptr ? g_gamMan.getActorNo(emy->GetOid()) : -1; no >= 0)
            g_magSystem.m_scene.m_actors[no].setMotionTime(0.0f);
    seed();
}

/* Their models come from the disc, in more or fewer steps. */
bool enemiesHere()
{
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && g_gamMan.getAchr(emy->GetOid()) != nullptr)
            if (const int no = g_gamMan.getActorNo(emy->GetOid()); no < 0 || !g_magSystem.m_scene.m_actors[no].isAlive())
                return false;
    return true;
}

bool s_now = false;                         /* room ... now */

Done room(std::istringstream &in)
{
    constexpr int CALM = 15, LIMIT = 30 * 240;
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    if (s_phase == 0)
    {
        s_now = false;
        RosePanEventJump jump;
        if (!(in >> jump.stage >> jump.room))
            return no("room CHAPTER ROOM [step NUMBER]");
        for (std::string word; in >> word;)
        {
            if (word == "step" && in >> jump.step)
                continue;
            if (word == "now")              /* doesn't wait until she can move: for looking at a film or a scene */
            {
                s_now = true;
                continue;
            }
            if (word != "run" || !(in >> std::hex >> jump.entry >> std::dec))
                return no("room CHAPTER ROOM [step NUMBER] [run ADDRESS]");
            jump.image = 2;             /* the room's own script */
        }
        clean();
        standEnemies(true);             /* those who live there wait until she can move: they had walked for more or fewer steps by then */
        sceneCutOff();                  /* the jump itself closes texts and menus */
        jump.restart = true;
        jump.label = "a test";
        RosePanEventTest_Request(jump);
        s_phase = 1;
        s_calm = s_waited = 0;
        return NOT_YET;
    }
    if (s_waited % 30 == 29)                /* the new room may begin with a text */
        closeTexts();
    if (s_phase == 1)                       /* the jump begins in this step or the next */
    {
        if (status.busy || ++s_waited > 30)
            s_phase = 2;
        return NOT_YET;
    }
    if (s_now && !status.busy)
    {
        standEnemies(false);
        return yes();
    }
    s_calm = controlFrame() != s_seen && !status.busy && alive() ? s_calm + 1 : 0;
    s_seen = controlFrame();
    if (s_calm == 0)
    {
        seed();                             /* those who live there get their life and their place by lot, and loading takes more or fewer steps */
        stepsBegin();                       /* and nothing goes on from the room before: pushed back by a blow there, she slid on here */
        standEnemies(true);
    }
    else if (s_calm == 1)
    {
        enemiesBegin();                     /* from here on it is the same number of steps every time */
        viewBegins(2);                      /* put down where she had just stood, the view stayed as the fight before had left it */
    }
    if (s_calm >= CALM)
    {
        int stage = 0, number = 0;
        in >> stage >> number;
        if (g_gamMan.m_chapter != stage || g_gamMan.m_wrdNo != number)
            return no(text("she is in %d:%d instead", (int)g_gamMan.m_chapter, (int)g_gamMan.m_wrdNo));
        seed();
        look::walks(false);
        for (const auto &[button, was] : s_keys)
            RosePan_InputSetButtonBinding(button, &was);
        s_keys.clear();
        stepsRound();                       /* each room begins with the same count, whatever was played before it */
        stepsBegin();
        eyesBegin();
        her().m_mode_frame = 0;
        freshBreath();
        sheBegins(true);
        u_short most = 0;
        g_gamMan.getPcParam(0x1c, &most);
        g_gamMan.setPcParam(0x1b, &most);
        s_roomBegan = s_clock;
        s_stepBegan = gameStep();
        s_roomStep = debug::frame();
        s_loadsBefore = loads();
        mark();
        s_toldBefore = debug::happenedEver();
        return yes();
    }
    if (++s_waited <= LIMIT)
        return NOT_YET;
    standEnemies(false);
    return no(text("she can't move there: %s", status.text));
}

/* Two numbers, or somebody: brown, enemy, lost, her. */
bool target(std::istringstream &in, float *x, float *z, std::string *rest)
{
    std::string first;
    in >> first;
    const Facts f = facts();
    if (const auto at = f.find(first + ".x"); at != f.end())
    {
        *x = std::stof(at->second);
        *z = std::stof(f.at(first + ".z"));
    }
    else if (std::size_t n = 0; first == "place")
    {
        if (!(in >> n) || n < 1 || n > places().size())
            return false;
        *x = places()[n - 1].at[0];
        *z = places()[n - 1].at[2];
    }
    else
    {
        char *end = nullptr;
        *x = std::strtof(first.c_str(), &end);
        if (first.empty() || *end != '\0' || !(in >> *z))
            return false;
    }
    if (rest != nullptr)
        in >> *rest;
    return true;
}

float howFar(const std::string &how)
{
    return how == "sneak" ? 0.35f : how == "run" || how == "sprint" ? 1.0f : 0.7f;
}

/* The stick for a way in the room, as the camera stands now.
 * The game of 2006 doesn't hear the first quarter of either axis (bedPadStick), which bends every way that isn't straight up, down or aside, by 13 degrees and more. In the view of 2006 she ran past
 * the door she was sent to, and stopped beside what she was sent to look at. So there what the game hears is worked out first, and then where the stick has to stand for it. */
void steer(float way, float push, float *stick)
{
    float heading = her().m_scene->m_camera_entity.getRotY();
    viewRotY(&heading);
    const float x = std::sin(way - heading), y = -std::cos(way - heading);
    if (moves::viewTurns() || feel().stick_round != 0.0f)      /* the camera comes round behind her, or the whole push is heard (stickRound): the way is straight by itself */
    {
        stick[0] = x * push;
        stick[1] = y * push;
        return;
    }
    const float heard = std::max((push * 127.5f - 32.5f) / 95.0f, 0.0f);
    const auto  stands = [](float v) { return v > 0.0f ? (32.6f + 95.0f * v) / 127.5f : v < 0.0f ? (-31.5f + 96.0f * v) / 127.5f : 0.0f; };
    stick[0] = stands(x * heard);
    stick[1] = stands(y * heard);
}

Done walk(std::istringstream &in)
{
    std::string to, how;
    float       x, z;
    in >> to;
    if (to != "to" || !target(in, &x, &z, &how))
        return no("walk to X Z, or to brown, enemy or lost, when there is one");
    static int s_from;
    if (s_clock - s_began < 2)
        s_from = g_gamMan.m_wrdNo;
    if (g_gamMan.m_wrdNo != s_from && alive())
        return yes(text("she came to room %d on the way", (int)g_gamMan.m_wrdNo));
    if (!alive() && s_clock - s_began > 1 && s_clock - s_began < 30 * 15)      /* on the way out of the room */
    {
        s_push[0] = s_push[1] = 0.0f;
        return NOT_YET;
    }
    if (!alive())
        return no("she isn't there");
    const float *at = her().m_actor->m_trans;
    const float  dx = x - at[0], dz = z - at[2], far = std::hypot(dx, dz);
    s_push[0] = s_push[1] = 0.0f;
    s_pressed = 0;
    if (far < (how == "sprint" || how == "run" ? 60.0f : 40.0f))
        return yes(text("%.1f s", (double)(s_clock - s_began) / 30.0));
    if (s_clock - s_began > 30 * 20)
        return no(text("she only gets as far as %.0f %.0f, %.0f cm away", at[0], at[2], far));
    steer(std::atan2(dx, dz), howFar(how), s_push);
    s_pressed = how == "sprint" ? 1u << 14 : 0u;
    return NOT_YET;
}

/* "R1+CIRCLE", and the stick as LSUP LSDOWN LSLEFT LSRIGHT, the right one as RSUP and so on. */
unsigned buttons(const std::string &words, bool *known, float *push)
{
    static const struct { const char *name; float x, y; } STICK[] = { { "LSUP", 0, -1 }, { "LSDOWN", 0, 1 }, { "LSLEFT", -1, 0 }, { "LSRIGHT", 1, 0 },
                                                                      { "RSUP", 0, -1 }, { "RSDOWN", 0, 1 }, { "RSLEFT", -1, 0 }, { "RSRIGHT", 1, 0 } };
    unsigned           all = 0;
    push[0] = push[1] = s_right[0] = s_right[1] = 0.0f;
    std::istringstream in(words);
    *known = true;
    for (std::string one; std::getline(in, one, '+');)
    {
        float      much = 1.0f;                                 /* "LSUP*0.5": only so far */
        if (const std::size_t star = one.find('*'); star != std::string::npos)
            much = std::strtof(one.c_str() + star + 1, nullptr), one.resize(star);
        const auto at = std::find(std::begin(BUTTONS), std::end(BUTTONS), one);
        const auto stick = std::find_if(std::begin(STICK), std::end(STICK), [&](const auto &s) { return s.name == one; });
        if (stick != std::end(STICK))
        {
            (stick->name[0] == 'R' ? s_right : push)[0] += stick->x * much;
            (stick->name[0] == 'R' ? s_right : push)[1] += stick->y * much;
        }
        else if (at == std::end(BUTTONS))
            *known = false;
        else
            all |= 1u << (at - std::begin(BUTTONS));
    }
    return all;
}

/* "her.life < 50", "brown.does is waits beside it". */
bool holds(const std::string &what, std::string *now, std::string *wrong)
{
    std::istringstream in(what);
    std::string        name, how, want;
    in >> name >> how;
    std::getline(in, want);
    want = lower(trimmed(want));
    if (const auto old = s_marked.find(name); want == "marked" && old != s_marked.end())
        want = lower(old->second);
    const Facts f = facts();
    const auto  at = f.find(name);
    if (at == f.end())
    {
        *now = "there is no " + name + " now";
        return false;
    }
    const std::string have = lower(at->second);
    *now = name + " is " + (at->second.empty() ? "empty" : at->second);
    if (how == "is" || how == "isn't")
    {
        char        *a = nullptr, *b = nullptr;
        const double x = std::strtod(have.c_str(), &a), y = std::strtod(want.c_str(), &b);
        const bool   same = !have.empty() && !want.empty() && *a == '\0' && *b == '\0' ? x == y : have == want;
        return same == (how == "is");
    }
    if (how == "has" || how == "hasn't")
        return (have.find(want) != have.npos) == (how == "has");
    char        *a = nullptr, *b = nullptr;
    const double x = std::strtod(have.c_str(), &a), y = std::strtod(want.c_str(), &b);
    if (have.empty() || want.empty() || *a != '\0' || *b != '\0')
        *wrong = "a number is needed on both sides, or: is, isn't, has";
    else if (how == "<")
        return x < y;
    else if (how == ">")
        return x > y;
    else if (how == "<=")
        return x <= y;
    else if (how == ">=")
        return x >= y;
    else
        *wrong = "I know < > <= >= is isn't has hasn't";
    return false;
}

Done until(const std::string &rest)
{
    std::string       what = rest, now, wrong;
    double            within = 20.0;
    const std::size_t cut = rest.rfind(" within ");
    if (cut != rest.npos)
    {
        what = rest.substr(0, cut);
        within = std::atof(rest.c_str() + cut + 8);
    }
    const double since = (double)(s_clock - s_began) / 30.0;
    if (holds(what, &now, &wrong))
        return yes(text("after %.1f s", since));
    if (!wrong.empty())
        return no(wrong);
    return since >= within ? no(text("not in %.0f s: ", within) + now) : NOT_YET;
}

Done brown(std::istringstream &in)
{
    MagLifeBwnCtrl &dog = g_magSystem.m_scene.m_bwn_ctrl;
    std::string     what;
    in >> what;
    if (!alive())
        return no("she isn't there");
    const float *at = her().m_actor->m_trans;
    float        to[4] = { at[0] + 40.0f, at[1], at[2] + 40.0f, 1.0f };
    if (what == "at" && !target(in, &to[0], &to[2], nullptr))
        return no("brown at X Z");
    if (what == "here" || what == "at")
    {
        if (s_phase++ == 0)
        {
            g_gamMan.setInuMode(1);         /* with her, shown and on his own; the story does that */
            return NOT_YET;
        }
        if (dog.m_bwn == nullptr)
            return s_phase > 60 ? no("he doesn't come") : NOT_YET;
        if (s_phase < 12)
            return NOT_YET;
        to[1] = g_gamMan.getFloorY(to);
        dog.setPos(to);
        return yes();
    }
    if (dog.m_bwn == nullptr)
        return no("he isn't here: \"brown here\" first");
    if (what == "go")
        return dog.orderGo(0) != 0 ? yes() : yes("he has nothing to look for");
    if (what == "stay" || what == "come")
    {
        dog.requestState(what == "stay" ? 3 : 2, 0, 1);
        return yes();
    }
    if (what == "find")                     /* the scent of a thing, as from her bag, and off he goes */
    {
        int item = 0;
        in >> item;
        dog.setFindItem(item, 0, 0);
        return dog.orderGo(0) != 0 ? yes() : no("nothing smells of it");
    }
    return no("brown here, at X Z, go, stay, come, find ITEM");
}

Done she(std::istringstream &in)
{
    std::string what, rest;
    in >> what;
    if (!alive())
        return no("she isn't there");
    if (what == "at")
    {
        float x, z;
        std::string facing;
        if (!target(in, &x, &z, &facing))
            return no("her at X Z [facing X Z]");
        if (s_phase++ == 0)
            return debug::putHer(x, z) ? NOT_YET : no(text("there is no floor at %.0f %.0f", x, z));
        float toX, toZ;
        if (s_phase == 3 && facing == "facing")
        {
            if (!target(in, &toX, &toZ, nullptr))
                return no("her at X Z [facing X Z]");
            const float rot[4] = { 0.0f, std::atan2(toX - x, toZ - z), 0.0f, 0.0f };
            g_gamMan.setPcRot(rot);
            moves::lookAsShe();
        }
        return s_phase < 4 ? NOT_YET : yes();
    }
    std::getline(in, rest);
    rest = trimmed(rest);
    if (what == "unseen")                   /* her unseen: as a scene leaves her that has set her down elsewhere */
    {
        acts::unseen();
        return yes();
    }
    if (what == "life")
    {
        const u_short life = (u_short)std::max(0, std::atoi(rest.c_str()));
        g_gamMan.setPcParam(0x1b, &life);
        return yes();
    }
    if (what == "even")                     /* her even on: all pauses between her blows are alike */
    {
        panic::even(rest == "on");
        return yes();
    }
    if (what == "strikes")                  /* her strikes SLAP [right|left]: only this look, wherever it fits. her strikes anything: all of them again */
    {
        const std::size_t gap = rest.find(' ');
        brawl::only(rest == "anything" ? "" : rest.substr(0, gap).c_str(), gap == std::string::npos ? -1 : rest.substr(gap + 1) == "left");
        return yes();
    }
    if (what == "slow")
    {
        debug::slow(std::atoi(rest.c_str()));
        return yes();
    }
    if (what == "down")                         /* as after a heavy blow, without one */
    {
        tumble::knocked(0, rest != "face");
        g_magSystem.m_scene.setPCState14(rest != "face" ? 5 : 4, 1);
        return yes();
    }
    if (what == "lit")                      /* 0.6 is dark, 1 light; until the next room */
    {
        lightHer(std::strtof(rest.c_str(), nullptr));
        return yes();
    }
    if (what == "unhurt")
    {
        debug::unhurt = rest != "off";
        return yes();
    }
    if (what == "measured")                                    /* what she holds, beside her body (carry.h), and her legs under her skirt (skirt.h) */
    {
        carry::measure(rest != "off");
        skirt::measure(rest != "off");
        return yes();
    }
    if (what == "recorded")                                    /* her bones as they are drawn, into a file (skirt.h) */
    {
        skirt::records(rest != "off" ? rest : "");
        return yes();
    }
    if (what == "holds" || what == "has")
    {
        int takes = 0;                      /* "her holds iron pipe for 20": twenty steps, so that it is in her hand for longer or shorter with "disc late" */
        if (const std::size_t at = rest.rfind(" for "); at != rest.npos)
            takes = std::atoi(rest.c_str() + at + 5), rest = trimmed(rest.substr(0, at));
        const int id = itemCalled(rest);
        if (id < 0)
            return no("nothing is called " + rest);
        if (id != 0xa00 && g_gamMan.hasItem((short)id, 0) == 0 && g_gamMan.addItem((short)id, 0) != 0)
            return no("her bag is full");
        if (what == "holds" && alive())     /* its figure comes from the disc, in three steps or in six: always as long, and then it is in her hand */
        {
            constexpr int COMES = 15, LIMIT = 90;
            if (s_phase++ == s_discLate)
                g_gamMan.equipItem((short)id);
            if (s_phase <= std::max(COMES, takes) || (s_phase <= LIMIT && carry::comes(her().m_actor)))
                return NOT_YET;
            sheBegins();
        }
        else if (what == "holds")
            g_gamMan.equipItem((short)id);
        return yes();
    }
    if (what == "lacks")                                       /* all of it is out of her bag */
    {
        const int id = itemCalled(rest);
        if (id < 0)
            return no("nothing is called " + rest);
        g_gamMan.delItemAll((short)id);
        return yes();
    }
    return no("her at X Z, life N, holds THING, has THING, lacks THING, unhurt on|off");
}

Done enemy(std::istringstream &in)
{
    std::string first, who = "imp", how;
    in >> first;
    if (first == "life")
    {
        u_short life = 0;
        in >> life;
        for (EmyMain *emy : g_emyManager.m_emy)
            if (emy != nullptr)
                g_gamMan.setObjParam(emy->GetOid(), 0x1b, &life);
        return yes();
    }
    if (first == "dies")
    {
        std::vector<std::pair<float, unsigned>> all;
        int                                     but = 0;
        if (!alive())
            return no("nobody is here yet");
        if (std::string word; in >> word)
            in >> but;
        for (EmyMain *emy : g_emyManager.m_emy)
        {
            u_short life = 0;
            float   p[4] = {};
            if (emy == nullptr || g_gamMan.getAchr(emy->GetOid()) == nullptr)
                continue;
            g_gamMan.getObjParam(emy->GetOid(), 0x1b, &life);
            emy->getBasePos(p);
            if (life > 0)
                all.emplace_back(std::hypot(p[0] - her().m_actor->m_trans[0], p[2] - her().m_actor->m_trans[2]), emy->GetOid());
        }
        std::sort(all.rbegin(), all.rend());
        for (std::size_t i = 0; i + (std::size_t)but < all.size(); i++)
            scnChrRequest(0xb, g_gamMan.m_pcPtr->m_oid, 9999, 0, 2, all[i].second, 0);
        return yes();
    }
    if (first == "off")
    {
        for (EmyMain *emy : g_emyManager.m_emy)
            if (emy != nullptr)
                balance::thrown(emy->GetOid(), 100.0f);
        return yes();
    }
    if (first == "part")
    {
        int part = 0;
        in >> part;
        return boss::from(part) ? yes() : no("enemy part 1 to 4, and a boss has to be here");
    }
    if (first == "roams")                   /* one from next door comes in now */
    {
        const std::string why = roams::soon();
        return why.empty() ? yes() : no(why);
    }
    if (first == "holds")                   /* the first of them gets this into his hand */
    {
        std::string thing;
        std::getline(in >> std::ws, thing);
        const int id = itemCalled(thing);
        for (EmyMain *emy : g_emyManager.m_emy)
            if (id > 0 && emy != nullptr && g_gamMan.getAchr(emy->GetOid()) != nullptr && g_gamMan.getActorNo(emy->GetOid()) >= 0)
            {
                const float at[4] = {};
                u_int       its = chrCreateItemObj((short)id, at, at);
                u_short     kind = (u_short)id;
                if (emyAttachItem(emy->GetOid(), its) == 0)
                    return no("it can't be hung into his hand");
                g_gamMan.getAchr(emy->GetOid())->setParam(0x66, &kind);
                g_gamMan.getAchr(emy->GetOid())->setParam(0x67, &its);
                return yes();
            }
        return no("enemy holds THING, and an enemy has to be here");
    }
    if (first == "plays")
    {
        int which = -1, type = -1;
        if (std::string of; !(in >> which))
            which = -1;                     /* "on": what can't be read as a number becomes 0, and that is a move too */
        else if (in >> of)
            in >> type;
        return boss::show(which, type) ? yes() : no("no enemy is here");
    }
    float at[2] = {};
    in >> who >> how;
    if (how == "at" && !target(in, &at[0], &at[1], nullptr))
        return no("enemy COUNT KIND at X Z");
    bool  calm = how == "guard";
    float face[2] = {}, facing = 0.0f;
    if (std::string word; how == "at" && in >> word)
    {
        calm = word == "calm";
        if (in >> word && (word != "facing" || !target(in, &face[0], &face[1], nullptr)))
            return no("enemy COUNT KIND at X Z calm [facing X Z]");
        facing = std::atan2(face[0] - at[0], face[1] - at[1]);
    }
    const int want = std::clamp(std::atoi(first.c_str()), 0, 8);
    if (want == 0 || !alive())
        return no("enemy COUNT imp|pig|goat|any [guard | at X Z], or enemy life N");
    static int                                     s_ready, s_at;
    static std::map<unsigned, std::array<float, 4>> s_spots;
    constexpr int                                  LASTS = 260;         /* steps: longer than they can take */
    if (s_phase++ == 0)
    {
        holdEnemies(true);                  /* they all begin at the same step */
        standEnemies(true);
        s_at = gameStep();
        seed();                             /* who comes and where he looks is drawn by lot: two who looked away never noticed her */
        s_waited = bringEnemies(want, who, calm, how == "at" ? at : nullptr, face[0] != 0.0f || face[1] != 0.0f ? &facing : nullptr);
        s_ready = 0;
        s_spots.clear();
        for (EmyMain *emy : g_emyManager.m_emy)
            if (const ACHRstat *chr = emy != nullptr ? g_gamMan.getAchr(emy->GetOid()) : nullptr; chr != nullptr)
                s_spots[emy->GetOid()] = { chr->m_pos[0], chr->m_pos[1], chr->m_pos[2], 1.0f };
        return NOT_YET;
    }
    for (const auto &[oid, spot] : s_spots)     /* the first of them in a game drifts 2 cm aside, and what looks where he was a step ago sees it: his moves come from the disc after him */
        if (g_emyManager.findEmy(oid) != nullptr && g_gamMan.getAchr(oid) != nullptr)
            g_gamMan.setObjPos(oid, spot.data());
    if (s_ready == 0 && s_phase < 200 && (s_phase < 40 + s_discLate || !enemiesHere()))      /* they come one step before they are in their places; those that were here before are there sooner than others */
        return NOT_YET;
    if (s_ready++ == 0)
    {
        enemiesBegin();
        sheBegins();
    }
    if (s_ready < 20)
        return NOT_YET;
    holdEnemies(false);
    seed();
    const int rest = std::max(LASTS - (gameStep() - s_at), 0);  /* whatever looks at every fourth step, or trembles: the count goes on as if it had always taken the same time */
    g_magSystem.m_frame += rest;
    g_gamMan.m_vcount += rest;
    stepsBegin();
    if (breathLeft() >= 1.0f)
        freshBreath();
    const int apart = apartNow();
    const std::string words = apart > 0 ? text("%d of them she can't walk to", apart) : "";
    return s_waited == want ? yes(words) : no(text("only %d came", s_waited));
}

Done moves(std::istringstream &in)
{
    std::string who, all;
    in >> who;
    DogActor *actor = alive() && (who == "her" || who.empty()) ? her().m_actor : nullptr;
    if (who == "brown" && g_gamMan.m_dogPtr != nullptr)
        actor = &g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(g_gamMan.m_dogPtr->m_oid)];
    for (EmyMain *emy : g_emyManager.m_emy)
        if (who == "enemy" && emy != nullptr && actor == nullptr && g_gamMan.getActorNo(emy->GetOid()) >= 0)
            actor = &g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(emy->GetOid())];
    if (actor == nullptr)
        return no("moves her|enemy|brown, and they have to be here");
    for (int i = 0; i < 400; i++)
        if (const char *name = actor->getMotionName(i); name != nullptr)
            all += text("%d %s %.0f; ", i, name, (double)actor->getMotionLength(i) * 60.0);
    return yes(all);
}

Done lay(std::istringstream &in)
{
    std::string thing, where, more;
    in >> thing >> where;
    const int id = itemCalled(thing);
    float     at[3] = {};
    int       room = g_gamMan.m_wrdNo;
    if (id < 0 || !alive())
        return no("nothing is called " + thing);
    const float *hers = her().m_actor->m_trans;
    std::copy(hers, hers + 3, at);
    if (where == "beside")
        at[0] += 50.0f;
    else if (where != "at" || !target(in, &at[0], &at[2], &more))
        return no("lay THING at X Z [in ROOM], or beside her");
    if (more == "in")
        in >> room;
    costLay(id, room, at);
    return yes();
}

/* Every variable that has a fixed place, as it is now, the enemies, and how she and they stand: each bone's place, turn and size, and where that puts it. What differs between two fights that should be the same has a name in the program: tools/memory.py. */
bool keepMemory(const std::string &file)
{
#if defined(__linux__)
    std::unique_ptr<std::FILE, int (*)(std::FILE *)> f(std::fopen(file.c_str(), "wb"), std::fclose);
    if (f == nullptr)
        return false;
    const char *const begin = &__data_start, *const end = &_end;
    const auto keeps = [&](const char *name, const void *what, std::size_t size) {
        std::fprintf(f.get(), "%s %zu\n", name, size);
        return std::fwrite(what, 1, size, f.get()) == size;
    };
    bool good = keeps("variables", begin, (std::size_t)(end - begin));
    int  n = 0;
    for (const EmyMain *emy : g_emyManager.m_emy)
        if (++n; emy != nullptr)
        {
            good &= keeps(("EmyMain_" + std::to_string(n)).c_str(), emy, sizeof(*emy));
            good &= emy->m_emy_out == nullptr || keeps(("EmyOut_" + std::to_string(n)).c_str(), emy->m_emy_out, sizeof(*emy->m_emy_out));
        }
    n = 0;
    for (const DogActor &someone : g_magSystem.m_scene.m_actors)
        if (++n; someone.m_posture != nullptr && someone.m_mat_model != nullptr && someone.isAlive())
        {
            const std::string whose = &someone == her().m_actor ? "Her" : "Actor_" + std::to_string(n);
            good &= keeps((whose + "_pose").c_str(), someone.m_posture, (std::size_t)someone.m_num_posture_node * 0x30);
            good &= someone.m_posture_prev == nullptr || keeps((whose + "_pose_before").c_str(), someone.m_posture_prev, (std::size_t)someone.m_num_posture_node * 0x30);
            good &= keeps((whose + "_bones").c_str(), someone.m_mat_model, (std::size_t)((const char *)someone.m_mat_flag - (const char *)someone.m_mat_model));
        }
    return good;
#else
    return false;
#endif
}

std::vector<DogActor *> twiceWho()
{
    std::vector<DogActor *> all{ her().m_actor };
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && g_gamMan.getAchr(emy->GetOid()) != nullptr && g_gamMan.getActorNo(emy->GetOid()) >= 0)
            all.push_back(&g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(emy->GetOid())]);
    return all;
}

int bonesOf(const DogActor &one) { return one.m_mat_model == nullptr ? 0 : (int)(((const char *)one.m_mat_flag - (const char *)one.m_mat_model) / (std::ptrdiff_t)sizeof(sceVu0FMATRIX)); }

/* Every bone in the room: which one parts first, and by how much. */
void twiceBones()
{
    std::vector<float> now;
    for (DogActor *one : twiceWho())
        for (int i = 0; i < bonesOf(*one); i++)
        {
            sceVu0FMATRIX m;
            one->getNodeWorldMatrix(m, i);
            for (const auto &row : m)
                now.insert(now.end(), row, row + 3);
        }
    if (!s_twice.second)
        return s_twice.bones.push_back(now);
    if (s_twice.bonesPart >= 0 || s_twice.at >= s_twice.bones.size() || s_twice.bones[s_twice.at] == now)
        return;
    const std::vector<float> &was = s_twice.bones[s_twice.at];
    s_twice.bonesPart = (int)s_twice.at;
    s_twice.bonesWhat = was.size() == now.size() ? "" : "how many there are";
    if (was.size() != now.size())
        return;
    std::size_t i = 0;
    int         many = 0, who = 0;
    float       most = 0.0f;
    for (const DogActor *one : twiceWho())
    {
        for (int bone = 0; bone < bonesOf(*one); bone++, i += 12)
        {
            const float gap = std::hypot(was[i + 9] - now[i + 9], was[i + 10] - now[i + 10], was[i + 11] - now[i + 11]);
            const bool  other = !std::equal(now.begin() + (std::ptrdiff_t)i, now.begin() + (std::ptrdiff_t)i + 12, was.begin() + (std::ptrdiff_t)i);
            many += other;
            if (other && (s_twice.bonesWhat.empty() || gap > most))
                most = gap, s_twice.bonesWhat = (who == 0 ? "her " : "number " + std::to_string(who) + ", ") + std::string(one->DogModel::getNodeName(bone)) + text(" by %g cm", (double)gap);
        }
        who++;
    }
    s_twice.bonesWhat += text(", %d bones in all", many);
}

void twiceStep()
{
    twiceBones();
    std::vector<float> now(her().m_actor->m_trans, her().m_actor->m_trans + 3);
    const auto         more = [&](const float *at) { now.insert(now.end(), at, at + 3); };
    float              at[4] = {};
    for (const char *hand : { "Bip01 R Hand", "Bip01 L Hand" })
    {
        emyGetNodePos(g_magSystem.m_scene.m_pc_no, hand, at);
        more(at);
    }
    u_short life = 0;
    g_gamMan.getPcParam(0x1b, &life);
    now.push_back((float)life);
    for (EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && g_gamMan.getAchr(emy->GetOid()) != nullptr)
        {
            emy->getBasePos(at);
            more(at);
            g_gamMan.getObjParam(emy->GetOid(), 0x1b, &life);
            now.push_back((float)life);
            now.push_back(g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(emy->GetOid())].getRotY() * 57.2958f);
        }
    std::vector<float> inside{ (float)(g_utl_rand_seed >> 8), her().m_actor->getMotionTime() };
    for (const EmyMain *emy : g_emyManager.m_emy)
        if (emy != nullptr && g_gamMan.getAchr(emy->m_oid) != nullptr && g_gamMan.getActorNo(emy->m_oid) >= 0)
        {
            DogActor &his = g_magSystem.m_scene.m_actors[g_gamMan.getActorNo(emy->m_oid)];
            inside.insert(inside.end(), { (float)his.m_motion.getNo(), his.getMotionTime(), his.isBlendIn() ? 1.0f : 0.0f, emy->m_move != nullptr && (unsigned)emy->m_move->m_step < 16 ? (float)emy->m_move->m_step : -1.0f });
        }
    if (!s_twice.second)
        return s_twice.inside.push_back(inside), s_twice.steps.push_back(now);
    const std::size_t step = s_twice.at++;
    if (s_twice.insideParts < 0 && step < s_twice.inside.size() && s_twice.inside[step] != inside)
    {
        static const char *const WHICH[] = { "his move", "the time of his move", "whether his move blends in", "the step of his walk" };
        const auto &was = s_twice.inside[step];
        const std::size_t i = (std::size_t)(std::mismatch(was.begin(), was.begin() + (std::ptrdiff_t)std::min(was.size(), inside.size()), inside.begin()).first - was.begin());
        s_twice.insideParts = (int)step;
        s_twice.insideWhat = i >= std::min(was.size(), inside.size()) ? "how many are here" : std::string(i == 0 ? "the dice" : i == 1 ? "the time of her move" : WHICH[(i - 2) % 4]) + text(", %g and %g", (double)was[i], (double)inside[i]);
    }
    if (step >= s_twice.steps.size())
        return;
    const std::vector<float> &then = s_twice.steps[step];
    float                     gap = then.size() == now.size() ? 0.0f : 1000.0f;       /* one more of them, or one less */
    static const char *const  WHAT[] = { "she", "her right hand", "her left hand" };
    std::string               what = gap > 0.0f ? "how many are here" : "";
    for (std::size_t i = 0; i < std::min(then.size(), now.size()); i++)
        if (const float one = std::fabs(then[i] - now[i]); one > 0.0f)
        {
            gap = std::max(gap, one);
            const std::string name = i < 9 ? WHAT[i / 3] : i == 9 ? "her life" : text((i - 10) % 5 == 3 ? "the life of number %d" : (i - 10) % 5 == 4 ? "where number %d looks" : "number %d", (int)(i - 10) / 5 + 1);
            if (what.find(name) == std::string::npos)
                what += (what.empty() ? "" : ", ") + name + text(" by %.3f", one);
        }
    s_twice.most = std::max(s_twice.most, gap);
    if (gap > 0.0f && s_twice.parts < 0)
    {
        s_twice.parts = (int)step;
        s_twice.what = what;
    }
}

/* Only what changed since the step before: a test of ten seconds has 300 of them. */
void traceStep()
{
    std::string line;
    Facts now = facts();
    now["dice"] = text("%08x", g_utl_rand_seed);        /* somebody threw them once more, or once less */
    for (const auto &[name, value] : now)
        if (name != "step" && name != "time" && name != "loads" && name != "busy")
            if (std::string &before = s_traced[name]; before != value)
            {
                before = value;
                line += "\t" + name + "=" + value;
            }
    if (!line.empty())
        std::fprintf(stderr, "ror15step %ld%s\n", s_clock - s_roomBegan, line.c_str());
}

Done picture(const std::string &name)
{
    static std::string s_path;
    static const char *const s_dir = std::getenv("ROSEPAN_SHOT_DIR");
    std::error_code ec;
    if (s_dir == nullptr || name.empty() || name.find('/') != name.npos)
        return no("picture NAME, and ROSEPAN_SHOT_DIR says where");
    if (s_phase == 0)
    {
        s_path = std::string(s_dir) + "/" + name + ".png";
        std::filesystem::remove(s_path, ec);
        s_phase = 1;
        s_waited = 0;
        return NOT_YET;
    }
    if (++s_waited == 3)                    /* what this step shows, not the one before */
        RosePan_RendererKeepPicture(s_path.c_str());
    if (s_waited > 3 && std::filesystem::exists(s_path, ec))
        return yes(s_path);
    return s_waited > (sceneHurries() ? 20000 : 600) ? no("no picture came") : NOT_YET;
}

/* NAME-01.png and so on. While one isn't written yet the game stands still. The log says where she is in each, from -1 to 1, and how high: tools/looks.py cuts by it. */
Done strip(std::istringstream &in, long steps);

/* While a film runs: the next picture, and in the log what was asked for in that moment. One that isn't drawn yet lets the next wait. */
std::string s_kept[60];                         /* the last pictures of the film of a mark */
std::size_t s_keptCount;

/* tools/film.py takes each picture and deletes it. When it is slower than the game they pile up, and a long mark filled the whole disk of the PC (31 December): so the
 * game stands until the one from sixty pictures ago has been taken. False: there is no space left, whoever takes them. */
bool roomFor()
{
    std::error_code   ec;
    const std::string old = s_kept[s_keptCount % std::size(s_kept)];
    for (int i = 0; i < 2000 && !old.empty() && old.rfind(s_film, 0) == 0 && std::filesystem::exists(old, ec); i++)
        SDL_Delay(5);
    if (!old.empty() && old.rfind(s_film, 0) == 0 && std::filesystem::exists(old, ec))
        return false;                               /* nobody takes them any more */
    const std::filesystem::space_info space = std::filesystem::space(std::filesystem::path(s_film).parent_path(), ec);
    return ec || space.available > 2000000000u;
}

void films(const std::string &words)
{
    if (s_film.empty() || s_looks || s_clock - s_filmLast < s_filmEvery || RosePan_RendererKeepsPicture() || storybook::waits())
        return;
    if (truth::films() && (!marks::playing() || playOver()))            /* the way to where it begins, and what comes after the press: nobody looks at that */
        return;
    s_filmLast = s_clock;
    const long at = s_clock - s_filmBegan;
    if (truth::films() && !roomFor())
    {
        std::fprintf(stderr, "ror15films over: nobody takes the pictures, or the disk is nearly full\n");
        s_film.clear();
        return;
    }
    RosePan_RendererKeepPicture((s_film + text("-%06ld.png", at)).c_str());
    if (truth::films())
        RosePan_RendererKeepPlain();                /* tools/film.py looks at what is in the file, not at its name */
    s_kept[s_keptCount++ % std::size(s_kept)] = s_film + text("-%06ld.png", at);
    std::fprintf(stderr, "ror15film %ld %s\n", at, words.c_str());
}

Done strip(std::istringstream &in, long steps)
{
    static const char *const s_dir = std::getenv("ROSEPAN_SHOT_DIR");
    std::string name;
    int         count = 0, every = 0;
    in >> name >> count >> every;
    if (s_dir == nullptr || name.empty() || name.find('/') != name.npos || count < 1 || every < 1)
        return no("strip NAME COUNT EVERY, and ROSEPAN_SHOT_DIR says where");
    if (steps >= (long)count * every + 3)
        return yes(std::string(s_dir) + "/" + name);
    if (steps % every == 0 && steps / every < count)
    {
        RosePan_RendererKeepPicture((std::string(s_dir) + "/" + name + text("-%02ld.png", steps / every + 1)).c_str());
        if (alive())
        {
            const float *me = her().m_actor->m_trans, feet[4] = { me[0], me[1], me[2], 1.0f }, head[4] = { me[0], me[1] - 165.0f, me[2], 1.0f };
            float        low[4], high[4];
            toClip(feet, low);
            toClip(head, high);
            std::fprintf(stderr, "ror15strip %s-%02ld %.3f %.3f %.3f\n", name.c_str(), steps / every + 1, (double)((low[0] / low[3] + high[0] / high[3]) * 0.5f),
                         (double)((low[1] / low[3] + high[1] / high[3]) * 0.5f), (double)std::fabs(high[1] / high[3] - low[1] / low[3]));
        }
    }
    return NOT_YET;
}

/* Through whatever the story shows until she can move: a text is read with Cross, a question answered with the marked word, or with
 * another one ("on 2"). Scenes play; "on skip" turns their pages, as START held does. */
Done goesOn(const std::string &rest, long steps)
{
    static int s_asked;
    if (steps == 0)
        s_calm = s_asked = 0;
    RosePanEventStatus status;
    RosePanEventTest_GetStatus(&status);
    const bool asks = sceneAsks(), reads = textOpen();
    s_calm = controlFrame() != s_seen && !status.busy && alive() && !asks && !reads && !sceneRuns() ? s_calm + 1 : 0;
    s_seen = controlFrame();
    s_pressed = 0;
    if (s_calm >= 15)
        return yes(text("after %.1f s", (double)steps / 30.0));
    if (steps > 30 * 60 * 6)
        return no(text("she can't move for six minutes: scene %d, film %d, text %d, question %d, chapter %d, room %d, step %d", sceneRuns(),
                       g_taskMan.getTask(g_gamMan.m_movieTaskId) != 0, reads, asks, (int)g_gamMan.m_chapter, (int)g_gamMan.m_wrdNo, status.step));
    const int want = std::atoi(rest.c_str() + (rest.rfind("skip", 0) == 0 ? 4 : 0));
    if (asks)
    {
        s_asked++;
        if (want > 1 && s_asked > 30 && s_asked <= 30 + (want - 1) * 12)
            s_pressed = (s_asked - 31) % 12 < 2 ? g_taskMan.getTask(g_gamMan.m_selectTaskId) != 0 ? 1u << 3 : 1u << 1 : 0u;     /* Yes and No stand side by side, a list goes down */
        else if (s_asked > 60 + want * 12)
            s_pressed = s_asked % 30 < 2 ? 1u << 5 : 0u;
        return NOT_YET;
    }
    s_asked = 0;
    const bool skips = rest.rfind("skip", 0) == 0, film = g_taskMan.getTask(g_gamMan.m_movieTaskId) != 0;
    if (sceneStands())                      /* a short press of Start: once more, and it goes on */
        s_pressed = steps % 24 < 2 ? 1u << 12 : 0u;
    else if (sceneHerTurn())                /* tied up in 2:0: she is shaken free */
        s_pressed = steps % 16 < 4 ? 1u << (steps / 16 % 2 != 0 ? 2 : 3) : 0u;
    else if (skips && sceneRuns() && g_magSystem.m_scene.m_sub_mode.m_mode != 5)
        s_pressed = sceneHurries() ? 0u : 1u << 12;
    else if (reads)
        s_pressed = steps % 24 < 2 ? 1u << 5 : 0u;
    else if (((g_gamMan.m_flags & 0x10000) != 0 || (g_magSystem.m_scene.m_menu_id & ~0x3fffffu) == 0) && !sceneRuns() && !film)
        s_pressed = 1u << 3 | (steps % 12 < 2 ? 1u << 7 : 0u);              /* a book: the pages to the right, Circle closes the last one */
    return NOT_YET;
}

/* Does this order let the game's time pass? */
bool passes(const std::string &verb)
{
    for (const char *still : { "picture", "show", "expect", "who", "facts", "world", "told", "moves", "places", "spots", "floors", "set", "scan", "scripts", "triggers", "things", "doors", "scents", "where", "fast", "film", "whole", "note", "mark", "profile", "trace", "watch", "bones", "close", "twice", "memory", "litter", "build", "yard", "hide" })
        if (verb == still)
            return false;
    return true;
}

struct { bool on = false, follows = false; float eye[3], at[3], from[2]; } s_stage;

void stage(std::istringstream &in)
{
    std::string first;
    float       away = 420.0f, up = 110.0f, ahead = 0.0f, aside = 0.0f;
    in >> first >> away >> up >> ahead >> aside;
    in.clear();
    std::string follow;
    in >> follow;
    s_stage.follows = follow == "follow";
    s_stage.on = first != "off" && !first.empty();
    if (!s_stage.on)
        return;
    const DogActor &she = *her().m_actor;
    s_stage.from[0] = she.m_trans[0], s_stage.from[1] = she.m_trans[2];
    const float     facing = she.m_rotate[1], from = facing + (float)std::atof(first.c_str()) / 57.2958f;
    s_stage.at[0] = she.m_trans[0] + std::sin(facing) * ahead + std::cos(facing) * aside;
    s_stage.at[1] = she.m_trans[1] - 80.0f;
    s_stage.at[2] = she.m_trans[2] + std::cos(facing) * ahead - std::sin(facing) * aside;
    s_stage.eye[0] = s_stage.at[0] + std::sin(from) * away;
    s_stage.eye[1] = she.m_trans[1] - up;
    s_stage.eye[2] = s_stage.at[2] + std::cos(from) * away;
}

Done run(const std::string &line, std::string *more);

/* tale begins | goes [SECONDS] [when LINE]: what somebody who plays would do, order by order, until a scene begins; until it is over, or has come to that second of it. when: she does what the "when" of
 * that line waits for as soon as it can come true. */
Done goesAlong(const std::string &verb, std::istringstream &in, long steps)
{
    static std::vector<std::string> s_next;
    static long                     s_since;
    float                           until = 0.0f;
    std::string                     word;
    int                             line = 0;
    while (in >> word)
        word == "when" ? (void)(in >> line) : (void)(until = (float)std::atof(word.c_str()));
    if (steps == 0)
        s_next.clear();
    for (int i = 0; i < 40; i++)
    {
        const bool now = tale::runs();
        if (verb == "begins" ? now : !now || (until > 0.0f && tale::seconds() >= until))
        {
            s_held = 0, s_hold[0] = s_hold[1] = s_wayPush = 0.0f;
            return verb == "goes" && !now && until > 0.0f ? no("it was over before") : yes(text("%.1f s", (double)steps / 30.0));
        }
        if (steps > 30 * (verb == "begins" ? 60 : 300))
            return no((verb == "begins" ? "it doesn't begin. " : "it doesn't end. ") + facts()["tale.waits"] + "; " + facts()["tale.refused"]);
        if (s_next.empty())
        {
            std::string        all;
            std::istringstream with(line != 0 ? "how " + std::to_string(line) : "how"), without("how");
            if (!tale::order(with, &all) || all.empty())
                all.clear(), tale::order(without, &all);
            std::istringstream each(all);
            for (std::string one; std::getline(each, one);)
                s_next.push_back(trimmed(one));
            s_since = s_clock;
        }
        std::string more;
        const long  began = s_began;
        s_began = s_since;
        const Done done = run(s_next.front(), &more);
        s_began = began;
        if (done == NOT_YET)
            return NOT_YET;
        s_pressed = 0;
        s_next.erase(s_next.begin());
        s_since = s_clock;
    }
    return NOT_YET;
}

Done run(const std::string &line, std::string *more)
{
    std::istringstream in(line);
    std::string        verb, rest;
    in >> verb;
    rest = trimmed(line.substr(std::min(line.size(), line.find(verb) + verb.size())));
    const long steps = s_clock - s_began;
    if (verb == "room" || verb == "chapter")
        launcher::gone();
    if (verb == "room")
        return room(in);
    if (verb == "click")                    /* a room clicked on in ROR: it goes there from whatever is going on, and nobody waits */
    {
        RosePanEventJump jump;
        in >> jump.stage >> jump.room;
        jump.label = "a click";
        RosePanEventTest_Request(jump);
        return yes();
    }
    if (verb == "scene")
    {
        if (s_phase++ == 0)
        {
            RosePanEventJump jump;
            in >> jump.stage >> jump.room >> jump.scene;
            const RosePanEventChapter *chapter = RosePanEventTest_Chapter(RosePanEventTest_ChapterOfStage(jump.stage));
            std::string                has;
            bool                       known = false;
            const std::string want = jump.scene;
            for (std::size_t i = 0; chapter != nullptr && i < chapter->events.size(); i++)
                if (const RosePanEvent &e = chapter->events[i]; e.has_scene && (e.room == jump.room || e.room == -1))
                {
                    has += (has.empty() ? "" : " ") + e.name;
                    if (e.name != want || known)
                        continue;
                    known = true;
                    s_length = (float)e.frames / 30.0f;
                    if (e.entry != 0)       /* as the story does it: the script goes on after the scene and gives her back */
                    {
                        jump.image = e.image;
                        jump.entry = e.entry;
                        jump.scene.clear();
                    }
                }
            if (!known)                     /* the game would crash */
                return no(has.empty() ? "scene CHAPTER ROOM evNUMBER" : "this room has " + has);
            clean();
            sceneCutOff();
            jump.restart = true;
            jump.label = "a test";
            RosePanEventTest_Request(jump);
        }
        return sceneRuns() && s_phase > 30 ? yes(text("%.0f s long", (double)s_length)) : steps > 30 * 120 ? no("no scene began") : NOT_YET;
    }
    if (verb == "wait")
        return (double)steps >= std::atof(rest.c_str()) * 30.0 ? yes() : NOT_YET;
    if (verb == "free")                     /* after a door, a scene, loading */
    {
        RosePanEventStatus status;
        RosePanEventTest_GetStatus(&status);
        s_calm = s_phase++ > 0 && controlFrame() != s_seen && !status.busy && alive() ? s_calm + 1 : 0;
        s_seen = controlFrame();
        if (s_calm < 15)
            return steps > 30 * 60 ? no("she can't move for a minute") : NOT_YET;
        seed();                             /* a film, a voice and the disc go by the clock: a step more or less, and the whole fight after it went another way */
        for (EmyMain *emy : g_emyManager.m_emy)
            if (emy != nullptr && g_gamMan.getAchr(emy->GetOid()) != nullptr)
            {
                eyesBegin();
                stepsRound();               /* only for a fight: it can be 48 seconds on, and in hide and seek footprints dry by that clock */
                stepsBegin();
                break;
            }
        if (breathLeft() >= 1.0f)
            freshBreath();
        return yes(text("after %.1f s", (double)steps / 30.0));
    }
    if (verb == "until")
        return until(rest);
    if (verb == "expect")
    {
        std::string now, wrong;
        const bool  good = holds(rest, &now, &wrong);
        return good ? yes(now) : no(wrong.empty() ? now : wrong);
    }
    if (verb == "walk")
        return walk(in);
    if (verb == "go" || verb == "door" || verb == "touch" || verb == "take")
    {
        const GoStep step = goStep(line, steps);
        s_push[0] = s_push[1] = 0.0f;
        if (step.push != 0.0f)
        {
            if (float eyes; feel().view == VIEW_EYES && viewNow(&eyes))     /* she looks where she goes, as a player's hand turns it: a door only opens for who looks at it */
                look::turn(std::clamp(std::remainder(step.way - eyes, 6.2831853f), -0.2f, 0.2f), 0.0f);
            steer(step.way, step.push, s_push);
        }
        s_pressed = step.buttons;
        s_answer = step.words;
        return step.how == GoHow::ON ? NOT_YET : step.how == GoHow::THERE ? YES : NO;
    }
    if (verb == "on")
        return goesOn(rest, steps);
    if (verb == "use")                      /* a thing by its number, as when she picks it in her bag: a book opens, the script hears of it */
    {
        if (!alive())
            return steps > 0 ? yes("something begins") : no("she isn't there");         /* a door her key opened */
        if (steps == 0)
        {
            g_sequence.m_global[0x11] = std::atoi(rest.c_str());
            g_sequence.m_global[0x15] = 3;
            g_gamMan.checkMenuReq();
            return NOT_YET;
        }
        g_sequence.m_global[0x15] = 0;
        return steps < 5 ? NOT_YET : yes();
    }
    if (verb == "chapter")                  /* its own beginning, as after the one before it, with nothing in her bag */
    {
        if (steps == 0)
        {
            RosePanEventJump jump;
            in >> jump.stage;
            clean();
            sceneCutOff();
            jump.restart = true;
            jump.label = "a chapter";
            RosePanEventTest_Request(jump);
            s_calm = 0;
            return NOT_YET;
        }
        RosePanEventStatus status;
        RosePanEventTest_GetStatus(&status);
        s_calm = status.busy ? 0 : s_calm + 1;
        s_roomBegan = s_clock;
        s_stepBegan = gameStep();
        if (steps > 10 && s_calm > 8)
            seed();                             /* the same luck as after "room": it was that of the test before, and a blow in the way through chapter 2 fell or didn't (776) */
        return steps > 10 && s_calm > 8 ? yes() : steps > 30 * 60 ? no("the chapter doesn't begin") : NOT_YET;
    }
    if (verb == "where")
    {
        const Facts f = facts();
        std::string all = f.at("chapter") + ":" + f.at("room") + " step " + f.at("step");
        if (f.count("her.x") != 0)
            all += " at " + f.at("her.x") + " " + f.at("her.z") + (std::fabs(her().m_actor->m_trans[1]) > 60.0f ? text(" height %.0f", (double)-her().m_actor->m_trans[1]) : "") + ", " + f.at("her.move") + ", life " + f.at("her.life") + ", has " + f.at("bag");
        for (const char *what : { "scene", "film", "reads", "asks", "waits", "paused", "dark", "frame" })
            if (const auto at = f.find(what); at != f.end() && at->second != "0" && at->second != "no")
                all += std::string(", ") + what;
        return yes(all);
    }
    if (verb == "scents")
    {
        *more = goScents(std::atoi(rest.c_str()));
        return yes();
    }
    if (verb == "save")
    {
        static int s_open, s_life;
        const bool page = g_magSystem.m_scene.m_menu_id == 0x10003;
        u_short    life = 0;
        g_gamMan.getPcParam(0x1b, &life);
        if (steps == 0)
            s_open = 0;
        if (page && s_open++ == 0)
            s_life = life;
        s_pressed = 0;
        if (s_open > 0 && !page && alive() && controlFrame() + 2 >= gameStep())
            return s_life == life ? yes(text("saved after %.0f s, unhurt", (double)steps / 30.0)) : no(text("while the page was open her life went from %.0f to ", (double)s_life) + text("%.0f", (double)life));
        if (steps > 30 * 90)
            return no(s_open == 0 ? "the page didn't open" : page ? "she doesn't get out of the page" : "the page is closed, but she can't move");
        if (steps % 24 < 2)                 /* saving takes some seconds; then Circle leads out of the list, but "Overwrite?" only knows Cross */
            s_pressed = page && s_open > 30 * 10 && steps / 24 % 3 != 0 ? 1u << 7 : 1u << 5;
        return NOT_YET;
    }
    if (verb == "list")
    {
        static int s_open, s_life, s_least, s_chest;
        const bool asks = sceneAsks(), chest = g_magSystem.m_scene.m_menu_id == 0x10002;
        const int  down = std::max(std::atoi(rest.c_str()) - 1, 0);
        u_short    life = 0;
        g_gamMan.getPcParam(0x1b, &life);
        if (steps == 0)
            s_open = s_calm = s_chest = 0;
        if (asks && s_open++ == 0)
            s_life = s_least = life;
        if (asks)
            s_least = std::min<int>(s_least, life);
        s_pressed = 0;
        s_calm = !asks && alive() && controlFrame() + 2 >= gameStep() ? s_calm + 1 : 0;
        if (s_calm > 20)
            return s_open == 0 ? no("nothing asks her") : s_least < s_life ? no(text("while it asked her life went from %.0f to ", (double)s_life) + text("%.0f", (double)s_least)) : yes(text("asked after %.0f s", (double)(steps - s_open - s_chest) / 30.0) + (s_chest > 0 ? ", the chest opened" : "") + ", unhurt");
        if (steps > 30 * 100)
            return no(s_open == 0 ? "no question, and she can't move" : asks ? "the last answer doesn't end it" : "answered, but she can't move");
        if (chest && s_chest++ == 0)
            s_life = s_least = life;
        if (chest)
            s_least = std::min<int>(s_least, life);
        const int now = chest ? s_chest - 150 : asks ? s_open - 151 : steps, press = now / 12;
        if (now >= 0 && now % 12 < 2)       /* yes and no stand side by side, a list goes down */
            s_pressed = chest ? 1u << 7 : !asks ? (press % 2 == 0 && s_calm == 0 && (s_open == 0 || textOpen()) ? 1u << 5 : 0u) : press % (down + 3) >= down ? (press % (down + 3) == down ? 1u << 5 : 0u) :
                        g_taskMan.getTask(g_gamMan.m_selectTaskId) != 0 ? 1u << 3 : 1u << 1;
        return NOT_YET;
    }
    if (verb == "bag")                      /* what she has, and which of it the bag lets her put away */
    {
        std::string all;
        const auto  is = [](int id, unsigned bit) { return g_gamMan.m_sysData.testFlags((short)id, bit) == 1; };
        for (GamItemSlot *slot = g_gamMan.m_itemHave.m_begin; slot != g_gamMan.m_itemHave.m_end; slot++)
            if (slot->m_id != 0xa00)
                all += "  " + itemName(slot->m_id) + text(" (%x), %.0f of it", (unsigned)slot->m_id, (double)slot->m_num) +
                       (is(slot->m_id, 0x1000000) ? ", stays with her" : is(slot->m_id, 0x2000000) ? ", can't be put away" : ", can be put away") +
                       (is(slot->m_id, 0x4000) ? ", to use" : "") + (is(slot->m_id, 8) ? ", has a scent" : "") + (is(slot->m_id, 0x10000) ? ", for her hand" : "") + "\n";
        *more = all.empty() ? "  nothing\n" : all;
        return yes();
    }
    if (verb == "things")
    {
        *more = rest == "all" ? goAllThings() : goThings();
        return yes();
    }
    if (verb == "yard")                     /* yard new | has WORD | hasn't WORD: what she has done for the backyard (yard.cpp) */
    {
        std::string why;
        return yard::order(rest, &why) ? yes() : no(why);
    }
    if (verb == "hide")                     /* hide and seek upstairs (hide.cpp) */
    {
        std::string why;
        return hide::order(rest, &why) ? yes() : no(why);
    }
    if (verb == "tale")                     /* our own scenes (tale.cpp) */
    {
        std::string said, which;
        if (std::istringstream first(rest); first >> which && (which == "begins" || which == "goes"))
            return goesAlong(which, first, steps);
        const bool  good = tale::order(in, &said);
        if (good)
            *more += said;
        return good ? yes() : no(said);
    }
    if (verb == "build")                    /* our own things in the room: furnish.h */
    {
        std::string said;
        const bool  good = furnish::order(rest, &said);
        if (good)
            *more += said;
        return good ? yes() : no(said.empty() ? "no" : said);
    }
    if (verb == "doors")
    {
        for (SeqNode<FCHRstat *> *node = g_gamMan.m_fchrList.m_used.begin(); node != g_gamMan.m_fchrList.m_used.end(); node = node->m_next)
        {
            FCHRstat *door = node->m_data;
            if (gamOidType(door->m_oid) != 9 || door->m_actor < 0)
                continue;
            float place[4] = { 0.0f, 0.0f, 0.0f, 1.0f }, turned[4] = {};
            int   param[4] = {}, room[2] = { -1, -1 };
            door->getPos(place);
            door->getRot(turned);
            door->getParam(0x41, param);
            g_gamMan.ctlObjParam((u_int)param[0], 0xc, room, 0);
            const DogActor &leaf = g_magSystem.m_scene.m_actors[door->m_actor];
            *more += "  " + (text("%x model %x at %.0f %.0f %.0f turned %.3f between %d and %d, %s", door->m_oid, (unsigned)leaf.getId(), place[0], place[1], place[2], turned[1], room[0], room[1],
                                 leaf.isHide() ? "hidden" : "seen")) + "\n";
        }
        return yes();
    }
    if (verb == "leaf")                     /* a door that stands open behind her: doorway.h */
    {
        std::string how, which;
        in >> how >> which;
        if (how == "ways")
            return *more += doorway::leafWays(), yes();
        return how == "open" && doorway::standsOpen((unsigned)std::strtoul(which.c_str(), nullptr, 16)) ? yes() : no("leaf open NUMBER, as \"doors\" names them, or leaf ways");
    }
    if (verb == "loose")
    {
        for (const nextroom::Lying &l : nextroom::looseNow())
            *more += "  " + text("model %x at %.1f %.1f %.1f turned %.3f %.3f %.3f", (unsigned)(unsigned short)l.model, l.at[0], l.at[1], l.at[2], l.turn[0], l.turn[1], l.turn[2]) +
                     text(" pose %d at %.3f", l.pose, l.moment) + "\n";
        return yes();
    }
    if (verb == "scan")
    {
        *more += scan::enemies();
        return yes();
    }
    if (verb == "snag")
    {
        float at[2] = {}, to = 0.0f, pace = 8.5f;
        int   steps = 12;
        in >> at[0] >> at[1] >> to >> steps >> pace;
        return yes(edges::snag(at[0], at[1], to, pace == 0.0f ? 8.5f : pace, std::clamp(steps, 0, 90), more));
    }
    if (verb == "snags")
    {
        float       pace = 8.5f;
        const bool  places = rest.find("list") != std::string::npos;
        in >> pace;
        return yes(edges::snags(pace == 0.0f ? 8.5f : std::clamp(pace, 1.0f, 20.0f), 24, places, more));
    }
    if (verb == "scripts")
    {
        if (std::string word; in >> word && word == "left")
        {
            unsigned oid = 0;
            while (in >> oid)
                midway::leaves(oid);
            return yes();
        }
        *more += rest == "flags" ? midway::flags() : midway::told();
        return yes();
    }
    if (verb == "triggers")
    {
        *more += goTriggers();
        return yes();
    }
    if (verb == "press")
    {
        std::string which;
        int         count = 3;
        bool        known;
        in >> which >> count;
        float          push[2];
        const unsigned all = buttons(which, &known, push);
        if (!known)
            return no("I know UP DOWN LEFT RIGHT TRIANGLE CROSS SQUARE CIRCLE L1 L2 R1 R2 START SELECT L3 R3");
        s_pressed = steps < count ? all : 0u;
        s_push[0] = steps < count ? push[0] : 0.0f;
        s_push[1] = steps < count ? push[1] : 0.0f;
        if (steps >= count)
            s_right[0] = s_right[1] = 0.0f;
        return steps >= count + 2 ? yes() : NOT_YET;        /* and let go again */
    }
    if (verb == "choose")                   /* wherever it lies: it depends on what else she has */
    {
        const MnuItem &bag = g_magSystem.m_scene.m_menu_item.m_menu;
        int            there = -1;
        for (int i = 0; i < 12; i++)
            if (g_gamMan.m_itemHave.m_begin + i < g_gamMan.m_itemHave.m_end && itemName(g_gamMan.m_itemHave.m_begin[i].m_id) == rest)
                there = i;
        s_pressed = 0;
        if (g_magSystem.m_scene.m_menu_id != 0x10000 || there < 0)
            return steps < 60 ? NOT_YET : no(there < 0 ? "she hasn't got it: " + bagWords() + text(" (menu %x page %.0f)", (unsigned)g_magSystem.m_scene.m_menu_id, (double)bag.m_page) : "the bag isn't open");
        const int cur = bag.m_work[bag.m_page == 1 ? 2 : bag.m_page == 2 ? 5 : 1], down = there / 4 - cur / 4, right = there % 4 - cur % 4;
        if (steps % 14 >= 2)                /* let go in between, and give the page time to follow */
            return down == 0 && right == 0 && steps % 14 == 13 ? yes() : steps > 600 ? no("the cursor doesn't get there" + text(" (page %.0f, it is at ", (double)bag.m_page) + text("%.0f)", (double)cur)) : NOT_YET;
        s_pressed = cur == 12 ? 1u << 2 : down > 0 ? 1u << 1 : down < 0 ? 1u << 0 : right > 0 ? 1u << 3 : right < 0 ? 1u << 2 : 0u;
        return NOT_YET;          /* 12 is the place beside the others: only left and right lead out of it */
    }
    if (const std::size_t to = rest.find("toward "); verb == "hold" && to != std::string::npos)
    {
        std::string how;
        float       x, z;
        bool        known = true;
        const unsigned with = to > 0 ? buttons(rest.substr(0, to - 1), &known, s_hold) : 0u;
        while (in >> how && how != "toward")
            ;
        if (!target(in, &x, &z, &how) || !alive())
            return no("hold toward X Z, or toward brown, enemy or lost, when there is one");
        s_way = std::atan2(x - her().m_actor->m_trans[0], z - her().m_actor->m_trans[2]);
        s_wayPush = howFar(how);
        s_held = with | (how == "sprint" ? 1u << 14 : 0u);
        return known ? yes() : no("I don't know these buttons");
    }
    if (verb == "hold")
    {
        bool known;
        s_held = buttons(rest, &known, s_hold);
        return known ? yes() : no("I know UP DOWN LEFT RIGHT TRIANGLE CROSS SQUARE CIRCLE L1 L2 R1 R2 START SELECT L3 R3");
    }
    if (verb == "let")
    {
        s_held = 0;
        s_hold[0] = s_hold[1] = s_wayPush = 0.0f;
        return yes();
    }
    if (verb == "lead")
    {
        if (rest.rfind("boss", 0) == 0 || rest.rfind("people", 0) == 0)
        {
            std::vector<int> food;
            int         errs = 0, blocks = 0, seed = 1;
            std::string word, which;
            std::istringstream how(rest);
            for (how >> word; how >> which;)
                how >> (which == "errs" ? errs : which == "blocks" ? blocks : which == "food" ? food.emplace_back() : seed);
            boss::carries(food);
            boss::person(errs, blocks, (unsigned)seed);
            rest = word;
        }
        s_leads = rest == "off" ? "" : rest;
        s_leadNumber++;
        return yes();
    }
    if (verb == "her")
        return she(in);
    if (verb == "brown")
        return brown(in);
    if (verb == "moves")
        return moves(in);
    if (verb == "enemy")
        return enemy(in);
    if (verb == "lay")
        return lay(in);
    if (verb == "set")
    {
        s_numbers += rest + ";";
        const std::string wrong = testFeel(s_numbers);
        return wrong.empty() ? yes() : no(wrong);
    }
    if (verb == "touched")                  /* only in the program tools/touch.py builds: which lines ran since the last time */
    {
#ifdef ROR15_TOUCH
        if (rest != "reset")
            __gcov_dump();
        __gcov_reset();
        return yes();
#else
        return no("this program doesn't count its lines (tools/touch.py)");
#endif
    }
#ifdef __linux__
    if (verb == "number")                   /* number OFFSET BYTES VALUE: another number for a TUNED one; tools/game.py try knows where it is */
    {
        std::string at;
        int         bytes = 0;
        double      value = 0.0;
        if (!(in >> at >> bytes >> value) || (bytes != 4 && bytes != 8))
            return no("number OFFSET 4|8 VALUE");
        char *const where = &__executable_start + std::strtoull(at.c_str(), nullptr, 16);
        if (where < reinterpret_cast<char *>(&__data_start) || where + bytes > &_end)
            return no("that is no number of ours");
        const double was = bytes == 4 ? (double)*reinterpret_cast<float *>(where) : *reinterpret_cast<double *>(where);
        bytes == 4 ? (void)(*reinterpret_cast<float *>(where) = (float)value) : (void)(*reinterpret_cast<double *>(where) = value);
        return yes(text("%g", was));
    }
#endif
    if (verb == "fast")
    {
        s_fast = rest != "off";
        return yes();
    }
    if (verb == "disc")
    {
        std::string how;
        in >> how >> s_discLate;
        s_discLate = how == "late" ? std::clamp(s_discLate, 0, 12) : 0;
        return how == "late" ? yes() : no("disc late STEPS, up to 12");
    }
    if (verb == "sounds")
    {
        std::string how;
        in >> how;
        if (how == "missing")
        {
            for (int bank = 0; bank < (int)std::size(g_sndMan.m_bank); bank++)
                if (const int id = g_sndMan.playSeBank(bank, 12, 120); id >= 0)
                    return g_sndMan.setSe(id, 1, 1, 1.0f, 0) >= 0 ? yes(text("bank %d", bank)) : no("it didn't begin");
            return no("no bank is loaded");
        }
        in >> how;
        const int seed = std::atoi(how.c_str());
        if (seed == 0 && how != "off")
            return no("sounds lost SEED|off, the seed any number but 0");
        loseSounds(seed);
        return yes();
    }
    if (verb == "deep")
    {
        std::string kind;
        in >> kind;
        const int sounds = deep::tries(kind.c_str());           /* what a press on the page Feel does */
        return sounds > 0 ? yes(std::to_string(sounds)) : no("deep KIND, one of deep.def");
    }
    if (verb == "flag")
    {
        int         bit = -1;
        std::string how;
        in >> bit >> how;
        if (bit < 0)
            return no("flag NUMBER on|off");
        if (how.empty())
        {
            s_flag = bit;
            return yes(flagSet() ? "1" : "0");
        }
        RosePanEventTest_SetFlag(bit, how != "off");
        return yes();
    }
    if (verb == "moment")                   /* moment keep NAME | go NAME | back SECONDS | forget */
    {
        std::string how, name;
        in >> how;
        std::getline(in >> std::ws, name);
        static std::map<std::string, std::string> s_ids;
        if (how == "keep")
        {
            const std::string id = moments::keep(name);
            s_ids[name] = id;
            return id.empty() ? no("not now: she has to stand there and listen") : yes(id);
        }
        if (how == "play")
        {
            if (steps == 0)
            {
                const Play p = moments::playOf(s_ids.count(name) != 0 ? s_ids[name] : name);
                if (p.script.empty())
                    return no("moment play NAME: one that \"That was wrong\" has kept");
                startPlay(p);
            }
            return steps < 60 || !playStatus().empty() ? (steps > 30 * 900 ? no("it doesn't end") : NOT_YET) : yes();
        }
        if (how == "shows")                                     /* VIEW NAME: the same for its film. What was written down then is put back, seen from that view */
        {
            const std::string view = name.substr(0, name.find(' ')), its = name.find(' ') == name.npos ? "" : name.substr(name.find(' ') + 1);
            static long       s_since;                          /* the step it began at */
            s_since = steps == 0 ? -1 : s_since;
            if (s_since < 0)
            {
                const std::string id = s_ids.count(its) != 0 ? s_ids[its] : its, file = moments::fileOf(id, ".true");
                const Play        p = moments::playOf(id);
                const int         seen = view == "own" ? truth::OWN : view == "original" ? VIEW_ORIGINAL : view == "behind" ? VIEW_BEHIND : view == "eyes" ? VIEW_EYES : -2;
                std::error_code   ec;
                if (p.script.empty() || seen == -2)
                    return no("moment shows own|original|behind|eyes NAME: one that \"That was wrong\" has kept");
                if (steps < 90 && s_ids.count(its) != 0 && !std::filesystem::exists(file, ec))          /* marked just now: it is still being written */
                    return NOT_YET;
                truth::shows(file, seen);
                startPlay(p);
                s_since = steps;
            }
            return steps - s_since < 60 || !playStatus().empty() ? (steps - s_since > 30 * 900 ? no("it doesn't end") : NOT_YET) : yes();
        }
        if (how == "upto")                                      /* the same, and the game stands at the very step of the press */
        {
            if (steps == 0)
            {
                const Play p = moments::playOf(s_ids.count(name) != 0 ? s_ids[name] : name);
                if (p.script.empty())
                    return no("moment upto NAME: one that \"That was wrong\" has kept");
                startPlay(p);
            }
            return playOver() ? yes() : steps > 60 && playStatus().empty() ? no("it was over before") : steps > 30 * 900 ? no("it doesn't end") : NOT_YET;
        }
        if (how == "without")                                   /* SWITCH NAME: as one from before there was that switch */
        {
            std::istringstream words(name);
            std::string        which, its;
            words >> which >> its;
            const std::string file = moments::fileOf(s_ids.count(its) != 0 ? s_ids[its] : its, ".txt");
            std::ifstream     in(file, std::ios::binary);
            std::string       all{ std::istreambuf_iterator<char>(in), {} };
            in.close();
            const std::size_t at = all.find("; " + which + " = "), end = at == std::string::npos ? at : all.find_first_of(";\n", at + 1);
            if (end == std::string::npos)
                return no("moment without SWITCH NAME: that mark doesn't name such a switch");
            all.erase(at, end - at);
            std::ofstream(file, std::ios::binary) << all;
            return yes();
        }
        if (how == "done")
        {
            stopPlay();
            return playStatus().empty() || steps > 30 ? yes() : NOT_YET;
        }
        if (how == "switches")                                  /* SECONDS NAME = VALUE; ...: of the next play, from so long before its end */
        {
            std::istringstream words(name);
            double             seconds = 1.0;
            std::string        numbers;
            words >> seconds;
            std::getline(words >> std::ws, numbers);
            playSwitches(seconds, numbers);
            return yes();
        }
        if (how == "spot")                                      /* what lies there in the picture, and where that is in the room */
        {
            float x = 0.5f, y = 0.5f, at[3] = {};
            std::istringstream(name) >> x >> y;
            const std::string what = report::under(x, y, at);
            return yes(text("%.1f %.1f %.1f ", at[0], at[1], at[2]) + what);
        }
        if (how == "forget")                                    /* what was before this: a replay can only begin here */
        {
            moments::elsewhere();
            return yes();
        }
        if (how == "key")                                       /* as F12 */
        {
            if (markkey::frozen())
            {
                markkey::goesOn();
                return yes("it goes on");
            }
            markkey::mark();
            s_ids[name] = markkey::last();
            return yes(markkey::last());
        }
        if (how == "write")                                     /* into the line, without Enter */
            return markkey::writes(name) ? yes() : no("the game doesn't stand for a mark");
        if (how == "ring")                                      /* as drawn with the mouse: its middle, half as wide and as high */
        {
            report::Ring r;
            std::istringstream(name) >> r.x >> r.y >> r.wide >> r.high;
            return markkey::rings(r) ? yes(report::under(r.x, r.y)) : no("the game doesn't stand for a mark");
        }
        if (how == "kind")                                      /* as the keys 1 to 6 after it */
            return markkey::says(name == "else" ? 6 : std::atoi(name.c_str()) - 1) ? yes() : no("the game doesn't stand for a mark");
        if (how == "same")                                      /* as a press on one of the photos: 1 is the newest from before */
            return markkey::says(6 + std::atoi(name.c_str())) ? yes() : no("the game doesn't stand for a mark, or there is none from before");
        if (how == "wrong")                                     /* as the button "That was wrong" */
        {
            const std::string id = moments::keepWrong("Wrong: " + name);
            s_ids[name] = id;
            return id.empty() ? no("nothing to go back to yet") : yes(id);
        }
        if (steps == 0 && !(how == "back" ? moments::rewind(std::atoi(name.c_str())) : how == "go" && moments::go(s_ids.count(name) != 0 ? s_ids[name] : name)))
            return no("moment keep NAME, go NAME or back SECONDS, and there has to be one");
        return steps < 20 || !moments::can() ? (steps > 900 ? no("she didn't get there") : NOT_YET) : yes();
    }
    if (verb == "menu")                     /* a menu of 2006 as the scripts open it: menu 10003 is the save pages; from her walk or from another place where none is open */
    {
        MagScene &scene = g_magSystem.m_scene;
        unsigned  id = 0;
        in >> std::hex >> id;
        if (id == 0 || (steps == 0 && (int)scene.m_menu_id != -1))
            return no("menu and its number, like 10003, and no other menu may be open");
        if (steps == 0)
            scene.requestMenu((int)id, 0);
        return scene.m_menu_id == (int)id ? yes() : steps > 200 ? no("it didn't open") : NOT_YET;
    }
    if (verb == "title")                    /* the game's own title screen, with its three lines to choose from after a second */
    {
        if (steps == 0)
        {
            clean();
            toTitle();
        }
        const bool there = g_gamMan.m_chapter == 99 && g_magSystem.m_scene.m_menu_id == 0x10005 && (g_gamMan.m_flags2 & 3) == 0;
        return steps < 30 || !there ? (steps > 900 ? no("the title didn't come") : NOT_YET) : yes();
    }
    if (verb == "die" || verb == "reload")
    {
        if (!alive())
            return no("she isn't there");
        verb == "die" ? dieNow() : saveAndLoad();
        return yes();
    }
    if (verb == "show")
    {
        debug::Look &look = debug::looks();
        const bool   on = rest.find(" off") == std::string::npos;
        for (const auto &[name, which] : { std::pair{ "hits", &look.hits }, { "walls", &look.walls }, { "areas", &look.areas }, { "sight", &look.sight } })
            if (rest.rfind(name, 0) == 0)
            {
                *which = on;
                return yes();
            }
        return no("show hits, walls, areas or sight, then on or off");
    }
    if (verb == "picture")
    {
        const std::size_t of = rest.find(" of ");
        const Done        done = picture(rest.substr(0, of));
        if (done != NOT_YET && of != rest.npos)         /* the picture is there; but does it show what it is about? */
            for (const std::string &who : { rest.substr(of + 4) })
                if (const Facts f = facts(); f.count(who + ".seen") == 0 || f.at(who + ".seen") != "yes")
                    return no(who + " isn't in the picture");
        return done;
    }
    if (verb == "film")
    {
        static const char *const s_dir = std::getenv("ROSEPAN_SHOT_DIR");
        std::string name;
        s_film.clear();
        RosePan_RendererKeepWaits(0);
        RosePan_VoiceFilm(nullptr);
        if (rest == "off")
            return yes();
        if (!(in >> name >> s_filmEvery) || s_dir == nullptr || name.find('/') != name.npos || s_filmEvery < 1)
            return no("film NAME EVERY, or film off, and ROSEPAN_SHOT_DIR says where");
        s_film = std::string(s_dir) + "/" + name;
        std::fill(std::begin(s_kept), std::end(s_kept), "");
        s_filmBegan = s_clock;
        s_filmLast = s_clock - s_filmEvery;
        RosePan_RendererKeepWaits(s_filmEvery == 1);
        if (in >> name && name == "sound")
            RosePan_VoiceFilm((s_film + ".raw").c_str());
        return yes(s_film);
    }
    if (verb == "whole")
    {
        RosePan_RendererKeepWhole(rest == "on");
        return yes();
    }
    if (verb == "strip")
        return strip(in, steps);
    if (verb == "who")
    {
        for (const debug::Thing &t : debug::things())
        {
            *more += "  " + t.name + ":";
            for (const auto &[name, value] : t.facts)
                *more += " " + lower(name) + " " + value + (&name == &t.facts.back().first ? "" : ";");
            *more += "\n";
        }
        return yes();
    }
    if (verb == "watch")
    {
        std::string how, what;
        int         line = 0;
        long        after = 0;
        in >> how;
        if (how == "at")
        {
            in >> line >> after;
            std::getline(in >> std::ws, what);
            return !passes(what.substr(0, what.find(' '))) && witness::later(line, after, what) ? yes() : no("watch at LINE STEPS ORDER, one that takes no time");
        }
        std::getline(in >> std::ws, what);
        const std::string wrong = how == "begin" ? witness::begin(what) : how == "end" ? "" : "watch begin FILE | at LINE STEPS ORDER | end";
        return !wrong.empty() ? no(wrong) : how == "end" ? yes(witness::end()) : yes();
    }
    if (verb == "bones")                    /* on | off: the watcher writes down where her hands, her feet, her head and the tip of what she holds are too, for the moves that must stay as they are */
    {
        witness::bonesToo(rest == "on");
        return yes();
    }
    if (verb == "trace")
    {
        s_trace = rest != "off";
        s_traced.clear();
        return yes();
    }
    if (verb == "memory")                   /* memory FILE STEPS: FILE.000 now, and one more after each of so many steps while the test goes on */
    {
        std::string file;
        s_memorySteps = 0;
        in >> file >> s_memorySteps;
        s_memoryFile = file, s_memoryAt = 0;
        return keepMemory(s_memorySteps > 0 ? file + ".000" : file) ? yes() : no("memory FILE [STEPS], and it has to be a place that can be written");
    }
    if (verb == "litter")
    {
        s_litter = rest != "off";
        return yes();
    }
    if (verb == "floors" && rest.rfind("maps", 0) == 0)
    {
        std::string word;
        float       x = 0.0f, z = 0.0f, cm = 100.0f;
        in >> word >> x >> z >> cm;
        for (int i = 0; i < 4; i++)
        {
            const SctLayer &map = g_magSystem.m_scene.m_8542c.m_list[i];
            for (int n = 0; map.m_head != nullptr && map.m_cells != nullptr && n < map.m_head->m_cell_num; n++)
            {
                const GamSecta &c = map.m_cells[n];
                if (c.m_x1 < x - cm || c.m_x0 > x + cm || c.m_z1 < z - cm || c.m_z0 > z + cm)
                    continue;
                *more += text("  map %d cell %d of %d: %.0f to %.0f, %.0f to %.0f, height %.0f, flags %x, beside", i, n, c.m_sector, c.m_x0, c.m_x1, c.m_z0, c.m_z1, c.m_y, c.m_flags);
                for (int next : c.m_next)
                    *more += next < 0 ? " -" : " " + std::to_string(next);
                *more += "\n";
            }
        }
        return yes("");
    }
    if (verb == "floors")                   /* what the floor here is made of, and which parts of it are something else */
        return yes(ways::grounds());
    if (verb == "places")
    {
        if (rest.rfind("wall", 0) == 0)             /* two places she can stand on, with a wall between */
        {
            int found = 0;
            for (const auto &w : wallsHere())
            {
                const float x = (w[0] + w[2]) * 0.5f, z = (w[1] + w[3]) * 0.5f, len = std::hypot(w[2] - w[0], w[3] - w[1]);
                if (len < 60.0f)
                    continue;
                const float nx = (w[3] - w[1]) / len * 38.0f, nz = (w[0] - w[2]) / len * 38.0f, y = her().m_actor->m_trans[1];
                const float a[4] = { x + nx, y, z + nz, 1.0f }, b[4] = { x - nx, y, z - nz, 1.0f };
                if (g_gamMan.pickSectaCell(a, 0) == NULL || g_gamMan.pickSectaCell(b, 0) == NULL || !wallBetween(a, b))
                    continue;
                if (++found <= 12)
                    *more += text("  %.0f %.0f and %.0f %.0f, from %.0f to %.0f cm\n", a[0], a[2], b[0], b[2], y - w[5], y - w[4]);
            }
            return yes(std::to_string(found) + " walls");
        }
        std::size_t most = 12;
        in >> most;
        const std::vector<Place> &all = places();
        for (std::size_t n = 0; n < all.size() && n < most; n++)
            *more += "  place " + std::to_string(n + 1) + text(": %.0f %.0f, height %.0f, space %.0f\n", all[n].at[0], all[n].at[2], all[n].at[1], all[n].space);
        return yes(std::to_string(all.size()) + " places");
    }
    if (verb == "spots")
    {
        int count = 3, times = 20;
        in >> count >> times;
        return yes(wouldStand(std::clamp(count, 1, 8), std::clamp(times, 1, 100), more, &s_spots[0], &s_spots[1]));
    }
    if (verb == "twice")
    {
        if (rest == "off")
        {
            s_twice.on = false;
            if (!s_twice.second)
                return yes(text("%zu steps", s_twice.steps.size()));
            if (s_twice.insideParts >= 0)
                std::fprintf(stderr, "ror15twice what one doesn't see parts at step %d: %s\n", s_twice.insideParts, s_twice.insideWhat.c_str());
            if (s_twice.bonesPart >= 0)
                std::fprintf(stderr, "ror15twice bones part at step %d: %s\n", s_twice.bonesPart, s_twice.bonesWhat.c_str());
            if (s_twice.at != s_twice.steps.size() && s_twice.parts < 0)        /* one of them was longer */
                s_twice.parts = (int)std::min(s_twice.at, s_twice.steps.size());
            return yes(s_twice.parts < 0 ? text("the same, %zu steps", s_twice.at) : text("the same until step %d of %zu, then %.2f cm apart at most; first %s", s_twice.parts, s_twice.steps.size(), s_twice.most, s_twice.what.c_str()));
        }
        if (rest != "first" && rest != "second")
            return no("twice first|second, and twice off after each");
        s_twice.on = true;
        s_twice.second = rest == "second";
        if (!s_twice.second)
            s_twice.steps.clear(), s_twice.inside.clear(), s_twice.bones.clear();
        s_twice.at = 0, s_twice.parts = s_twice.insideParts = s_twice.bonesPart = -1, s_twice.most = 0.0f;
        s_twice.what = "one of them was longer";
        return yes();
    }
    if (verb == "world")
    {
        Facts all = facts();
        world::facts(&all);
        for (const auto &[name, value] : all)
            *more += "  " + name + " is " + value + "\n";
        return yes();
    }
    if (verb == "facts")
    {
        for (const auto &[name, value] : facts())
            if (name.compare(0, rest.size(), rest) == 0)
                *more += "  " + name + " is " + value + "\n";
        return yes();
    }
    if (verb == "close")
    {
        in >> s_close.what;
        if (s_close.what == "watch")            /* PART DEGREES CM: what the watcher saw deepest in her, from outside of her, at the place where the way out is shortest */
        {
            std::string part;
            float       out[3];
            in >> part >> s_close.degrees >> s_close.away;
            if (!witness::spot(part, s_close.at, out))
            {
                s_close.what = "off";
                return no("close watch right|left|held|across DEGREES CM, while it is in her");
            }
            const float way[3] = { out[0] - s_close.at[0], out[1] - s_close.at[1], out[2] - s_close.at[2] }, far = std::max(std::hypot(way[0], way[1], way[2]), 1e-3f);
            s_close.from = std::hypot(way[0], way[2]) > 0.2f * far ? std::atan2(way[0], way[2]) : her().m_actor->m_rotate[1];
            s_close.up = std::clamp(-way[1] / far * s_close.away, -0.3f * s_close.away, 0.9f * s_close.away) + 0.15f * s_close.away;
            std::copy_n(out, 3, s_close.at);
            s_close.what = "at";
            return yes();
        }
        if (s_close.what == "at")               /* a place of the room: 0 degrees is where the camera is now */
        {
            const float *eye = viewAt();
            in >> s_close.at[0] >> s_close.at[1] >> s_close.at[2];
            s_close.from = std::atan2(eye[0] - s_close.at[0], eye[2] - s_close.at[2]);
            for (int i = 0; i < 3; i++)         /* a little off the wall it lies on */
                s_close.at[i] += (eye[i] - s_close.at[i]) * std::min(1.0f, 4.0f / std::max(1.0f, std::hypot(eye[0] - s_close.at[0], eye[1] - s_close.at[1], eye[2] - s_close.at[2])));
        }
        in >> s_close.degrees >> s_close.up >> s_close.away;
        if (s_close.what == "at")               /* and never behind another wall */
        {
            const float way = s_close.from + s_close.degrees / 57.2958f, far = std::hypot(s_close.away, s_close.up);
            const float to[3] = { std::sin(way) * s_close.away / far, -s_close.up / far, std::cos(way) * s_close.away / far };
            if (const furnish::Hit wall = furnish::look(s_close.at, to); far > 1.0f && wall.kind != furnish::Hit::NOTHING && wall.far < far + 10.0f)
            {
                const float less = std::max(0.1f, (wall.far - 10.0f) / far);
                s_close.up *= less;
                s_close.away *= less;
            }
        }
        return yes();
    }
    if (verb == "keys")
    {
        std::string how;
        in >> how;
        if (how == "caps")                  /* the key itself */
        {
            if (steps == 0)
            {
                SDL_Event e = {};
                e.type = SDL_EVENT_KEY_DOWN;
                e.key.scancode = SDL_SCANCODE_CAPSLOCK, e.key.key = SDLK_CAPSLOCK, e.key.down = true;
                SDL_PushEvent(&e);
                e.type = SDL_EVENT_KEY_UP, e.key.down = false;
                SDL_PushEvent(&e);
            }
            return steps < 3 ? NOT_YET : yes();
        }
        look::walks(how == "walk");
        return yes();
    }
    if (verb == "f9")
    {
        controls::shows();
        return yes();
    }
    if (verb == "device")                   /* "device keys", "device pad": somebody presses something there that the game doesn't know */
    {
        std::string how;
        in >> how;
        if (how != "keys" && how != "pad")
            return no("device keys, or device pad");
        if (steps == 0)
        {
            SDL_Event e = {};
            e.type = how == "keys" ? SDL_EVENT_KEY_DOWN : SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            if (how == "keys")
                e.key.scancode = SDL_SCANCODE_KP_0, e.key.down = true;
            else
                e.gbutton.button = SDL_GAMEPAD_BUTTON_MISC1, e.gbutton.down = true;
            SDL_PushEvent(&e);
        }
        return look::withPad() == (how == "pad") ? yes() : steps > 90 ? no("the game didn't notice") : NOT_YET;
    }
    if (verb == "key")                      /* CROSS J: that key does it from now on, as if the player had changed it; "room" gives it back */
    {
        static const std::map<std::string, int> KEYS = { { "CROSS", controls::CROSS }, { "CIRCLE", controls::CIRCLE }, { "SQUARE", controls::SQUARE }, { "TRIANGLE", controls::TRIANGLE } };
        std::string button, name;
        in >> button >> name;
        const SDL_Scancode code = SDL_GetScancodeFromName(name.c_str());
        RosePan_InputButtonBinding is;
        if (!KEYS.contains(button) || code == SDL_SCANCODE_UNKNOWN || !RosePan_InputGetButtonBinding(KEYS.at(button), &is))
            return no("key CROSS|CIRCLE|SQUARE|TRIANGLE and the name of a key");
        s_keys.try_emplace(KEYS.at(button), is);
        for (RosePan_InputSource &src : is.src)
            if (src.kind == ROSEPAN_SRC_KEY)
                src.code = (int)code;
        RosePan_InputSetButtonBinding(KEYS.at(button), &is);
        return yes();
    }
    if (verb == "look")                     /* degrees to the right, and down */
    {
        float right = 0.0f, down = 0.0f;
        in >> right >> down;
        look::turn(right / 57.2958f, down / 57.2958f);
        return yes();
    }
    if (verb == "act")                      /* to look at a move: named as the game does it, without pc_ and __x */
    {
        std::string name;
        float       speed = 1.0f;
        in >> name >> speed;
        if (!alive() || her().changeMotion(speed / 60.0f, name.c_str(), 0, nullptr, -1) < 0)
            return no("she has no move called " + name);
        return yes();
    }
    if (verb == "moves")
    {
        DogActor *she = her().m_actor;
        std::string part;
        in >> part;
        for (int i = 0; she != nullptr && i < she->m_max_motion; i++)
            if (const char *name = she->m_motion_data[i].m_i3m_root != nullptr ? she->getMotionName(i) : nullptr; name != nullptr && std::strstr(name, part.c_str()) != nullptr)
                *more += text("  %d %s %.2f\n", i, name, she->getMotionLength(i));
        return yes();
    }
    if (verb == "told")
    {
        const auto &all = debug::happened();
        for (std::size_t gone = debug::happenedEver() - all.size(), i = s_toldBefore > gone ? std::min(s_toldBefore - gone, all.size()) : 0; i < all.size(); i++)
            *more += text("  %.1f s: ", (double)(all[i].frame - s_roomStep) / 30.0) + all[i].text + (all[i].times > 1 ? text(" (%d times)", all[i].times) : "") + "\n";
        return yes();
    }
    if (verb == "seams")                    /* on: how far the parts of a figure come apart between two steps, from now on. Only pictures that are drawn count: film something */
    {
        RosePan_RendererMeasureSeams(rest != "off");
        return yes();
    }
    if (verb == "mark")
    {
        mark();
        s_marked = facts();
        return yes();
    }
    if (verb == "profile")
    {
        if (rest == "on")
            profileStart();
        else
            *more += profileEnd();
        return yes();
    }
    if (verb == "stage")
    {
        if (!alive())
            return no("she isn't there");
        stage(in);
        return yes();
    }
    if (verb == "outfit")                       /* outfit dress 2: so many further; also hair, sleeves, shoes, brown */
    {
        std::string piece;
        int         by = 1;
        in >> piece >> by;
        for (int p = 0; p < outfits::PIECES; p++)
            if (std::string one = outfits::name((outfits::Piece)p); (one[0] = (char)std::tolower(one[0])) != 0 && one == piece)
                return outfits::change((outfits::Piece)p, by) ? yes() : no("she can't change now");
        return no("dress, hair, sleeves, shoes or brown");
    }
    if (verb == "note")
        return yes();
    return no("I don't know \"" + verb + "\"");
}

/* ---- the socket ---- */

#if defined(__linux__)
void reply(int client, const std::string &words)
{
    for (std::size_t at = 0; at < words.size();)
    {
        const ssize_t n = send(client, words.data() + at, words.size() - at, MSG_NOSIGNAL);
        if (n <= 0)
            return;
        at += (std::size_t)n;
    }
}

/* One at a time: it sends all its lines, gets an answer for each, and leaves. */
void listens(int door)
{
    for (;;)
    {
        const int client = accept(door, nullptr, nullptr);
        if (client < 0)
            continue;
        std::string all;
        char        part[4096];
        for (ssize_t n; (n = read(client, part, sizeof(part))) > 0;)
        {
            all.append(part, (std::size_t)n);
            for (std::size_t end; (end = all.find('\n')) != all.npos; all.erase(0, end + 1))
            {
                const std::lock_guard<std::mutex> guard(s_lock);
                s_lines.push_back({ all.substr(0, end), client });
                s_came.notify_one();
            }
        }
        {
            const std::lock_guard<std::mutex> guard(s_lock);
            s_left = client;
        }
        for (bool waits = true; waits;)     /* the game closes it: it may be answering just now */
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            const std::lock_guard<std::mutex> guard(s_lock);
            waits = s_left == client;
        }
        close(client);
    }
}

bool opens()
{
    const char *const path = std::getenv("ROR15_ASK");
    sockaddr_un       at = {};
    if (path == nullptr || std::strlen(path) >= sizeof(at.sun_path))
        return false;
    at.sun_family = AF_UNIX;
    std::strcpy(at.sun_path, path);
    unlink(path);
    const int door = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (door < 0 || bind(door, (const sockaddr *)&at, sizeof(at)) != 0 || listen(door, 4) != 0)
    {
        std::fprintf(stderr, "ror15ask can't listen at %s\n", path);
        return false;
    }
    std::thread(listens, door).detach();
    return true;
}
#else
void reply(int, const std::string &) {}
bool opens() { return false; }
#endif
} // namespace

std::map<std::string, std::string> askFacts()
{
    return facts();
}

/* An order from inside, of a test that clicks in the windows as well (ui/hand.cpp). */
void askFromInside(const std::string &order)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    s_lines.push_back({ order, -1 });
    s_insideDone = false;
    s_came.notify_all();
}

bool askInsideDone(bool *good, std::string *answer)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    *good = s_insideGood;
    *answer = s_insideAnswer;
    return s_insideDone;
}

double askClock()
{
    return s_open ? (double)s_clock / 30.0 : -1.0;
}

bool askHurries()
{
    return s_fast && s_busy && !s_looks && (s_film.empty() || !RosePan_RendererKeepsPicture());        /* a picture under way has to be drawn */
}

unsigned askLeadNumber()
{
    return s_leadNumber;
}

const std::string &askLeads()
{
    return s_leads;
}

bool askPad(unsigned char *stick_x, unsigned char *stick_y, unsigned *all)
{
    if (!s_open)
        return false;
    *all |= s_held | s_pressed;
    if (s_wayPush != 0.0f && her().m_scene != nullptr)
        steer(s_way, s_wayPush, s_hold);
    const float *push = s_push[0] != 0.0f || s_push[1] != 0.0f ? s_push : s_hold;
    if (push[0] != 0.0f || push[1] != 0.0f)
    {
        *stick_x = (unsigned char)std::clamp(127.5f + push[0] * 127.5f, 0.0f, 255.0f);
        *stick_y = (unsigned char)std::clamp(127.5f + push[1] * 127.5f, 0.0f, 255.0f);
    }
    return true;
}

void askRight(unsigned char *stick_x, unsigned char *stick_y)
{
    if (!s_open || (s_right[0] == 0.0f && s_right[1] == 0.0f))
        return;
    *stick_x = (unsigned char)std::clamp(127.5f + s_right[0] * 127.5f, 0.0f, 255.0f);
    *stick_y = (unsigned char)std::clamp(127.5f + s_right[1] * 127.5f, 0.0f, 255.0f);
}

bool askHolds()
{
    return s_holds;
}

/* Pieces of memory of every small size, written full and given back: the next ones who ask for some get these. 0x7e in all four bytes is a number with 37 noughts. */
void litter()
{
    std::vector<std::vector<unsigned char>> all;
    for (std::size_t size = 24; size <= 1024; size += 16)
        for (int i = 0; i < 24; i++)
            all.emplace_back(size, (unsigned char)0x7e);
}

/* "watch at": what is asked for at this very step, before the line of the test goes on as if nothing had been. False: it isn't ready yet, and the game stands for it. */
bool between()
{
    static std::string s_now;
    static int         s_its, s_itsWaited;
    static long        s_itsBegan;
    for (;;)
    {
        if (s_now.empty())
        {
            s_now = witness::due(s_clock - s_began);
            s_its = s_itsWaited = 0, s_itsBegan = s_clock;
        }
        if (s_now.empty())
            return true;
        s_looks = s_now.compare(0, 8, "picture ") == 0;
        std::string more, answer = s_answer;
        std::swap(s_phase, s_its), std::swap(s_waited, s_itsWaited), std::swap(s_began, s_itsBegan);
        const Done done = run(s_now, &more);
        std::swap(s_phase, s_its), std::swap(s_waited, s_itsWaited), std::swap(s_began, s_itsBegan);
        std::swap(s_answer, answer);
        if (done == NOT_YET)
            return false;
        std::fprintf(stderr, "ror15between %s: %s %s\n", done == YES ? "ok" : "no", s_now.c_str(), answer.c_str());
        s_now.clear();
    }
}

bool askTick()
{
    s_holds = false;
    static const bool        s_dice = std::getenv("ROR15_DICE") != nullptr;
    if (s_dice && s_busy)                   /* does a test go the same way each time? The state of the dice at every step */
        std::fprintf(stderr, "ror15dice %ld %08x\n", s_clock - s_roomBegan, g_utl_rand_seed);
    if (s_litter && s_busy)
        litter();
    if (s_trace && s_busy)
        traceStep();
    if (s_twice.on && s_busy && alive())
        twiceStep();
    if (s_memoryAt < s_memorySteps && s_busy && alive())
        keepMemory(s_memoryFile + text(".%03d", ++s_memoryAt));
    static bool              s_first = true, s_fresh = true, s_went;
    static Clock::time_point s_last = Clock::now();
    static const double      s_patience = std::getenv("ROR15_ASK_PATIENCE") != nullptr ? std::atof(std::getenv("ROR15_ASK_PATIENCE")) : 900.0;
    if (s_first)
    {
        s_open = opens();
        s_first = false;
    }
    if (!s_open)
        return false;
    for (;;)
    {
        Line line;
        {
            const std::lock_guard<std::mutex> guard(s_lock);
            if (s_lines.empty())
            {
                if (s_left >= 0)            /* it sent everything, has every answer, and left */
                    s_left = -1;
                break;
            }
            line = s_lines.front();
        }
        const std::string words = trimmed(line.text);
        if (s_fresh)
        {
            s_began = s_clock;
            s_phase = 0;
            s_answer.clear();
            s_fresh = false;
            std::fprintf(stderr, "ror15ask %ld %s\n", s_began, words.c_str());
            if (witness::on() && words.compare(0, 6, "watch ") != 0)
                witness::order(words);
        }
        s_busy = true;
        s_looks = words.compare(0, 8, "picture ") == 0 || words.compare(0, 6, "strip ") == 0;       /* it has to be drawn */
        s_last = Clock::now();
        s_holds = !s_film.empty() && s_filmEvery == 1 && RosePan_RendererKeepsPicture();
        if ((words.compare(0, 6, "strip ") == 0 || s_holds) && RosePan_RendererKeepsPicture())       /* a film of every step: the next one waits for its picture */
            return true;
        if (witness::on() && !between())
            return true;
        std::string more;
        const Done  done = words.empty() || words[0] == '#' ? yes() : run(words, &more);
        if (done == NOT_YET)
        {
            s_went = true;
            if (!passes(words.substr(0, words.find(' '))))
                return true;
            witness::step(s_clock - s_began, s_clock - s_roomBegan);
            s_clock++;
            s_menuDark = g_magSystem.m_scene.m_menu_id != -1 && (s_menuDark || g_magSystem.m_scene.getFadeState() != 5);
            RosePan_VoiceFilmStep();
            films(words);
            static float s_was[2], s_wayWas;
            if (float way = 0.0f; viewRotY(&way))
            {
                s_turned += std::fabs(std::remainder(way - s_wayWas, 6.2831853f)) * 57.2958f;
                s_wayWas = way;
            }
            if (alive())
            {
                const float *at = her().m_actor->m_trans;
                s_pace = std::hypot(at[0] - s_was[0], at[2] - s_was[1]);
                s_was[0] = at[0];
                s_was[1] = at[2];
            }
            return false;
        }
        if (done == NO)
            std::fprintf(stderr, "ror15ask no: %s\n", s_answer.c_str());
        reply(line.client, more + (done == YES ? "ok" : "no") + (s_answer.empty() ? "" : " ") + s_answer + "\n");
        s_fresh = true;
        s_pressed = 0;
        s_push[0] = s_push[1] = 0.0f;
        const std::lock_guard<std::mutex> guard(s_lock);
        if (line.client < 0)
            s_insideDone = true, s_insideGood = done == YES, s_insideAnswer = more + s_answer;
        s_lines.pop_front();
        if (done == NO && words.compare(0, 5, "room ") == 0)        /* the rest would only fail as well */
            while (!s_lines.empty() && s_lines.front().client == line.client)
            {
                reply(line.client, "no skipped\n");
                s_lines.pop_front();
            }
    }
    s_busy = false;
    if (!s_went && g_magSystem.m_scene.m_menu_id != 0x10005)        /* it starts up: to the title */
        return false;
    const double alone = std::chrono::duration<double>(Clock::now() - s_last).count();
    if (alone > s_patience)
    {
        std::fprintf(stderr, "ror15ask nobody asked for %.0f s: it closes\n", alone);
#if defined(__linux__)
        kill(getpid(), SIGTERM);        /* to the whole program: SDL closes this thread to it */
#endif
    }
    std::unique_lock<std::mutex> guard(s_lock);     /* it rests: nearly no work for the PC, and awake at once when somebody asks */
    s_came.wait_for(guard, std::chrono::milliseconds(alone > 3.0 ? 1000 : 3), [] { return !s_lines.empty(); });
    return true;
}
bool askStage(float *eye, float *at)
{
    const DogActor *she = alive() ? her().m_actor : acts::figure();
    if (!s_open || !s_stage.on || she == nullptr)
        return false;
    std::copy_n(s_stage.eye, 3, eye);
    std::copy_n(s_stage.at, 3, at);
    if (s_stage.follows)
        for (int i = 0; i < 2; i++)
        {
            const float gone = she->m_trans[i * 2] - s_stage.from[i];
            eye[i * 2] += gone;
            at[i * 2] += gone;
        }
    return true;
}

bool askClose(DogActor *she, float *eye, float *at)
{
    static const struct { const char *what, *node; } PIECES[] = { { "head", "Bip01 Head" }, { "chest", "Bip01 Spine1" }, { "r_hand", "b_fg_r" }, { "l_hand", "b_fg_l" }, { "feet", "Bip01 R Foot" }, { "hip", "Bip01 Pelvis" } };
    if (!s_open || s_close.what.empty() || s_close.what == "off")
        return false;
    if (s_close.what == "at")
    {
        const float way = s_close.from + s_close.degrees / 57.2958f;
        std::copy_n(s_close.at, 3, at);
        eye[0] = at[0] + std::sin(way) * s_close.away;
        eye[1] = at[1] - s_close.up;
        eye[2] = at[2] + std::cos(way) * s_close.away;
        return true;
    }
    for (const auto &piece : PIECES)
        if (const int node = s_close.what == piece.what ? she->getNodeIndexByName(piece.node) : -1; node >= 0)
        {
            float spot[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
            she->getNodeWorldPos(spot, node);
            const float way = she->m_rotate[1] + s_close.degrees / 57.2958f;
            std::copy_n(spot, 3, at);
            eye[0] = spot[0] + std::sin(way) * s_close.away;
            eye[1] = spot[1] - s_close.up;
            eye[2] = spot[2] + std::cos(way) * s_close.away;
            return true;
        }
    return false;
}
} // namespace ror15
