#pragma once
/* So that a test goes the same way each time (holds.cpp). holdEnemies (ror15.h): they stand there and decide nothing. */
namespace ror15
{
void standEnemies(bool on);     /* nothing of theirs goes on at all: a room or their models come from the disc, in more or fewer steps */
bool enemiesStand();
bool voiceGoes(const int &se);  /* is this voice of an enemy still to be heard? The number itself, where he keeps it: that is how a test knows whose it is */
int  voiceCame(int se);         /* the number playSE gave it: in a test one that found no free place goes on all the same, unheard */
void loseSounds(int seed);      /* for tests: half of all sounds find no free place, other ones with another seed; 0: none is lost. What happens must not hang on it */
bool soundLost();               /* is this one of them? */
}
