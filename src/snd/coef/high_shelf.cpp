#include "snd/coef/bi_quad_coef.h"

namespace snd {
namespace coef {

/** The estimated sine of an angle in radians. */
// FAKE: always_inline: the original has a copy at every use.
__attribute__((always_inline, nodebug)) static inline f32 HighShelfSinEst(f32 radian) {
    f32 sign;
    f32 x = nn::util::detail::ReduceRadian(&sign, radian);
    f32 x2 = x * x;
    f32 y = nn::util::detail::SinCoefficients[0];
    y = nn::util::detail::SinCoefficients[1] - y * x2;
    y = x2 * y - nn::util::detail::SinCoefficients[2];
    y = nn::util::detail::SinCoefficients[3] + x2 * y;
    y = x2 * y - nn::util::detail::SinCoefficients[4];
    y = x2 * y + 1.0f;
    return x * y;
}

/**
 * Works out the coefficients of a filter that raises or lowers everything above its frequency by
 * its gain.
 */
void HighShelf::Calc() {
    f32 omega = GetOmega(m_Frequency);
    f32 cos = nn::util::CosEst(omega);
    f32 sin = HighShelfSinEst(omega);
    f32 amplitude = std::pow(10.0f, m_Gain / 40.0f);
    f32 alpha;
    if (m_UseSlope) {
        alpha = sin * 0.5f * std::sqrt((amplitude + 1.0f / amplitude) * (1.0f / m_Slope - 1.0f) + 2.0f);
    } else {
        alpha = sin / (2.0f * m_Q);
    }
    f32 beta = 2.0f * std::sqrt(amplitude) * alpha;
    f32 ap1 = amplitude + 1.0f;
    f32 am1 = amplitude - 1.0f;
    f32 b0 = amplitude * (ap1 + am1 * cos + beta);
    f32 b1 = -2.0f * amplitude * (am1 + ap1 * cos);
    f32 b2 = amplitude * (ap1 + am1 * cos - beta);
    f32 a0 = ap1 - am1 * cos + beta;
    f32 a1 = 2.0f * (am1 - ap1 * cos);
    f32 a2 = ap1 - am1 * cos - beta;
    SetCoef(a0, a1, a2, b0, b1, b2);
}

}  // namespace coef
}  // namespace snd
