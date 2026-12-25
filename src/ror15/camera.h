/* The classic cameras, as the player sees them (classic.cpp). A header of its own, for the few who ask. */
#pragma once

namespace ror15::camera
{
int  cuts();                            /* that were seen, since the game began */
int  asked();                           /* cuts the game wanted: as many as there would have been in 2006 */
int  hidden();                                  /* steps in which one beside her was out of the classic picture */
void mark();                                    /* these three count from here */
bool held(float *yaw);                  /* the picture stays with the last camera although the game is already at the next: the way it looks */
bool leans();                           /* it has turned, widened or gone back, to show her or one beside her */
} // namespace ror15::camera
