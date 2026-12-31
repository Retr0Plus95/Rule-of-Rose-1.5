/* What was really drawn, step by step, for the last seconds before a mark (no ROM counterpart).
 *
 * Played again, the buttons of then can lead her another way: an enemy decides anew, a menu opens a step later. So nothing is guessed here. While somebody
 * plays, every figure of every step is written down as it was drawn, with all its bones, and the camera with it. It stays in memory, and only a mark takes it to the disc.
 * The film of a mark puts it all back: the hidden game plays the buttons, so that rooms, doors, lights and menus come by themselves, and before each step she and
 * everybody else are set to where they were, and in each picture they stand as they stood. From another view it is the same step, only the camera is another one. */
#pragma once

#include <functional>
#include <string>
#include <vector>

struct DogActor;
struct MagScene;

namespace ror15::truth
{
/* ---- while somebody plays ---- */
void reads(long read);                                  /* a step begins, and this is the number of the read of the pad that belongs to it */
void lets(const std::function<bool(long)> &needs);      /* what no mark would keep any more goes */
int  keep(const std::string &file, const std::vector<long> &reads);     /* the steps of these reads; the file is written beside the game. The answer: how many are known */
int  drawn(DogActor *who, int nodes);                   /* its bones are where they will be in the picture. The answer: is it drawn with bones? */

/* ---- the film ---- */
enum View { OWN = -1 };                                 /* the view it was played in; else one of feel.h */
bool shows(const std::string &file, int view);          /* for the next play of a mark. False: nothing was written down, so only the view is another one */
void ends();
bool films();                                           /* a mark is played for its film, whether anything was written down or not */
bool showing();                                         /* what was written down is put back now */
void to(int read);                                      /* the read that is played now, counted from the first one */

void stays(DogActor *who);                              /* it is drawn, and its shadow stands where it stands, whatever turned it meanwhile */

/* Around everything that chooses a camera: the picture is seen with other eyes, and the game doesn't know. */
class Eyes
{
public:
    explicit Eyes(MagScene *scene);
    ~Eyes();
    Eyes(const Eyes &) = delete;
    Eyes &operator=(const Eyes &) = delete;

private:
    int m_was = -1;                                     /* the view that was played; -1: it is that one */
};

/* After the last one that moves the camera: it is written down, or put where it was. */
class Picture
{
public:
    explicit Picture(MagScene *scene);
    ~Picture();
    Picture(const Picture &) = delete;
    Picture &operator=(const Picture &) = delete;

private:
    MagScene *m_scene;
    float     m_trans[4], m_rotate[4], m_angle;
    bool      m_put = false;
};

/* ---- for tests and the page of facts ---- */
struct Told
{
    float cost = 0.0f;                                  /* millionths of a second for each step, on the whole */
    float worst = 0.0f;                                 /* the most for one step */
    int   steps = 0, size = 0;                          /* that are kept now; KB of memory */
    float rounds = 0.0f;                                /* cm: so far a bone lies beside itself because it is written down shorter */
    float beside = 0.0f;                                /* cm: in the last film, the bone that was furthest from where it was then */
    int   misses = 0;                                   /* pictures of the last film that don't show what was written down */
    int   lacks = 0, shown = 0;                         /* figures the film couldn't show, over all steps; steps that were put back */
};
Told told();
} // namespace ror15::truth
