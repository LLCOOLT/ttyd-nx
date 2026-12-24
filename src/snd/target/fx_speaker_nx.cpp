#include "snd/target/fx_speaker_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's speaker filter for `type` channels, gives it its memory and switches it on.
 */
FxSpeakerNX::FxSpeakerNX(Manager* owner, const char* name, s32 type, s32 option) : fx::FxSpeaker(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxSpeaker), 0x20)) nn::atk::FxSpeaker());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxSpeakerNX::~FxSpeakerNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Has no work once a frame. */
void FxSpeakerNX::Update() {}

/** Switches the effect on if it is off. */
void FxSpeakerNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxSpeakerNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxSpeakerNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

/** The level of filter `index` on channel `channel`, in decibels. */
f32 FxSpeakerNX::GetLevel(s32 index, s32 channel) {
    GetEffect()->m_Mutex.Lock();
    f32 level = GetEffect()->GetLevel(index, channel);
    GetEffect()->m_Mutex.Unlock();
    return level;
}

}  // namespace target
}  // namespace snd
