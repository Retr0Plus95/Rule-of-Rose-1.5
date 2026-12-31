/* What is only painted (painted.cpp, no ROM counterpart). The walls of 2006 that stop her are coarser than the picture: a beam under a roof, a post, a pipe is in the
 * picture and in no wall. The camera of 2006 stood where none of them hid her. Ours goes after her, so it has to know them. */
#pragma once

struct MagScene;

namespace ror15::painted
{
/* How far the camera may be from her on its way from `from` to `to`, 0..1, before something painted hides her: `from` is in the middle of her, at the height of her eyes, `beside`
 * a unit to the right of the picture. 1: she is seen. A lamp or a rope before her hides nothing; it takes her head and most of the rest. */
float free(MagScene *scene, const float *from, const float *to, const float *beside);
int   hides(MagScene *scene, const float *from, const float *to, const float *beside);         /* of seven places on her, how many are behind something painted. For tests */
} // namespace ror15::painted
