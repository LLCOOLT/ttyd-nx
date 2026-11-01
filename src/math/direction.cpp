// Directions on the XZ plane for script namespace `math` (AngleABf and MoveDir on vectors,
// 0x7100286b40 onward; not decompiled yet) and the conversion constants the script reads.

#include "math/angle.h"

namespace math {

const f32 M_DEG2RAD = 0.017453292f;
const f32 M_RAD2DEG = 57.29578f;
const f32 M_FRAME_TO_MSEC = 16.666666f;
const f32 M_MSEC_TO_FRAME = 0.06f;

}  // namespace math
