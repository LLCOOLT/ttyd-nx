#include "snd/target/fx_cpu_limiter_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_cpu_limiter.h"
#include "snd/proxy.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's limiter for `type` channels, gives it its memory and the settings `param`
 * and switches it on.
 */
FxCpuLimiterNX::FxCpuLimiterNX(Manager* owner, const char* name, s32 type, const fx::LimiterParam* param, s32 option)
    : fx::FxCpuLimiter(owner, name, type, param, option), m_BufferSize(0), m_Buffer(nullptr) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxCpuLimiter), 0x20)) nn::atk::FxCpuLimiter());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    static_cast<nn::atk::FxCpuLimiter*>(m_Target->m_Aux.get())->m_ChannelCount = type;
    static_cast<nn::atk::FxCpuLimiter*>(m_Target->m_Aux.get())->SetSampleRate(g_Proxy->GetRendererSampleRate());
    SetParam(1.0f, param);
    m_BufferSize = static_cast<nn::atk::FxCpuLimiter*>(m_Target->m_Aux.get())->GetRequiredBufferSize(param->attackTime > param->releaseTime ? param->attackTime : param->releaseTime);
    m_Buffer = BaseNX::GetInstance()->AllocFxBuffer(m_BufferSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Buffer);
    static_cast<nn::atk::FxCpuLimiter*>(m_Target->m_Aux.get())->Setup(m_Buffer, m_BufferSize);
    m_Target->m_Aux->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxCpuLimiterNX::~FxCpuLimiterNX() {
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

/** Hands the settings `param` to the effect. The rate is not used. */
void FxCpuLimiterNX::SetParam(f32 rate, const fx::LimiterParam* param) {
    nn::atk::FxCpuLimiter* aux = static_cast<nn::atk::FxCpuLimiter*>(m_Target->m_Aux.get());
    aux->m_Param.attackTime = nn::TimeSpan::FromMilliSeconds(param->attackTime);
    aux->m_Param.releaseTime = nn::TimeSpan::FromMilliSeconds(param->releaseTime);
    aux->m_Param.threshold = param->threshold;
    static_cast<nn::atk::FxCpuLimiter*>(m_Target->m_Aux.get())->ApplyParam();
}

/** Switches the effect on if it is off. */
void FxCpuLimiterNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxCpuLimiterNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxCpuLimiterNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

}  // namespace target
}  // namespace snd
