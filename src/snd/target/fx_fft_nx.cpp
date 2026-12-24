#include "snd/target/fx_fft_nx.h"

#include <cstring>
#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"
#include "snd/target/fx_eq_nx.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's frequency analysis for `type` channels, gives it its memory and switches it
 * on.
 */
FxFFTNX::FxFFTNX(Manager* owner, const char* name, Handle eq, s32 type, s32 option)
    : fx::FxFFT(owner, name, eq, type, option), m_Links() {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxFFT), 0x20)) nn::atk::FxFFT());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

/**
 * Makes the toolkit's frequency analysis for `type` channels, gives it its memory and switches it
 * on.
 */
FxFFTNX::FxFFTNX(Manager* owner, const char* name, Handle eq, Handle eq2, s32 type, s32 option)
    : fx::FxFFT(owner, name, eq, eq2, type, option), m_Links() {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxFFT), 0x20)) nn::atk::FxFFT());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxFFTNX::~FxFFTNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Has no work once a frame. */
void FxFFTNX::Update() {}

/**
 * Finds each band's level in the spectrum and switches on, with its gain, every band whose level
 * reaches one of its thresholds.
 */
void FxFFTNX::UpdateEQ(EQLink* link, FxEQNX* eq) {
    if (link->m_Thresholds[0] == nullptr || link->m_Gains[0] == nullptr) {
        return;
    }
    nn::atk::FxFFT* effect = GetEffect();
    s32 size = effect->m_FFTSize;
    f32 sampleRate = effect->m_SampleRate;
    for (s32 i = 0; i < nn::atk::FxEQ::BAND_COUNT; i++) {
        link->m_Levels[i] = -100;
    }
    u32 bands = 0;
    u32 band = 0;
    for (s32 i = 1; i < size - 1; i++) {
        if (band >= nn::atk::FxEQ::BAND_COUNT) {
            continue;
        }
        f32 frequency = sampleRate * i / size;
        for (; band < nn::atk::FxEQ::BAND_COUNT; band++) {
            if (frequency >= link->m_Edges[band] && frequency < link->m_Edges[band + 1]) {
                break;
            }
        }
        if (band >= nn::atk::FxEQ::BAND_COUNT) {
            continue;
        }
        // The level in decibels, whole (kept as a float for the thresholds); the band's peak is
        // raised before the thresholds and after each one. The band's rows are taken before the
        // level, its peak and gain slots after it.
        const f32*& thresholds = link->m_Thresholds[band];
        const f32*& gains = link->m_Gains[band];
        f32 level = static_cast<s32>(effect->ToDecibels(effect->m_Spectrum.get()[i]));
        s32& maxLevel = link->m_Levels[band];
        f32& setGain = link->m_SetGains[band];
        f32& userValue = eq->m_BandUserValues[band];
        if (maxLevel < static_cast<s32>(level)) {
            maxLevel = static_cast<s32>(level);
        }
        // The peak is raised after each threshold but the last.
        for (s32 j = 0;;) {
            f32 threshold = thresholds[j];
            if (threshold >= 0.0f) {
                break;
            }
            if (threshold <= level) {
                setGain = gains[j];
                userValue = thresholds[j];
                bands |= 1 << band;
            }
            if (++j >= nn::atk::FxEQ::BAND_COUNT) {
                break;
            }
            if (maxLevel < static_cast<s32>(level)) {
                maxLevel = static_cast<s32>(level);
            }
        }
    }
    for (s32 i = 0; i < nn::atk::FxEQ::BAND_COUNT; i++) {
        link->m_LastLevels[i] = link->m_Levels[i];
    }
    if (bands != 0) {
        for (s32 i = 0; i < nn::atk::FxEQ::BAND_COUNT; i++) {
            if (bands & (1 << i)) {
                eq->m_BandGains[i] = link->m_SetGains[i];
            }
        }
        eq->m_RequestedBands |= bands;
    }
}

/** Drives the equalisers' bands from the spectrum. */
void FxFFTNX::UpdateTime(f32 time) {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        return;
    }
    FxEQNX* eq = m_EQ.DynamicCast<FxEQNX>();
    if (eq == nullptr) {
        return;
    }
    FxEQNX* eq2 = m_EQ2.DynamicCast<FxEQNX>();
    UpdateEQ(&m_Links[0], eq);
    if (eq2 != nullptr) {
        UpdateEQ(&m_Links[1], eq2);
    }
}

/** Takes the band edges and the user values of `eq`'s coefficients into `link`. */
// FAKE: always_inline: the original has a copy at every use.
__attribute__((always_inline)) static inline void SetLink(FxFFTNX::EQLink* link, FxEQNX* eq) {
    nn::atk::FxEQ::BiQuad4* filters = eq->GetEffect()->m_Filters.get();
    for (s32 i = 0; i < nn::atk::FxEQ::BAND_COUNT; i++) {
        if (filters->m_Coefs[i]->m_Type == coef::FILTER_TYPE_PEAKING_EQ) {
            s32 frequency =
                static_cast<coef::PeakingEQ*>(filters->m_Coefs[i]->m_Filters[coef::FILTER_TYPE_PEAKING_EQ])->m_Frequency;
            if (i + 1 < nn::atk::FxEQ::BAND_COUNT) {
                s32 next = static_cast<coef::PeakingEQ*>(
                               filters->m_Coefs[i + 1]->m_Filters[coef::FILTER_TYPE_PEAKING_EQ])
                               ->m_Frequency;
                link->m_Edges[i + 1] = frequency + (next - frequency) / 2;
            } else {
                link->m_Edges[i + 1] = frequency + frequency / 2;
            }
        }
        link->m_Thresholds[i] = filters->m_Coefs[i]->m_UserParams[0];
        link->m_Gains[i] = filters->m_Coefs[i]->m_UserParams[1];
    }
}

/** Takes the equalisers' band frequencies and user values. */
void FxFFTNX::Apply() {
    FxEQNX* eq = m_EQ.DynamicCast<FxEQNX>();
    if (eq == nullptr) {
        return;
    }
    FxEQNX* eq2 = m_EQ2.DynamicCast<FxEQNX>();
    SetLink(&m_Links[0], eq);
    if (eq2 != nullptr) {
        SetLink(&m_Links[1], eq2);
    }
}

/** Switches the effect on if it is off. */
void FxFFTNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxFFTNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxFFTNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

}  // namespace target
}  // namespace snd
