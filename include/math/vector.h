#pragma once

// The script value types math::Vec2, math::Vec3 and math::Vec4 (registered sizes 8, 16 and 16).
//
// Vec3 and Vec4 extend the SDK's nn::util::Vector3f / Vector4f: one float32x4_t, operated on with
// NEON. A Vec3 keeps 0 in w, which set_z and the operations that could disturb it restore. Vec2
// is two plain floats.
//
// Vec3 has a user-provided copy constructor (a copy of the base) and Vec4 a user-declared
// destructor, so both are returned through memory (x8) even though they are copied like plain
// data. Vec3 has no destructor: arrays of records holding a Vec3 are allocated without a new[]
// cookie (CTreeWiiU::Load, 0x710021e384).
//
// Every member is inline: the game inlines them everywhere, and the out-of-line copies in `main`
// are the ones the script registration (src/math/vector.cpp) takes the address of.

#include <cmath>

#include "nn/util/util_MathEst.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace math {

class Vec3;
class Mtx43;
class Mtx44;
class Quat;

class Vec2 {
public:
    Vec2() { x = 0.0f; y = 0.0f; }
    explicit Vec2(const f32* pv) { Set(pv[0], pv[1]); }
    Vec2(f32 x_, f32 y_) { x = x_; y = y_; }
    Vec2(const Vec2& v) { x = v.x; y = v.y; }
    explicit Vec2(const Vec3& v);
    ~Vec2() {}

    f32 get_x() const { return x; }
    f32 get_y() const { return y; }
    void set_x(f32 v) { x = v; }
    void set_y(f32 v) { y = v; }
    void Set(f32 x_, f32 y_) { x = x_; y = y_; }

    Vec2& operator=(const Vec2& v) {
        x = v.x;
        y = v.y;
        return *this;
    }
    Vec2& operator=(const Vec3& v);

    bool operator==(const Vec2& v) const { return x == v.x && y == v.y; }
    Vec2 operator-() const { return Vec2(-x, -y); }
    Vec2 operator+(const Vec2& v) const { return Vec2(x + v.x, y + v.y); }
    Vec2 operator-(const Vec2& v) const { return Vec2(x - v.x, y - v.y); }
    Vec2 operator*(f32 f) const { return Vec2(x * f, y * f); }
    Vec2 operator/(f32 f) const { return Vec2(x / f, y / f); }
    Vec2& operator+=(const Vec2& v) {
        x = x + v.x;
        y = y + v.y;
        return *this;
    }
    Vec2& operator-=(const Vec2& v) {
        x = x - v.x;
        y = y - v.y;
        return *this;
    }
    Vec2& operator*=(f32 f) {
        x = x * f;
        y = y * f;
        return *this;
    }
    Vec2& operator/=(f32 f) {
        x = x / f;
        y = y / f;
        return *this;
    }

    f32 Dot(const Vec2& v) const { return x * v.x + y * v.y; }
    f32 Cross(const Vec2& v) const { return x * v.y - y * v.x; }
    f32 LengthSquared() const { return x * x + y * y; }
    f32 Length() const { return std::sqrt(LengthSquared()); }

    // Scales to length 1; false (and unchanged) for the zero vector.
    bool Normalize() {
        bool isZero = x == 0.0f && y == 0.0f;
        if (!isZero) {
            f32 length = Length();
            x /= length;
            y /= length;
        }
        return !isZero;
    }

    // The angle between the two vectors in radians, 0 if either is zero.
    f32 Angle(const Vec2& v) const;

    f32 x;
    f32 y;
};

class Vec3 : public nn::util::Vector3f {
public:
    // The zero vector, kept in a function-local static (0x7100312ee8; a copy of
    // Vec3Static::Zero's; provisional name).
    static const Vec3& Zero();

    Vec3() { _v = nn::util::neon::VectorZero(); }
    explicit Vec3(const f32* pv) { _v = nn::util::neon::VectorSet(pv[0], pv[1], pv[2]); }
    Vec3(f32 x, f32 y, f32 z) { _v = nn::util::neon::VectorSet(x, y, z); }
    explicit Vec3(const Vec2& v) {
        float32x4_t xy00 = {v.x, v.y, 0.0f, 0.0f};
        _v = xy00;
    }
    Vec3(const nn::util::Vector3f& v) : nn::util::Vector3f(v) {}
    explicit Vec3(float32x4_t v) { _v = v; }
    Vec3(const Vec3& v) : nn::util::Vector3f(v) {}

    f32 get_x() const { return vgetq_lane_f32(_v, 0); }
    f32 get_y() const { return vgetq_lane_f32(_v, 1); }
    f32 get_z() const { return vgetq_lane_f32(_v, 2); }
    void set_x(f32 v) { _v = vsetq_lane_f32(v, _v, 0); }
    void set_y(f32 v) { _v = vsetq_lane_f32(v, _v, 1); }
    void set_z(f32 v) {
        _v = vsetq_lane_f32(v, _v, 2);
        _v = vsetq_lane_f32(0.0f, _v, 3);
    }
    void Set(f32 x, f32 y, f32 z) { _v = nn::util::neon::VectorSet(x, y, z); }

    Vec3& operator=(const Vec3& v) {
        set_x(v.get_x());
        set_y(v.get_y());
        set_z(v.get_z());
        return *this;
    }
    Vec3& operator=(const Vec2& v) {
        set_x(v.x);
        set_y(v.y);
        set_z(0.0f);
        return *this;
    }

    bool operator==(const Vec3& v) const {
        return get_x() == v.get_x() && get_y() == v.get_y() && get_z() == v.get_z();
    }
    Vec3 operator-() const { return Vec3(nn::util::neon::VectorNegate(_v)); }
    Vec3 operator+(const Vec3& v) const { return Vec3(vaddq_f32(_v, v._v)); }
    Vec3 operator-(const Vec3& v) const { return Vec3(vsubq_f32(_v, v._v)); }
    Vec3 operator*(f32 f) const { return Vec3(vmulq_n_f32(_v, f)); }
    Vec3 operator/(f32 f) const { return Vec3(nn::util::neon::VectorMaskW(vmulq_n_f32(_v, 1.0f / f))); }
    Vec3& operator+=(const Vec3& v) {
        _v = vaddq_f32(_v, v._v);
        return *this;
    }
    Vec3& operator-=(const Vec3& v) {
        _v = vsubq_f32(_v, v._v);
        return *this;
    }
    Vec3& operator*=(f32 f) {
        _v = vmulq_n_f32(_v, f);
        return *this;
    }
    Vec3& operator/=(f32 f) {
        _v = nn::util::neon::VectorMaskW(vmulq_n_f32(_v, 1.0f / f));
        return *this;
    }

    f32 Dot(const Vec3& v) const { return vget_lane_f32(nn::util::neon::VectorDot(_v, v._v), 0); }
    Vec3 Cross(const Vec3& v) const { return Vec3(nn::util::neon::VectorCross(_v, v._v)); }
    f32 Length() const { return nn::util::neon::VectorLength(_v); }
    f32 LengthSquared() const { return nn::util::neon::VectorLengthSquared(_v); }

    // Scales to length 1; false for the zero vector, which stays zero.
    bool Normalize() {
        f32 lengthSquared;
        _v = nn::util::neon::VectorNormalize(&lengthSquared, _v);
        return lengthSquared != 0.0f;
    }

    // The angle between the two vectors in radians, 0 if either is zero.
    f32 Angle(const Vec3& v) const {
        f32 length = Length();
        if (length <= 0.0f) {
            return 0.0f;
        }
        f32 otherLength = v.Length();
        if (otherLength <= 0.0f) {
            return 0.0f;
        }
        f32 cos = Dot(v) / (length * otherLength);
        return nn::util::AcosEst(std::fmin(std::fmax(cos, -1.0f), 1.0f));
    }

    // The vector projected onto a coordinate plane (the other component 0).
    Vec3 XZ() const { return Vec3(get_x(), 0.0f, get_z()); }
    Vec3 XY() const { return Vec3(get_x(), get_y(), 0.0f); }
    Vec3 YZ() const { return Vec3(0.0f, get_y(), get_z()); }

    // The operations above in one coordinate plane.
    bool XZ_Normalize() {
        set_y(0.0f);
        return Normalize();
    }
    f32 XZ_Dot(const Vec3& v) const { return XZ().Dot(v.XZ()); }
    Vec3 XZ_Cross(const Vec3& v) const { return XZ().Cross(v.XZ()); }
    f32 XZ_Length() const { return XZ().Length(); }
    f32 XZ_LengthSquared() const { return XZ().LengthSquared(); }
    f32 XZ_Angle(const Vec3& v) const { return XZ().Angle(v.XZ()); }

    bool XY_Normalize() {
        set_z(0.0f);
        return Normalize();
    }
    f32 XY_Dot(const Vec3& v) const { return XY().Dot(v.XY()); }
    Vec3 XY_Cross(const Vec3& v) const { return XY().Cross(v.XY()); }
    f32 XY_Length() const { return XY().Length(); }
    f32 XY_LengthSquared() const { return XY().LengthSquared(); }
    f32 XY_Angle(const Vec3& v) const { return XY().Angle(v.XY()); }

    bool YZ_Normalize() {
        set_x(0.0f);
        return Normalize();
    }
    f32 YZ_Dot(const Vec3& v) const { return YZ().Dot(v.YZ()); }
    Vec3 YZ_Cross(const Vec3& v) const { return YZ().Cross(v.YZ()); }
    f32 YZ_Length() const { return YZ().Length(); }
    f32 YZ_LengthSquared() const { return YZ().LengthSquared(); }
    f32 YZ_Angle(const Vec3& v) const { return YZ().Angle(v.YZ()); }
};

class Vec4 : public nn::util::Vector4f {
public:
    Vec4() { _v = nn::util::neon::VectorZero(); }
    explicit Vec4(const f32* pv) { _v = nn::util::neon::VectorSet(pv[0], pv[1], pv[2], pv[3]); }
    Vec4(f32 x, f32 y, f32 z, f32 w) { _v = nn::util::neon::VectorSet(x, y, z, w); }
    Vec4(const nn::util::Vector4f& v) : nn::util::Vector4f(v) {}
    explicit Vec4(float32x4_t v) { _v = v; }
    ~Vec4() {}

    f32 get_x() const { return vgetq_lane_f32(_v, 0); }
    f32 get_y() const { return vgetq_lane_f32(_v, 1); }
    f32 get_z() const { return vgetq_lane_f32(_v, 2); }
    f32 get_w() const { return vgetq_lane_f32(_v, 3); }
    void set_x(f32 v) { _v = vsetq_lane_f32(v, _v, 0); }
    void set_y(f32 v) { _v = vsetq_lane_f32(v, _v, 1); }
    void set_z(f32 v) { _v = vsetq_lane_f32(v, _v, 2); }
    void set_w(f32 v) { _v = vsetq_lane_f32(v, _v, 3); }
    void Set(f32 x, f32 y, f32 z, f32 w) { _v = nn::util::neon::VectorSet(x, y, z, w); }

    Vec4& operator=(const Vec4& v) {
        set_x(v.get_x());
        set_y(v.get_y());
        set_z(v.get_z());
        set_w(v.get_w());
        return *this;
    }

    bool operator==(const Vec4& v) const {
        return get_x() == v.get_x() && get_y() == v.get_y() && get_z() == v.get_z() && get_w() == v.get_w();
    }
    Vec4 operator-() const { return Vec4(nn::util::neon::VectorNegate(_v)); }
    Vec4 operator+(const Vec4& v) const { return Vec4(vaddq_f32(_v, v._v)); }
    Vec4 operator-(const Vec4& v) const { return Vec4(vsubq_f32(_v, v._v)); }
    Vec4 operator*(f32 f) const { return Vec4(vmulq_n_f32(_v, f)); }
    Vec4 operator/(f32 f) const { return Vec4(vmulq_n_f32(_v, 1.0f / f)); }
    Vec4& operator+=(const Vec4& v) {
        _v = vaddq_f32(_v, v._v);
        return *this;
    }
    Vec4& operator-=(const Vec4& v) {
        _v = vsubq_f32(_v, v._v);
        return *this;
    }
    Vec4& operator*=(f32 f) {
        _v = vmulq_n_f32(_v, f);
        return *this;
    }
    Vec4& operator/=(f32 f) {
        _v = vmulq_n_f32(_v, 1.0f / f);
        return *this;
    }

    f32 Dot(const Vec4& v) const { return vget_lane_f32(nn::util::neon::VectorDot(_v, v._v), 0); }
    f32 Length() const { return nn::util::neon::VectorLength(_v); }
    f32 LengthSquared() const { return nn::util::neon::VectorLengthSquared(_v); }

    bool Normalize() {
        f32 lengthSquared;
        _v = nn::util::neon::VectorNormalize(&lengthSquared, _v);
        return lengthSquared != 0.0f;
    }

    f32 Angle(const Vec4& v) const {
        f32 length = Length();
        if (length <= 0.0f) {
            return 0.0f;
        }
        f32 otherLength = v.Length();
        if (otherLength <= 0.0f) {
            return 0.0f;
        }
        f32 cos = Dot(v) / (length * otherLength);
        return nn::util::AcosEst(std::fmin(std::fmax(cos, -1.0f), 1.0f));
    }
};

inline Vec2::Vec2(const Vec3& v) {
    x = v.get_x();
    y = v.get_y();
}

inline Vec2& Vec2::operator=(const Vec3& v) {
    x = v.get_x();
    y = v.get_y();
    return *this;
}

inline f32 Vec2::Angle(const Vec2& v) const {
    f32 length = Length();
    if (length <= 0.0f) {
        return 0.0f;
    }
    f32 otherLength = v.Length();
    if (otherLength <= 0.0f) {
        return 0.0f;
    }
    f32 cos = Dot(v) / (length * otherLength);
    return nn::util::AcosEst(std::fmin(std::fmax(cos, -1.0f), 1.0f));
}

// `value` scaled to length 1 into `out`, with w 0; a zero vector stays zero (0x71003132b0).
void Normalize(const Vec3& value, Vec3* out);

// A scale applied from the left.
inline Vec2 operator*(f32 f, const Vec2& v) { return v * f; }
inline Vec3 operator*(f32 f, const Vec3& v) { return v * f; }

// Script namespaces `math::Vec2Static`, `math::Vec3Static` and `math::Vec4Static`: the operations
// on two vectors, and the constant vectors. The XZ_, XY_ and YZ_ versions work on the projections
// onto a coordinate plane.
namespace Vec2Static {
f32 Dot(const Vec2& a, const Vec2& b);
f32 Cross(const Vec2& a, const Vec2& b);
f32 Distance(const Vec2& a, const Vec2& b);
f32 DistanceSquared(const Vec2& a, const Vec2& b);
Vec2 Normalize(const Vec2& value);
Vec2 Maximize(const Vec2& a, const Vec2& b);
Vec2 Minimize(const Vec2& a, const Vec2& b);
Vec2 Lerp(const Vec2& a, const Vec2& b, f32 t);
Vec2 Rotate(const Vec2& value, f32 rotation);
f32 Angle(const Vec2& a, const Vec2& b);
const Vec2& Zero();
const Vec2& One();
const Vec2& UnitX();
const Vec2& UnitY();
}  // namespace Vec2Static

namespace Vec3Static {
f32 Dot(const Vec3& a, const Vec3& b);
f32 Distance(const Vec3& a, const Vec3& b);
f32 DistanceSquared(const Vec3& a, const Vec3& b);
Vec3 Normalize(const Vec3& value);
Vec3 Cross(const Vec3& a, const Vec3& b);
Vec3 Maximize(const Vec3& a, const Vec3& b);
Vec3 Minimize(const Vec3& a, const Vec3& b);
Vec3 Lerp(const Vec3& a, const Vec3& b, f32 t);
Vec3 Rotate(const Vec3& value, const Quat& rotation);
Vec3 Rotate(const Vec3& value, const Vec3& rotation);
Vec3 Transform(const Vec3& value, const Mtx43& transform);
Vec3 TransformNormal(const Vec3& value, const Mtx43& transform);
Vec3 TransformCoord(const Vec3& value, const Mtx44& transform);
f32 Angle(const Vec3& a, const Vec3& b);
Vec3 XZ(f32 x, f32 z);
f32 XZ_Dot(const Vec3& a, const Vec3& b);
f32 XZ_Distance(const Vec3& a, const Vec3& b);
f32 XZ_DistanceSquared(const Vec3& a, const Vec3& b);
Vec3 XZ_Normalize(const Vec3& value);
Vec3 XZ_Cross(const Vec3& a, const Vec3& b);
Vec3 XZ_Maximize(const Vec3& a, const Vec3& b);
Vec3 XZ_Minimize(const Vec3& a, const Vec3& b);
Vec3 XZ_Lerp(const Vec3& a, const Vec3& b, f32 t);
Vec3 XZ_Transform(const Vec3& value, const Mtx43& transform);
Vec3 XZ_TransformNormal(const Vec3& value, const Mtx43& transform);
Vec3 XZ_TransformCoord(const Vec3& value, const Mtx44& transform);
f32 XZ_Angle(const Vec3& a, const Vec3& b);
Vec3 XY(f32 x, f32 y);
f32 XY_Dot(const Vec3& a, const Vec3& b);
f32 XY_Distance(const Vec3& a, const Vec3& b);
f32 XY_DistanceSquared(const Vec3& a, const Vec3& b);
Vec3 XY_Normalize(const Vec3& value);
Vec3 XY_Cross(const Vec3& a, const Vec3& b);
Vec3 XY_Maximize(const Vec3& a, const Vec3& b);
Vec3 XY_Minimize(const Vec3& a, const Vec3& b);
Vec3 XY_Lerp(const Vec3& a, const Vec3& b, f32 t);
Vec3 XY_Transform(const Vec3& value, const Mtx43& transform);
Vec3 XY_TransformNormal(const Vec3& value, const Mtx43& transform);
Vec3 XY_TransformCoord(const Vec3& value, const Mtx44& transform);
f32 XY_Angle(const Vec3& a, const Vec3& b);
Vec3 YZ(f32 y, f32 z);
f32 YZ_Dot(const Vec3& a, const Vec3& b);
f32 YZ_Distance(const Vec3& a, const Vec3& b);
f32 YZ_DistanceSquared(const Vec3& a, const Vec3& b);
Vec3 YZ_Normalize(const Vec3& value);
Vec3 YZ_Cross(const Vec3& a, const Vec3& b);
Vec3 YZ_Maximize(const Vec3& a, const Vec3& b);
Vec3 YZ_Minimize(const Vec3& a, const Vec3& b);
Vec3 YZ_Lerp(const Vec3& a, const Vec3& b, f32 t);
Vec3 YZ_Transform(const Vec3& value, const Mtx43& transform);
Vec3 YZ_TransformNormal(const Vec3& value, const Mtx43& transform);
Vec3 YZ_TransformCoord(const Vec3& value, const Mtx44& transform);
f32 YZ_Angle(const Vec3& a, const Vec3& b);
const Vec3& Zero();
const Vec3& One();
const Vec3& UnitX();
const Vec3& UnitY();
const Vec3& UnitZ();
}  // namespace Vec3Static

namespace Vec4Static {
f32 Dot(const Vec4& a, const Vec4& b);
f32 Distance(const Vec4& a, const Vec4& b);
f32 DistanceSquared(const Vec4& a, const Vec4& b);
Vec4 Normalize(const Vec4& value);
Vec4 Maximize(const Vec4& a, const Vec4& b);
Vec4 Minimize(const Vec4& a, const Vec4& b);
Vec4 Lerp(const Vec4& a, const Vec4& b, f32 t);
f32 Angle(const Vec4& a, const Vec4& b);
const Vec4& Zero();
const Vec4& One();
const Vec4& UnitX();
const Vec4& UnitY();
const Vec4& UnitZ();
const Vec4& UnitW();
}  // namespace Vec4Static

}  // namespace math
