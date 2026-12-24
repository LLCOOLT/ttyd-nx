#include "snd/target/fx_final_mix_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's filter effect of the final mix for `type` channels, gives it its memory and
 * switches it on.
 */
FxFinalMixNX::FxFinalMixNX(Manager* owner, const char* name, s32 type, s32 option) : fx::FxFinalMix(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxFinalMix), 0x20)) nn::atk::FxFinalMix());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxFinalMixNX::~FxFinalMixNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Has no work once a frame. */
void FxFinalMixNX::Update() {}

/** Switches the effect on if it is off. */
void FxFinalMixNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxFinalMixNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxFinalMixNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

/** Sets the filter of every band that `data` names. */
void FxFinalMixNX::SetData(const data::FinalMixData* data) {
    const data::FilterBand* band = data->bands;
    GetEffect()->m_Mutex.Lock();
    for (s32 i = 0; i < data->bandCount; i++, band++) {
        coef::BiQuadCoef* coef = GetEffect()->m_Filters->m_Coefs[band->index - 1].get();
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
void FxFinalMixNX::SetData(const char* name) {
    SetData(data::FindFinalMixData(name));
}

/** Starts the filtering, if the effect is on. */
void FxFinalMixNX::Start() {
    if (m_Target->m_Aux->IsEnabled()) {
        GetEffect()->SetActive(true);
    }
}

/** Stops the filtering, if the effect is on. */
void FxFinalMixNX::Stop() {
    if (m_Target->m_Aux->IsEnabled()) {
        GetEffect()->SetActive(false);
    }
}

}  // namespace target
}  // namespace snd
