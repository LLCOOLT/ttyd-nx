#include "snd/target/fx_light_limiter_nx.h"

#include "nn/atk/atk_EffectLightLimiter.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxLightLimiterNX::~FxLightLimiterNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxLightLimiterNX::Enable() {
    if (!static_cast<nn::atk::EffectLightLimiter*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectLightLimiter*>(m_Target->m_Effect.get())->SetEnabled(true);
    }
}

void FxLightLimiterNX::Disable() {
    if (static_cast<nn::atk::EffectLightLimiter*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectLightLimiter*>(m_Target->m_Effect.get())->SetEnabled(false);
    }
}

bool FxLightLimiterNX::IsRemovable() { return m_Target->m_Effect.get()->IsRemovable(); }

}  // namespace target
}  // namespace snd
