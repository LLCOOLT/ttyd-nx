#include "snd/target/fx_multi_bridge_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/** Makes the toolkit's bridge for `type` channels, gives it its memory and switches it on. */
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

/** Frees the toolkit's effect and the memory the back end gave it. */
FxMultiBridgeNX::~FxMultiBridgeNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Updates every effect on the bridge. */
void FxMultiBridgeNX::Update() {
    fx::FxMultiBridge::Update();
}

/** Moves the volumes of the effects on the bridge by `time` milliseconds. */
void FxMultiBridgeNX::UpdateTime(f32 time) {
    fx::FxMultiBridge::UpdateTime(time);
}

/** Switches the effect on if it is off. */
void FxMultiBridgeNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxMultiBridgeNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxMultiBridgeNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

/** The back-end part of the effect a handle names. */
static inline FxBase* GetTargetOf(Handle& handle) {
    return static_cast<FxBase*>(handle.Get<fx::FxBase>()->GetTarget());
}

/**
 * Puts the effect a handle names on the bridge, together with its toolkit effect. Only user
 * effects can be on a bridge; returns false for others or when the bridge is full.
 */
bool FxMultiBridgeNX::Add(Handle handle) {
    if (handle.isValid() && GetTargetOf(handle)->m_Effect.get() == nullptr && fx::FxMultiBridge::Add(handle)) {
        return GetEffect()->Add(GetTargetOf(handle)->m_Aux.get());
    }
    return false;
}

/** Takes the effect a handle names off the bridge. Returns false if it is not on it. */
bool FxMultiBridgeNX::Remove(Handle handle) {
    if (handle.isValid() && GetTargetOf(handle)->m_Effect.get() == nullptr && fx::FxMultiBridge::Remove(handle)) {
        return GetEffect()->Remove(GetTargetOf(handle)->m_Aux.get());
    }
    return false;
}

}  // namespace target
}  // namespace snd
