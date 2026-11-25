#include "snd/target/fx_surround_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxSurroundNX::FxSurroundNX(Manager* owner, const char* name, s32 type, s32 option) : fx::FxSurround(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxSurround), 0x20)) nn::atk::FxSurround());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

FxSurroundNX::~FxSurroundNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxSurroundNX::Update() {}

void FxSurroundNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

void FxSurroundNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

bool FxSurroundNX::IsRemovable() { return m_Target->m_Aux.get()->IsRemovable(); }

void FxSurroundNX::Start() { GetEffect()->SetActive(true); }

void FxSurroundNX::Stop() { GetEffect()->SetActive(false); }

void FxSurroundNX::SetFrontDelay(s32 delay) { GetEffect()->SetFrontDelay(delay); }

void FxSurroundNX::SetFrontGain(s32 gain) { GetEffect()->SetFrontGain(gain); }

void FxSurroundNX::SetSideGain(s32 gain) { GetEffect()->SetSideGain(gain); }

void FxSurroundNX::SetMidGain(s32 gain) { GetEffect()->SetMidGain(gain); }

void FxSurroundNX::SetRearDelay(s32 delay) { GetEffect()->SetRearDelay(delay); }

void FxSurroundNX::SetRearGain(s32 gain) { GetEffect()->SetRearGain(gain); }

s32 FxSurroundNX::GetFrontDelay() { return GetEffect()->m_FrontDelay; }

s32 FxSurroundNX::GetFrontGain() { return GetEffect()->m_FrontGain; }

s32 FxSurroundNX::GetSideGain() { return GetEffect()->m_SideGain; }

s32 FxSurroundNX::GetMidGain() { return GetEffect()->m_MidGain; }

s32 FxSurroundNX::GetRearDelay() { return GetEffect()->m_RearDelay; }

s32 FxSurroundNX::GetRearGain() { return GetEffect()->m_RearGain; }

void FxSurroundNX::SetQ(s32 index, f32 q) { GetEffect()->SetQ(index, q); }

void FxSurroundNX::SetFrequency(s32 index, u16 frequency) { GetEffect()->SetFrequency(index, frequency); }

void FxSurroundNX::SetGain(s32 index, f32 gain) { GetEffect()->SetGain(index, gain); }

f32 FxSurroundNX::GetQ(s32 index) { return GetEffect()->m_Q[index]; }

u16 FxSurroundNX::GetFrequency(s32 index) { return GetEffect()->m_Frequency[index]; }

f32 FxSurroundNX::GetGain(s32 index) { return GetEffect()->m_Gain[index]; }

void FxSurroundNX::SetCenterDelay(s32 delay) { GetEffect()->SetCenterDelay(delay); }

s32 FxSurroundNX::GetCenterDelay() { return GetEffect()->m_CenterDelay; }

}  // namespace target
}  // namespace snd
