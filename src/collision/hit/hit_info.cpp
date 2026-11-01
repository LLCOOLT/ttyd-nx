// The hit records of the collision objects. Not decompiled yet.

#include "collision/hit/hit_info.h"

// FAKE: the collision objects (not decompiled yet) each hold a pool of hit records; until they
// are, an explicit instantiation emits the pool's members.
template class util::FastAllocMini<collision::hit::HitInfoUnit, 0>;
template class util::FastAllocBase<collision::hit::HitInfoUnit, 0, u8>;
