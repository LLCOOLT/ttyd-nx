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

FxWaveformNX::~FxWaveformNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxWaveformNX::Update() {}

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

void FxWaveformNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

void FxWaveformNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

bool FxWaveformNX::IsRemovable() { return m_Target->m_Aux.get()->IsRemovable(); }

}  // namespace target
}  // namespace snd
