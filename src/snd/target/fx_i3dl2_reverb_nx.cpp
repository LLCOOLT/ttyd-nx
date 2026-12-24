#include "snd/target/fx_i3dl2_reverb_nx.h"

#include <new>

#include "nn/atk/atk_EffectI3dl2Reverb.h"
#include "snd/proxy.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's I3DL2 reverb for `type` channels, gives it its memory and the settings
 * `param` and switches it on.
 */
FxI3dl2ReverbNX::FxI3dl2ReverbNX(Manager* owner, const char* name, s32 type, const fx::I3dl2ReverbParam* param) : fx::FxI3dl2Reverb(owner, name, type) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Effect.reset(new (snd::Alloc(sizeof(nn::atk::EffectI3dl2Reverb), 0x20)) nn::atk::EffectI3dl2Reverb());
    nn::atk::EffectBase::ChannelMode channelMode = type == 6   ? nn::atk::EffectBase::ChannelMode_6Ch
                                                   : type == 4 ? nn::atk::EffectBase::ChannelMode_4Ch
                                                               : nn::atk::EffectBase::ChannelMode_2Ch;
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->SetChannelMode(channelMode);
    nn::atk::EffectBase::SampleRate sampleRate = g_Proxy->GetRendererSampleRate() == 32000
                                                     ? nn::atk::EffectBase::SampleRate_32000
                                                     : nn::atk::EffectBase::SampleRate_48000;
    m_Target->m_Effect->SetSampleRate(sampleRate);
    SetParam(1.0f, param);
    m_WorkSize = m_Target->m_Effect->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxI3dl2ReverbNX::~FxI3dl2ReverbNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Hands the settings `param` to the effect; `rate` scales how much of the sound goes into it. */
void FxI3dl2ReverbNX::SetParam(f32 rate, const fx::I3dl2ReverbParam* param) {
    // The room gains are taken at the full rate.
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())
        ->SetRoomGain(fx::ScaleGain(param->roomGain, nn::atk::EffectI3dl2Reverb::RoomGainMin,
                                    nn::atk::EffectI3dl2Reverb::RoomGainMax, 1.0f));
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())
        ->SetRoomHfGain(fx::ScaleGain(param->roomHfGain, nn::atk::EffectI3dl2Reverb::RoomHfGainMin,
                                      nn::atk::EffectI3dl2Reverb::RoomHfGainMax, 1.0f));
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())
        ->SetLateReverbDecayTime(nn::TimeSpan::FromMilliSeconds(param->lateReverbDecayTime));
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())
        ->SetLateReverbHfDecayRatio(param->lateReverbHfDecayRatio);
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())
        ->SetReflectionsGain(param->reflectionsGain);
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())
        ->SetReflectionDelayTime(nn::TimeSpan::FromMilliSeconds(param->reflectionDelayTime));
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->SetReverbGain(param->reverbGain * rate);
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())
        ->SetLateReverbDelayTime(nn::TimeSpan::FromMilliSeconds(param->lateReverbDelayTime));
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())
        ->SetLateReverbDiffusion(param->lateReverbDiffusion);
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())
        ->SetLateReverbDensity(param->lateReverbDensity);
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->SetHfReference(param->hfReference);
    static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->SetDryGain(param->dryGain * rate);
}

/** Switches the effect on if it is off. */
void FxI3dl2ReverbNX::Enable() {
    if (!static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxI3dl2ReverbNX::Disable() {
    if (static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxI3dl2ReverbNX::IsRemovable() {
    return m_Target->m_Effect.get()->IsRemovable();
}

}  // namespace target
}  // namespace snd
