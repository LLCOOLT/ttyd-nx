#include "snd/target/fx_ms_nx.h"

#include "nn/atk/atk_EffectBase.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxMSNX::~FxMSNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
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

}  // namespace target
}  // namespace snd
