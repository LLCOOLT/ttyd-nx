#pragma once

// A hit record of a collision object (RTTI: collision::hit::HitInfoUnit, 0x28 bytes); each object
// keeps a pool of them (util::FastAllocMini<HitInfoUnit, 0>). Not mapped yet.

#include "collision/fast_alloc.h"
#include "types.h"

namespace collision {
namespace hit {

class HitInfoUnit {
public:
    u8 pad_00[0x28];
};

}  // namespace hit
}  // namespace collision
