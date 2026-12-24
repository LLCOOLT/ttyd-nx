#include "snd/target/fx_lfe_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's low-frequency effect for `type` channels, gives it its memory and switches
 * it on.
 */
FxLFENX::FxLFENX(Manager* owner, const char* name, s32 type, s32 option) : fx::FxLFE(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxLFE), 0x20)) nn::atk::FxLFE());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxLFENX::~FxLFENX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Has no work once a frame. */
void FxLFENX::Update() {}

/** Switches the effect on if it is off. */
void FxLFENX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxLFENX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxLFENX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

/** Switches filter `index` off. */
void FxLFENX::ResetFilter(s32 index) {
    GetEffect()->ResetFilter(index);
}

/** Sets the frequency, Q and bandwidth of filter `index`. */
void FxLFENX::SetFilterParam(s32 index, u16 frequency, f32 q, f32 bandwidth, bool use_bandwidth) {
    GetEffect()->SetFilterParam(index, frequency, q, bandwidth, use_bandwidth);
}

/** Sets the flag. */
static inline void SetMuteOthersFlag(nn::atk::FxLFE* effect, bool mute) {
    effect->m_IsMuteOthers = mute;
}

/** Sets whether the effect silences the channels it does not make itself. */
void FxLFENX::SetMuteOthers(bool mute) {
    SetMuteOthersFlag(GetEffect(), mute);
}

}  // namespace target
}  // namespace snd
