#include "snd/target/fx_cpu_i3dl2_reverb_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/atk/atk_EffectI3dl2Reverb.h"
#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_cpu_i3dl2_reverb.h"
#include "snd/proxy.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's I3DL2 reverb for `type` channels, gives it its memory and the settings
 * `param` and switches it on.
 */
FxCpuI3dl2ReverbNX::FxCpuI3dl2ReverbNX(Manager* owner, const char* name, s32 type, const fx::I3dl2ReverbParam* param,
                                       s32 option)
    : fx::FxCpuI3dl2Reverb(owner, name, type, param, option), m_BufferSize(0), m_Buffer(nullptr) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxCpuI3dl2Reverb), 0x20)) nn::atk::FxCpuI3dl2Reverb());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    static_cast<nn::atk::FxCpuI3dl2Reverb*>(m_Target->m_Aux.get())->m_ChannelCount = type;
    nn::atk::FxCpuI3dl2Reverb* aux = static_cast<nn::atk::FxCpuI3dl2Reverb*>(m_Target->m_Aux.get());
    aux->m_SampleRate = g_Proxy->GetRendererSampleRate();
    SetParam(1.0f, param);
    m_BufferSize = static_cast<nn::atk::FxCpuI3dl2Reverb*>(m_Target->m_Aux.get())->GetRequiredBufferSize();
    m_Buffer = BaseNX::GetInstance()->AllocFxBuffer(m_BufferSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Buffer);
    static_cast<nn::atk::FxCpuI3dl2Reverb*>(m_Target->m_Aux.get())->Setup(m_Buffer, m_BufferSize);
    m_Target->m_Aux->SetEnabled(true);
}

/** Hands the settings `param` to the effect; `rate` scales how much of the sound goes into it. */
void FxCpuI3dl2ReverbNX::SetParam(f32 rate, const fx::I3dl2ReverbParam* param) {
    nn::atk::FxCpuI3dl2Reverb* aux = static_cast<nn::atk::FxCpuI3dl2Reverb*>(m_Target->m_Aux.get());
    aux->m_Param.roomGain = fx::ScaleGain(param->roomGain, nn::atk::EffectI3dl2Reverb::RoomGainMin,
                                          nn::atk::EffectI3dl2Reverb::RoomGainMax, 1.0f);
    aux->m_Param.roomHfGain = fx::ScaleGain(param->roomHfGain, nn::atk::EffectI3dl2Reverb::RoomHfGainMin,
                                            nn::atk::EffectI3dl2Reverb::RoomHfGainMax, 1.0f);
    aux->m_Param.lateReverbDecayTime = static_cast<f32>(param->lateReverbDecayTime) / 1000.0f;
    aux->m_Param.lateReverbHfDecayRatio = param->lateReverbHfDecayRatio;
    aux->m_Param.reflectionsGain = param->reflectionsGain;
    aux->m_Param.reflectionsDelayTime = static_cast<f32>(param->reflectionDelayTime) / 1000.0f;
    aux->m_Param.reverbGain = fx::ScaleGain(param->reverbGain, nn::atk::EffectI3dl2Reverb::ReverbGainMin,
                                            nn::atk::EffectI3dl2Reverb::ReverbGainMax, rate);
    aux->m_Param.reverbDelayTime = static_cast<f32>(param->lateReverbDelayTime) / 1000.0f;
    aux->m_Param.diffusion = param->lateReverbDiffusion;
    aux->m_Param.density = param->lateReverbDensity;
    aux->m_Param.hfReference = param->hfReference;
    aux->m_Param.dryGain = param->dryGain * rate;
    static_cast<nn::atk::FxCpuI3dl2Reverb*>(m_Target->m_Aux.get())->ApplyParam();
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxCpuI3dl2ReverbNX::~FxCpuI3dl2ReverbNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
    if (m_Buffer != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Buffer);
    }
}

/** Switches the effect on if it is off. */
void FxCpuI3dl2ReverbNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxCpuI3dl2ReverbNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxCpuI3dl2ReverbNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

}  // namespace target
}  // namespace snd
