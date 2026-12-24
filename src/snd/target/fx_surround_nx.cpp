#include "snd/target/fx_surround_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/** Makes the toolkit's surround mix for `type` channels, gives it its memory and switches it on. */
FxSurroundNX::FxSurroundNX(Manager* owner, const char* name, s32 type, s32 option) : fx::FxSurround(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxSurround), 0x20)) nn::atk::FxSurround());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxSurroundNX::~FxSurroundNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Has no work once a frame. */
void FxSurroundNX::Update() {}

/** Switches the effect on if it is off. */
void FxSurroundNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxSurroundNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxSurroundNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

/** Switches the surround mix on. */
void FxSurroundNX::Start() {
    GetEffect()->SetActive(true);
}

/** Switches the surround mix off. */
void FxSurroundNX::Stop() {
    GetEffect()->SetActive(false);
}

/** Sets the delay of the front channels, in samples. */
void FxSurroundNX::SetFrontDelay(s32 delay) {
    GetEffect()->SetFrontDelay(delay);
}

/** Sets the gain of the front channels. */
void FxSurroundNX::SetFrontGain(s32 gain) {
    GetEffect()->SetFrontGain(gain);
}

/** Sets the gain of the side signal. */
void FxSurroundNX::SetSideGain(s32 gain) {
    GetEffect()->SetSideGain(gain);
}

/** Sets the gain of the mid signal. */
void FxSurroundNX::SetMidGain(s32 gain) {
    GetEffect()->SetMidGain(gain);
}

/** Sets the delay of the rear channels, in samples. */
void FxSurroundNX::SetRearDelay(s32 delay) {
    GetEffect()->SetRearDelay(delay);
}

/** Sets the gain of the rear channels. */
void FxSurroundNX::SetRearGain(s32 gain) {
    GetEffect()->SetRearGain(gain);
}

/** Returns the delay of the front channels, in samples. */
s32 FxSurroundNX::GetFrontDelay() {
    return GetEffect()->m_FrontDelay;
}

/** Returns the gain of the front channels. */
s32 FxSurroundNX::GetFrontGain() {
    return GetEffect()->m_FrontGain;
}

/** Returns the gain of the side signal. */
s32 FxSurroundNX::GetSideGain() {
    return GetEffect()->m_SideGain;
}

/** Returns the gain of the mid signal. */
s32 FxSurroundNX::GetMidGain() {
    return GetEffect()->m_MidGain;
}

/** Returns the delay of the rear channels, in samples. */
s32 FxSurroundNX::GetRearDelay() {
    return GetEffect()->m_RearDelay;
}

/** Returns the gain of the rear channels. */
s32 FxSurroundNX::GetRearGain() {
    return GetEffect()->m_RearGain;
}

/** Sets the Q of equaliser `index`. */
void FxSurroundNX::SetQ(s32 index, f32 q) {
    GetEffect()->SetQ(index, q);
}

/** Sets the frequency of equaliser `index`. */
void FxSurroundNX::SetFrequency(s32 index, u16 frequency) {
    GetEffect()->SetFrequency(index, frequency);
}

/** Sets the gain of equaliser `index`. */
void FxSurroundNX::SetGain(s32 index, f32 gain) {
    GetEffect()->SetGain(index, gain);
}

/** Returns the Q of equaliser `index`. */
f32 FxSurroundNX::GetQ(s32 index) {
    return GetEffect()->m_Q[index];
}

/** Returns the frequency of equaliser `index`. */
u16 FxSurroundNX::GetFrequency(s32 index) {
    return GetEffect()->m_Frequency[index];
}

/** Returns the gain of equaliser `index`. */
f32 FxSurroundNX::GetGain(s32 index) {
    return GetEffect()->m_Gain[index];
}

/** Sets the delay of the centre signal, in samples. */
void FxSurroundNX::SetCenterDelay(s32 delay) {
    GetEffect()->SetCenterDelay(delay);
}

/** Returns the delay of the centre signal, in samples. */
s32 FxSurroundNX::GetCenterDelay() {
    return GetEffect()->m_CenterDelay;
}

}  // namespace target
}  // namespace snd
