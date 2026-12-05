#pragma once

// A helper of nn::util's NEON vector math kept out of util_Vector.h until that wide header's
// next batch; the name is ours (see util_Vector.h).

#include <arm_neon.h>

namespace nn {
namespace util {
namespace neon {

// `v` with w set to 0 through the integer view of the lanes. The float `operator=` that follows
// cannot fold its own lane-3 zero into this one, which gives the game's doubled
// `mov v.s[3], wzr` after one `ldr q` (btl::camera SetHomingUnitAudience).
inline float32x4_t VectorZeroW(float32x4_t v) {
    return vreinterpretq_f32_u32(vsetq_lane_u32(0, vreinterpretq_u32_f32(v), 3));
}

}  // namespace neon
}  // namespace util
}  // namespace nn
