#pragma once

// Vector types of the NintendoSDK's nn::util vector math, NEON build. A 3- or 4-component vector
// is one float32x4_t (16 bytes; a 3-vector keeps 0 in w), a 4x3 or 4x4 matrix four of them.
//
// The class names and their constants are exact: nnSdk exports `nn::util::Vector3f::ConstantZero`,
// `MatrixRowMajor4x3f::ConstantIdentity`, ... and the game imports them. The SDK's operations are
// inline, so they survive only inside the game's code; the helpers in `neon` are rebuilt from
// those inlined copies (math::Vec3, math::Vec4, math::Mtx43, ...) and their names are ours (see
// NAME_PROVENANCE.md).
//
// Every helper takes and returns vectors by value: callers load their operands before the
// operation starts, which shows in the order of the loads.

#include <arm_neon.h>
#include "fake.h"

namespace nn {
namespace util {

namespace detail {
// Below this squared length a quaternion counts as zero (nnSdk import).
extern const float FloatQuaternionEpsilon;
// The spacing of floats around 1 (nnSdk import).
extern const float FloatUlp;
}  // namespace detail

struct Vector2fType {
    float32x2_t _v;
};

struct Vector3fType {
    float32x4_t _v;
};

struct Vector4fType {
    float32x4_t _v;
};

// Four rows; a 4x3 matrix keeps its fourth column (w of each row) at 0.
struct MatrixRowMajor4x3fType {
    float32x4x4_t _m;
};

struct MatrixRowMajor4x4fType {
    float32x4x4_t _m;
};

struct QuaternionType {
    float32x4_t _v;
};

class Vector2f : public Vector2fType {
public:
    static const Vector2f ConstantZero;
};

class Vector3f : public Vector3fType {
public:
    static const Vector3f ConstantZero;
    static const Vector3f ConstantOne;
    static const Vector3f ConstantUnitX;
    static const Vector3f ConstantUnitY;
    static const Vector3f ConstantUnitZ;

    // The SDK class's accessors (inline there): the lanes, and the constants by reference.
    float GetX() const { return vgetq_lane_f32(_v, 0); }
    float GetY() const { return vgetq_lane_f32(_v, 1); }
    float GetZ() const { return vgetq_lane_f32(_v, 2); }
    void SetX(float x) { _v = vsetq_lane_f32(x, _v, 0); }
    void SetY(float y) { _v = vsetq_lane_f32(y, _v, 1); }
    void SetZ(float z) { _v = vsetq_lane_f32(z, _v, 2); }
    static const Vector3f& Zero() { return ConstantZero; }
    static const Vector3f& One() { return ConstantOne; }
    static const Vector3f& UnitX() { return ConstantUnitX; }
    static const Vector3f& UnitY() { return ConstantUnitY; }
    static const Vector3f& UnitZ() { return ConstantUnitZ; }
};

class Vector4f : public Vector4fType {
public:
    Vector4f() {}
    static const Vector4f ConstantZero;
    static const Vector4f ConstantOne;
    static const Vector4f ConstantUnitX;
    static const Vector4f ConstantUnitY;
    static const Vector4f ConstantUnitZ;
    static const Vector4f ConstantUnitW;
};

class MatrixRowMajor4x3f : public MatrixRowMajor4x3fType {
public:
    static const MatrixRowMajor4x3f ConstantZero;
    static const MatrixRowMajor4x3f ConstantIdentity;
};

class MatrixRowMajor4x4f : public MatrixRowMajor4x4fType {
public:
    MatrixRowMajor4x4f() {}
    static const MatrixRowMajor4x4f ConstantZero;
    static const MatrixRowMajor4x4f ConstantIdentity;
};

class Quaternion : public QuaternionType {
public:
    static const Quaternion ConstantIdentity;
};

namespace neon {

// Byte indices for vtbl2_u8 over the two halves of a vector: two lanes of the result each.
namespace detail {
const uint8x8_t SwizzleXY = {0, 1, 2, 3, 4, 5, 6, 7};
const uint8x8_t SwizzleXZ = {0, 1, 2, 3, 8, 9, 10, 11};
const uint8x8_t SwizzleXW = {0, 1, 2, 3, 12, 13, 14, 15};
const uint8x8_t SwizzleYY = {4, 5, 6, 7, 4, 5, 6, 7};
const uint8x8_t SwizzleYZ = {4, 5, 6, 7, 8, 9, 10, 11};
const uint8x8_t SwizzleYW = {4, 5, 6, 7, 12, 13, 14, 15};
const uint8x8_t SwizzleZX = {8, 9, 10, 11, 0, 1, 2, 3};
const uint8x8_t SwizzleWX = {12, 13, 14, 15, 0, 1, 2, 3};
const uint8x8_t SwizzleWW = {12, 13, 14, 15, 12, 13, 14, 15};
// Byte indices for vtbl4_u8 over two vectors a and b (b's lanes at 16..31).
const uint8x8_t PermuteAXAX = {0, 1, 2, 3, 0, 1, 2, 3};
const uint8x8_t PermuteAYBZ = {4, 5, 6, 7, 24, 25, 26, 27};
const uint8x8_t PermuteAZBY = {8, 9, 10, 11, 20, 21, 22, 23};
const uint8x8_t PermuteAXBX = {0, 1, 2, 3, 16, 17, 18, 19};
const uint8x8_t PermuteBZBY = {24, 25, 26, 27, 20, 21, 22, 23};
const uint8x8_t PermuteBXAX = {16, 17, 18, 19, 0, 1, 2, 3};
}  // namespace detail

// Two lanes of `v`, picked by a byte-index table.
inline float32x2_t VectorSwizzle2(float32x4_t v, uint8x8_t index) {
    uint8x8x2_t table = {{vreinterpret_u8_f32(vget_low_f32(v)), vreinterpret_u8_f32(vget_high_f32(v))}};
    return vreinterpret_f32_u8(vtbl2_u8(table, index));
}

inline float32x4_t VectorSwizzle(float32x4_t v, uint8x8_t low, uint8x8_t high) {
    return vcombine_f32(VectorSwizzle2(v, low), VectorSwizzle2(v, high));
}

// Two lanes picked from the lanes of `a` and `b` by a byte-index table.
inline float32x2_t VectorPermute2(float32x4_t a, float32x4_t b, uint8x8_t index) {
    uint8x8x4_t table = {{vreinterpret_u8_f32(vget_low_f32(a)), vreinterpret_u8_f32(vget_high_f32(a)),
                          vreinterpret_u8_f32(vget_low_f32(b)), vreinterpret_u8_f32(vget_high_f32(b))}};
    return vreinterpret_f32_u8(vtbl4_u8(table, index));
}

inline float32x4_t VectorPermute(float32x4_t a, float32x4_t b, uint8x8_t low, uint8x8_t high) {
    return vcombine_f32(VectorPermute2(a, b, low), VectorPermute2(a, b, high));
}

inline float32x4_t VectorZero() { return vdupq_n_f32(0.0f); }

// (x, y, z, 0), built from two halves.
inline float32x4_t VectorSet(float x, float y, float z) {
    float32x2_t xy = {x, y};
    float32x2_t z0 = {z, 0.0f};
    return vcombine_f32(xy, z0);
}

inline float32x4_t VectorSet(float x, float y, float z, float w) {
    float32x2_t xy = {x, y};
    float32x2_t zw = {z, w};
    return vcombine_f32(xy, zw);
}

// The sum of the four products, in both lanes of the result.
inline float32x2_t VectorDot(float32x4_t a, float32x4_t b) {
    float32x4_t product = vmulq_f32(a, b);
    float32x2_t sum = vadd_f32(vget_high_f32(product), vget_low_f32(product));
    return vpadd_f32(sum, sum);
}

inline float VectorLengthSquared(float32x4_t v) { return vget_lane_f32(VectorDot(v, v), 0); }

inline float VectorLength(float32x4_t v) {
    float32x2_t dot = VectorDot(v, v);
    return vgetq_lane_f32(vsqrtq_f32(vcombine_f32(dot, dot)), 0);
}

// `v` scaled to length 1 by two Newton steps on the reciprocal square root estimate; a zero
// vector stays zero. `*pOutLengthSquared` receives the squared length.
inline float32x4_t VectorNormalize(float* pOutLengthSquared, float32x4_t v) {
    float32x2_t dot = VectorDot(v, v);
    float32x4_t lengthSquared = vcombine_f32(dot, dot);
    float32x4_t rsqrt = vrsqrteq_f32(lengthSquared);
    rsqrt = vmulq_f32(rsqrt, vrsqrtsq_f32(rsqrt, vmulq_f32(rsqrt, lengthSquared)));
    rsqrt = vmulq_f32(rsqrt, vrsqrtsq_f32(rsqrt, vmulq_f32(lengthSquared, rsqrt)));
    // The product comes before the zero test (main schedules the fcmeq after it: hammer_hit's initialiser,
    // mri::puniModeEnter).
    float32x4_t scaled = vmulq_f32(v, rsqrt);
    uint32x4_t isZero = vceqq_f32(lengthSquared, vdupq_n_f32(0.0f));
    *pOutLengthSquared = vget_lane_f32(dot, 0);
    return vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(scaled), isZero));
}

// a x b: (y, z, x, w) * (z, x, y, w) - (z, x, y, w) * (y, z, x, w), lane by lane.
// FAKE: always_inline. With plain `inline` clang defers inlining VectorCross into
// Vec3::Cross when Cross sits at a cold call site (Player::checkEdge), so Cross gets
// inlined there instead of staying a call. The SDK probably forces it (NN_FORCEINLINE).
__attribute__((always_inline)) inline float32x4_t VectorCross(float32x4_t a, float32x4_t b) {
    float32x4_t product = vmulq_f32(VectorSwizzle(a, detail::SwizzleYZ, detail::SwizzleXW),
                                    VectorSwizzle(b, detail::SwizzleZX, detail::SwizzleYW));
    return vfmsq_f32(product, VectorSwizzle(a, detail::SwizzleZX, detail::SwizzleYW),
                     VectorSwizzle(b, detail::SwizzleYZ, detail::SwizzleXW));
}

inline float32x4_t VectorLerp(float32x4_t from, float32x4_t to, float t) {
    return vfmaq_n_f32(from, vsubq_f32(to, from), t);
}

inline float32x4_t VectorNegate(float32x4_t v) { return vsubq_f32(vdupq_n_f32(0.0f), v); }

// Lanes x, y and z of `v`; w becomes 0.
inline float32x4_t VectorMaskW(float32x4_t v) {
    const uint32x4_t mask = {0xffffffff, 0xffffffff, 0xffffffff, 0};
    return vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(v), mask));
}

// Lanes x, y and z of `v` with w 0, rebuilt from the two halves (`ext; mov v.s[1], wzr;
// mov v.d[1]`): how a 3-vector is loaded from four floats in element::Manager::add.
inline float32x4_t VectorClearW(float32x4_t v) {
    float32x2_t z0 = vset_lane_f32(0.0f, vget_high_f32(v), 1);
    return vcombine_f32(vget_low_f32(v), z0);
}

// Row vector times matrix. The matrix rows are loaded after the vector.
inline float32x4_t VectorTransformNormal(float32x4_t v, float32x4x4_t m) {
    float32x4_t r = vmulq_laneq_f32(m.val[0], v, 0);
    r = vfmaq_laneq_f32(r, m.val[1], v, 1);
    r = vfmaq_laneq_f32(r, m.val[2], v, 2);
    return r;
}

// As VectorTransformNormal, plus the fourth row (the translation).
inline float32x4_t VectorTransform(float32x4_t v, float32x4x4_t m) {
    float32x4_t r = vmulq_laneq_f32(m.val[0], v, 0);
    r = vfmaq_laneq_f32(r, m.val[1], v, 1);
    r = vfmaq_laneq_f32(r, m.val[2], v, 2);
    return vaddq_f32(m.val[3], r);
}

// All four components of `v` times the four rows.
inline float32x4_t Vector4Transform(float32x4_t v, float32x4x4_t m) {
    float32x4_t r = vmulq_laneq_f32(m.val[0], v, 0);
    r = vfmaq_laneq_f32(r, m.val[1], v, 1);
    r = vfmaq_laneq_f32(r, m.val[2], v, 2);
    r = vfmaq_laneq_f32(r, m.val[3], v, 3);
    return r;
}

// The point transformed and divided by its w; w becomes 0.
inline float32x4_t VectorTransformCoord(float32x4_t v, float32x4x4_t m) {
    float32x4_t r = VectorTransform(v, m);
    return VectorMaskW(vmulq_n_f32(r, 1.0f / vgetq_lane_f32(r, 3)));
}

// Matrices, row by row.
inline float32x4x4_t MatrixNegate(float32x4x4_t m) {
    float32x4x4_t r;
    for (int i = 0; i < 4; i++) {
        r.val[i] = VectorNegate(m.val[i]);
    }
    return r;
}

inline float32x4x4_t MatrixAdd(float32x4x4_t a, float32x4x4_t b) {
    float32x4x4_t r;
    for (int i = 0; i < 4; i++) {
        r.val[i] = vaddq_f32(a.val[i], b.val[i]);
    }
    return r;
}

inline float32x4x4_t MatrixSubtract(float32x4x4_t a, float32x4x4_t b) {
    float32x4x4_t r;
    for (int i = 0; i < 4; i++) {
        r.val[i] = vsubq_f32(a.val[i], b.val[i]);
    }
    return r;
}

inline float32x4x4_t MatrixMultiply(float32x4x4_t m, float f) {
    float32x4x4_t r;
    for (int i = 0; i < 4; i++) {
        r.val[i] = vmulq_n_f32(m.val[i], f);
    }
    return r;
}

// a * b for 4x3 matrices: each row of `a` transforms the rows of `b` as a point.
inline float32x4x4_t MatrixMultiply4x3(float32x4x4_t a, float32x4x4_t b) {
    float32x4x4_t r;
    for (int i = 0; i < 4; i++) {
        r.val[i] = VectorTransformNormal(a.val[i], b);
    }
    r.val[3] = vaddq_f32(b.val[3], r.val[3]);
    return r;
}

inline float32x4x4_t MatrixMultiply4x4(float32x4x4_t a, float32x4x4_t b) {
    float32x4x4_t r;
    for (int i = 0; i < 4; i++) {
        r.val[i] = Vector4Transform(a.val[i], b);
    }
    return r;
}

// Hamilton product a * b.
inline float32x4_t QuaternionMultiply(float32x4_t a, float32x4_t b) {
    const float32x4_t sign = {1.0f, 1.0f, 1.0f, -1.0f};
    float32x4_t r = vmulq_f32(b, VectorSwizzle(a, detail::SwizzleWW, detail::SwizzleWW));
    r = vfmaq_f32(r, vmulq_f32(VectorSwizzle(a, detail::SwizzleXY, detail::SwizzleZX),
                               VectorSwizzle(b, detail::SwizzleWW, detail::SwizzleWX)),
                  sign);
    r = vfmaq_f32(r, vmulq_f32(VectorSwizzle(a, detail::SwizzleYZ, detail::SwizzleXY),
                               VectorSwizzle(b, detail::SwizzleZX, detail::SwizzleYY)),
                  sign);
    return vfmsq_f32(r, VectorSwizzle(a, detail::SwizzleZX, detail::SwizzleYZ),
                     VectorSwizzle(b, detail::SwizzleYZ, detail::SwizzleXZ));
}

// The conjugate divided by the squared length (two Newton steps on the reciprocal estimate); the
// plain conjugate for a zero quaternion.
inline float32x4_t QuaternionInverse(float32x4_t q) {
    const float32x4_t conjugateSign = {-1.0f, -1.0f, -1.0f, 1.0f};
    float32x4_t conjugate = vmulq_f32(q, conjugateSign);
    float32x2_t dot = VectorDot(q, q);
    float32x4_t lengthSquared = vcombine_f32(dot, dot);
    float32x4_t rcp = vrecpeq_f32(lengthSquared);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, lengthSquared));
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, lengthSquared));
    uint32x4_t isZero = vceqq_f32(lengthSquared, vdupq_n_f32(0.0f));
    return vbslq_f32(isZero, conjugate, vmulq_f32(conjugate, rcp));
}

// a / b, which the SDK computes as b^-1 * a.
inline float32x4_t QuaternionDivide(float32x4_t a, float32x4_t b) {
    return QuaternionMultiply(QuaternionInverse(b), a);
}

// As VectorNormalize, but zero below detail::FloatQuaternionEpsilon.
inline float32x4_t QuaternionNormalize(float* pOutLengthSquared, float32x4_t q) {
    float32x4_t epsilon = vld1q_dup_f32(&::nn::util::detail::FloatQuaternionEpsilon);
    float32x2_t dot = VectorDot(q, q);
    float32x4_t lengthSquared = vcombine_f32(dot, dot);
    float32x4_t rsqrt = vrsqrteq_f32(lengthSquared);
    rsqrt = vmulq_f32(rsqrt, vrsqrtsq_f32(rsqrt, vmulq_f32(rsqrt, lengthSquared)));
    rsqrt = vmulq_f32(rsqrt, vrsqrtsq_f32(rsqrt, vmulq_f32(lengthSquared, rsqrt)));
    uint32x4_t isSmall = vcgtq_f32(epsilon, lengthSquared);
    *pOutLengthSquared = vgetq_lane_f32(
        vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(lengthSquared), isSmall)), 0);
    return vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(vmulq_f32(q, rsqrt)), isSmall));
}

// `v` rotated by the quaternion: q * v * conjugate(q); w becomes 0. The SDK's VectorRotate takes
// the vector first: callers load it before the quaternion.
inline float32x4_t VectorRotate(float32x4_t v, float32x4_t q) {
    const float32x4_t conjugateSign = {-1.0f, -1.0f, -1.0f, 1.0f};
    float32x4_t conjugate = vmulq_f32(q, conjugateSign);
    return VectorMaskW(QuaternionMultiply(q, QuaternionMultiply(v, conjugate)));
}

inline float32x4_t QuaternionRotate(float32x4_t q, float32x4_t v) { return VectorRotate(v, q); }

// The rotation that takes the unit vector `from` to the unit vector `to`. When they point in
// opposite directions (1 + dot at most FloatUlp) the result is (1, 0, 0, 0), a half turn about x.
inline float32x4_t QuaternionMakeVectorRotation(float32x4_t from, float32x4_t to) {
    float32x4_t cross = VectorCross(from, to);
    float32x2_t dot = VectorDot(from, to);
    float32x4_t onePlusDot = vaddq_f32(vcombine_f32(dot, dot), vdupq_n_f32(1.0f));
    float32x4_t s = vsqrtq_f32(vaddq_f32(onePlusDot, onePlusDot));
    float32x4_t q = vdivq_f32(cross, s);
    q = vcopyq_laneq_f32(q, 3, vmulq_f32(s, vdupq_n_f32(0.5f)), 3);
    uint32x4_t isOpposite = vcleq_f32(onePlusDot, vdupq_n_f32(::nn::util::detail::FloatUlp));
    const float32x4_t halfTurn = {1.0f, 0.0f, 0.0f, 0.0f};
    return vbslq_f32(isOpposite, halfTurn, q);
}

// The rotation of a 4x3 matrix (rows: x, y, z axes and the translation), normalised. Each of
// the four candidate solutions is built from the diagonal and the sums and differences of the
// off-diagonal elements; the one with the largest leading term wins.
inline float32x4_t QuaternionFromMatrix(float32x4x4_t m) {
    const float32x4_t signX = {1.0f, -1.0f, -1.0f, 1.0f};
    const float32x4_t signY = {-1.0f, 1.0f, -1.0f, 1.0f};
    const float32x4_t signZ = {-1.0f, -1.0f, 1.0f, 1.0f};
    // The four leading terms: (tx, ty, tz, tw).
    float32x4_t t = vmulq_laneq_f32(signX, m.val[0], 0);
    t = vfmaq_laneq_f32(t, signY, m.val[1], 1);
    t = vfmaq_laneq_f32(t, signZ, m.val[2], 2);
    t = vaddq_f32(t, vdupq_n_f32(1.0f));
    // (m01, m20, m12, 0) and (m10, m02, m21, 0).
    float32x4_t upper = vcombine_f32(vext_f32(vget_low_f32(m.val[0]), vget_low_f32(m.val[2]), 1),
                                     vset_lane_f32(vgetq_lane_f32(m.val[1], 2), vdup_n_f32(0.0f), 0));
    float32x4_t lower = vcombine_f32(vzip1_f32(vget_low_f32(m.val[1]), vget_high_f32(m.val[0])),
                                     vset_lane_f32(vgetq_lane_f32(m.val[2], 1), vdup_n_f32(0.0f), 0));
    // (m01 + m10, m20 + m02, m12 + m21) and the differences.
    float32x4_t sum = vaddq_f32(upper, lower);
    float32x4_t diff = vsubq_f32(upper, lower);
    // The four candidates, each with its leading term in place.
    float32x4_t qx = VectorPermute(sum, diff, detail::PermuteAXAX, detail::PermuteAYBZ);
    qx = vsetq_lane_f32(vgetq_lane_f32(t, 0), qx, 0);
    float32x4_t qy = VectorPermute(sum, diff, detail::PermuteAXAX, detail::PermuteAZBY);
    qy = vsetq_lane_f32(vgetq_lane_f32(t, 1), qy, 1);
    float32x4_t qz = VectorPermute(sum, diff, detail::SwizzleYZ, detail::PermuteAXBX);
    qz = vsetq_lane_f32(vgetq_lane_f32(t, 2), qz, 2);
    float32x4_t qw = VectorPermute(sum, diff, detail::PermuteBZBY, detail::PermuteBXAX);
    qw = vsetq_lane_f32(vgetq_lane_f32(t, 3), qw, 3);
    float32x4_t largest = vdupq_laneq_f32(t, 0);
    float32x4_t ty = vdupq_laneq_f32(t, 1);
    uint32x4_t useY = vcgeq_f32(ty, largest);
    largest = vbslq_f32(useY, ty, largest);
    float32x4_t q = vbslq_f32(useY, qy, qx);
    float32x4_t tz = vdupq_laneq_f32(t, 2);
    uint32x4_t useZ = vcgeq_f32(tz, largest);
    largest = vbslq_f32(useZ, tz, largest);
    q = vbslq_f32(useZ, qz, q);
    uint32x4_t useW = vcgeq_f32(vdupq_laneq_f32(t, 3), largest);
    q = vbslq_f32(useW, qw, q);
    float lengthSquared;
    return VectorNormalize(&lengthSquared, q);
}

// Transposes the 3x3 part of a 4x3 matrix with rows r0, r1, r2 into *pOut; the fourth row of the
// result is (r0.w, r1.w, r2.w, 0), which is 0 for a 4x3 matrix.
inline void MatrixTranspose4x3(float32x4x4_t* pOut, float32x4_t r0, float32x4_t r1, float32x4_t r2) {
    float32x4x2_t xz = vzipq_f32(r0, r2);
    float32x4x2_t yw = vzipq_f32(r1, vdupq_n_f32(0.0f));
    float32x4x2_t rows01 = vzipq_f32(xz.val[0], yw.val[0]);
    float32x4x2_t rows23 = vzipq_f32(xz.val[1], yw.val[1]);
    pOut->val[0] = rows01.val[0];
    pOut->val[1] = rows01.val[1];
    pOut->val[2] = rows23.val[0];
    pOut->val[3] = rows23.val[1];
}

inline float32x4x4_t MatrixTranspose4x4(const float32x4x4_t& m) {
    return vld4q_f32(reinterpret_cast<const float*>(m.val));
}

// Transposes a 4x4 matrix in registers using two rounds of vzipq_f32.
inline void MatrixTranspose4x4(float32x4x4_t* pOut, const float32x4x4_t& m) {
    float32x4x2_t xz = vzipq_f32(m.val[0], m.val[2]);
    float32x4x2_t yw = vzipq_f32(m.val[1], m.val[3]);
    float32x4x2_t rows01 = vzipq_f32(xz.val[0], yw.val[0]);
    float32x4x2_t rows23 = vzipq_f32(xz.val[1], yw.val[1]);
    pOut->val[0] = rows01.val[0];
    pOut->val[1] = rows01.val[1];
    pOut->val[2] = rows23.val[0];
    pOut->val[3] = rows23.val[1];
}

// Builds a right-handed look-at view matrix (transposed 4x3) in `*pOut`.
inline void MatrixLookAtRightHanded(float32x4x4_t* pOut, float32x4_t eye, float32x4_t target, float32x4_t up) {
    float lengthSquared;
    float32x4_t axisZ = VectorNormalize(&lengthSquared, vsubq_f32(eye, target));
    float32x4_t axisX = VectorNormalize(&lengthSquared, VectorCross(up, axisZ));
    float32x4_t axisY = VectorCross(axisZ, axisX);
    // -eye is negated at the first dot, and the dots run x, z, y (both omni shadow setLight
    // functions schedule from this order; base_nx's listener matrix is unaffected).
    axisX = vsetq_lane_f32(vget_lane_f32(VectorDot(axisX, vnegq_f32(eye)), 1), axisX, 3);
    axisZ = vsetq_lane_f32(vget_lane_f32(VectorDot(axisZ, vnegq_f32(eye)), 1), axisZ, 3);
    axisY = vsetq_lane_f32(vget_lane_f32(VectorDot(axisY, vnegq_f32(eye)), 1), axisY, 3);
    MatrixTranspose4x3(pOut, axisX, axisY, axisZ);
}

// The inverse of a 4x3 matrix (two Newton steps on the reciprocal estimate); zero when the
// determinant is 0. `*pOutDeterminant` receives it.
inline float32x4x4_t MatrixInverse4x3(float* pOutDeterminant, float32x4x4_t m) {
    float32x4_t r1_yzxw = VectorSwizzle(m.val[1], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t r2_zxyw = VectorSwizzle(m.val[2], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t r1_zxyw = VectorSwizzle(m.val[1], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t r2_yzxw = VectorSwizzle(m.val[2], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t p0 = vmulq_f32(vmulq_f32(m.val[0], r1_yzxw), r2_zxyw);
    // FAKE: __builtin_annotation (docs/FAKES.md): rank r0 after r1_zxyw and r2_yzxw after
    // (r1_zxyw * r0) so Reassociate keeps (r1_zxyw * r0) * r2_yzxw without INLINEASM
    // scheduling effects.
    uint64x2_t m0u = vreinterpretq_u64_f32(m.val[0]);
    uint64x2_t m0u_ann = {
        __builtin_annotation(vgetq_lane_u64(m0u, 0), "fake"),
        __builtin_annotation(vgetq_lane_u64(m0u, 1), "fake")
    };
    float32x4_t r0 = vreinterpretq_f32_u64(m0u_ann);
    uint64x2_t r2u = vreinterpretq_u64_f32(r2_yzxw);
    uint64x2_t r2u_ann = {
        __builtin_annotation(vgetq_lane_u64(r2u, 0), "fake"),
        __builtin_annotation(vgetq_lane_u64(r2u, 1), "fake")
    };
    float32x4_t r2_yzxw_ann = vreinterpretq_f32_u64(r2u_ann);
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), r2_yzxw_ann);
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);

    float32x4x4_t t;
    MatrixTranspose4x3(&t, r0, m.val[1], m.val[2]);
    float32x4_t t1_yzxw = VectorSwizzle(t.val[1], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t t2_zxyw = VectorSwizzle(t.val[2], detail::SwizzleZX, detail::SwizzleYW);
    rcp = vmulq_f32(rcp, rcpStep2);
    float32x4_t t2_yzxw = VectorSwizzle(t.val[2], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t t1_zxyw = VectorSwizzle(t.val[1], detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t t0_zxyw = VectorSwizzle(t.val[0], detail::SwizzleZX, detail::SwizzleYW);
    // c0 before the last swizzle: register allocation order of the masks (Mtx43::InverseTranspose).
    float32x4_t c0 = vfmsq_f32(vmulq_f32(t1_yzxw, t2_zxyw), t2_yzxw, t1_zxyw);
    float32x4_t t0_yzxw = VectorSwizzle(t.val[0], detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t c1 = vfmsq_f32(vmulq_f32(t2_yzxw, t0_zxyw), t0_yzxw, t2_zxyw);
    float32x4_t c2 = vfmsq_f32(vmulq_f32(t1_zxyw, t0_yzxw), t1_yzxw, t0_zxyw);

    float32x4_t row0 = vmulq_f32(rcp, c0);
    float32x4_t row1 = vmulq_f32(rcp, c1);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    float32x4_t tr = m.val[3];
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);

    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    float32x4x4_t inverse;
    inverse.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inverse.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inverse.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inverse.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    *pOutDeterminant = vpadds_f32(detPair);
    return inverse;
}

// The inverse of a 4x4 matrix by cofactors; zero when the determinant is 0.
inline float32x4x4_t MatrixInverse4x4(float* pOutDeterminant, const float32x4x4_t& matrix) {
    float32x4_t r0 = matrix.val[0];
    float32x4_t r1 = matrix.val[1];
    float32x4_t r2 = matrix.val[2];
    float32x4_t r3 = matrix.val[3];

    float32x4x2_t xz0 = vzipq_f32(r0, r2);
    float32x4x2_t yw0 = vzipq_f32(r1, r3);
    float32x4_t c0 = vzip1q_f32(xz0.val[0], yw0.val[0]);
    float32x4_t c1 = vzip2q_f32(xz0.val[0], yw0.val[0]);
    float32x4_t c2 = vzip1q_f32(xz0.val[1], yw0.val[1]);
    float32x4_t c3 = vzip2q_f32(xz0.val[1], yw0.val[1]);

    // The swizzles are table lookups (tbl), as in the game.
    const uint8x8_t SwizzleYX = {4, 5, 6, 7, 0, 1, 2, 3};
    const uint8x8_t SwizzleXX = {0, 1, 2, 3, 0, 1, 2, 3};
    const uint8x8_t SwizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};
    const uint8x8_t SwizzleWZ = {12, 13, 14, 15, 8, 9, 10, 11};
    auto shuf1000 = [&](float32x4_t v) { return VectorSwizzle(v, SwizzleYX, SwizzleXX); };
    auto shuf2211 = [&](float32x4_t v) { return VectorSwizzle(v, SwizzleZZ, detail::SwizzleYY); };
    auto shuf3332 = [&](float32x4_t v) { return VectorSwizzle(v, detail::SwizzleWW, SwizzleWZ); };

    // Columns 0 to 3 in order (c3's 2211 before its 1000): the tbl lookups are calls to Reassociate,
    // which ranks them by position, so this order gives every product the game's operand order and
    // leaves rcp*cof0, rcp*cof1 but cof2*rcp, cof3*rcp. cof0 and cof1 follow the p23 products, before
    // the p01 ones (the game's schedule; UnprojectCorners, Viewproj::calcWorldPos).
    float32x4_t c0_1000 = shuf1000(c0);
    float32x4_t c0_2211 = shuf2211(c0);
    float32x4_t c0_3332 = shuf3332(c0);
    float32x4_t c1_1000 = shuf1000(c1);
    float32x4_t c1_2211 = shuf2211(c1);
    float32x4_t c1_3332 = shuf3332(c1);
    float32x4_t c2_1000 = shuf1000(c2);
    float32x4_t c2_2211 = shuf2211(c2);
    float32x4_t c2_3332 = shuf3332(c2);
    float32x4_t c3_2211 = shuf2211(c3);
    float32x4_t c3_1000 = shuf1000(c3);
    float32x4_t c3_3332 = shuf3332(c3);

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
    // High half first: the game adds the upper pair to the lower.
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

// The rotation matrix of a unit quaternion, for row vectors (v * M); the translation is 0.
inline float32x4x4_t MatrixFromQuaternion(float32x4_t q) {
    float x = vgetq_lane_f32(q, 0);
    float y = vgetq_lane_f32(q, 1);
    float z = vgetq_lane_f32(q, 2);
    float w = vgetq_lane_f32(q, 3);
    float32x4x4_t m;
    m.val[0] = VectorSet(1.0f - 2.0f * (y * y + z * z), 2.0f * (x * y + z * w), 2.0f * (x * z - y * w), 0.0f);
    m.val[1] = VectorSet(2.0f * (x * y - z * w), 1.0f - 2.0f * (x * x + z * z), 2.0f * (y * z + x * w), 0.0f);
    m.val[2] = VectorSet(2.0f * (x * z + y * w), 2.0f * (y * z - x * w), 1.0f - 2.0f * (x * x + y * y), 0.0f);
    m.val[3] = VectorZero();
    return m;
}

// (x, y, z, 0) built lane by lane into a zero vector (`movi v.2d, #0; mov v.s[0..2]`), as the
// game's light code makes its directions and colours.
inline float32x4_t VectorSetLanes(float x, float y, float z) {
    float32x4_t v = vdupq_n_f32(0.0f);
    v = vsetq_lane_f32(x, v, 0);
    v = vsetq_lane_f32(y, v, 1);
    v = vsetq_lane_f32(z, v, 2);
    return v;
}

}  // namespace neon
}  // namespace util
}  // namespace nn

#include "nn/util/util_VectorApi.h"
