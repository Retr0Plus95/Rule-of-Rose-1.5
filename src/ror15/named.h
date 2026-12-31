#ifndef ROR15_NAMED_H
#define ROR15_NAMED_H

/* Names for things that never got one: the disc of 2006 has them in Japanese only, because she could never carry them. */
struct GamSysData;

namespace ror15::named
{
void given(GamSysData &data);                   /* the table of things has just been read */
int  without();                                 /* so many of the weapons one can try have no name one can read */
}

#endif
