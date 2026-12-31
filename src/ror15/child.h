/* A child of the disc, walking about in a room by its own moves (child.cpp, no ROM counterpart). It is a figure of the scene and nothing else: the game's
 * lists of people don't have it, so no weapon, no blow and no lock ever finds it, and no save keeps it. Its own mind has it: hide.cpp. */
#pragma once

#include <array>
#include <string>
#include <vector>

struct DogActor;

namespace ror15::child
{
/* PEEKS, CLOSES: behind a door that stands ajar, and shutting it. LAUGHS: at her. SITS, CRIES, RISES: down on its heels, its face in its hands on and on, and up again; only Olivia has those.
 * ACTS: any other move of its own, by its name (acts). ASKS: its hand is out, and stays so; TAKES, after that: it looks at what lies in it now. Both are Nicholas' */
enum Does { STANDS, WALKS, RUNS, TURNS, LOOKS, STARTLED, PEEKS, CLOSES, LAUGHS, CRIES, SITS, RISES, ASKS, TAKES, ACTS };

class Body
{
public:
    bool      comes(const std::string &name, const float *at, float facing);       /* its figure from the disc; false: there is none, or no room for it */
    void      stand(const float *at, float facing);         /* right there, from one moment to the next */
    void      goes();                                       /* and it is gone. Also before the room goes */
    bool      there() const;
    void      hides(bool on);

    void      way(std::vector<std::array<float, 3>> points, bool run);      /* along these; there it stands */
    void      stands();
    void      turns(float heading);                         /* on the spot, with its feet */
    void      plays(Does what);                             /* LOOKS or STARTLED: once, then it stands. SITS: then it cries */
    bool      can(const std::string &move) const;           /* it has this move of its own: "look" is nic02_look for nic02 */
    bool      acts(const std::string &move, bool loops);    /* once, then it stands; or on and on. false: it has none */
    void      pace(float walk, float run, float quick) { m_walk = walk, m_run = run, m_quick = quick; }        /* times the speed of its moves on the disc; quick: of turning round */
    float     faces();                                      /* where its face points, as it was drawn last; its heading without a figure: for tests */
    void      learns(const Body *from) { m_teacher = from; }        /* a move it doesn't have it does as this one does (SITS, CRIES, RISES), as long as that one is there too, seen or not */
    void      looksAt(const float *place);                  /* its eyes go there, as far as a neck turns; nullptr: straight on */
    bool      met() const { return m_held >= HELD; }        /* behind the door: its look has found her */
    void      step();                                       /* every step of the game */

    Does      does() const { return m_does; }
    bool      done() const { return m_does == STANDS; }     /* there, turned round, looked round */
    float     left() const;                                 /* cm of its way */
    const float *at() const { return m_at; }
    float     heading() const { return m_heading; }
    bool      head(float *out) const;                       /* where its head is, in the world */
    bool      hand(float *out) const;                       /* and its left hand */
    DogActor *actor() const;
    float     slip() const { return m_steps > 0 ? m_slip / (float)m_steps : 0.0f; }     /* for tests: cm a step that the foot on the floor slides, on average */
    float     speed() const { return m_speed; }             /* cm a second */
    int       treads() const { return m_treads; }           /* how often a foot of it has come down */

private:
    static constexpr int HELD = 14;                         /* steps until its head has come to rest */
    void      moves(Does what, const char *name, float speed);
    void      turn(float to, float most);
    void      feet();
    void      gazes();
    void      lends();

    int       m_no = -1, m_id = -1;
    std::string m_name;
    float     m_at[4] = {}, m_heading = 0.0f, m_to = 0.0f, m_walk = 1.0f, m_run = 1.0f, m_quick = 1.0f, m_speed = 0.0f;
    Does      m_does = STANDS;
    std::vector<std::array<float, 3>> m_way;
    std::size_t m_next = 0;
    bool      m_runs = false, m_ends = false, m_onAndOn = false;
    float     m_look[3] = {}, m_posed = 0.0f;
    int       m_held = -1;                                  /* so long its look has rested on her; -1: it doesn't */
    bool      m_looks = false;
    int       m_since = 0, m_steps = 0, m_foot = -1, m_treads = 0, m_trod = 0;
    float     m_slip = 0.0f, m_lowest = 100.0f, m_was[2][3] = {};
    const Body *m_teacher = nullptr;
    float     m_lentSpeed = 0.0f, m_lentLong = 0.0f;        /* seconds of that move in a step; how long it is */
    bool      m_lent = false, m_lentLoops = false, m_lentOver = false;
};

void bend(DogActor *who, unsigned char *poses, int count);      /* its neck, before its pose of this step becomes matrices */
/* The same neck for a figure that isn't a child of ours: how far to the side and up it looks, from where it faces. */
void gaze(const DogActor *who, float yaw, float pitch, float heading);
std::vector<std::array<float, 3>> around();                    /* where every child of ours stands that can be seen in this room */
} // namespace ror15::child
