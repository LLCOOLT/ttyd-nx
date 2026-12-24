#include "snd/target/fx_reverb_nx.h"

#include <new>

#include "nn/atk/atk_EffectReverb.h"
#include "snd/proxy.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's reverb for `type` channels, gives it its memory and the settings `param` and
 * switches it on.
 */
FxReverbNX::FxReverbNX(Manager* owner, const char* name, s32 type, const fx::ReverbParam* param)
    : fx::FxReverb(owner, name, type) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Effect.reset(new (snd::Alloc(sizeof(nn::atk::EffectReverb), 0x20)) nn::atk::EffectReverb());
    nn::atk::EffectBase::ChannelMode channelMode = type == 6   ? nn::atk::EffectBase::ChannelMode_6Ch
                                                   : type == 4 ? nn::atk::EffectBase::ChannelMode_4Ch
                                                               : nn::atk::EffectBase::ChannelMode_2Ch;
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetChannelMode(channelMode);
    nn::atk::EffectBase::SampleRate sampleRate = g_Proxy->GetRendererSampleRate() == 32000
                                                     ? nn::atk::EffectBase::SampleRate_32000
                                                     : nn::atk::EffectBase::SampleRate_48000;
    m_Target->m_Effect->SetSampleRate(sampleRate);
    SetParam(1.0f, param);
    m_WorkSize = m_Target->m_Effect->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxReverbNX::~FxReverbNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Hands the settings `param` to the effect; `rate` scales how much of the sound goes into it. */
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

/** Switches the effect on if it is off. */
void FxReverbNX::Enable() {
    if (!static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxReverbNX::Disable() {
    if (static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectReverb*>(m_Target->m_Effect.get())->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxReverbNX::IsRemovable() {
    return m_Target->m_Effect.get()->IsRemovable();
}

}  // namespace target
}  // namespace snd
