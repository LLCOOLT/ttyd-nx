#include "snd/target/fx_compressor_nx.h"

#include "snd/fx/effect_compressor.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxCompressorNX::~FxCompressorNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxCompressorNX::Enable() {
    if (!static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->SetEnabled(true);
    }
}

void FxCompressorNX::Disable() {
    if (static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->IsEnabled()) {
        static_cast<nn::atk::EffectCompressor*>(m_Target->m_Effect.get())->SetEnabled(false);
    }
}

bool FxCompressorNX::IsRemovable() { return m_Target->m_Effect.get()->IsRemovable(); }

}  // namespace target
}  // namespace snd
