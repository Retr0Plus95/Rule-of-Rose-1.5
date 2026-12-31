#pragma once
/* A fight of the story that a script begins once and waits for: loaded in the middle of it, he comes in again and the script waits again (fightagain.cpp). */
namespace ror15::fights
{
void     setBack(int chapter, int room);        /* right after a save was read: is it one from inside such a fight? Then the story is where it was before he came */
void     arrived();                             /* she stands in the room */
void     step();
bool     comes();                               /* his entrance is being played, unseen */
bool     knows(int chapter, int room);          /* a room with a fight of ours to begin again: its saves stay as they are */
unsigned who();                                 /* the one it is about, for his place and his life; 0: nobody */
}
