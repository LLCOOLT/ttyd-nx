#pragma once

// The script value types math::Mtx43 and math::Mtx44 (registered size 0x40 each).
//
// Both extend the SDK's row-major matrices: four float32x4_t rows, the axes x, y, z and w (the
// translation). A Mtx43 keeps 0 in the w lane of each row. Vectors are row vectors: v * M.
// The default constructors leave the matrix uninitialised.

#include "math/vector.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace math {

class Mtx44;
class Quat;

class Mtx43 : public nn::util::MatrixRowMajor4x3f {
public:
    Mtx43() {}
    explicit Mtx43(const f32* pv) {
        float32x4x4_t m = {{nn::util::neon::VectorSet(pv[0], pv[1], pv[2]),
                            nn::util::neon::VectorSet(pv[3], pv[4], pv[5]),
                            nn::util::neon::VectorSet(pv[6], pv[7], pv[8]),
                            nn::util::neon::VectorSet(pv[9], pv[10], pv[11])}};
        _m = m;
    }
    Mtx43(f32 m00, f32 m01, f32 m02, f32 m10, f32 m11, f32 m12, f32 m20, f32 m21, f32 m22, f32 m30, f32 m31,
          f32 m32) {
        _m.val[0] = nn::util::neon::VectorSet(m00, m01, m02);
        _m.val[1] = nn::util::neon::VectorSet(m10, m11, m12);
        _m.val[2] = nn::util::neon::VectorSet(m20, m21, m22);
        _m.val[3] = nn::util::neon::VectorSet(m30, m31, m32);
    }
    Mtx43(const Vec3& axisX, const Vec3& axisY, const Vec3& axisZ, const Vec3& axisW) {
        Set(axisX, axisY, axisZ, axisW);
    }
    Mtx43(const nn::util::MatrixRowMajor4x3f& m) : nn::util::MatrixRowMajor4x3f(m) {}
    Mtx43(const Mtx43& m) : nn::util::MatrixRowMajor4x3f(m) {}
    explicit Mtx43(float32x4x4_t m) { _m = m; }
    ~Mtx43() {}

    Vec3 get_axis_x() const;
    Vec3 get_axis_y() const;
    Vec3 get_axis_z() const;
    Vec3 get_axis_w() const;
    void set_axis_x(const Vec3& v);
    void set_axis_y(const Vec3& v);
    void set_axis_z(const Vec3& v);
    void set_axis_w(const Vec3& v);
    void Set(const Vec3& x, const Vec3& y, const Vec3& z, const Vec3& w);

    // The scale `v` on the diagonal; the translation stays.
    void SetScale(const Vec3& v);
    void SetTranslate(const Vec3& v);
    // The rotation part from a quaternion, or from rotation angles in radians (0x71002827c4).
    void SetRotate(const Quat& v);
    void SetRotate(const Vec3& v);
    // The identity, then a rotation by `degree` about the axis 'x', 'y' or 'z' (0x7100283430).
    void SetRotateAxis(char axis, f32 degree);

    // Transposes the rotation part; the translation becomes 0.
    void Transpose();
    // Inverts the matrix; false (and the zero matrix) when it is singular.
    inline bool Inverse();
    // The inverse, transposed: the matrix that transforms normals.
    inline bool InverseTranspose();

    // The point `v` transformed: v.x * x + v.y * y + v.z * z + w.
    Vec3 Transform(const Vec3& v) const;

    // The direction `v` transformed (no translation).
    Vec3 TransformNormal(const Vec3& v) const;

    Mtx43& operator=(const Mtx43& m);
    bool operator==(const Mtx43& m) const;
    Mtx43 operator-() const { return Mtx43(nn::util::neon::MatrixNegate(_m)); }
    Mtx43 operator+(const Mtx43& m) const { return Mtx43(nn::util::neon::MatrixAdd(m._m, _m)); }
    Mtx43 operator-(const Mtx43& m) const {
        float32x4x4_t other = m._m;
        return Mtx43(nn::util::neon::MatrixSubtract(_m, other));
    }
    Mtx43 operator*(const Mtx43& m) const {
        float32x4x4_t other = m._m;
        return Mtx43(nn::util::neon::MatrixMultiply4x3(_m, other));
    }
    Mtx44 operator*(const Mtx44& m) const;
    Mtx43 operator*(f32 f) const { return Mtx43(nn::util::neon::MatrixMultiply(_m, f)); }
    Mtx43 operator/(f32 f) const { return Mtx43(nn::util::neon::MatrixMultiply(_m, 1.0f / f)); }
    Mtx43& operator+=(const Mtx43& m) {
        _m = nn::util::neon::MatrixAdd(m._m, _m);
        return *this;
    }
    Mtx43& operator-=(const Mtx43& m) {
        float32x4x4_t other = m._m;
        _m = nn::util::neon::MatrixSubtract(_m, other);
        return *this;
    }
    Mtx43& operator*=(const Mtx43& m) {
        float32x4x4_t other = m._m;
        _m = nn::util::neon::MatrixMultiply4x3(_m, other);
        return *this;
    }
    Mtx43& operator*=(f32 f) {
        _m = nn::util::neon::MatrixMultiply(_m, f);
        return *this;
    }
    Mtx43& operator/=(f32 f) {
        _m = nn::util::neon::MatrixMultiply(_m, 1.0f / f);
        return *this;
    }

    // Script namespace `math::Mtx43`.
    static Mtx43 MakeTranslation(const Vec3& value) {
        const float32x4_t axisX = {1.0f, 0.0f, 0.0f, 0.0f};
        const float32x4_t axisY = {0.0f, 1.0f, 0.0f, 0.0f};
        const float32x4_t axisZ = {0.0f, 0.0f, 1.0f, 0.0f};
        float32x4x4_t m = {{axisX, axisY, axisZ, value._v}};
        return Mtx43(m);
    }
    static Mtx43 MakeScale(const Vec3& value) {
        Mtx43 m;
        m.SetScale(value);
        m._m.val[3] = nn::util::neon::VectorZero();
        return m;
    }
    static Mtx43 MakeRotation(const Vec3& radian);
    static Mtx43 MakeRotation(const Quat& value);
    static Mtx43 MakeTranspose(const Mtx43& value);
    static Mtx43 LookAtRightHanded(const Vec3& position, const Vec3& target, const Vec3& upward);
    static Mtx43 LookToRightHanded(const Vec3& position, const Vec3& direction, const Vec3& upward);
    static Mtx44 ToMatrix4x4f(const Mtx43& value);
    static const Mtx43& Zero();
    static const Mtx43& Identity();
};

class Mtx44 : public nn::util::MatrixRowMajor4x4f {
public:
    Mtx44() {}
    explicit Mtx44(const f32* pv) {
        float32x4x4_t m = {{nn::util::neon::VectorSet(pv[0], pv[1], pv[2], pv[3]),
                            nn::util::neon::VectorSet(pv[4], pv[5], pv[6], pv[7]),
                            nn::util::neon::VectorSet(pv[8], pv[9], pv[10], pv[11]),
                            nn::util::neon::VectorSet(pv[12], pv[13], pv[14], pv[15])}};
        _m = m;
    }
    Mtx44(f32 m00, f32 m01, f32 m02, f32 m03, f32 m10, f32 m11, f32 m12, f32 m13, f32 m20, f32 m21, f32 m22,
          f32 m23, f32 m30, f32 m31, f32 m32, f32 m33) {
        _m.val[0] = nn::util::neon::VectorSet(m00, m01, m02, m03);
        _m.val[1] = nn::util::neon::VectorSet(m10, m11, m12, m13);
        _m.val[2] = nn::util::neon::VectorSet(m20, m21, m22, m23);
        _m.val[3] = nn::util::neon::VectorSet(m30, m31, m32, m33);
    }
    Mtx44(const Vec4& axisX, const Vec4& axisY, const Vec4& axisZ, const Vec4& axisW) {
        Set(axisX, axisY, axisZ, axisW);
    }
    Mtx44(const nn::util::MatrixRowMajor4x4f& m) : nn::util::MatrixRowMajor4x4f(m) {}
    explicit Mtx44(float32x4x4_t m) { _m = m; }
    ~Mtx44() {}

    Vec4 get_axis_x() const;
    Vec4 get_axis_y() const;
    Vec4 get_axis_z() const;
    Vec4 get_axis_w() const;
    void set_axis_x(const Vec4& v);
    void set_axis_y(const Vec4& v);
    void set_axis_z(const Vec4& v);
    void set_axis_w(const Vec4& v);
    void Set(const Vec4& x, const Vec4& y, const Vec4& z, const Vec4& w);

    void Transpose();
    // Inverts the matrix; false (and the zero matrix) when it is singular.
    bool Inverse();
    bool InverseTranspose();

    Vec4 Transform(const Vec4& v) const;

    // The point `v` transformed and divided by the resulting w.
    Vec3 TransformCoord(const Vec3& v) const;

    Mtx44& operator=(const Mtx44& m);
    bool operator==(const Mtx44& m) const;
    Mtx44 operator-() const { return Mtx44(nn::util::neon::MatrixNegate(_m)); }
    Mtx44 operator+(const Mtx44& m) const { return Mtx44(nn::util::neon::MatrixAdd(m._m, _m)); }
    Mtx44 operator-(const Mtx44& m) const {
        float32x4x4_t other = m._m;
        return Mtx44(nn::util::neon::MatrixSubtract(_m, other));
    }
    Mtx44 operator*(const Mtx44& m) const {
        float32x4x4_t other = m._m;
        return Mtx44(nn::util::neon::MatrixMultiply4x4(_m, other));
    }
    // This matrix times a 4x3 one, extended by the column (0, 0, 0, 1).
    Mtx44 operator*(const Mtx43& m) const;
    Mtx44 operator*(f32 f) const { return Mtx44(nn::util::neon::MatrixMultiply(_m, f)); }
    Mtx44 operator/(f32 f) const { return Mtx44(nn::util::neon::MatrixMultiply(_m, 1.0f / f)); }
    Mtx44& operator+=(const Mtx44& m) {
        _m = nn::util::neon::MatrixAdd(m._m, _m);
        return *this;
    }
    Mtx44& operator-=(const Mtx44& m) {
        float32x4x4_t other = m._m;
        _m = nn::util::neon::MatrixSubtract(_m, other);
        return *this;
    }
    Mtx44& operator*=(const Mtx44& m) {
        float32x4x4_t other = m._m;
        _m = nn::util::neon::MatrixMultiply4x4(_m, other);
        return *this;
    }
    Mtx44& operator*=(f32 f) {
        _m = nn::util::neon::MatrixMultiply(_m, f);
        return *this;
    }
    Mtx44& operator/=(f32 f) {
        _m = nn::util::neon::MatrixMultiply(_m, 1.0f / f);
        return *this;
    }

    // Script namespace `math::Mtx44`.
    static Mtx44 MakeTranspose(const Mtx44& value);
    static Mtx44 PerspectiveRightHanded(f32 width, f32 height, f32 nearClip, f32 farClip);
    static Mtx44 PerspectiveFieldOfViewRightHanded(f32 fieldOfView, f32 aspectRatio, f32 nearClip, f32 farClip);
    static Mtx44 PerspectiveOffCenterRightHanded(f32 left, f32 right, f32 bottom, f32 top, f32 nearClip,
                                                 f32 farClip);
    static Mtx44 OrthographicRightHanded(f32 width, f32 height, f32 nearClip, f32 farClip);
    static Mtx44 OrthographicOffCenterRightHanded(f32 left, f32 right, f32 bottom, f32 top, f32 nearClip,
                                                  f32 farClip);
    static Mtx43 ToMatrix4x3f(const Mtx44& value);
    static const Mtx44& Zero();
    static const Mtx44& Identity();
};

inline bool Mtx43::Inverse() {
    f32 determinant;
    _m = nn::util::neon::MatrixInverse4x3(&determinant, _m);
    return determinant != 0.0f;
}

inline bool Mtx43::InverseTranspose() {
    f32 determinant;
    float32x4x4_t inverse = nn::util::neon::MatrixInverse4x3(&determinant, _m);
    nn::util::neon::MatrixTranspose4x3(&_m, inverse.val[0], inverse.val[1], inverse.val[2]);
    return determinant != 0.0f;
}

inline Mtx44 Mtx43::ToMatrix4x4f(const Mtx43& value) {
    Mtx44 m(value._m);
    m._m.val[3] = vsetq_lane_f32(1.0f, m._m.val[3], 3);
    return m;
}

inline Mtx43 Mtx44::ToMatrix4x3f(const Mtx44& value) {
    Mtx43 m(value._m);
    for (int i = 0; i < 4; i++) {
        m._m.val[i] = nn::util::neon::VectorMaskW(m._m.val[i]);
    }
    return m;
}

}  // namespace math
