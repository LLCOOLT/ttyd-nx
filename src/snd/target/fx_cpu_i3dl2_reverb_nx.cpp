#include "snd/target/fx_cpu_i3dl2_reverb_nx.h"

#include "nn/atk/atk_EffectBase.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxCpuI3dl2ReverbNX::~FxCpuI3dl2ReverbNX() {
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

void FxCpuI3dl2ReverbNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

void FxCpuI3dl2ReverbNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

bool FxCpuI3dl2ReverbNX::IsRemovable() { return m_Target->m_Aux.get()->IsRemovable(); }

}  // namespace target
}  // namespace snd
