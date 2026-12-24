#pragma once

// A helper of nn::util's NEON vector math; the name is invented (see util_Vector.h).

#include <arm_neon.h>

namespace nn {
namespace util {
namespace neon {

/**
 * `v` with w set to 0, as a whole number. The original clears w a second time when it stores the vector, which would
 * be left out if this were the number 0.0f.
 */
inline float32x4_t VectorZeroW(float32x4_t v) {
    return vreinterpretq_f32_u32(vsetq_lane_u32(0, vreinterpretq_u32_f32(v), 3));
}

}  // namespace neon
}  // namespace util
}  // namespace nn
