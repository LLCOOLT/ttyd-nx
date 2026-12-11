// NintendoWare g3d's skeletal animation blender (0x7100370d0c-0x7100375104): the blend and
// apply steps that SkeletalAnimBlender::Blend and ApplyTo call through s_pFuncBlend and
// s_pFuncApplyTo. SDK code built with the game (LTO), written from main's code.

#include <arm_neon.h>

#include <cmath>

#include "nn/g3d/g3d_AnimObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/util/util_Vector.h"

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
    const uint8x8_t swizzleYX = {4, 5, 6, 7, 0, 1, 2, 3};
    const uint8x8_t swizzleZZ = {8, 9, 10, 11, 8, 9, 10, 11};
    float32x4_t xyz = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(q), xyzMask));
    float32x4_t yxx = VectorSwizzle(xyz, swizzleYX, detail::SwizzleXW);
    float32x4_t zzy = VectorSwizzle(xyz, swizzleZZ, detail::SwizzleYW);
    float32x4_t squaresA = vmulq_f32(yxx, yxx);
    float32x4_t squaresB = vmulq_f32(zzy, zzy);
    squaresA = vaddq_f32(squaresA, squaresA);
    squaresB = vaddq_f32(squaresB, squaresB);
    const float32x4_t ones = {1.0f, 1.0f, 1.0f, 0.0f};
    float32x4_t diagonal = vsubq_f32(ones, vaddq_f32(squaresB, squaresA));
    float32x4_t yzx = VectorSwizzle(xyz, detail::SwizzleYZ, detail::SwizzleXW);
    float32x4_t zxy = VectorSwizzle(xyz, detail::SwizzleZX, detail::SwizzleYW);
    float32x4_t products = vmulq_f32(yzx, xyz);
    float32x4_t withW = vmulq_laneq_f32(zxy, q, 3);
    products = vaddq_f32(products, products);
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
            RotationRows(pResult->rotate[0]._v, pLocal->mtx._m.val[0], pLocal->mtx._m.val[1], pLocal->mtx._m.val[2]);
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
