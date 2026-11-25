#include "snd/target/fx_vib_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxVibNX::FxVibNX(Manager* owner, const char* name, s32 type, s32 option) : fx::FxVib(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxVib), 0x20)) nn::atk::FxVib());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

FxVibNX::~FxVibNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxVibNX::Update() {}

void FxVibNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

void FxVibNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

bool FxVibNX::IsRemovable() { return m_Target->m_Aux.get()->IsRemovable(); }

void FxVibNX::SetFilterParam(s32 index, u16 frequency, f32 q) { GetEffect()->SetFilterParam(index, frequency, q); }

u16 FxVibNX::GetFrequency(s32 index) { return GetEffect()->GetFrequency(index); }

f32 FxVibNX::GetLowLevel(s32 index) { return GetEffect()->m_Levels[index].low; }

f32 FxVibNX::GetHighLevel(s32 index) { return GetEffect()->m_Levels[index].high; }

void FxVibNX::SetCallback(Callback callback) { GetEffect()->SetCallback(this, callback); }

}  // namespace target
}  // namespace snd
