#pragma once

// Fast trigonometric estimates from the NintendoSDK's nn::util. The game has them
// inlined, so only the constant tables they read survive as imports from nnSdk
// (nn::util::detail::FloatPi, SinCoefficients, ...). Their bodies here are rebuilt from the
// game's inlined copies; the function names follow the SDK's `...Est` naming (see NAME_PROVENANCE.md).

#include <arm_neon.h>
#include <cmath>

namespace nn {
namespace util {

// The SDK's public pi (nnSdk import; the same value as detail::FloatPi).
extern const float FloatPi;

namespace detail {

extern const float FloatPi;
extern const float Float2Pi;
extern const float FloatPiDivided2;
extern const float Float1Divided2Pi;
extern const float FloatDegree180;

// Polynomial coefficients, highest power first.
extern const float SinCoefficients[5];
extern const float CosCoefficients[5];
extern const float AtanCoefficients[8];

/**
 * Reduces `radian` to [-pi/2, pi/2]. Returns the reduced angle; `sign` is set to -1 when the
 * angle was reflected about +-pi/2 (cosine changes sign), +1 otherwise.
 */
inline float ReduceRadian(float* sign, float radian) {
    float rounding = radian >= 0.0f ? 0.5f : -0.5f;
    float turns = static_cast<float>(static_cast<int>(radian * Float1Divided2Pi + rounding));
    radian -= Float2Pi * turns;
    if (radian > FloatPiDivided2) {
        radian = FloatPi - radian;
        *sign = -1.0f;
    } else if (radian < -FloatPiDivided2) {
        radian = -FloatPi - radian;
        *sign = -1.0f;
    } else {
        *sign = 1.0f;
    }
    return radian;
}

/** atan(x) for x in [-1, 1]. */
inline float AtanPoly(float x) {
    float x2 = x * x;
    float y = AtanCoefficients[0];
    y = x2 * y - AtanCoefficients[1];
    y = AtanCoefficients[2] + x2 * y;
    y = x2 * y - AtanCoefficients[3];
    y = AtanCoefficients[4] + x2 * y;
    y = x2 * y - AtanCoefficients[5];
    y = AtanCoefficients[6] + x2 * y;
    y = x2 * y - AtanCoefficients[7];
    y = x2 * y + 1.0f;
    return x * y;
}

/**
 * The arctangent of the complementary or supplementary angle: `offset` (a constant read here, in
 * the polynomial's own scope) plus or minus the polynomial. Reading the constant inside keeps its
 * load in the same debug scope as the polynomial: with -g, a load from the caller's scope that the
 * scheduler sinks into the polynomial cuts the scope's variable ranges, and the debug values
 * re-emitted after it change main's A57 FP register choice (math::AtanDeg, Atan2Deg). The
 * polynomial is written out in each (a call to AtanPoly would be a scope of its own again).
 */
inline float AtanPolyAdd(const float& constant, float x) {
    float offset = constant;
    float x2 = x * x;
    float y = AtanCoefficients[0];
    y = x2 * y - AtanCoefficients[1];
    y = AtanCoefficients[2] + x2 * y;
    y = x2 * y - AtanCoefficients[3];
    y = AtanCoefficients[4] + x2 * y;
    y = x2 * y - AtanCoefficients[5];
    y = AtanCoefficients[6] + x2 * y;
    y = x2 * y - AtanCoefficients[7];
    y = x2 * y + 1.0f;
    return offset + x * y;
}

inline float AtanPolySub(const float& constant, float x) {
    float offset = constant;
    float x2 = x * x;
    float y = AtanCoefficients[0];
    y = x2 * y - AtanCoefficients[1];
    y = AtanCoefficients[2] + x2 * y;
    y = x2 * y - AtanCoefficients[3];
    y = AtanCoefficients[4] + x2 * y;
    y = x2 * y - AtanCoefficients[5];
    y = AtanCoefficients[6] + x2 * y;
    y = x2 * y - AtanCoefficients[7];
    y = x2 * y + 1.0f;
    return offset - x * y;
}

inline float AtanPolyNegAdd(const float& constant, float x) {
    float offset = -constant;
    float x2 = x * x;
    float y = AtanCoefficients[0];
    y = x2 * y - AtanCoefficients[1];
    y = AtanCoefficients[2] + x2 * y;
    y = x2 * y - AtanCoefficients[3];
    y = AtanCoefficients[4] + x2 * y;
    y = x2 * y - AtanCoefficients[5];
    y = AtanCoefficients[6] + x2 * y;
    y = x2 * y - AtanCoefficients[7];
    y = x2 * y + 1.0f;
    return offset + x * y;
}

inline float AtanPolyNegSub(const float& constant, float x) {
    float offset = -constant;
    float x2 = x * x;
    float y = AtanCoefficients[0];
    y = x2 * y - AtanCoefficients[1];
    y = AtanCoefficients[2] + x2 * y;
    y = x2 * y - AtanCoefficients[3];
    y = AtanCoefficients[4] + x2 * y;
    y = x2 * y - AtanCoefficients[5];
    y = AtanCoefficients[6] + x2 * y;
    y = x2 * y - AtanCoefficients[7];
    y = x2 * y + 1.0f;
    return offset - x * y;
}

}  // namespace detail

// The polynomials are evaluated by Horner's scheme, innermost coefficient first, each multiply
// written inside the add (no named product). Written inside each function (not in a shared
// helper), the steps keep the operand order of the game's code; with -g this form also leaves the
// debug values main's A57 FP load balancing sees (snd::coef::Apf::Calc, PeakingEQ::Calc).

/** sin(x) = x * (1 - x^2/3! + x^4/5! - ...) */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline float SinEst(float radian) {
    float sign;
    float x = detail::ReduceRadian(&sign, radian);
    float x2 = x * x;
    float y = detail::SinCoefficients[0];
    y = detail::SinCoefficients[1] - y * x2;
    y = x2 * y - detail::SinCoefficients[2];
    y = x2 * y + detail::SinCoefficients[3];
    y = x2 * y - detail::SinCoefficients[4];
    y = x2 * y + 1.0f;
    return x * y;
}

/** cos(x) = 1 - x^2/2! + x^4/4! - ... */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline float CosEst(float radian) {
    float sign;
    float x = detail::ReduceRadian(&sign, radian);
    float x2 = x * x;
    float y = detail::CosCoefficients[0];
    y = detail::CosCoefficients[1] - y * x2;
    y = x2 * y - detail::CosCoefficients[2];
    y = x2 * y + detail::CosCoefficients[3];
    y = x2 * y - detail::CosCoefficients[4];
    y = x2 * y + 1.0f;
    return sign * y;
}

/**
 * Each polynomial one expression after its first coefficient, and the sine finished before the
 * cosine: with -g that is main's register choice (math::Mtx44::PerspectiveFieldOfViewRightHanded,
 * TanDeg, TanRad, gfx::cam::View::getExtLookAt).
 */
inline void SinCosEst(float* pOutSin, float* pOutCos, float radian) {
    float sign;
    float x = detail::ReduceRadian(&sign, radian);
    float x2 = x * x;
    float s = detail::SinCoefficients[0];
    s = x2 * (x2 * (x2 * (x2 * (detail::SinCoefficients[1] - s * x2) - detail::SinCoefficients[2]) +
                    detail::SinCoefficients[3]) -
              detail::SinCoefficients[4]) +
        1.0f;
    s = x * s;
    float c = detail::CosCoefficients[0];
    c = x2 * (x2 * (x2 * (x2 * (detail::CosCoefficients[1] - c * x2) - detail::CosCoefficients[2]) +
                    detail::CosCoefficients[3]) -
              detail::CosCoefficients[4]) +
        1.0f;
    c = sign * c;
    *pOutSin = s;
    *pOutCos = c;
}

inline float TanEst(float radian) {
    float sinValue;
    float cosValue;
    SinCosEst(&sinValue, &cosValue, radian);
    return sinValue / cosValue;
}

namespace neon {

inline void VectorSinCosEst(float32x4_t* pOutSin, float32x4_t* pOutCos, float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(::nn::util::detail::FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-::nn::util::detail::FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), x2, vdupq_n_f32(-CosCoefficients[0]));
    float32x4_t s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), x2, vdupq_n_f32(-SinCoefficients[0]));
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), x2, c);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), x2, s);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), x2, c);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), x2, s);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), x2, c);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), x2, s);
    c = vfmaq_f32(vdupq_n_f32(1.0f), x2, c);
    s = vfmaq_f32(vdupq_n_f32(1.0f), x2, s);
    s = vmulq_f32(x, s);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    *pOutSin = s;
    *pOutCos = c;
}

inline float32x4x4_t MatrixSetRotateXyz(float32x4_t radian) {
    float32x4_t s, c;
    VectorSinCosEst(&s, &c, radian);
    float32x2_t c_hi = vget_high_f32(c);
    float32x2_t s_hi = vget_high_f32(s);
    float32x2_t czsz = vzip1_f32(c_hi, s_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x2_t zero = vdup_n_f32(0.0f);
    float32x4_t szcz = vcombine_f32(szcz2, zero);
    float32x2_t cy_dup = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy_dup, 1);
    float32x2_t sy_cy = vmul_f32(vdup_n_f32(vgetq_lane_f32(s, 1)), czsz);
    float32x4_t q = vcombine_f32(sy_cy, cy_0);
    float32x4_t row0 = vcombine_f32(
        vmul_f32(czsz, cy_dup),
        vmul_f32(vset_lane_f32(0.0f, vdup_n_f32(vgetq_lane_f32(s, 1)), 1), float32x2_t{-1.0f, 0.0f}));
    float32x4_t row1 = vaddq_f32(vmulq_f32(vmulq_laneq_f32(szcz, c, 0), float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f}),
                                 vmulq_laneq_f32(q, s, 0));
    float32x4_t row2 = vaddq_f32(vmulq_f32(vmulq_laneq_f32(szcz, s, 0), float32x4_t{1.0f, -1.0f, 0.0f, 0.0f}),
                                 vmulq_laneq_f32(q, c, 0));
    float32x4x4_t r;
    r.val[0] = row0;
    r.val[1] = row1;
    r.val[2] = row2;
    r.val[3] = vdupq_n_f32(0.0f);
    return r;
}

}  // namespace neon

// FAKE: always_inline. The game inlines all four polynomial copies; a plain `inline` is over
// clang's -O3 threshold and stays a call.
__attribute__((always_inline)) inline float AtanEst(float x) {
    if (x >= 0.0f) {
        if (x > 1.0f) {
            return detail::AtanPolySub(detail::FloatPiDivided2, 1.0f / x);
        }
        return detail::AtanPoly(x);
    }
    if (x < -1.0f) {
        return detail::AtanPolyNegAdd(detail::FloatPiDivided2, -1.0f / x);
    }
    return detail::AtanPoly(x);
}

// FAKE: always_inline, as for AtanEst (eight polynomial copies).
__attribute__((always_inline)) inline float Atan2Est(float y, float x) {
    if (x == 0.0f && y == 0.0f) {
        return 0.0f;
    }
    if (x >= 0.0f) {
        if (y >= 0.0f) {
            if (x >= y) {
                return detail::AtanPoly(y / x);
            }
            return detail::AtanPolySub(detail::FloatPiDivided2, x / y);
        }
        y = -y;
        if (x >= y) {
            return -detail::AtanPoly(y / x);
        }
        return detail::AtanPolyNegAdd(detail::FloatPiDivided2, x / y);
    }
    x = -x;
    if (y >= 0.0f) {
        if (x >= y) {
            return detail::AtanPolySub(detail::FloatPi, y / x);
        }
        return detail::AtanPolyAdd(detail::FloatPiDivided2, x / y);
    }
    y = -y;
    if (x >= y) {
        return detail::AtanPolyNegAdd(detail::FloatPi, y / x);
    }
    return detail::AtanPolyNegSub(detail::FloatPiDivided2, x / y);
}

// sin(pi/4): beyond it the arcsine goes through the complementary angle.
const float AsinAtanThreshold = 0.70710677f;

// FAKE: always_inline, as for AtanEst.
__attribute__((always_inline)) inline float AsinEst(float x) {
    if (x >= 0.0f) {
        if (x > AsinAtanThreshold) {
            return detail::FloatPiDivided2 - detail::AtanPoly(std::sqrt(1.0f - x * x) / x);
        }
        return detail::AtanPoly(x / std::sqrt(1.0f - x * x));
    }
    if (x < -AsinAtanThreshold) {
        return -detail::FloatPiDivided2 + detail::AtanPoly(-std::sqrt(1.0f - x * x) / x);
    }
    return -detail::AtanPoly(-x / std::sqrt(1.0f - x * x));
}

// FAKE: always_inline, as for AtanEst.
__attribute__((always_inline)) inline float AcosEst(float x) {
    if (x >= 0.0f) {
        if (x > AsinAtanThreshold) {
            return detail::AtanPoly(std::sqrt(1.0f - x * x) / x);
        }
        return detail::FloatPiDivided2 - detail::AtanPoly(x / std::sqrt(1.0f - x * x));
    }
    if (x < -AsinAtanThreshold) {
        return detail::FloatPi - detail::AtanPoly(-std::sqrt(1.0f - x * x) / x);
    }
    return detail::FloatPiDivided2 + detail::AtanPoly(-x / std::sqrt(1.0f - x * x));
}

inline float DegreeToRadian(float degree) {
    return detail::FloatPi / detail::FloatDegree180 * degree;
}

inline float RadianToDegree(float radian) {
    return radian * (detail::FloatDegree180 / detail::FloatPi);
}

}  // namespace util
}  // namespace nn
