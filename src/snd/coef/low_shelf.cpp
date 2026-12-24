#include "snd/coef/bi_quad_coef.h"

namespace snd {
namespace coef {

/**
 * Works out the coefficients of a filter that raises or lowers everything below its frequency by
 * its gain.
 */
void LowShelf::Calc() {
    f32 omega = GetOmega(m_Frequency);
    f32 cos = nn::util::CosEst(omega);
    f32 sin = nn::util::SinEst(omega);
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
    f32 am1Cos = am1 * cos;
    f32 ap1Cos = ap1 * cos;
    f32 b0 = amplitude * (ap1 - am1Cos + beta);
    f32 b1 = 2.0f * amplitude * (am1 - ap1Cos);
    f32 b2 = amplitude * (ap1 - am1Cos - beta);
    f32 a0 = ap1 + am1Cos + beta;
    f32 a1 = -2.0f * (am1 + ap1Cos);
    f32 a2 = ap1 + am1Cos - beta;
    SetCoef(a0, a1, a2, b0, b1, b2);
}

}  // namespace coef
}  // namespace snd
