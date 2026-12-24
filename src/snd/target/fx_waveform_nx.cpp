#include "snd/target/fx_waveform_nx.h"

#include <string.h>

#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_waveform.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

/**
 * Makes the toolkit's waveform recorder for `type` channels, gives it its memory and switches it
 * on.
 */
FxWaveformNX::FxWaveformNX(Manager* owner, const char* name, s32 type, s32 option) : fx::FxWaveform(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxWaveform), 0x20)) nn::atk::FxWaveform());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEnabled(true);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxWaveformNX::~FxWaveformNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

/** Has no work once a frame. */
void FxWaveformNX::Update() {}

/**
 * Moves the samples collected since the last call into `buffers`, one buffer for each channel.
 * Returns how many there were.
 */
s32 FxWaveformNX::ReadSamples(s32** buffers) {
    static_cast<nn::atk::FxWaveform*>(m_Target->m_Aux.get())->m_Mutex.Lock();
    s32 count = static_cast<nn::atk::FxWaveform*>(m_Target->m_Aux.get())->m_Count;
    for (s32 i = 0; i < m_Type; i++) {
        memcpy(buffers[i], static_cast<nn::atk::FxWaveform*>(m_Target->m_Aux.get())->m_Samples[i],
               count * sizeof(s32));
    }
    static_cast<nn::atk::FxWaveform*>(m_Target->m_Aux.get())->m_Count = 0;
    static_cast<nn::atk::FxWaveform*>(m_Target->m_Aux.get())->m_Mutex.Unlock();
    return count;
}

/** Switches the effect on if it is off. */
void FxWaveformNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxWaveformNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxWaveformNX::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

}  // namespace target
}  // namespace snd
