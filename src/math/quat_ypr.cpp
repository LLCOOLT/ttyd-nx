// Quat::FromYawPitchRoll, the rotation from three angles.
// FAKE: a file of its own, because this function matches only when it is built without debug information (NO_DEBUG_INFO
// in configure.py). In the original it stands with the rest of src/math/quat.cpp.

#include "math/quat.h"

#include "nn/util/util_MathEst.h"

namespace math {

/** The sine and the cosine of `radian`. */
// FAKE: nn::util::SinCosEst written out, with one product worked out a step later. The result is the same.
static inline void SinCosEstQuat(f32* outSin, f32* outCos, f32 radian) {
    f32 sign;
    f32 x = nn::util::detail::ReduceRadian(&sign, radian);
    f32 x2 = x * x;
    f32 s = nn::util::detail::SinCoefficients[0] * x2;
    s = nn::util::detail::SinCoefficients[1] - s;
    s = x2 * s;
    s = s - nn::util::detail::SinCoefficients[2];
    s = x2 * s;
    s = nn::util::detail::SinCoefficients[3] + s;
    s = x2 * s;
    s = s - nn::util::detail::SinCoefficients[4];
    s = x2 * s;
    s = s + 1.0f;
    s = x * s;
    f32 c = nn::util::detail::CosCoefficients[0];
    c = nn::util::detail::CosCoefficients[1] - c * x2;
    c = x2 * c;
    c = c - nn::util::detail::CosCoefficients[2];
    c = x2 * c;
    c = nn::util::detail::CosCoefficients[3] + c;
    c = x2 * c;
    c = c - nn::util::detail::CosCoefficients[4];
    c = x2 * c;
    c = c + 1.0f;
    c = sign * c;
    *outSin = s;
    *outCos = c;
}

/** The rotation by roll (z), then pitch (x), then yaw (y), in radians. */
Quat Quat::FromYawPitchRoll(f32 yaw, f32 pitch, f32 roll) {
    f32 sr, cr, sp, cp, sy, cy;
    SinCosEstQuat(&sr, &cr, roll * 0.5f);
    SinCosEstQuat(&sp, &cp, pitch * 0.5f);
    SinCosEstQuat(&sy, &cy, yaw * 0.5f);
    return Quat(sp * cy * cr + cp * sy * sr, cp * sy * cr - sp * cy * sr, cp * cy * sr - sp * sy * cr,
                cp * cy * cr + sp * sy * sr);
}

}  // namespace math
