#include "snd/target/fx_lfe_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxLFENX::FxLFENX(Manager* owner, const char* name, s32 type, s32 option) : fx::FxLFE(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxLFE), 0x20)) nn::atk::FxLFE());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

FxLFENX::~FxLFENX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxLFENX::Update() {}

void FxLFENX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

void FxLFENX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

bool FxLFENX::IsRemovable() { return m_Target->m_Aux.get()->IsRemovable(); }

void FxLFENX::ResetFilter(s32 index) { GetEffect()->ResetFilter(index); }

void FxLFENX::SetFilterParam(s32 index, u16 frequency, f32 q, f32 bandwidth, bool use_bandwidth) {
    GetEffect()->SetFilterParam(index, frequency, q, bandwidth, use_bandwidth);
}

// The flag's setter, inline in the original: the bool is converted where it is stored, after the
// effect is loaded.
static inline void SetMuteOthersFlag(nn::atk::FxLFE* effect, bool mute) {
    effect->m_IsMuteOthers = mute;
}

// 0x71000a69a8
void FxLFENX::SetMuteOthers(bool mute) { SetMuteOthersFlag(GetEffect(), mute); }

}  // namespace target
}  // namespace snd
