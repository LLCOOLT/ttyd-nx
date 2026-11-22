#include "math/quat.h"

namespace math {

void Quat::Inverse() { _v = nn::util::neon::QuaternionInverse(_v); }

Vec3 Quat::Rotate(const Vec3& v) const { return Vec3(nn::util::neon::VectorRotate(v._v, _v)); }

bool Quat::Normalize() {
    f32 lengthSquared;
    _v = nn::util::neon::QuaternionNormalize(&lengthSquared, _v);
    return lengthSquared != 0.0f;
}

f32 Quat::Dot(const Quat& q) const { return vget_lane_f32(nn::util::neon::VectorDot(_v, q._v), 0); }

void Quat::ToEulerianAngle(f32& yaw, f32& pitch, f32& roll) const {
    f64 ysqr = get_y() * get_y();
    f64 t0 = 2.0 * (get_w() * get_x() + get_y() * get_z());
    f64 t1 = 1.0 - 2.0 * (get_x() * get_x() + ysqr);
    roll = std::atan2(t0, t1);
    f64 t2 = 2.0 * (get_w() * get_y() - get_z() * get_x());
    t2 = t2 > 1.0 ? 1.0 : t2;
    t2 = t2 < -1.0 ? -1.0 : t2;
    pitch = std::asin(t2);
    f64 t3 = 2.0 * (get_w() * get_z() + get_x() * get_y());
    f64 t4 = 1.0 - 2.0 * (ysqr + get_z() * get_z());
    yaw = std::atan2(t3, t4);
}

Vec3 Quat::ToEulerianAngle() const {
    f32 yaw;
    f32 pitch;
    f32 roll;
    ToEulerianAngle(yaw, pitch, roll);
    return Vec3(roll, pitch, yaw);
}

Quat Quat::Slerp(const Quat& a, const Quat& b, f32 t) {
    f32 dot = vget_lane_f32(nn::util::neon::VectorDot(a._v, b._v), 0);
    f32 sign = 1.0f;
    if (dot < 0.0f) {
        dot = -dot;
        sign = -1.0f;
    }
    f32 scale0;
    f32 scale1;
    if (dot > 1.0f - nn::util::detail::FloatQuaternionEpsilon) {
        scale0 = 1.0f - t;
        scale1 = t;
    } else {
        f32 theta = nn::util::AcosEst(dot);
        f32 invSin = 1.0f / nn::util::SinEst(theta);
        scale0 = nn::util::SinEst((1.0f - t) * theta) * invSin;
        scale1 = nn::util::SinEst(t * theta) * invSin;
    }
    scale1 *= sign;
    return Quat(vfmaq_n_f32(vmulq_n_f32(a._v, scale0), b._v, scale1));
}

Quat Quat::FromYawPitchRoll(f32 yaw, f32 pitch, f32 roll) {
    f32 sr, cr, sp, cp, sy, cy;
    nn::util::SinCosEst(&sr, &cr, roll * 0.5f);
    nn::util::SinCosEst(&sp, &cp, pitch * 0.5f);
    nn::util::SinCosEst(&sy, &cy, yaw * 0.5f);
    return Quat(sp * cy * cr + cp * sy * sr, cp * sy * cr - sp * cy * sr, cp * cy * sr - sp * sy * cr,
                cp * cy * cr + sp * sy * sr);
}

}  // namespace math
