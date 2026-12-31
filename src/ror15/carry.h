/* What she holds, and her own body beside it. Its shape in her hand, and how far it has to go to be out of her, is what acts.cpp asks for. The rest
 * is for tests, since mark(): is it in her, and are both hands on it? Measured only after "her measured on", on the points of both models as they
 * are drawn, in every step and every view. */
#pragma once

#include <array>
#include <string>
#include <vector>

struct DogActor;
struct DogModel;

namespace ror15::carry
{
struct Thing                                    /* all of it in the space of the bone it hangs on */
{
    std::vector<std::array<float, 3>> points;
    std::array<float, 3>              axis, middle;     /* the handle: which way its tip is, and where it goes through her right palm */
    float                             butt = 0.0f;      /* cm of it behind her palm */
};
const Thing *thing(DogActor *her, const float *palm, const float *up);      /* her right palm and the side of her thumb, in that space; nullptr: she holds nothing, or it hasn't been drawn yet */

void         edgeFirst(const DogModel *thing, const DogModel *holder, float *local, bool fresh);       /* as it is hung into her hand (fresh: just now, as the disc says): turned round its handle, so that its edge goes first in a blow */
void         fitted(const DogModel *thing, const DogModel *holder, float *local, bool fresh);          /* and as large as fits her */
float        fits(int item);                    /* so large is a thing of hers, 1 as on the disc: for where one lies on the floor */
bool         comes(DogActor *her);              /* she has a weapon, and its figure isn't in her hand yet */
void         anew();                            /* where its handle is, is looked up anew: it was measured in the step it came, a hair another way each time */

bool         countsAsHung(DogModel *thing, bool hung);             /* for the step of a blow: a sickle as the disc hangs it, and back; false: nothing was changed */

struct Shell                                    /* her body without her arms, seen from one side: how far it comes out there, in cells of 2 cm */
{
    static constexpr int WIDE = 40, HIGH = 90;
    float                middle[3], to[3], side[3];
    float                over = 1.0e6f, under = 1.0e6f;       /* cm over and under the middle that anybody asks for: what lies beyond isn't looked at */
    float                front[HIGH][WIDE], back[HIGH][WIDE];
};
void  shell(DogActor *her, const float *middle, const float *to, Shell *out);   /* to: from which side, level and one long; her bones as they are in m_mat_model */
void  shells(DogActor *her, const float *middle, const float *const *to, Shell *const *out, int count);        /* several ways at once, for the price of one */
float inside(const Shell &shell, const float *p, float more, bool other = false);                   /* so far that point has to come out that way, and `more` cm further; 0: it is outside. other: out on the other side */

/* For the watcher (witness.h): the same measure without "her measured on". It only looks, turns nothing round and remembers for itself, so that no test goes another way by it. */
struct Within
{
    float                deep = 0.0f;           /* cm; 0: it is outside */
    int                  bone = -1;             /* of her body, nearest to it */
    std::array<float, 3> at = {}, out = {};     /* that point, and the nearest one of her skin or cloth, in the room */
    bool                 open = false;          /* none of her body lies between the camera and there */
};
enum Eyes { RIGHT, LEFT, HELD, ACROSS, RIGHT_SLEEVE, LEFT_SLEEVE, LEG, EYES };          /* the middle of an arm; what she holds; that in her own arms; the outside of a forearm; a leg through her dress */
void        drawn(DogActor *her, const float *nodes);       /* she is being drawn: only written down, it costs nothing */
bool        within(Within (&out)[EYES], bool *was);         /* as she was drawn last. was: she was drawn since the last time */
float       longNow();                                      /* what she holds, from one end to the other, as large as it hangs in her hand, cm; 0: nothing. It costs next to nothing */
bool        tipNow(float *at);                              /* and that end of it that is further from her hand, in the room */
const char *boneName(int bone);

void        measure(bool on);
void        look(DogActor *her, const float *nodes);
void        mark();
float       in();                               /* how deep it was in her trunk, her legs, her head or her clothes, at most, cm */
int         steps();                            /* steps in which it was more than DEEP in there */
float       arm();                              /* the same for her arms, without her hands */
int         armSteps();
float       hand();                             /* how far her left palm was from what is held with both hands, at most, cm */
int         handSteps();                        /* steps in which that was more than AWAY */
float       skin();                             /* the skin of her own hands in her body, cm, and which finger */
const char *skinWhere();
int         seen();                             /* steps that were measured */
std::string  lieWay();                          /* in the last step: which way its tip and its edge are, degrees above level and round from ahead (to the right: more), and how far that end stands out */
float        strikes();                         /* how far its edge was beside the way it went while a blow counted, degrees; -1: no blow */
float        strikesTurn();                    /* so far it would have to be turned round its handle for its edge to go first, degrees, with a sign */
float        limb();                             /* how deep the middle of an arm was in her trunk, her legs or her clothes, at most, cm. With empty hands too */
int          limbSteps();                       /* steps in which that was more than DEEP */
std::string  limbWhere();
float        longest();                         /* from one end of what she holds to the other, as it is drawn, cm; 0: nothing */
float        longest(int no);                   /* the same of any figure in the room */
std::string where();                            /* the deepest place: which bone, how deep, in which step and state */
} // namespace ror15::carry
