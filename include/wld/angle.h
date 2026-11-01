#pragma once

// The angle helper the world's movement code shares (the battle units' moves, the field, the
// script `util` namespace). It works like math::AngleABf with its own table and rounding.

#include "types.h"

namespace wld {

// atan correction: for t = 45 * ratio (ratio in [0, 1]), atan(ratio) in degrees is
// t * g_AtanTable[round(2 * t)] (0x7100ecbc68, writable).
extern f32 g_AtanTable[91];

// Direction from (ax, az) to (bx, bz) on the XZ plane, in [0, 360): 0 along -Z, 90 along +X
// (0x71003fe9d0).
f32 AngleABf(f32 ax, f32 az, f32 bx, f32 bz);

}  // namespace wld
