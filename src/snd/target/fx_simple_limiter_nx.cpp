#include "snd/target/fx_simple_limiter_nx.h"

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_simple_limiter.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's simple limiter for `type` channels, gives it its memory and switches it on.
 */
FxSimpleLimiterNX::FxSimpleLimiterNX(Manager* owner, const char* name, s32 type, s32 option) : fx::FxSimpleLimiter(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxSimpleLimiter), 0x20)) nn::atk::FxSimpleLimiter());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxSimpleLimiterNX::~FxSimpleLimiterNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Has no work once a frame. */
void FxSimpleLimiterNX::Update() {}

/** Switches the effect on if it is off. */
void FxSimpleLimiterNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxSimpleLimiterNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxSimpleLimiterNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

/** Starts the limiting, if the effect is on. */
void FxSimpleLimiterNX::Start() {
    if (m_Target->m_Aux->IsEnabled()) {
        static_cast<nn::atk::FxSimpleLimiter*>(m_Target->m_Aux.get())->Start();
    }
}

/** Stops the limiting, if the effect is on. */
void FxSimpleLimiterNX::Stop() {
    if (m_Target->m_Aux->IsEnabled()) {
        static_cast<nn::atk::FxSimpleLimiter*>(m_Target->m_Aux.get())->Stop();
    }
}

/** The level measured last, in decibels; 0 while the effect is off. */
f32 FxSimpleLimiterNX::GetLevel() {
    if (m_Target->m_Aux->IsEnabled()) {
        return static_cast<nn::atk::FxSimpleLimiter*>(m_Target->m_Aux.get())->m_State.level;
    }
    return 0.0f;
}

/** How far the sound is turned down, in percent; 0 while the effect is off. */
s32 FxSimpleLimiterNX::GetReduction() {
    if (m_Target->m_Aux->IsEnabled()) {
        return static_cast<nn::atk::FxSimpleLimiter*>(m_Target->m_Aux.get())->GetReduction();
    }
    return 0;
}

}  // namespace target
}  // namespace snd
