#include "snd/coef/bi_quad_coef.h"

#include <new>

namespace snd {
namespace coef {

namespace {

// The filters live in the sound library's memory; it hands out 0x20-aligned blocks.
const s32 FILTER_ALIGNMENT = 0x20;

/** Makes a filter of type T that writes its result into `coef`. */
template <typename T>
T* NewFilter(Coefficients* coef) {
    return new (g_ProxyMem->Alloc(sizeof(T), FILTER_ALIGNMENT)) T(coef);
}

}  // namespace

/** Stores the coefficients divided by a0. A result that is not a number clears all five. */
void BiQuadFilter::SetCoef(f32 a0, f32 a1, f32 a2, f32 b0, f32 b1, f32 b2) {
    m_Coef->b0 = b0 / a0;
    m_Coef->b1 = b1 / a0;
    m_Coef->b2 = b2 / a0;
    m_Coef->a1 = a1 / a0;
    m_Coef->a2 = a2 / a0;
    if (__builtin_isnan(m_Coef->b0) || __builtin_isnan(m_Coef->b1) || __builtin_isnan(m_Coef->b2) ||
        __builtin_isnan(m_Coef->a1) || __builtin_isnan(m_Coef->a2)) {
        m_Coef->b0 = 0.0f;
        m_Coef->b1 = 0.0f;
        m_Coef->b2 = 0.0f;
        m_Coef->a1 = 0.0f;
        m_Coef->a2 = 0.0f;
    }
}

/** Makes a filter of every type; none of them is chosen yet. */
BiQuadCoef::BiQuadCoef() : m_Type(FILTER_TYPE_NONE), m_Filters(), m_Mix(), m_FadeInTime(), m_On(), m_HoldTime(), m_FadeOutTime(), m_Gain(), m_UserParams(), m_HoldFrames(), m_FadeOutFrames(),
      m_CurrentGain(), m_UserValue() {
    m_Filters[FILTER_TYPE_NONE] = NewFilter<None>(&m_Coef);
    m_Filters[FILTER_TYPE_LPF] = NewFilter<Lpf>(&m_Coef);
    m_Filters[FILTER_TYPE_HPF] = NewFilter<Hpf>(&m_Coef);
    m_Filters[FILTER_TYPE_BPF] = NewFilter<Bpf>(&m_Coef);
    m_Filters[FILTER_TYPE_NOTCH] = NewFilter<Notch>(&m_Coef);
    m_Filters[FILTER_TYPE_APF] = NewFilter<Apf>(&m_Coef);
    m_Filters[FILTER_TYPE_PEAKING_EQ] = NewFilter<PeakingEQ>(&m_Coef);
    m_Filters[FILTER_TYPE_LOW_SHELF] = NewFilter<LowShelf>(&m_Coef);
    m_Filters[FILTER_TYPE_HIGH_SHELF] = NewFilter<HighShelf>(&m_Coef);
    m_Filters[m_Type]->Calc();
}

/** Frees the filters. */
BiQuadCoef::~BiQuadCoef() {
    for (s32 i = 0; i < FILTER_TYPE_COUNT; i++) {
        BiQuadFilter* filter = m_Filters[i];
        filter->~BiQuadFilter();
        g_ProxyMem->Free(filter);
    }
}

/** Selects the filter and computes its coefficients. */
void BiQuadCoef::SetType(FilterType type) {
    if (m_Type == type) {
        return;
    }
    m_Type = type;
    m_Filters[type]->Calc();
}

}  // namespace coef
}  // namespace snd
