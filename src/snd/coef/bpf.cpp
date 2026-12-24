#include "snd/coef/bi_quad_coef.h"

namespace snd {
namespace coef {

/** Works out the coefficients of a band-pass filter from its frequency and its Q or bandwidth. */
void Bpf::Calc() {
    f32 omega = GetOmega(m_Frequency);
    f32 cos = nn::util::CosEst(omega);
    f32 sin = nn::util::SinEst(omega);
    f32 alpha;
    if (m_UseBandwidth) {
        alpha = sin * std::sinh(omega / sin * (m_Bandwidth * HALF_LN2));
    } else {
        alpha = sin / (2.0f * m_Q);
    }
    f32 b0;
    f32 b2;
    if (m_ConstantSkirtGain) {
        b0 = alpha * m_Q;
        b2 = alpha * -m_Q;
    } else {
        b0 = alpha;
        b2 = -alpha;
    }
    f32 b1 = 0.0f;
    f32 a1 = -2.0f * cos;
    f32 a0 = 1.0f + alpha;
    f32 a2 = 1.0f - alpha;
    SetCoef(a0, a1, a2, b0, b1, b2);
}

}  // namespace coef
}  // namespace snd
