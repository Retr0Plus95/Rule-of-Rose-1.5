/* The lamp over the desk in the Sick Bay can be put out (design/chapter-one.md, "Four more pieces"; no ROM counterpart). Cross puts it out, and lights it again. In the dark the boys see little
 * more than half as far in that room; and when his round brings him there, the one who seeks goes to it and lights it (hide.cpp). It is kept in the save (soothes::LAMP_OUT).
 *
 * On people and on what stands loose in the room it shines as a lamp of the game. But on the room itself its light was painted, corner by corner, together with the moon's. lamp.cpp takes the two
 * apart again. */
#pragma once

#include <map>
#include <sstream>
#include <string>

struct I3rRoot;

namespace ror15::lamp
{
constexpr int ROOM = 195;

bool        on();                                               /* the switch */
bool        out();                                              /* it is out now */
void        puts(bool out, const char *who);                    /* and that can be heard */
const char *reads(const char *text);                            /* the paper under it, as in 2006: she reads it once, and from then on Cross is for the lamp. nullptr: it isn't that text */
const float *at();                                              /* X Y Z in the room, cm */
const float *from();                                            /* X Z: where he stands to light it */
float       sight(int room);                                    /* so many times as far they see in there */

void        clears();                                           /* the file is read again (hide.txt) */
bool        reads(const std::string &kind, std::istringstream &in);
void        step(bool there);                                   /* every step; there: it is that chapter, and hide and seek is on */
bool        sees(float *at);
bool        pad(unsigned char *six);
bool        order(std::istringstream &in, std::string *more);   /* tests: lamp out | lit | read | unread */
void        facts(std::map<std::string, std::string> *f);

/* ---- the picture (rosepan_i3dmesh.cpp) ---- */
enum Kind { NOTHING, LIT, DESK, GLOWS, CABINET };               /* what its light does to a material of the room, or of the small cabinet beside the window */
float       gone(const I3rRoot *root);                          /* of this model: how much of the lamp's light is taken out of it, 0 to 1. 0 for every other room */
Kind        kind(int material);                                 /* of the model that gone() was asked about last */
void        dims(Kind kind, const float at[3], float colour[3], float gone);      /* one corner of it; at: in the room (of a cabinet: in itself) */

/* Around the drawing of one picture: the lamp that shines on her, on him and on the cabinet. */
class Light
{
public:
    Light();
    ~Light();
    Light(const Light &) = delete;
    Light &operator=(const Light &) = delete;

private:
    float *m_at = nullptr, m_was[3] = {};
};
} // namespace ror15::lamp
