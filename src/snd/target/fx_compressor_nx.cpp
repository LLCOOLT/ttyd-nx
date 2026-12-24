#include "snd/target/fx_compressor_nx.h"

#include <new>

#include "snd/fx/effect_compressor.h"
#include "snd/proxy.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's compressor for `type` channels, gives it its memory and the settings `param`
 * and switches it on.
 */
FxCompressorNX::FxCompressorNX(Manager* owner, const char* name, s32 type, const fx::CompressorParam* param) : fx::FxCompressor(owner, name, type) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Effect.reset(new (snd::Alloc(sizeof(nn::atk::EffectCompressor), 0x20)) nn::atk::EffectCompressor());
    nn::atk::EffectBase::ChannelMode channelMode = type == 6   ? nn::atk::EffectBase::ChannelMode_6Ch
                                                   : type == 4 ? nn::atk::EffectBase::ChannelMode_4Ch
                                                               : nn::atk::EffectBase::ChannelMode_2Ch;
    static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->SetChannelMode(channelMode);
    nn::atk::EffectBase::SampleRate sampleRate = g_Proxy->GetRendererSampleRate() == 32000
                                                     ? nn::atk::EffectBase::SampleRate_32000
                                                     : nn::atk::EffectBase::SampleRate_48000;
    m_Target->m_Effect->SetSampleRate(sampleRate);
    SetParam(1.0f, param);
    m_WorkSize = m_Target->m_Effect->GetRequiredMemSize();
    if (m_WorkSize != 0) {
        m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    }
    static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxCompressorNX::~FxCompressorNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Hands the settings `param` to the effect; `rate` scales how much of the sound goes into it. */
void FxCompressorNX::SetParam(f32 rate, const fx::CompressorParam* param) {
    static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())
        ->SetAttackTime(nn::TimeSpan::FromMilliSeconds(param->attackTime));
    static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())
        ->SetReleaseTime(nn::TimeSpan::FromMilliSeconds(param->releaseTime));
    static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->SetThreshold(param->threshold);
    static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->SetRatio(param->ratio);
    static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->SetOutGain(param->outGain * rate);
    static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())
        ->SetMakeupGainEnabled(param->makeupGainEnabled);
}

/** Switches the effect on if it is off. */
void FxCompressorNX::Enable() {
    if (!static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxCompressorNX::Disable() {
    if (static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxCompressorNX::IsRemovable() {
    return m_Target->m_Effect.get()->IsRemovable();
}

}  // namespace target
}  // namespace snd
