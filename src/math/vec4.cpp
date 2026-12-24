// Out-of-line vector helpers placed after the Vec4 members.

#include "math/vector.h"

namespace math {

/** `value` scaled to length 1 into `out`, with w 0; a zero vector stays zero. */
void Normalize(const Vec3& value, Vec3* out) {
    f32 lengthSquared;
    out->_v = vsetq_lane_f32(0.0f, nn::util::neon::VectorNormalize(&lengthSquared, value._v), 3);
}

}  // namespace math
