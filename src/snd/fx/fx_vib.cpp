#include "snd/fx/fx_vib.h"

#include <new>

#include "snd/fx/atk/fx_vib.h"

namespace snd {
namespace fx {

FxVib::FxVib(Manager* owner, const char* name, s32 type, s32 option) : FxBase(owner, name, type, option) {}

void FxVib::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

FxVib::FxVib()
    : m_HighGain(1.0f), m_TargetHighGain(1.0f), m_LowGain(1.0f), m_TargetLowGain(1.0f), m_Levels(),
      m_CallbackUser(nullptr), m_Callback(nullptr) {
    m_Filters.reset(new (snd::Alloc(sizeof(BiQuad4), 0x20)) BiQuad4());
    InitFilter(0, 500);
    InitFilter(1, 2000);
}

FxVib::~FxVib() { m_Filters.reset(nullptr); }

FxVib::BiQuad4::BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(new (snd::Alloc(sizeof(snd::coef::BiQuadCoef), 0x20)) snd::coef::BiQuadCoef());
    }
    SetSampleRate(snd::g_Proxy->GetRendererSampleRate());
}

FxVib::BiQuad4::~BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(nullptr);
    }
}

void FxVib::SetFilterParam(int index, uint16_t frequency, float q) {
    snd::coef::Bpf* filter = static_cast<snd::coef::Bpf*>(m_Filters->m_Coefs[index]->GetFilter());
    filter->m_Frequency = frequency;
    filter->m_Q = q;
    m_Mutex.Lock();
    filter->Calc();
    m_Mutex.Unlock();
}

uint16_t FxVib::GetFrequency(int index) const {
    return static_cast<snd::coef::Bpf*>(m_Filters->m_Coefs[index]->GetFilter())->m_Frequency;
}

void FxVib::SetCallback(void* user, Callback callback) {
    m_Mutex.Lock();
    m_CallbackUser = user;
    m_Callback = callback;
    m_Mutex.Unlock();
}

}  // namespace atk
}  // namespace nn
