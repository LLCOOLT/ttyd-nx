#include "snd/target/fx_reverb_nx.h"

#include "nn/atk/atk_EffectReverb.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxReverbNX::~FxReverbNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxReverbNX::SetParam(f32 rate, const fx::ReverbParam* param) {
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetEarlyMode(param->earlyMode);
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetEarlyGain(param->earlyGain);
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())
        ->SetPredelayTime(nn::TimeSpan::FromMilliSeconds(param->predelayTime));
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetLateMode(param->lateMode);
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetLateGain(param->lateGain);
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())
        ->SetDecayTime(nn::TimeSpan::FromMilliSeconds(param->decayTime));
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())
        ->SetHighFrequencyDecayRatio(param->highFrequencyDecayRatio);
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetColoration(param->coloration);
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetReverbGain(param->reverbGain);
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetOutGain(param->outGain * rate);
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetDryGain(param->dryGain);
}

void FxReverbNX::Enable() {
    if (!static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetEnabled(true);
    }
}

void FxReverbNX::Disable() {
    if (static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetEnabled(false);
    }
}

bool FxReverbNX::IsRemovable() { return m_Target->m_Effect.get()->IsRemovable(); }

}  // namespace target
}  // namespace snd
