#pragma once
/* A pose has a place for each bone that the move itself knows, in the move's own order. The model counts its bones in another one, and DogActor::m_assign_tbl is the way
 * between them: how many there are, then the model's number for each place. */
#include "dog/dogactor.h"

namespace ror15
{
/* The place of a bone of the model in the pose that plays now, or -1: this move doesn't know it. */
inline int placeInPose(const DogActor *who, int node, int count)
{
    for (int i = 0; node >= 0 && i < count; i++)
        if (who->m_assign_tbl[1 + i] == node)
            return i;
    return -1;
}
}
