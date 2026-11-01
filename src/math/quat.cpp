#include "math/quat.h"

namespace math {

void Quat::Inverse() { _v = nn::util::neon::QuaternionInverse(_v); }

Vec3 Quat::Rotate(const Vec3& v) const { return Vec3(nn::util::neon::QuaternionRotate(_v, v._v)); }

bool Quat::Normalize() {
    f32 lengthSquared;
    _v = nn::util::neon::QuaternionNormalize(&lengthSquared, _v);
    return lengthSquared != 0.0f;
}

f32 Quat::Dot(const Quat& q) const { return vget_lane_f32(nn::util::neon::VectorDot(_v, q._v), 0); }

}  // namespace math
