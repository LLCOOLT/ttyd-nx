#include "snd/target/fx_cpu_reverb_nx.h"

#include "nn/atk/atk_EffectBase.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxCpuReverbNX::~FxCpuReverbNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxCpuReverbNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

void FxCpuReverbNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

bool FxCpuReverbNX::IsRemovable() { return m_Target->m_Aux.get()->IsRemovable(); }

}  // namespace target
}  // namespace snd
