#include "snd/target/fx_eq_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

namespace {

// A band fades in over 4 frames; the data's times are in milliseconds at 60 frames a second.
const f32 FADE_IN_FRAMES = 4.0f;
const f32 FRAME_MILLISECONDS = 1000.0f / 60.0f;

}  // namespace

/** Makes the toolkit's equaliser for `type` channels, gives it its memory and switches it on. */
FxEQNX::FxEQNX(Manager* owner, const char* name, s32 type, s32 option) : fx::FxEQ(owner, name, type, option), m_ActiveBands(), m_RequestedBands(), m_BandUserValues(), m_BandGains() {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxEQ), 0x20)) nn::atk::FxEQ());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxEQNX::~FxEQNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Has no work once a frame. */
void FxEQNX::Update() {}

/** Switches the effect on if it is off. */
void FxEQNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxEQNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxEQNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

/** Moves the bands' envelopes on by `time` milliseconds, switching on the requested bands. */
void FxEQNX::UpdateTime(f32 time) {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        u32 on = m_RequestedBands & ~m_ActiveBands;
        u32 off = m_ActiveBands & ~m_RequestedBands;
        UpdateBands(GetEffect(), on, off, time);
        m_ActiveBands = m_RequestedBands;
        m_RequestedBands = 0;
    }
}

/** Starts and stops the bands' fades: the bits of `on` and `off` are band indices. */
void FxEQNX::UpdateBands(nn::atk::FxEQ* effect, u32 on, u32 off, f32 time) {
    nn::atk::FxEQ::BiQuad4* filters = effect->m_Filters.get();
    f32 frames = time / snd::g_Proxy->GetFrameMilliSeconds();
    for (s32 i = 0; i < nn::atk::FxEQ::BAND_COUNT; i++) {
        coef::BiQuadCoef* coef = filters->m_Coefs[i].get();
        u32 bit = 1 << i;
        u32 offBit = off & bit;
        if ((on & bit) != 0) {
            if (coef->m_FadeInTime > 0.0f) {
            } else if (coef->m_On > 0.0f) {
            } else if (coef->m_HoldTime > 0.0f) {
                coef->m_On = 1.0f;
                coef->m_HoldTime = 0.0f;
            } else if (coef->m_FadeOutTime > 0.0f) {
                coef->m_FadeOutTime = 0.0f;
                coef->m_On = 1.0f;
            } else {
                coef->m_FadeInTime = FADE_IN_FRAMES;
            }
        }
        f32 fadeOutFrames = coef->m_FadeOutFrames;
        f32 fadeInTime = coef->m_FadeInTime;
        if (offBit != 0) {
            f32 holdFrames = coef->m_HoldFrames;
            if (fadeInTime > 0.0f) {
                coef->m_FadeInTime = 0.0f;
                coef->m_HoldTime = holdFrames;
            } else if (coef->m_On > 0.0f) {
                coef->m_On = 0.0f;
                coef->m_HoldTime = holdFrames;
            }
        }
        if (coef->m_FadeInTime > 0.0f) {
            coef->m_FadeInTime -= frames;
            if (coef->m_FadeInTime <= 0.0f) {
                coef->m_On = 1.0f;
            }
        } else if (coef->m_On > 0.0f) {
        } else {
            if (coef->m_HoldTime > 0.0f) {
                coef->m_HoldTime -= frames;
                if (coef->m_HoldTime <= 0.0f) {
                    coef->m_FadeOutTime = fadeOutFrames;
                }
            } else if (coef->m_FadeOutTime > 0.0f) {
                coef->m_FadeOutTime -= frames;
            }
        }
        f32 mix;
        if (coef->m_FadeOutTime > 0.0f) {
            mix = coef->m_FadeOutTime / fadeOutFrames;
        } else if (coef->m_HoldTime > 0.0f || coef->m_On > 0.0f) {
            mix = 1.0f;
        } else if (coef->m_FadeInTime > 0.0f) {
            mix = 1.0f - coef->m_FadeInTime / FADE_IN_FRAMES;
        } else {
            mix = 0.0f;
        }
        coef->m_Mix = mix;
        coef->m_CurrentGain = coef->m_Gain + m_BandGains[i];
        coef->m_UserValue = m_BandUserValues[i];
        if (coef->m_Type == coef::FILTER_TYPE_PEAKING_EQ && mix > 0.0f) {
            effect->m_Mutex.Lock();
            coef::PeakingEQ* filter = static_cast<coef::PeakingEQ*>(coef->GetFilter());
            filter->m_Gain = coef->m_CurrentGain;
            filter->Calc();
            effect->m_Mutex.Unlock();
        }
    }
}

/**
 * Sets the filter, the gain, the fade times and the user values of every band that `data` names.
 */
void FxEQNX::SetData(const data::FinalMixData* data) {
    const data::FilterBand* band = data->bands;
    GetEffect()->m_Mutex.Lock();
    for (s32 i = 0; i < data->bandCount; i++, band++) {
        coef::BiQuadCoef* coef = GetEffect()->m_Filters->m_Coefs[band->index - 1].get();
        coef->m_Gain = band->gain;
        for (s32 k = 0; k < 8; k++) {
            coef->m_UserParams[0][k] = band->userParams[0][k];
            coef->m_UserParams[1][k] = band->userParams[1][k];
        }
        coef->m_HoldFrames = static_cast<s32>(static_cast<f32>(band->holdTime) / FRAME_MILLISECONDS);
        coef->m_FadeOutFrames = static_cast<s32>(static_cast<f32>(band->fadeOutTime) / FRAME_MILLISECONDS);
        switch (band->type) {
        case coef::FILTER_TYPE_NONE:
            coef->SetType(coef::FILTER_TYPE_NONE);
            break;
        case coef::FILTER_TYPE_LPF: {
            coef::Lpf* filter = static_cast<coef::Lpf*>(coef->m_Filters[coef::FILTER_TYPE_LPF]);
            filter->m_Frequency = band->frequency;
            filter->m_Q = band->q;
            filter->m_Bandwidth = band->bandwidth;
            filter->m_UseBandwidth = band->q == 0.0f;
            coef->SetType(coef::FILTER_TYPE_LPF);
            break;
        }
        case coef::FILTER_TYPE_HPF: {
            coef::Hpf* filter = static_cast<coef::Hpf*>(coef->m_Filters[coef::FILTER_TYPE_HPF]);
            filter->m_Frequency = band->frequency;
            filter->m_Q = band->q;
            filter->m_Bandwidth = band->bandwidth;
            filter->m_UseBandwidth = band->q == 0.0f;
            coef->SetType(coef::FILTER_TYPE_HPF);
            break;
        }
        case coef::FILTER_TYPE_BPF: {
            coef::Bpf* filter = static_cast<coef::Bpf*>(coef->m_Filters[coef::FILTER_TYPE_BPF]);
            filter->m_Frequency = band->frequency;
            filter->m_Q = band->q;
            filter->m_Bandwidth = band->bandwidth;
            filter->m_ConstantSkirtGain = band->constantSkirtGain;
            filter->m_UseBandwidth = band->q == 0.0f;
            coef->SetType(coef::FILTER_TYPE_BPF);
            break;
        }
        case coef::FILTER_TYPE_NOTCH: {
            coef::Notch* filter = static_cast<coef::Notch*>(coef->m_Filters[coef::FILTER_TYPE_NOTCH]);
            filter->m_Frequency = band->frequency;
            filter->m_Q = band->q;
            filter->m_Bandwidth = band->bandwidth;
            filter->m_UseBandwidth = band->q == 0.0f;
            coef->SetType(coef::FILTER_TYPE_NOTCH);
            break;
        }
        case coef::FILTER_TYPE_APF: {
            coef::Apf* filter = static_cast<coef::Apf*>(coef->m_Filters[coef::FILTER_TYPE_APF]);
            filter->m_Frequency = band->frequency;
            filter->m_Q = band->q;
            filter->m_Bandwidth = band->bandwidth;
            filter->m_UseBandwidth = band->q == 0.0f;
            coef->SetType(coef::FILTER_TYPE_APF);
            break;
        }
        case coef::FILTER_TYPE_PEAKING_EQ: {
            coef::PeakingEQ* filter = static_cast<coef::PeakingEQ*>(coef->m_Filters[coef::FILTER_TYPE_PEAKING_EQ]);
            filter->m_Frequency = band->frequency;
            filter->m_Q = band->q;
            filter->m_Bandwidth = band->bandwidth;
            filter->m_Gain = band->gain;
            filter->m_UseBandwidth = band->q == 0.0f;
            coef->SetType(coef::FILTER_TYPE_PEAKING_EQ);
            break;
        }
        case coef::FILTER_TYPE_LOW_SHELF: {
            coef::LowShelf* filter = static_cast<coef::LowShelf*>(coef->m_Filters[coef::FILTER_TYPE_LOW_SHELF]);
            filter->m_Frequency = band->frequency;
            filter->m_Q = band->q;
            filter->m_Slope = band->slope;
            filter->m_Gain = band->gain;
            filter->m_UseSlope = band->q == 0.0f;
            coef->SetType(coef::FILTER_TYPE_LOW_SHELF);
            break;
        }
        case coef::FILTER_TYPE_HIGH_SHELF: {
            coef::HighShelf* filter = static_cast<coef::HighShelf*>(coef->m_Filters[coef::FILTER_TYPE_HIGH_SHELF]);
            filter->m_Frequency = band->frequency;
            filter->m_Q = band->q;
            filter->m_Slope = band->slope;
            filter->m_Gain = band->gain;
            filter->m_UseSlope = band->q == 0.0f;
            coef->SetType(coef::FILTER_TYPE_HIGH_SHELF);
            break;
        }
        default:
            break;
        }
    }
    GetEffect()->m_Mutex.Unlock();
}

/** Takes the filter settings called `name` from the sound data. */
void FxEQNX::SetData(const char* name) {
    SetData(data::FindFinalMixData(name));
}

/** Lets the signal pass through untouched, or not. */
void FxEQNX::SetBypass(bool bypass) {
    GetEffect()->m_Mutex.Lock();
    GetEffect()->SetBypass(bypass);
    GetEffect()->m_Mutex.Unlock();
}

/** Whether the signal passes through untouched. */
bool FxEQNX::IsBypassed() const {
    return GetEffect()->IsBypassed();
}

}  // namespace target
}  // namespace snd
