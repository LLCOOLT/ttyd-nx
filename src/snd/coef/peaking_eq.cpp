#include "snd/coef/bi_quad_coef.h"

namespace snd {
namespace coef {

/**
 * Works out the coefficients of a filter that raises or lowers the band around its frequency by
 * its gain.
 */
void PeakingEQ::Calc() {
    f32 omega = GetOmega(m_Frequency);
    f32 cos = nn::util::CosEst(omega);
    f32 sin = nn::util::SinEst(omega);
    f32 alpha;
    if (m_UseBandwidth) {
        alpha = sin * std::sinh(omega / sin * (m_Bandwidth * HALF_LN2));
    } else {
        alpha = sin / (2.0f * m_Q);
    }
    f32 amplitude = std::pow(10.0f, m_Gain / 40.0f);
    f32 b0 = 1.0f + alpha * amplitude;
    f32 b1 = -2.0f * cos;
    f32 b2 = 1.0f - alpha * amplitude;
    f32 a0 = 1.0f + alpha / amplitude;
    f32 a1 = -2.0f * cos;
    f32 a2 = 1.0f - alpha / amplitude;
    SetCoef(a0, a1, a2, b0, b1, b2);
}

}  // namespace coef
}  // namespace snd
