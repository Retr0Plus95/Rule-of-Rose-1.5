/* 1.5: a blow and what it does, hers and theirs. A header of its own: whoever works on the fights compiles a few files, not all. */
#pragma once

struct BedPad;
struct DogActor;
struct MagLifePC;
struct MagScene;

namespace ror15
{
/* Theirs (fair.cpp) */
float viewDown();                               /* how far down she looks in first person or over the shoulder, radians; 0 under the fixed cameras (ror15.cpp) */
void hurtHer(unsigned oid, int damage);              /* a hit has landed */
int hurtState(int state, int damage);           /* how she takes it: 1 staggers, 2 falls, below 0 runs on */
bool safeNow(const char *what);
void metHer(unsigned oid);                      /* its blow has met her weapon: that was its turn */

/* What a weapon has been through (cost.cpp). costStep: 0 as new, 1 worn, 2 badly worn, and there it stays. costRepair: for the save point, not used yet */
void costWears(int item, float blows);
int  costStep(int item);
void costRepair(int item);

/* Hers (stealth.cpp) */
int struck(unsigned oid, int damage);       // what a hit of hers does: more to one that hasn't noticed her

/* Bare hands and the grab (hands.cpp). handHeight: which of her moves this blow is; handStrength: 2 puts the enemy on the floor. */
void aimBlow(MagLifePC *pc, int combo);          /* turns her to the nearest one, and has her step in */
void stepIn(MagLifePC *pc, float *move);
int  handHeight(MagLifePC *pc, int combo, int height);
int  handStrength(MagLifePC *pc, unsigned oid);
bool kicking();                                  /* the blow under way is her kick at one that stands */
float handSpeed(const char *motion);
bool mayHit(unsigned oid, bool reacting);        /* once per blow; and one on the floor, though it still reacts to the last */
int  handDamage(unsigned oid, int damage);
bool lightEnemy(unsigned oid);                   /* one of the imps: small enough to be thrown */

/* What a hit feels like (impact.cpp): the world stands still for a blink, the camera shakes. blowLands: her blow, before the life is
 * taken; blowHurts: one of theirs. impactStands: asked once a step, whether it stands now. */
void blowLands(int damage, int left, int full);
void blowHurts(int damage, int full);
void jolts(float strength);                     /* the picture shakes, without a hit: 1 is a hard blow */
void standsStill(int steps);                    /* so many steps longer */
bool impactStands();
void wallJolts(float jolts, int buzzes);         /* her weapon against a wall */
int  impactStops();
void impactPad(BedPad *pad, bool still);                /* once a step: presses during a stop count when it goes on */
bool safeFrom(u_int oid);           /* nothing hurts her for a moment after a hit. Held by one she is only safe from that one (fair.cpp) */
void warns(u_int oid, int sound);   /* an enemy has begun a blow, and this sound says so: for the log (fair.cpp) */
int  safeLeft();                    /* frames nothing hits her any more (fair.cpp) */

class ShakeGuard
{
public:
    explicit ShakeGuard(MagScene *scene);
    ~ShakeGuard();
    ShakeGuard(const ShakeGuard &) = delete;
    ShakeGuard &operator=(const ShakeGuard &) = delete;

private:
    MagScene *m_scene = nullptr;    // set only while it shakes
    float     m_rotate[4] = {};
};
float loudest(const float *me, float *at, bool *hers, float hears = -1.0f, float wall = 1.6f);         /* the loudest noise somebody here can hear now, 0 to 1, and where it was. hers: she made it; hears: how well, -1: as the enemies do;
                                                             wall: so many times further off it seems behind one */
} // namespace ror15
