#include "snd/target/fx_delay_nx.h"

#include <new>

#include "nn/atk/atk_EffectDelay.h"
#include "snd/proxy.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's delay for `type` channels, gives it its memory and the settings `param` and
 * switches it on.
 */
FxDelayNX::FxDelayNX(Manager* owner, const char* name, s32 type, const fx::DelayParam* param) : fx::FxDelay(owner, name, type) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Effect.reset(new (snd::Alloc(sizeof(nn::atk::EffectDelay), 0x20)) nn::atk::EffectDelay());
    nn::atk::EffectBase::ChannelMode channelMode = type == 6   ? nn::atk::EffectBase::ChannelMode_6Ch
                                                   : type == 4 ? nn::atk::EffectBase::ChannelMode_4Ch
                                                               : nn::atk::EffectBase::ChannelMode_2Ch;
    static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->SetChannelMode(channelMode);
    nn::atk::EffectBase::SampleRate sampleRate = g_Proxy->GetRendererSampleRate() == 32000
                                                     ? nn::atk::EffectBase::SampleRate_32000
                                                     : nn::atk::EffectBase::SampleRate_48000;
    m_Target->m_Effect->SetSampleRate(sampleRate);
    SetParam(1.0f, param);
    m_WorkSize = m_Target->m_Effect->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxDelayNX::~FxDelayNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Hands the settings `param` to the effect; `rate` scales how much of the sound goes into it. */
void FxDelayNX::SetParam(f32 rate, const fx::DelayParam* param) {
    static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())
        ->SetDelayTimeMax(nn::TimeSpan::FromMilliSeconds(param->delayTimeMax));
    static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())
        ->SetDelayTime(nn::TimeSpan::FromMilliSeconds(param->delayTime));
    static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->SetInGain(param->inGain * param->volume * rate);
    static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->SetFeedbackGain(param->feedbackGain);
    static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->SetDryGain(param->dryGain);
    static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->SetChannelSpread(param->channelSpread);
    static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->SetLowPassAmount(param->lowPassAmount);
}

/** Switches the effect on if it is off. */
void FxDelayNX::Enable() {
    if (!static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxDelayNX::Disable() {
    if (static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxDelayNX::IsRemovable() {
    return m_Target->m_Effect.get()->IsRemovable();
}

}  // namespace target
}  // namespace snd
