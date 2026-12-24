#include "snd/target/fx_ms_ctrl_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"
#include "snd/target/fx_ms_nx.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's mid-side control for `type` channels, gives it its memory and switches it
 * on.
 */
FxMSCtrlNX::FxMSCtrlNX(Manager* owner, const char* name, Handle handle, s32 type, s32 option)
    : fx::FxMSCtrl(owner, name, handle, type, option), m_Threshold(-100), m_Rate(0.0f) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxMSCtrl), 0x20)) nn::atk::FxMSCtrl());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxMSCtrlNX::~FxMSCtrlNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Has no work once a frame. */
void FxMSCtrlNX::Update() {}

/**
 * Sets the split's rate to 1 while the level is above the threshold and to 0 otherwise, and
 * reads its current rate back.
 */
void FxMSCtrlNX::UpdateTime(f32 time) {
    if (!GetEffect()->IsEnabled()) {
        return;
    }
    FxMSNX* split = m_Handle.DynamicCast<FxMSNX>();
    if (split == nullptr) {
        return;
    }
    if (m_Threshold > -100) {
        if (GetEffect()->m_Level > m_Threshold) {
            split->SetRate(1.0f);
        } else {
            split->SetRate(0.0f);
        }
    }
    m_Rate = split->GetRate();
}

/** Switches the effect on if it is off. */
void FxMSCtrlNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxMSCtrlNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxMSCtrlNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

}  // namespace target
}  // namespace snd
