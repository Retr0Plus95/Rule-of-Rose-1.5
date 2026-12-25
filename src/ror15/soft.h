/* Her pose goes softly from one move into the next (soft.cpp, switch soft_moves). A header of its own: only dogactor.cpp asks. */
#pragma once

struct DogActor;

namespace ror15
{
void softPose(DogActor *who, unsigned char *poses, int count);      /* the pose of this step, before it becomes matrices */
/* Somebody whose last pose is the one the model was made in ("pc_base", "dwf_base": arms spread, never meant to be seen). A new body has it until its first move. In 2006 the picture was still
 * black then. A move doesn't begin out of it: it begins whole. A door has a base too, that is a shut door. */
bool outOfNothing(const DogActor *who);
}
