/* Textures of the same name in two rooms (no ROM counterpart). The game knows its textures by their names, and has one room in its memory at a time: two rooms may
 * use one name for two pictures, the ground by moonlight here and the same ground in the shade there. With the next room beside this one it got the pictures of
 * this one, and changed its colours in the moment she was in it. */
#pragma once

struct BedPfh;
struct DogTexInfo;
struct I3rRoot;

namespace ror15::twins
{
/* As long as one of these is there, a room that is loaded is a second one beside hers. */
class Beside
{
public:
    Beside();
    ~Beside();
    Beside(const Beside &) = delete;
    Beside &operator=(const Beside &) = delete;
};
bool asks();
void renames(const DogTexInfo &has, const BedPfh &textures, I3rRoot *model);     /* names in it that stand for another picture already become names of its own */

/* The sky turns slowly, and every room begins it anew: with two rooms under one sky the clouds jumped at the gate. They go on where they were when it is the same sky. */
void skyGoes(const float (*nodes)[4][4], const float *spins, int count);
void skyComes(float (*nodes)[4][4], const float *spins, int count);
} // namespace ror15::twins
