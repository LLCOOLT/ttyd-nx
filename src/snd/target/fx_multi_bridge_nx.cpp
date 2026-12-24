#include "snd/target/fx_multi_bridge_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxMultiBridgeNX::FxMultiBridgeNX(Manager* owner, const char* name, s32 type, s32 option, s32 count)
    : fx::FxMultiBridge(owner, name, type, option, count) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxMultiBridge), 0x20)) nn::atk::FxMultiBridge(count));
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

FxMultiBridgeNX::~FxMultiBridgeNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxMultiBridgeNX::Update() { fx::FxMultiBridge::Update(); }

void FxMultiBridgeNX::UpdateTime(f32 time) { fx::FxMultiBridge::UpdateTime(time); }

void FxMultiBridgeNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

void FxMultiBridgeNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

bool FxMultiBridgeNX::IsRemovable() { return m_Target->m_Aux.get()->IsRemovable(); }

/** The back-end part of the effect a handle names. */
static inline FxBase* GetTargetOf(Handle& handle) {
    return static_cast<FxBase*>(handle.Get<fx::FxBase>()->GetTarget());
}

/**
 * Also put the effect's user effect on the bridge's, or take it off; only user effects can be on
 * a bridge.
 */
bool FxMultiBridgeNX::Add(Handle handle) {
    if (handle.isValid() && GetTargetOf(handle)->m_Effect.get() == nullptr && fx::FxMultiBridge::Add(handle)) {
        return GetEffect()->Add(GetTargetOf(handle)->m_Aux.get());
    }
    return false;
}

bool FxMultiBridgeNX::Remove(Handle handle) {
    if (handle.isValid() && GetTargetOf(handle)->m_Effect.get() == nullptr && fx::FxMultiBridge::Remove(handle)) {
        return GetEffect()->Remove(GetTargetOf(handle)->m_Aux.get());
    }
    return false;
}

}  // namespace target
}  // namespace snd
