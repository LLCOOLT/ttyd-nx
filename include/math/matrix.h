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

    Vec3 get_axis_x() const;
    Vec3 get_axis_y() const;
    Vec3 get_axis_z() const;
    Vec3 get_axis_w() const;
    void set_axis_x(const Vec3& v);
    void set_axis_y(const Vec3& v);
    void set_axis_z(const Vec3& v);
    void set_axis_w(const Vec3& v);
    void Set(const Vec3& x, const Vec3& y, const Vec3& z, const Vec3& w);

    /** The scale `v` on the diagonal; the translation stays. */
    void SetScale(const Vec3& v);
    void SetTranslate(const Vec3& v);
    /** The rotation part from a quaternion, or from rotation angles in radians. */
    void SetRotate(const Quat& v);
    void SetRotate(const Vec3& v);
    /** The identity, then a rotation by `degree` about the axis 'x', 'y' or 'z'. */
    void SetRotateAxis(char axis, f32 degree);

    /** Transposes the rotation part; the translation becomes 0. */
    void Transpose();
    /** Inverts the matrix; false (and the zero matrix) when it is singular. */
    inline bool Inverse();
    /** The inverse, transposed: the matrix that transforms normals. */
    inline bool InverseTranspose();

    /** The point `v` transformed: v.x * x + v.y * y + v.z * z + w. */
    Vec3 Transform(const Vec3& v) const;

    /** The direction `v` transformed (no translation). */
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

    /** Script namespace `math::Mtx43`. */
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
    /** Inverts the matrix; false (and the zero matrix) when it is singular. */
    inline bool Inverse();
    bool InverseTranspose();

    static inline float32x4x4_t InverseNeon(float* pOutDeterminant, const float32x4x4_t& m);

    Vec4 Transform(const Vec4& v) const;

    /** The point `v` transformed and divided by the resulting w. */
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
    /** This matrix times a 4x3 one, extended by the column (0, 0, 0, 1). */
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

    /** Script namespace `math::Mtx44`. */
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

/** The inverse of `m`; `pOutDeterminant` gets its determinant. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline float32x4x4_t Mtx44::InverseNeon(float* pOutDeterminant,
                                                                      const float32x4x4_t& m) {
    using namespace nn::util::neon;
    const uint8x8_t SwizzleYX = {4, 5, 6, 7, 0, 1, 2, 3};
    const uint8x8_t SwizzleXX = {0, 1, 2, 3, 0, 1, 2, 3};
    const uint8x8_t SwizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};
    const uint8x8_t SwizzleWZ = {12, 13, 14, 15, 8, 9, 10, 11};

    float32x4_t r0 = m.val[0];
    float32x4_t r1 = m.val[1];
    float32x4_t r2 = m.val[2];
    float32x4_t r3 = m.val[3];

    float32x4x2_t xz0 = vzipq_f32(r0, r2);
    float32x4x2_t yw0 = vzipq_f32(r1, r3);
    float32x4_t c0 = vzip1q_f32(xz0.val[0], yw0.val[0]);
    float32x4_t c1 = vzip2q_f32(xz0.val[0], yw0.val[0]);
    float32x4_t c2 = vzip1q_f32(xz0.val[1], yw0.val[1]);
    float32x4_t c3 = vzip2q_f32(xz0.val[1], yw0.val[1]);

    // Columns 0 and 1 first, then 2 and 3 (column 3 as 2211, 1000, 3332): Reassociate ranks the tbl calls by
    // position, so this order gives rcp*cof0, rcp*cof1, cof2*rcp, cof3*rcp as in the game (see MatrixInverse4x4).
    // cof0 and cof1 right after the p23 products, before p01's: the game's schedule (Mtx44::Inverse).
    float32x4_t c0_1000 = VectorSwizzle(c0, SwizzleYX, SwizzleXX);
    float32x4_t c0_2211 = VectorSwizzle(c0, SwizzleZZ, detail::SwizzleYY);
    float32x4_t c0_3332 = VectorSwizzle(c0, detail::SwizzleWW, SwizzleWZ);
    float32x4_t c1_1000 = VectorSwizzle(c1, SwizzleYX, SwizzleXX);
    float32x4_t c1_2211 = VectorSwizzle(c1, SwizzleZZ, detail::SwizzleYY);
    float32x4_t c1_3332 = VectorSwizzle(c1, detail::SwizzleWW, SwizzleWZ);
    float32x4_t c2_1000 = VectorSwizzle(c2, SwizzleYX, SwizzleXX);
    float32x4_t c2_2211 = VectorSwizzle(c2, SwizzleZZ, detail::SwizzleYY);
    float32x4_t c2_3332 = VectorSwizzle(c2, detail::SwizzleWW, SwizzleWZ);
    float32x4_t c3_2211 = VectorSwizzle(c3, SwizzleZZ, detail::SwizzleYY);
    float32x4_t c3_1000 = VectorSwizzle(c3, SwizzleYX, SwizzleXX);
    float32x4_t c3_3332 = VectorSwizzle(c3, detail::SwizzleWW, SwizzleWZ);

    float32x4_t p23_1 = vsubq_f32(vmulq_f32(c2_2211, c3_3332), vmulq_f32(c3_2211, c2_3332));
    float32x4_t p23_2 = vsubq_f32(vmulq_f32(c2_1000, c3_3332), vmulq_f32(c3_1000, c2_3332));
    float32x4_t p23_3 = vsubq_f32(vmulq_f32(c2_1000, c3_2211), vmulq_f32(c3_1000, c2_2211));

    const float32x4_t sign0 = {1.0f, -1.0f, 1.0f, -1.0f};
    const float32x4_t sign1 = {-1.0f, 1.0f, -1.0f, 1.0f};
    float32x4_t cof0 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c1_1000, p23_1), c1_2211, p23_2), c1_3332, p23_3), sign0);
    float32x4_t cof1 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c0_1000, p23_1), c0_2211, p23_2), c0_3332, p23_3), sign1);

    float32x4_t p01_1 = vsubq_f32(vmulq_f32(c0_2211, c1_3332), vmulq_f32(c1_2211, c0_3332));
    float32x4_t p01_2 = vsubq_f32(vmulq_f32(c0_1000, c1_3332), vmulq_f32(c1_1000, c0_3332));
    float32x4_t p01_3 = vsubq_f32(vmulq_f32(c0_1000, c1_2211), vmulq_f32(c1_1000, c0_2211));

    float32x4_t cof2 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c3_1000, p01_1), c3_2211, p01_2), c3_3332, p01_3), sign0);
    float32x4_t cof3 = vmulq_f32(vfmaq_f32(vfmsq_f32(vmulq_f32(c2_1000, p01_1), c2_2211, p01_2), c2_3332, p01_3), sign1);

    float32x4_t prod = vmulq_f32(c0, cof0);
    // High half first, as in the game.
    float32x2_t sum = vadd_f32(vget_high_f32(prod), vget_low_f32(prod));
    float32x2_t detPair = vpadd_f32(sum, sum);
    float det = vget_lane_f32(detPair, 0);
    float32x4_t det4 = vcombine_f32(detPair, detPair);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));

    float32x4x4_t inv;
    inv.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(vmulq_f32(rcp, cof0)), isZero));
    inv.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(vmulq_f32(rcp, cof1)), isZero));
    inv.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(vmulq_f32(rcp, cof2)), isZero));
    inv.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(vmulq_f32(rcp, cof3)), isZero));
    *pOutDeterminant = det;
    return inv;
}

inline bool Mtx44::Inverse() {
    f32 determinant;
    _m = InverseNeon(&determinant, _m);
    return determinant != 0.0f;
}

inline Mtx43 Mtx44::ToMatrix4x3f(const Mtx44& value) {
    Mtx43 m(value._m);
    for (int i = 0; i < 4; i++) {
        m._m.val[i] = nn::util::neon::VectorMaskW(m._m.val[i]);
    }
    return m;
}

}  // namespace math
