#include "snd/target/fx_i3dl2_reverb_nx.h"

#include "nn/atk/atk_EffectI3dl2Reverb.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxI3dl2ReverbNX::~FxI3dl2ReverbNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxI3dl2ReverbNX::Enable() {
    if (!static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->SetEnabled(true);
    }
}

void FxI3dl2ReverbNX::Disable() {
    if (static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectI3dl2Reverb*>(m_Target->m_Effect.get())->SetEnabled(false);
    }
}

bool FxI3dl2ReverbNX::IsRemovable() { return m_Target->m_Effect.get()->IsRemovable(); }

}  // namespace target
}  // namespace snd
