#include "snd/coef/bi_quad_coef.h"

namespace snd {
namespace coef {

/** Works out the coefficients of a filter that takes out a narrow band around its frequency. */
void Notch::Calc() {
    f32 omega = GetOmega(m_Frequency);
    f32 cos = nn::util::CosEst(omega);
    f32 sin = nn::util::SinEst(omega);
    f32 alpha;
    if (m_UseBandwidth) {
        alpha = sin * std::sinh(omega / sin * (m_Bandwidth * HALF_LN2));
    } else {
        alpha = sin / (2.0f * m_Q);
    }
    f32 b1 = -2.0f * cos;
    SetCoef(1.0f + alpha, b1, 1.0f - alpha, 1.0f, b1, 1.0f);
}

}  // namespace coef
}  // namespace snd
