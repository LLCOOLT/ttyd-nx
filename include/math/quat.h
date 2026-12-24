#pragma once

// The script value type math::Quat (registered size 0x10): a rotation quaternion (x, y, z, w) on
// top of the SDK's nn::util::Quaternion, one float32x4_t.

#include <cmath>

#include "math/vector.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace math {

class Mtx43;

class Quat : public nn::util::Quaternion {
public:
    Quat() { _v = nn::util::neon::VectorZero(); }
    explicit Quat(const f32* pv) { _v = nn::util::neon::VectorSet(pv[0], pv[1], pv[2], pv[3]); }
    Quat(f32 x, f32 y, f32 z, f32 w) { _v = nn::util::neon::VectorSet(x, y, z, w); }
    explicit Quat(float32x4_t v) { _v = v; }
    Quat(const nn::util::Quaternion& q) : nn::util::Quaternion(q) {}
    ~Quat() {}

    f32 get_x() const { return vgetq_lane_f32(_v, 0); }
    f32 get_y() const { return vgetq_lane_f32(_v, 1); }
    f32 get_z() const { return vgetq_lane_f32(_v, 2); }
    f32 get_w() const { return vgetq_lane_f32(_v, 3); }
    void set_x(f32 v) { _v = vsetq_lane_f32(v, _v, 0); }
    void set_y(f32 v) { _v = vsetq_lane_f32(v, _v, 1); }
    void set_z(f32 v) { _v = vsetq_lane_f32(v, _v, 2); }
    void set_w(f32 v) { _v = vsetq_lane_f32(v, _v, 3); }
    void Set(f32 x, f32 y, f32 z, f32 w) { _v = nn::util::neon::VectorSet(x, y, z, w); }

    Quat& operator=(const Quat& q) {
        set_x(q.get_x());
        set_y(q.get_y());
        set_z(q.get_z());
        set_w(q.get_w());
        return *this;
    }

    bool operator==(const Quat& q) const {
        return get_x() == q.get_x() && get_y() == q.get_y() && get_z() == q.get_z() && get_w() == q.get_w();
    }
    Quat operator-() const { return Quat(nn::util::neon::VectorNegate(_v)); }
    Quat operator+(const Quat& q) const { return Quat(vaddq_f32(_v, q._v)); }
    Quat operator-(const Quat& q) const { return Quat(vsubq_f32(_v, q._v)); }
    Quat operator*(const Quat& q) const { return Quat(nn::util::neon::QuaternionMultiply(_v, q._v)); }
    Quat operator/(const Quat& q) const { return Quat(nn::util::neon::QuaternionDivide(_v, q._v)); }
    Quat& operator+=(const Quat& q) {
        _v = vaddq_f32(_v, q._v);
        return *this;
    }
    Quat& operator-=(const Quat& q) {
        _v = vsubq_f32(_v, q._v);
        return *this;
    }
    Quat& operator*=(const Quat& q) {
        _v = nn::util::neon::QuaternionMultiply(_v, q._v);
        return *this;
    }
    Quat& operator/=(const Quat& q) {
        _v = nn::util::neon::QuaternionDivide(_v, q._v);
        return *this;
    }

    /** Turns the rotation round: x, y and z change sign. */
    void Conjugate() {
        set_x(-get_x());
        set_y(-get_y());
        set_z(-get_z());
    }
    f32 Length() const { return nn::util::neon::VectorLength(_v); }
    f32 LengthSquared() const { return nn::util::neon::VectorLengthSquared(_v); }
    f32 Dot(const Quat& q) const;
    void Inverse();

    /** Scales to length 1; false (and zero) when the length is below the SDK's epsilon. */
    bool Normalize();

    /** `v` rotated: q * v * q^-1 for a unit quaternion. */
    Vec3 Rotate(const Vec3& v) const;

    /** The rotation axis scaled by the angle. */
    Vec3 ToAxisAngle() const;
    /** Yaw, pitch and roll. */
    void ToEulerianAngle(f32& yaw, f32& pitch, f32& roll) const;
    Vec3 ToEulerianAngle() const;

    /**
     * Returns the shortest rotation that turns the unit vector `from` into `to`; the identity when they point
     * opposite ways.
     */
    static Quat SetRotationArc(const Vec3& from, const Vec3& to);

    /** Script namespace `math::Quat`. */
    static f32 Dot(const Quat& a, const Quat& b) { return vget_lane_f32(nn::util::neon::VectorDot(a._v, b._v), 0); }
    static Quat Normalize(const Quat& value) {
        f32 lengthSquared;
        return Quat(nn::util::neon::QuaternionNormalize(&lengthSquared, value._v));
    }
    static Quat Inverse(const Quat& value) { return Quat(nn::util::neon::QuaternionInverse(value._v)); }
    static Quat Lerp(const Quat& a, const Quat& b, f32 t) {
        return Quat(nn::util::neon::VectorLerp(a._v, b._v, t));
    }

    /** The rotation `t` of the way from `a` to `b`, the shorter way round. */
    static Quat Slerp(const Quat& a, const Quat& b, f32 t);
    /** The spherical spline from `a` (t = 0) to `d` (t = 1) with the control rotations `b` and `c`. */
    static Quat Squad(const Quat& a, const Quat& b, const Quat& c, const Quat& d, f32 t);
    /** The rotation by roll (z), then pitch (x), then yaw (y), in radians. */
    static Quat FromYawPitchRoll(f32 yaw, f32 pitch, f32 roll);

    /** In double precision with libm's sin and cos. */
    static Quat FromEulerianAngle(f32 yaw, f32 pitch, f32 roll);
    static Quat FromEulerianAngle(const Vec3& rot);

    /** The rotation of the matrix `value` (src/script/math/quat.cpp). */
    static Quat FromRotationMatrix(const Mtx43& value);
    static Quat FromAxisAngle(const Vec3& axis, f32 radian);
    static Quat MakeVectorRotation(const Vec3& from, const Vec3& to);
    /** The identity rotation (registered as `Zero`). */
    static const Quat& Zero();
};

inline Quat Quat::FromEulerianAngle(f32 yaw, f32 pitch, f32 roll) {
    f64 cosYaw = std::cos(yaw * 0.5);
    f64 sinYaw = std::sin(yaw * 0.5);
    f64 cosRoll = std::cos(roll * 0.5);
    f64 sinRoll = std::sin(roll * 0.5);
    f64 cosPitch = std::cos(pitch * 0.5);
    f64 sinPitch = std::sin(pitch * 0.5);
    f64 w = cosYaw * cosRoll * cosPitch + sinYaw * sinRoll * sinPitch;
    f32 fy = static_cast<f32>(cosYaw * cosRoll * sinPitch + sinYaw * sinRoll * cosPitch);
    f32 fx = static_cast<f32>(cosYaw * sinRoll * cosPitch - sinYaw * cosRoll * sinPitch);
#if defined(SCRIPT_MATH_QUAT_CPP)
    float32x4_t v;
    v = vsetq_lane_f32(fx, v, 0);
    v = vsetq_lane_f32(fy, v, 1);
    // FAKE: an empty asm hides `v` and `cosPitch` from the optimiser.
    asm("" : "+w"(v), "+w"(cosPitch));
    f32 fz = static_cast<f32>(sinYaw * cosRoll * cosPitch - cosYaw * sinRoll * sinPitch);
    f32 fw = static_cast<f32>(w);
    v = vsetq_lane_f32(fz, v, 2);
    v = vsetq_lane_f32(fw, v, 3);
    return Quat(v);
#else
    f32 fz = static_cast<f32>(sinYaw * cosRoll * cosPitch - cosYaw * sinRoll * sinPitch);
    f32 fw = static_cast<f32>(w);
    return Quat(fx, fy, fz, fw);
#endif
}

inline Quat Quat::FromEulerianAngle(const Vec3& rot) { return FromEulerianAngle(rot.get_z(), rot.get_y(), rot.get_x()); }

}  // namespace math
