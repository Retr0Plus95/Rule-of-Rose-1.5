#pragma once
/* When a blow counts, hers and theirs (hits.cpp). */
#include <vector>

struct UtlEnemyInfo;
struct MagLifePC;

namespace ror15::hits
{
constexpr float HAND = 7.0f;            /* cm, an imp's claw */

struct Bone                             /* a part of a body: thick around the line from a to b */
{
    float a[3], b[3], radius;
    int   node = -1;                    /* of the model */
};

/* Where somebody was touched last, by her weapon or by a blow at her. Nothing uses it for the damage yet: it is for the hurt parts to come. */
enum Part { NOWHERE, HEAD, CHEST, BELLY, ARM_L, ARM_R, LEG_L, LEG_R };
struct Touch
{
    int  node = -1, frame = -100000;    /* the limb's node in the model; when (m_frame) */
    Part part = NOWHERE;
    float way[3] = {};                  /* the way her weapon went there, cm in that step */
};
Touch       touched(unsigned oid);      /* her too, by her own oid */
void  sprays(unsigned oid, float *pos);         /* the blood comes from where he was touched just now; otherwise pos stays as 2006 has it */
const char *partName(Part part);        /* "head", "left arm" ... */
const char *partOf(unsigned oid, int node);                 /* the same, of that node of the body */

bool              on();                                     /* off: as in 2006 */
std::vector<Bone> body(int actor, float more);              /* every limb, as thick as the model is, and so much more */
std::vector<Bone> bodyOf(unsigned oid);                     /* as the blows see it: a little more for an enemy, a little less for her */

/* One step of her blow: where the weapon is now. Then for each enemy, how far the weapon passed from it: below 0 it touched. */
int   height(MagLifePC *pc, int weapon, int height);                                        /* how high a blow goes: low, at one that is bent down just now */
void  window(int weapon, int height, int combo, bool kick, float *from, float *to);         /* when her blow counts */
void  herWay(MagLifePC *pc, float *move);                   /* she steps into her blow, as far as the weapon needs */
void  herStep();
bool  stamps(unsigned oid, int height);                     /* one that lies there: her stamp counts */
void  aimShot(MagLifePC *pc, const float *from, float *dir, float *shake);         /* the gun: at the body as it is now, and steady */
int   shot(const float *from, const float *dir, float reach, const UtlEnemyInfo &e);          /* -1: as in 2006; else 0 or 1 */
float herGap(const UtlEnemyInfo &e, int *node = nullptr);
bool  herBlow(const UtlEnemyInfo &e);                       /* it touched, and no wall is between */

/* A blow at her. -1: not one of those it is for; else 0 or 1. */
int   theirBlow(unsigned oid, bool flat, unsigned target);
int   bossBlow(unsigned oid, float wide);                               /* asked each step of the blow: 1, it touches her now */
void  nearer(unsigned oid, float step, float until);         /* one step towards her, never through a wall and no nearer than this */
void  leaps(unsigned oid, int step, float reach);             /* each step of a leap to hold her: it aims at where she is, until it is in the air */
void  windUp(unsigned oid);                                 /* each step before the blow: it comes near enough */
void goesPast(unsigned oid, bool flat);                  /* this step of its blow would have touched her, had she not stepped away: she has dodged it */
float clawGap();                                            /* how far the last one was from her */
}
