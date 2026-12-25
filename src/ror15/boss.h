#pragma once

#include <vector>
/* The big enemies fight by our rules (boss.cpp). Hoffman, the first boss: chapter 3, room 36. */
class EmyMain;
struct MagLifePC;

namespace ror15::boss
{
bool  runs(EmyMain *emy);                       /* once a step: true, he is ours and has done his part of it */
bool  fights();                                 /* one of ours is in the room and alive */
bool  takes(unsigned oid, int damage);          /* her blow has landed: true, he takes it our way and nothing else happens */
int   hurts(unsigned oid, int damage);          /* what a blow of his costs her */
bool  avoids();                                 /* he can't get hold of her now: she dodges, or is safe for a moment */
float light();                                  /* times the light of the room */
void  gone(EmyMain *emy);
bool  ours(unsigned oid);
bool  isDown(unsigned oid);                     /* he has lost his balance, and the one finishing blow hasn't come yet */
bool  parried(unsigned oid);                    /* she has turned his blow aside. false: not one of ours */

struct Sign                                     /* for tests and for the pages */
{
    int         part = 0;                       /* 1 to 4; 0: no boss */
    const char *does = "";
    float       balance = 0.0f, breath = 0.0f;  /* 0 to 1. balance: 1, he goes down; breath: 0, he is worn out */
    int         since = 0;                      /* steps he has done it */
    int         comes = 0;                      /* of a blow: steps until his hand comes through, 0 or less: it is past */
    int         left = 0;                       /* steps his opening goes on */
    bool        lasts = true;                   /* no other blow follows this one */
};
Sign sign();

bool from(int part);                            /* he goes on from this part (1 to 4). false: no boss is here */
bool lead(MagLifePC &pc, unsigned *buttons, unsigned char *stick_x, unsigned char *stick_y);         /* tests: she plays him well (bosstest.cpp) */
bool leadCrowd(MagLifePC &pc, unsigned *buttons, unsigned char *stick_x, unsigned char *stick_y);    /* and against imps, pigs and goats, with the same mistakes */
void carries(const std::vector<int> &food);     /* what she has to eat, in percent of a whole life: she takes one when little is left */
void person(int errs, int blocks, unsigned seed);               /* or as people do: percent of his blows she answers wrongly, percent she blocks */
bool shows(EmyMain *emy);                       /* one move is being looked at: nothing else happens to him */
bool show(int motion, int type = -1);                          /* below 0: he goes on. false: nobody is there */
}
