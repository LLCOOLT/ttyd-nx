#include "snd/target/fx_cpu_delay_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_cpu_delay.h"
#include "snd/proxy.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's delay for `type` channels, gives it its memory and the settings `param` and
 * switches it on.
 */
FxCpuDelayNX::FxCpuDelayNX(Manager* owner, const char* name, s32 type, const fx::DelayParam* param, s32 option)
    : fx::FxCpuDelay(owner, name, type, param, option), m_BufferSize(0), m_Buffer(nullptr) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxCpuDelay), 0x20)) nn::atk::FxCpuDelay());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    static_cast<nn::atk::FxCpuDelay*>(m_Target->m_Aux.get())->m_ChannelCount = type;
    static_cast<nn::atk::FxCpuDelay*>(m_Target->m_Aux.get())->SetSampleRate(g_Proxy->GetRendererSampleRate());
    SetParam(1.0f, param);
    m_BufferSize = static_cast<nn::atk::FxCpuDelay*>(m_Target->m_Aux.get())->GetRequiredBufferSize(param->delayTimeMax);
    m_Buffer = BaseNX::GetInstance()->AllocFxBuffer(m_BufferSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Buffer);
    static_cast<nn::atk::FxCpuDelay*>(m_Target->m_Aux.get())->Setup(m_Buffer, m_BufferSize);
    m_Target->m_Aux->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxCpuDelayNX::~FxCpuDelayNX() {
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

/** Hands the settings `param` to the effect; `rate` scales how much of the sound goes into it. */
void FxCpuDelayNX::SetParam(f32 rate, const fx::DelayParam* param) {
    nn::atk::FxCpuDelay* aux = static_cast<nn::atk::FxCpuDelay*>(m_Target->m_Aux.get());
    aux->m_Param.delayTime = nn::TimeSpan::FromMilliSeconds(param->delayTime);
    aux->m_Param.inGain = param->inGain * param->volume * rate;
    aux->m_Param.feedbackGain = param->feedbackGain;
    aux->m_Param.dryGain = param->dryGain;
    aux->m_Param.channelSpread = param->channelSpread;
    aux->m_Param.lowPassAmount = param->lowPassAmount;
    static_cast<nn::atk::FxCpuDelay*>(m_Target->m_Aux.get())->ApplyParam();
}

/** Switches the effect on if it is off. */
void FxCpuDelayNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxCpuDelayNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxCpuDelayNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

}  // namespace target
}  // namespace snd
