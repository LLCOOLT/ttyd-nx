#include "snd/target/fx_ms_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxMSNX::FxMSNX(Manager* owner, const char* name, s32 type, s32 option) : fx::FxMS(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxMS), 0x20)) nn::atk::FxMS());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

FxMSNX::~FxMSNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxMSNX::Update() {
    nn::atk::FxMS* effect = GetEffect();
    effect->m_IsBypassed = m_IsBypassed;
}

void FxMSNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

void FxMSNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

bool FxMSNX::IsRemovable() { return m_Target->m_Aux.get()->IsRemovable(); }

void FxMSNX::ResetFilter(s32 index) { GetEffect()->ResetFilter(index); }

void FxMSNX::SetPeakingEQ(s32 index, u16 frequency, f32 q, f32 gain) { GetEffect()->SetPeakingEQ(index, frequency, q, gain); }

}  // namespace target
}  // namespace snd
