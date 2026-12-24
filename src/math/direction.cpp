// Directions on the XZ plane for script namespace `math` (AngleABf and MoveDir on vectors) and the conversion
// constants the script reads. AngleABf(f32 x4), CorrectDeg and CompareAngle are in angle.cpp.

#include "math/angle.h"

#include <cmath>

#include "nn/util/util_MathEst.h"

namespace math {

const f32 M_DEG2RAD = 0.017453292f;
const f32 M_RAD2DEG = 57.29578f;
const f32 M_FRAME_TO_MSEC = 16.666666f;
const f32 M_MSEC_TO_FRAME = 0.06f;

/** Direction of `v` on the XZ plane, in [0, 360). */
f32 CalcDir(const Vec3& v) {
    return CalcDir(v.get_x(), v.get_z());
}

/** Direction from `va` to `vb` on the XZ plane, and a step of `spd` in direction `dir`. */
// FAKE: spare temporary `a` loads `va` before `vb` so `fsub` uses `v1 - v0` instead of `v0 - v1`.
f32 AngleABf(const Vec3& va, const Vec3& vb) {
    Vec3 a = va;
    return CalcDir(vb.get_x() - a.get_x(), vb.get_z() - a.get_z());
}

/** Moves the point `spd` units in the direction `dir`, in degrees. */
void MoveDir(f32& x, f32& z, f32 spd, f32 dir) {
    f32 rad = nn::util::DegreeToRadian(dir);
    f32 s = nn::util::SinEst(rad);
    f32 c = nn::util::CosEst(rad);
    x = x + s * spd;
    z = z - c * spd;
}

/** Moves the point `spd` units in the direction `dir`, in degrees. */
void MoveDir(Vec3& pos, f32 spd, f32 dir) {
    f32 rad = nn::util::DegreeToRadian(dir);
    f32 s = nn::util::SinEst(rad);
    f32 c = nn::util::CosEst(rad);
    pos.set_x(pos.get_x() + s * spd);
    pos.set_z(pos.get_z() - c * spd);
}

/** `d` wrapped into [center - 180, center + 180). */
f32 WrapDeg(f32 d, f32 center) {
    f32 min = center - 180.0f;
    f32 range = (center + 180.0f) - min;
    return min + std::fmod(range + std::fmod(d - min, range), range);
}

/** `value` with the mantissa bits below 2^(exponent + 1) cleared, toward zero. */
f32 TruncateToPow2(f32 value, s8 exponent) {
    union {
        f32 f;
        u32 u;
    } bits;
    bits.f = value;
    u32 biased = (bits.u >> 23) & 0xff;
    s32 shift = exponent + 151 - static_cast<s32>(biased);
    if (shift >= 24) {
        return 0.0f;
    }
    u32 mantissa = (bits.u & 0x7fffff) | 0x800000;
    u32 sign = bits.u & 0x80000000;
    if (shift >= 1) {
        mantissa &= ~0u << shift;
        if (mantissa == 0) {
            return 0.0f;
        }
    }
    bits.u = sign | (biased << 23) | (mantissa & 0x7fffff);
    return bits.f;
}

}  // namespace math
