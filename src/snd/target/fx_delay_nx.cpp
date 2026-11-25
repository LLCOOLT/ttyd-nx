#include "snd/target/fx_delay_nx.h"

#include "nn/atk/atk_EffectDelay.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxDelayNX::~FxDelayNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxDelayNX::Enable() {
    if (!static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->SetEnabled(true);
    }
}

void FxDelayNX::Disable() {
    if (static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectDelay*>(m_Target->m_Effect.get())->SetEnabled(false);
    }
}

bool FxDelayNX::IsRemovable() { return m_Target->m_Effect.get()->IsRemovable(); }

}  // namespace target
}  // namespace snd
