#include "math/quat.h"

#include <cfloat>

#include "nn/util/util_MathEst.h"

namespace math {

void Quat::Inverse() { _v = nn::util::neon::QuaternionInverse(_v); }

Vec3 Quat::Rotate(const Vec3& v) const { return Vec3(nn::util::neon::VectorRotate(v._v, _v)); }

bool Quat::Normalize() {
    f32 lengthSquared;
    _v = nn::util::neon::QuaternionNormalize(&lengthSquared, _v);
    return lengthSquared != 0.0f;
}

f32 Quat::Dot(const Quat& q) const { return vget_lane_f32(nn::util::neon::VectorDot(_v, q._v), 0); }

namespace {

// The sine of two angles at once: VectorSinCosEst's range reduction and sine polynomial on a
// float32x2_t, without the cosine. Main's Slerp/Squad compute sin((1 - t) * theta) and
// sin(t * theta) this way (fcmge/bsl rounding, fmls by 2*pi, two bit selects, an fmla chain).
// FAKE (docs/FAKES.md): an invented local helper standing for the SDK's 2-lane form.
inline float32x2_t SinEst2(float32x2_t radian) {
    using namespace ::nn::util::detail;
    float32x2_t turnsFloat = vmul_n_f32(radian, Float1Divided2Pi);
    uint32x2_t isNonNeg = vcge_f32(turnsFloat, vdup_n_f32(0.0f));
    float32x2_t rounding = vbsl_f32(isNonNeg, vdup_n_f32(0.5f), vdup_n_f32(-0.5f));
    int32x2_t turns = vcvt_s32_f32(vadd_f32(turnsFloat, rounding));
    float32x2_t x = vfms_f32(radian, vcvt_f32_s32(turns), vdup_n_f32(Float2Pi));
    uint32x2_t gtPi2 = vcgt_f32(x, vdup_n_f32(FloatPiDivided2));
    x = vbsl_f32(gtPi2, vsub_f32(vdup_n_f32(FloatPi), x), x);
    uint32x2_t ltNegPi2 = vcgt_f32(vdup_n_f32(-FloatPiDivided2), x);
    x = vbsl_f32(ltNegPi2, vsub_f32(vdup_n_f32(-FloatPi), x), x);
    float32x2_t x2 = vmul_f32(x, x);
    float32x2_t nc0 = vdup_n_f32(-SinCoefficients[0]);
    float32x2_t s = vfma_f32(vdup_n_f32(SinCoefficients[1]), nc0, x2);
    s = vfma_f32(vdup_n_f32(-SinCoefficients[2]), s, x2);
    s = vfma_f32(vdup_n_f32(SinCoefficients[3]), s, x2);
    s = vfma_f32(vdup_n_f32(-SinCoefficients[4]), s, x2);
    s = vfma_f32(vdup_n_f32(1.0f), s, x2);
    return vmul_f32(x, s);
}

}  // namespace

// 0x7100284b8c
void Quat::ToEulerianAngle(f32& yaw, f32& pitch, f32& roll) const {
    // FAKE (docs/FAKES.md): the assume (x is not NaN) sits between the first vector load and its lane
    // extracts, so VectorCombine keeps main's ldr q + lane moves for the first block only.
    float32x4_t q = _v;
    FAKE_KEEP_VECTOR(q);
    f64 ysqr = q[1] * q[1];
    f64 t0 = 2.0 * (q[3] * q[0] + q[1] * q[2]);
    f64 t1 = 1.0 - 2.0 * (q[0] * q[0] + ysqr);
    roll = std::atan2(t0, t1);
    f64 t2 = 2.0 * (get_w() * get_y() - get_z() * get_x());
    t2 = t2 > 1.0 ? 1.0 : t2;
    t2 = t2 < -1.0 ? -1.0 : t2;
    pitch = std::asin(t2);
    f64 t3 = 2.0 * (get_w() * get_z() + get_x() * get_y());
    f64 t4 = 1.0 - 2.0 * (ysqr + get_z() * get_z());
    yaw = std::atan2(t3, t4);
}

// 0x7100284c7c
Vec3 Quat::ToEulerianAngle() const {
    f32 yaw;
    f32 pitch;
    f32 roll;
    ToEulerianAngle(yaw, pitch, roll);
    return Vec3(roll, pitch, yaw);
}

// 0x7100284d7c
Quat Quat::Slerp(const Quat& a, const Quat& b, f32 t) {
    float32x4_t va = a._v;
    float32x4_t vb = b._v;
    f32 dot = vget_lane_f32(nn::util::neon::VectorDot(va, vb), 0);
    f32 cosTheta = dot >= 0.0f ? dot : -dot;
    f32 sign = dot >= 0.0f ? 1.0f : -1.0f;
    dot = cosTheta;
    f32 theta = nn::util::AcosEst(dot);
    f32 sinTheta = nn::util::SinEst(theta);
    float32x2_t angles = vmul_n_f32(float32x2_t{1.0f - t, t}, theta);
    float32x2_t sins = SinEst2(angles);
    f32 sin0 = vget_lane_f32(sins, 0);
    f32 sin1 = vget_lane_f32(sins, 1);
    f32 invSin = 1.0f / sinTheta;
    f32 scale0 = invSin * sin0;
    f32 scale1 = invSin * (sign * sin1);
    bool small = dot > 1.0f - nn::util::detail::FloatQuaternionEpsilon;
    scale0 = small ? (1.0f - t) : scale0;
    scale1 = small ? (sign * t) : scale1;
    return Quat(vfmaq_n_f32(vmulq_n_f32(va, scale0), vb, scale1));
}

// 0x71002861b4
// FAKE: (docs/FAKES.md) nn::util::SinCosEst with the cosine's first step loading its second
// coefficient before the product (main's order here; the SDK inline gives the product first).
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

Quat Quat::FromYawPitchRoll(f32 yaw, f32 pitch, f32 roll) {
    f32 sr, cr, sp, cp, sy, cy;
    SinCosEstQuat(&sr, &cr, roll * 0.5f);
    SinCosEstQuat(&sp, &cp, pitch * 0.5f);
    SinCosEstQuat(&sy, &cy, yaw * 0.5f);
    return Quat(sp * cy * cr + cp * sy * sr, cp * sy * cr - sp * cy * sr, cp * cy * sr - sp * sy * cr,
                cp * cy * cr + sp * sy * sr);
}

namespace {

__attribute__((always_inline)) inline Quat SlerpInline(const Quat& a, const Quat& b, f32 t) {
    float32x4_t va = a._v;
    float32x4_t vb = b._v;
    f32 dot = vget_lane_f32(nn::util::neon::VectorDot(va, vb), 0);
    f32 cosTheta = dot >= 0.0f ? dot : -dot;
    f32 sign = dot >= 0.0f ? 1.0f : -1.0f;
    dot = cosTheta;
    f32 theta = nn::util::AcosEst(dot);
    f32 sinTheta = nn::util::SinEst(theta);
    float32x2_t angles = vmul_n_f32(float32x2_t{1.0f - t, t}, theta);
    float32x2_t sins = SinEst2(angles);
    f32 sin0 = vget_lane_f32(sins, 0);
    f32 sin1 = vget_lane_f32(sins, 1);
    f32 invSin = 1.0f / sinTheta;
    f32 scale0 = invSin * sin0;
    f32 scale1 = invSin * (sign * sin1);
    bool small = dot > 1.0f - nn::util::detail::FloatQuaternionEpsilon;
    scale0 = small ? (1.0f - t) : scale0;
    scale1 = small ? (sign * t) : scale1;
    return Quat(vfmaq_n_f32(vmulq_n_f32(va, scale0), vb, scale1));
}

// FAKE (docs/FAKES.md): a copy of SlerpInline for Squad's final slerp only, with `sign * t` computed
// after scale1 (main's register choice for the tail there; the first two copies need the other order).
__attribute__((always_inline)) inline Quat SlerpInlineLast(const Quat& a, const Quat& b, f32 t) {
    float32x4_t va = a._v;
    float32x4_t vb = b._v;
    f32 dot = vget_lane_f32(nn::util::neon::VectorDot(va, vb), 0);
    f32 cosTheta = dot >= 0.0f ? dot : -dot;
    f32 sign = dot >= 0.0f ? 1.0f : -1.0f;
    dot = cosTheta;
    f32 theta = nn::util::AcosEst(dot);
    f32 sinTheta = nn::util::SinEst(theta);
    float32x2_t angles = vmul_n_f32(float32x2_t{1.0f - t, t}, theta);
    float32x2_t sins = SinEst2(angles);
    f32 sin0 = vget_lane_f32(sins, 0);
    f32 sin1 = vget_lane_f32(sins, 1);
    f32 invSin = 1.0f / sinTheta;
    f32 scale0 = invSin * sin0;
    f32 scale1 = invSin * (sign * sin1);
    f32 st = sign * t;
    bool small = dot > 1.0f - nn::util::detail::FloatQuaternionEpsilon;
    scale0 = small ? (1.0f - t) : scale0;
    scale1 = small ? st : scale1;
    return Quat(vfmaq_n_f32(vmulq_n_f32(va, scale0), vb, scale1));
}

}  // namespace

// 0x710028523c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) Quat Quat::Squad(const Quat& a, const Quat& b, const Quat& c, const Quat& d, f32 t) {
    f32 t2 = 2.0f * t * (1.0f - t);
    Quat qa = a;
    Quat qd = d;
    Quat qb = b;
    Quat qc = c;
    Quat outer = SlerpInline(qa, qd, t);
    Quat inner = SlerpInline(qb, qc, t);
    return SlerpInlineLast(outer, inner, t2);
}

// 0x71002838f8
Vec3 Quat::ToAxisAngle() const {
    f32 x = get_x();
    f32 y = get_y();
    f32 w = get_w();
    f32 xx = x * x;
    f32 yy = y * y;
    f32 ww = w * w;
    f32 z = get_z();
    f32 zz = z * z;
    f32 lenSq = ww + (zz + (xx + yy));
    f32 s = (x * y + z * w);
    s += s;
    if (s - lenSq >= -FLT_EPSILON) {
        return Vec3(0.0f, 2.0f * nn::util::Atan2Est(x, w), nn::util::FloatPi * 0.5f);
    }
    if (s + lenSq <= FLT_EPSILON) {
        return Vec3(0.0f, -2.0f * nn::util::Atan2Est(x, w), nn::util::FloatPi * -0.5f);
    }
    f32 vx = nn::util::Atan2Est(w * (x + x) - z * (y + y), ww + ((yy - xx) - zz));
    f32 vy = nn::util::Atan2Est(w * (y + y) - z * (x + x), ww + ((xx - yy) - zz));
    f32 vz = nn::util::AsinEst(s / lenSq);
    return Vec3(vx, vy, vz);
}

// 0x71002864b0
Quat Quat::SetRotationArc(const Vec3& from, const Vec3& to) {
    return Quat(nn::util::neon::QuaternionMakeVectorRotation(from._v, to._v));
}

}  // namespace math
