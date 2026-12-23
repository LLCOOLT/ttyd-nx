// NintendoWare g3d's skeletal animation blender (0x7100370d0c-0x7100375104): the blend and
// apply steps that SkeletalAnimBlender::Blend and ApplyTo call through s_pFuncBlend and
// s_pFuncApplyTo. SDK code built with the game (LTO), written from main's code.

#include <arm_neon.h>

#include <cmath>
#include <cstring>

#include "fake.h"

#include "nn/g3d/g3d_AnimObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_Vector.h"

namespace nn {
namespace util {
namespace detail {
// The angle index of pi (nnSdk import), and the 256 samples of sin and cos over a full turn.
extern const u32 AngleIndexHalfRound;
struct SinCosSample {
    float cosValue;
    float sinValue;
    float cosDelta;
    float sinDelta;
};
extern const SinCosSample SinCosSampleTable[];
}  // namespace detail
}  // namespace util
}  // namespace nn

namespace nn {
namespace g3d {

namespace {

// One bone of the blended result (0x50 bytes).
struct BlendResult {
    nn::util::Vector3fType scale;      // 0x00
    nn::util::Vector3fType translate;  // 0x10
    // A quaternion (modes 2 and 3), or the x and y axes of the rotation (modes 0 and 1).
    nn::util::Vector4fType rotate[2];  // 0x20
    u32 flag;                          // 0x40
    f32 weight;                        // 0x44
    u8 pad_48[0x50 - 0x48];
};

// The identity bits of a result's flags, inverted into the local matrix's.
const u32 FLAG_RESULT_MASK = 0x0f800000;

// Four lanes picked by byte index (0-15 from `a`, 16-31 from `b`), two lanes per half.
inline float32x4_t Lookup(float32x4_t a, float32x4_t b, uint8x8_t low, uint8x8_t high) {
    uint8x16x2_t table = {{vreinterpretq_u8_f32(a), vreinterpretq_u8_f32(b)}};
    return vcombine_f32(vreinterpret_f32_u8(vqtbl2_u8(table, low)), vreinterpret_f32_u8(vqtbl2_u8(table, high)));
}

// The rotation rows of a unit quaternion (as gfx::ExponentialFog::calc has it inlined).
inline void RotationRows(float32x4_t q, float32x4_t& row0, float32x4_t& row1, float32x4_t& row2) {
    using namespace nn::util::neon;
    const uint32x4_t xyzMask = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0u};
    const uint8x8_t swizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};
    float32x4_t xyz = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(q), xyzMask));
    float32x2_t x0 = VectorSwizzle2(xyz, detail::SwizzleXW);
    float32x4_t yxx = vcombine_f32(vrev64_f32(vget_low_f32(xyz)), x0);
    float32x4_t zzy = VectorSwizzle(xyz, swizzleZZ, detail::SwizzleYW);
    float32x4_t squaresA = vmulq_f32(yxx, yxx);
    float32x4_t squaresB = vmulq_f32(zzy, zzy);
    squaresA = vaddq_f32(squaresA, squaresA);
    squaresB = vaddq_f32(squaresB, squaresB);
    // FAKE: an empty asm hides `squaresB` from the optimiser.
    FAKE_VALUE_FP(squaresB);
    float32x4_t ones = {1.0f, 1.0f, 1.0f, 0.0f};
    FAKE_VALUE_FP(ones);
    float32x4_t yzx = VectorSwizzle(xyz, detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t products = vmulq_f32(yzx, xyz);
    products = vaddq_f32(products, products);
    FAKE_VALUE_FP(products);
    float32x4_t diagonal = vsubq_f32(ones, vaddq_f32(squaresB, squaresA));
    float32x4_t zxy = VectorSwizzle(xyz, detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t withW = vmulq_laneq_f32(zxy, q, 3);
    withW = vaddq_f32(withW, withW);
    float32x4_t sums = vaddq_f32(products, withW);
    float32x4_t differences = vsubq_f32(products, withW);
    const uint8x8_t lastLow = {8, 9, 10, 11, 20, 21, 22, 23};
    const uint8x8_t lastHigh = {28, 29, 30, 31, 28, 29, 30, 31};
    const uint8x8_t mixedLow = {0, 1, 2, 3, 24, 25, 26, 27};
    const uint8x8_t mixedHigh = {16, 17, 18, 19, 4, 5, 6, 7};
    float32x4_t last = Lookup(sums, differences, lastLow, lastHigh);
    float32x4_t mixed = Lookup(sums, differences, mixedLow, mixedHigh);
    const uint8x8_t row0Low = {0, 1, 2, 3, 16, 17, 18, 19};
    const uint8x8_t row0High = {20, 21, 22, 23, 12, 13, 14, 15};
    const uint8x8_t row1Low = {24, 25, 26, 27, 4, 5, 6, 7};
    const uint8x8_t row1High = {28, 29, 30, 31, 12, 13, 14, 15};
    const uint8x8_t row2Low = {16, 17, 18, 19, 20, 21, 22, 23};
    const uint8x8_t row2High = {8, 9, 10, 11, 12, 13, 14, 15};
    row0 = Lookup(diagonal, mixed, row0Low, row0High);
    row1 = Lookup(diagonal, mixed, row1Low, row1High);
    row2 = Lookup(diagonal, last, row2Low, row2High);
}

// (x, y, z, 0), z's bits moved in through a general register (`fmov w, s` / `mov w, v.s[n]`, then
// `fmov d, x`): how the SDK's matrix code makes a 3-vector row.
inline float32x4_t MakeVector3(float x, float y, u32 zBits) {
    float32x2_t xy = {x, y};
    return vcombine_f32(xy, vcreate_f32(zBits));
}

template <int Lane>
inline u32 LaneBits(float32x4_t v) {
    return vgetq_lane_u32(vreinterpretq_u32_f32(v), Lane);
}

// Writes row `Lane` of the rotation from lane `Lane` of the three axes (the axes are the
// matrix's columns) and rewrites the translation row as a 3-vector, w 0.
template <int Lane>
inline void SetRotationRow(float32x4_t* rows, float32x4_t axisX, float32x4_t axisY, float32x4_t axisZ) {
    rows[Lane] = MakeVector3(vgetq_lane_f32(axisX, Lane), vgetq_lane_f32(axisY, Lane), LaneBits<Lane>(axisZ));
    rows[3] = MakeVector3(vgetq_lane_f32(rows[3], 0), vgetq_lane_f32(rows[3], 1), LaneBits<2>(rows[3]));
}

}  // namespace

// 0x7100373bd8 (0), 0x7100373e4c (1): the result holds the rotation's x and y axes; z is their
// cross product and x is made again from y and z, all normalised (a zero axis leaves the
// rotation as it was). 0x71003740c0 (2), 0x710037425c (3): the result holds a quaternion.
template <int Mode>
void SkeletalAnimBlender::ApplyToImpl(SkeletonObj* skeleton) const {
    using namespace nn::util::neon;
    m_Flag |= 8;
    const BlendResult* pResults = static_cast<const BlendResult*>(m_pResultBuffer);
    LocalMtx* pLocals = skeleton->GetLocalMtxArray();
    for (int i = 0; i < m_BoneCount; ++i) {
        const BlendResult* pResult = &pResults[i];
        LocalMtx* pLocal = &pLocals[i];
        pLocal->flag = ((pResult->flag & FLAG_RESULT_MASK) | (pLocal->flag & ~FLAG_RESULT_MASK)) ^ FLAG_RESULT_MASK;
        pLocal->scale = pResult->scale;
        pLocal->mtx._m.val[3] = pResult->translate._v;
        if constexpr ((Mode & 2) != 0) {
            float32x4_t r0, r1, r2;
            RotationRows(pResult->rotate[0]._v, r0, r1, r2);
            pLocal->mtx._m.val[1] = r1;
            pLocal->mtx._m.val[0] = r0;
            pLocal->mtx._m.val[2] = r2;
        } else {
            float lengthSquaredY = VectorLengthSquared(pResult->rotate[1]._v);
            if (lengthSquaredY == 0.0f) {
                continue;
            }
            float32x4_t axisZ = VectorCross(pResult->rotate[0]._v, pResult->rotate[1]._v);
            float lengthSquaredZ = VectorLengthSquared(axisZ);
            if (lengthSquaredZ == 0.0f) {
                continue;
            }
            float invY = 1.0f / std::sqrt(lengthSquaredY);
            float invZ = 1.0f / std::sqrt(lengthSquaredZ);
            float32x4_t axisY = vmulq_n_f32(pResult->rotate[1]._v, invY);
            axisZ = vmulq_n_f32(axisZ, invZ);
            float32x4_t axisX = VectorCross(axisY, axisZ);
            float32x4_t* rows = pLocal->mtx._m.val;
            SetRotationRow<0>(rows, axisX, axisY, axisZ);
            SetRotationRow<1>(rows, axisX, axisY, axisZ);
            SetRotationRow<2>(rows, axisX, axisY, axisZ);
        }
    }
}

namespace {

// One animation's result for a bone (0x30 bytes): its identity bits, scale and translate, then the
// rotation as a quaternion (x, y, z, w) or, in the packed forms, three Euler angles.
struct AnimBoneResult {
    u32 flag;           // 0x00
    f32 scale[3];       // 0x04
    f32 translate[3];   // 0x10
    u32 pad_1c;
    f32 rotate[4];      // 0x20
};
static_assert(sizeof(AnimBoneResult) == 0x30, "AnimBoneResult layout");

// What the blender's callback is given for a bone (slot 2 of the callback's vtable).
struct BlendCallbackArg {
    void* pad;
    u32 boneIndex;
    f32 weight;
};

class IBlendCallback {
public:
    virtual ~IBlendCallback() {}
    virtual void Exec(BlendCallbackArg* arg);
};

// The bind pose of a bone (0x60 bytes of the skeleton's resource).
struct BindBone {
    u8 pad_00[0x34];
    u32 flag;           // 0x34: rotation mode in bits 4-6 (0: the quaternion as stored)
    f32 scale[3];       // 0x38
    f32 rotate[4];      // 0x44 (Euler angles, or a quaternion)
    f32 translate[3];   // 0x54
    u8 pad_60[0x60 - 0x60];
};

inline void QuaternionToAxes(const f32* q, f32* axisX, f32* axisY) {
    f32 x = q[0], y = q[1], z = q[2], w = q[3];
    axisX[0] = 1.0f - 2.0f * (y * y + z * z);
    axisX[1] = 2.0f * (x * y + z * w);
    axisX[2] = 2.0f * (x * z - y * w);
    axisX[3] = 0.0f;
    axisY[0] = 2.0f * (x * y - z * w);
    axisY[1] = 1.0f - 2.0f * (x * x + z * z);
    axisY[2] = 2.0f * (y * z + x * w);
    axisY[3] = 0.0f;
}

inline f32* Floats(nn::util::Vector3fType& v) { return reinterpret_cast<f32*>(&v._v); }
inline f32* Floats(nn::util::Vector4fType& v) { return reinterpret_cast<f32*>(&v._v); }

inline void Lerp4(f32* dst, const f32* src, f32 weight, bool overwrite) {
    for (int i = 0; i < 4; ++i) {
        dst[i] = overwrite ? src[i] : dst[i] * (1.0f - weight) + src[i] * weight;
    }
}


// The sine of two angles at once (as math::Quat::Slerp's SinEst2 in src/math/quat.cpp).
// FAKE: an invented local helper standing for the SDK's 2-lane form.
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
    float32x2_t s = vfma_f32(vdup_n_f32(SinCoefficients[1]), x2, vdup_n_f32(-SinCoefficients[0]));
    s = vfma_f32(vdup_n_f32(-SinCoefficients[2]), s, x2);
    s = vfma_f32(vdup_n_f32(SinCoefficients[3]), s, x2);
    s = vfma_f32(vdup_n_f32(-SinCoefficients[4]), s, x2);
    s = vfma_f32(vdup_n_f32(1.0f), s, x2);
    return vmul_f32(x, s);
}

// SlerpImpl<1>'s copy: the SDK's MatrixSetRotateXyz as Mtx43::SetRotate builds it (cos(y) times (1, 0)
// is a real fmul by the (1, 0) constant in main), with VectorSinCosEst's sine polynomial finished
// before the cosine's (main computes the whole sine first here). Each step is `vfmaq(coefficient,
// poly, x2)` (main's `fmla v, x2, poly` operand order) and the cosine starts from its first
// coefficient (main loads CosCoefficients[0] before [1]). The tail's statement order gives main's
// registers and schedule: the cos(y) lanes and high halves, then the sin(y) lanes, then the products,
// with both q * sin(x) and q * cos(x) made before the first sum.
inline float32x4x4_t RotateXyzForSlerp(float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), x2, vdupq_n_f32(-SinCoefficients[0]));
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t c = vdupq_n_f32(-CosCoefficients[0]);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    float32x2_t cosYdup = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cosYY = vset_lane_f32(vgetq_lane_f32(c, 1), cosYdup, 1);
    float32x2_t cosZw = vget_high_f32(c);
    float32x2_t sinZw = vget_high_f32(s);
    float32x2_t czsz = vget_low_f32(vzip2q_f32(c, s));
    float32x2_t sinYdup = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t row0hi = vmul_f32(vset_lane_f32(0.0f, sinYdup, 1), float32x2_t{-1.0f, 0.0f});
    float32x2_t sinYY = vset_lane_f32(vgetq_lane_f32(s, 1), sinYdup, 1);
    float32x2_t cosY0 = vset_lane_f32(0.0f, cosYdup, 1);
    float32x2_t qhi = vmul_f32(cosY0, float32x2_t{1.0f, 0.0f});
    float32x2_t m0lo = vmul_f32(czsz, cosYY);
    float32x4_t q = vcombine_f32(vmul_f32(sinYY, czsz), qhi);
    float32x4_t szcz = vcombine_f32(vzip_f32(sinZw, cosZw).val[0], vdup_n_f32(0.0f));
    f32 sx = vgetq_lane_f32(s, 0);
    f32 cx = vgetq_lane_f32(c, 0);
    float32x4_t szczCx = vmulq_f32(vmulq_n_f32(szcz, cx), float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f});
    float32x4_t qsx = vmulq_n_f32(q, sx);
    float32x4_t qcx = vmulq_n_f32(q, cx);
    float32x4x4_t m;
    m.val[1] = vaddq_f32(szczCx, qsx);
    m.val[2] = vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, sx), float32x4_t{1.0f, -1.0f, 0.0f, 0.0f}), qcx);
    m.val[0] = vcombine_f32(m0lo, row0hi);
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}

// The same rotation for the bind pose of BlendImpl, in the statement order main's schedule of that
// loop follows: the cos(y) products first (cosYY, then czsz * cosYY), then sin(y), with q * sin(x)
// as its own temporary. SlerpImpl<1> keeps the form above (this order costs it lines).
// czsz is one shuffle of c and s (not a zip of their high halves): one level less of Reassociate
// rank, so the post-link pass puts it left of sinYY in their product as main has it.
inline float32x4x4_t RotateXyz(float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t s = vdupq_n_f32(-SinCoefficients[0]);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t c = vdupq_n_f32(-CosCoefficients[0]);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    float32x2_t cosYdup = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cosYY = vset_lane_f32(vgetq_lane_f32(c, 1), cosYdup, 1);
    float32x2_t cosZw = vget_high_f32(c);
    float32x2_t sinZw = vget_high_f32(s);
    float32x2_t czsz = vget_low_f32(vzip2q_f32(c, s));
    float32x2_t m0lo = vmul_f32(czsz, cosYY);
    float32x2_t cosY0 = vset_lane_f32(0.0f, cosYdup, 1);
    float32x2_t qhi = vmul_f32(cosY0, float32x2_t{1.0f, 0.0f});
    float32x2_t sinYdup = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t row0hi = vmul_f32(vset_lane_f32(0.0f, sinYdup, 1), float32x2_t{-1.0f, 0.0f});
    float32x2_t sinYY = vset_lane_f32(vgetq_lane_f32(s, 1), sinYdup, 1);
    f32 sx = vgetq_lane_f32(s, 0);
    f32 cx = vgetq_lane_f32(c, 0);
    float32x2_t szcz2 = vzip_f32(sinZw, cosZw).val[0];
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t q = vcombine_f32(vmul_f32(sinYY, czsz), qhi);
    float32x4x4_t m;
    float32x4_t qsx = vmulq_n_f32(q, sx);
    m.val[1] = vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, cx), float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f}), qsx);
    m.val[2] = vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, sx), float32x4_t{1.0f, -1.0f, 0.0f, 0.0f}), vmulq_n_f32(q, cx));
    m.val[0] = vcombine_f32(m0lo, row0hi);
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}
}  // namespace

// 0x7100374608 (0), 0x7100374b10 (1): the spherical interpolation of the result's quaternion
// towards the animation's. Mode 1 takes the target as Euler angles. The body is
// math::Quat::Slerp's (AcosEst, SinEst, the 2-lane sine) with t = weight / ((1 - weight) + weight).
// The whole-vector copy of the weight-1 path and the vst1q of the blend have different alignments,
// so the two stores stay apart as in main (one aligned store would be sunk into a shared tail).
template <int Mode>
void SkeletalAnimBlender::SlerpImpl(void* pResult, const void* pTarget, f32 weight) {
    float32x4_t* current = reinterpret_cast<float32x4_t*>(static_cast<u8*>(pResult) + 0x20);
    const f32* source = reinterpret_cast<const f32*>(static_cast<const u8*>(pTarget) + 0x20);
    float32x4_t target;
    if constexpr (Mode == 1) {
        // The angles as (x, y) and (z, 0): main reads z as a 32-bit integer zero-extended to 64
        // bits (`ldr w8; fmov d2, x8`), which the integer copy gives (a float lane load does not).
        float32x2_t xy = vld1_f32(source);
        u32 zbits;
        __builtin_memcpy(&zbits, source + 2, 4);
        float32x4_t angles = vcombine_f32(xy, vcreate_f32(zbits));
        target = nn::util::neon::QuaternionFromMatrix(RotateXyzForSlerp(angles));
    } else {
        target = *reinterpret_cast<const float32x4_t*>(source);
    }
    if (weight == 1.0f) {
        *current = target;
        return;
    }
    float32x4_t va = *current;
    f32 from = 1.0f - weight;
    f32 t = weight / (from + weight);
    f32 dot = vget_lane_f32(nn::util::neon::VectorDot(target, va), 0);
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
    vst1q_f32(reinterpret_cast<f32*>(current), vfmaq_n_f32(vmulq_n_f32(va, scale0), target, scale1));
}

namespace {

// (x, y, z, 0) from three packed floats: x and y as one 8-byte load, z zero-extended into the
// upper half (main's `ldr d; ldr w; fmov d, x; mov v.d[1]`).
inline float32x4_t LoadFloat3(const f32* value) {
    u32 z;
    std::memcpy(&z, &value[2], sizeof(z));
    return vcombine_f32(vld1_f32(value), vcreate_f32(static_cast<u64>(z)));
}

// sin and cos by the SDK's sample table (nn::util::SinTable, CosTable and RadianToAngleIndex): the
// top 8 bits of the angle index pick the sample, the low 24 interpolate.
inline u32 RadianToAngleIndex(f32 radian) {
    using namespace nn::util::detail;
    return static_cast<u32>(static_cast<s64>(radian * (static_cast<f32>(AngleIndexHalfRound) / FloatPi)));
}

inline f32 SinTable(u32 angle) {
    const nn::util::detail::SinCosSample& sample = nn::util::detail::SinCosSampleTable[(angle >> 24) & 0xff];
    f32 rest = static_cast<f32>(angle & 0xffffff) / 0x1000000;
    return sample.sinValue + sample.sinDelta * rest;
}

inline f32 CosTable(u32 angle) {
    const nn::util::detail::SinCosSample& sample = nn::util::detail::SinCosSampleTable[(angle >> 24) & 0xff];
    f32 rest = static_cast<f32>(angle & 0xffffff) / 0x1000000;
    return sample.cosValue + sample.cosDelta * rest;
}

// Rows 0 and 1 of the rotation by Euler angles x, then y, then z (w 0), from their sines and cosines.
inline void EulerToRows(f32 sx, f32 cx, f32 sy, f32 cy, f32 sz, f32 cz, float32x4_t* pRow0, float32x4_t* pRow1) {
    f32 cxcz = cx * cz;
    f32 sxsy = sx * sy;
    f32 cxsz = cx * sz;
    f32 row0x = cy * cz;
    f32 row0y = sxsy * cz - cxsz;
    f32 sycxcz = sy * cxcz;
    *pRow0 = nn::util::neon::VectorSet(row0x, row0y, sx * sz + sycxcz, 0.0f);
    *pRow1 = nn::util::neon::VectorSet(cy * sz, sxsy * sz + cxcz, sy * cxsz - sx * cz, 0.0f);
}

// Rows 0 and 1 of the rotation of a unit quaternion (w 0). Each component is read at its first use
// and the sums of a row are formed just before it, in the order main's registers follow.
inline void QuaternionToRows(const f32* q, float32x4_t* pRow0, float32x4_t* pRow1) {
    f32 y = q[1], y2 = y + y, yy = y * y2;
    f32 z = q[2], x = q[0], w = q[3];
    f32 z2 = z + z, zz = z * z2;
    f32 x2 = x + x, xx = x * x2;
    f32 xy = y * x2, yz = y2 * z, xz = z * x2;
    f32 w2 = w + w, yw = y * w2, zw = z * w2;
    f32 row0x = 1.0f - yy - zz;
    f32 row0z = xz + yw;
    f32 row0y = xy - zw;
    *pRow0 = nn::util::neon::VectorSet(row0x, row0y, row0z, 0.0f);
    f32 xw = x * w2;
    *pRow1 = nn::util::neon::VectorSet(xy + zw, 1.0f - xx - zz, yz - xw, 0.0f);
}

// The weights are scalars: with the callback (modes 4-7) main multiplies by element (fmul v, v, v.s[0])
// inside the blend; without it the splats are hoisted out of the loop.
inline float32x4_t BlendVector(float32x4_t current, float32x4_t target, f32 from, f32 to) {
    float32x4_t weighted = vmulq_n_f32(target, to);
    return vaddq_f32(vmulq_n_f32(current, from), weighted);
}

}  // namespace

// 0x7100370f1c-0x7100373880: blends `anim` into the result with `weight`. Mode bit 0: the
// animation's rotation is Euler angles (not a quaternion); bit 1: the result holds a quaternion
// (blended with SlerpImpl) and not rows 0 and 1 of the rotation; bit 2: the callback is told
// each bone first. Without an animation the result is the skeleton's bind pose, its rotation
// always as a quaternion.
template <int Mode>
void SkeletalAnimBlender::BlendImpl(SkeletalAnimObj* anim, f32 weight) {
    using namespace nn::util::neon;
    if (anim != nullptr) {
        const AnimBoneResult* animResults = *reinterpret_cast<AnimBoneResult* const*>(
            reinterpret_cast<const u8*>(anim) + 0x48);
        m_Flag |= 8;
        BlendResult* results = static_cast<BlendResult*>(m_pResultBuffer);
        for (int i = 0, count = anim->m_BindCount; i < count; ++i) {
            u32 bind = anim->m_pBindTable[i];
            if ((bind & 0x80000000u) != 0) {
                continue;
            }
            BlendResult* result = &results[bind & 0x7fff];
            f32 boneWeight = weight;
            if constexpr ((Mode & 4) != 0) {
                BlendCallbackArg arg = {nullptr, bind & 0x7fff, weight};
                static_cast<IBlendCallback*>(m_pCallback)->Exec(&arg);
                boneWeight = arg.weight;
            }
            f32 to = boneWeight;
            float32x4_t& resultScale = result->scale._v;
            const AnimBoneResult* animResult = &animResults[i];
            if constexpr ((Mode & 2) != 0) {
                SlerpImpl<Mode & 1>(result, animResult, boneWeight);
            } else {
                float32x4_t row0, row1;
                if constexpr ((Mode & 1) != 0) {
                    // Each angle is read just before its sine, the cosines come after the three sines.
                    u32 angleX = RadianToAngleIndex(animResult->rotate[0]);
                    f32 sx = SinTable(angleX);
                    u32 angleY = RadianToAngleIndex(animResult->rotate[1]);
                    f32 sy = SinTable(angleY);
                    u32 angleZ = RadianToAngleIndex(animResult->rotate[2]);
                    f32 sz = SinTable(angleZ);
                    f32 cx = CosTable(angleX), cy = CosTable(angleY), cz = CosTable(angleZ);
                    EulerToRows(sx, cx, sy, cy, sz, cz, &row0, &row1);
                } else {
                    QuaternionToRows(animResult->rotate, &row0, &row1);
                }
                // Each arm stores its rows, the blend through vst1q (as in SlerpImpl): the alignments differ, so
                // the stores are merged only after main's one address computation above the branch.
                if (boneWeight == 1.0f) {
                    result->rotate[0]._v = row0;
                    result->rotate[1]._v = row1;
                } else if constexpr ((Mode & 4) != 0) {
                    f32 from = 1.0f - boneWeight;
                    vst1q_f32(Floats(result->rotate[0]), BlendVector(result->rotate[0]._v, row0, from, to));
                    vst1q_f32(Floats(result->rotate[1]), BlendVector(result->rotate[1]._v, row1, from, to));
                } else {
                    // Without the callback both rows are weighted before the old ones are read.
                    float32x4_t weighted0 = vmulq_n_f32(row0, to);
                    float32x4_t weighted1 = vmulq_n_f32(row1, to);
                    f32 from = 1.0f - boneWeight;
                    row0 = vaddq_f32(vmulq_n_f32(result->rotate[0]._v, from), weighted0);
                    row1 = vaddq_f32(vmulq_n_f32(result->rotate[1]._v, from), weighted1);
                    vst1q_f32(Floats(result->rotate[0]), row0);
                    vst1q_f32(Floats(result->rotate[1]), row1);
                }
            }
            float32x4_t scale = LoadFloat3(animResult->scale);
            if (boneWeight == 1.0f) {
                resultScale = scale;
                result->translate._v = LoadFloat3(animResult->translate);
            } else {
                // main forms the weight's complement once, before the old scale is read.
                f32 from = 1.0f - boneWeight;
                resultScale = BlendVector(resultScale, scale, from, to);
                float32x4_t translate = LoadFloat3(animResult->translate);
                result->translate._v = BlendVector(result->translate._v, translate, from, to);
            }
            result->flag |= ~animResult->flag;
            result->weight = 0.0f;
        }
        return;
    }
    m_Flag |= 8;
    // The result walked as a pointer of its own (main's preheader sets it up after the flag mask).
    BlendResult* result = static_cast<BlendResult*>(m_pResultBuffer);
    for (int i = 0, count = m_pSkeleton->GetBoneCount(); i < count; ++i, ++result) {
        const BindBone* bone = reinterpret_cast<const BindBone*>(m_pSkeleton->GetResource()->GetBone(i));
        float32x4_t rotation;
        if ((bone->flag & 0x7000) != 0) {
            rotation = QuaternionFromMatrix(RotateXyz(LoadFloat3(bone->rotate)));
        } else {
            rotation = vld1q_f32(bone->rotate);
        }
        result->rotate[0]._v = rotation;
        result->scale._v = LoadFloat3(bone->scale);
        result->translate._v = LoadFloat3(bone->translate);
        result->flag = (result->flag | ~bone->flag) | 0xf078ffffu;
        result->weight = 0.0f;
    }
}

const SkeletalAnimBlender::BlendFunc SkeletalAnimBlender::s_pFuncBlend[8] = {
    &SkeletalAnimBlender::BlendImpl<0>, &SkeletalAnimBlender::BlendImpl<1>, &SkeletalAnimBlender::BlendImpl<2>,
    &SkeletalAnimBlender::BlendImpl<3>, &SkeletalAnimBlender::BlendImpl<4>, &SkeletalAnimBlender::BlendImpl<5>,
    &SkeletalAnimBlender::BlendImpl<6>, &SkeletalAnimBlender::BlendImpl<7>,
};

const SkeletalAnimBlender::ApplyToFunc SkeletalAnimBlender::s_pFuncApplyTo[4] = {
    &SkeletalAnimBlender::ApplyToImpl<0>, &SkeletalAnimBlender::ApplyToImpl<1>,
    &SkeletalAnimBlender::ApplyToImpl<2>, &SkeletalAnimBlender::ApplyToImpl<3>,
};

}  // namespace g3d
}  // namespace nn
