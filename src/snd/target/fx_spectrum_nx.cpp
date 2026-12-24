#include "snd/target/fx_spectrum_nx.h"

#include <cstring>
#include <new>

#include "nn/atk/atk_EffectBase.h"
#include "nn/diag/diag_Abort.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

FxSpectrumNX::FxSpectrumNX(Manager* owner, const char* name, s32 type, s32 option)
    : fx::FxSpectrum(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxSpectrum), 0x20)) nn::atk::FxSpectrum());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = BaseNX::GetInstance()->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    nn::atk::FxSpectrum* effect = GetEffect();
    effect->m_SampleRate = m_SampleRate;
    m_Target->m_Aux->SetEnabled(true);
}

FxSpectrumNX::~FxSpectrumNX() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        BaseNX::GetInstance()->FreeFxBuffer(m_Work);
    }
}

void FxSpectrumNX::Update() {}

/** Takes the user effect's samples, analyses them and measures the bands. */
void FxSpectrumNX::UpdateTime(f32 time) {
    if (!GetEffect()->IsEnabled()) {
        return;
    }
    nn::atk::FxSpectrum* effect = GetEffect();
    if (effect->m_Count > 0) {
        effect->m_Mutex.Lock();
        AddSamples(effect->m_Samples, effect->m_Count);
        effect->m_Count = 0;
        effect->m_Mutex.Unlock();
        Analyze(1);
        CalcLevels();
    }
}

void FxSpectrumNX::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

void FxSpectrumNX::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

bool FxSpectrumNX::IsRemovable() { return m_Target->m_Aux.get()->IsRemovable(); }

void FxSpectrumNX::GetLevels(s32* levels) { std::memcpy(levels, m_Levels, BAND_COUNT * sizeof(s32)); }

}  // namespace target
}  // namespace snd
