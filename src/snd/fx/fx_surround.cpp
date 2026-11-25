#include "snd/fx/fx_surround.h"

#include <algorithm>
#include <cstring>
#include <new>

#include "snd/fx/atk/fx_surround.h"

namespace snd {
namespace fx {

// The surround mix always works on six channels.
FxSurround::FxSurround(Manager* owner, const char* name, s32 type, s32 option)
    : FxBase(owner, name, type, nn::atk::FxSurround::CHANNEL_COUNT) {}

void FxSurround::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

FxSurround::FxSurround()
    : m_IsActive(false), m_FrontDelay(1), m_FrontGain(20), m_SideGain(GAIN_MAX), m_MidGain(20), m_RearDelay(1),
      m_RearGain(10), m_CenterDelay(1), m_Delay(), m_Frequency{1000, 4000}, m_Q{0.1f, 0.1f}, m_Gain{10.0f, 10.0f} {
    m_Filters.reset(new (snd::Alloc(sizeof(BiQuad4), 0x20)) BiQuad4());
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Filters->m_Coefs[i]->SetType(snd::coef::FILTER_TYPE_PEAKING_EQ);
        snd::coef::PeakingEQ* filter = static_cast<snd::coef::PeakingEQ*>(m_Filters->m_Coefs[i]->GetFilter());
        filter->m_Frequency = m_Frequency[i];
        filter->m_Q = m_Q[i];
        filter->m_UseBandwidth = false;
        filter->m_Gain = m_Gain[i];
        filter->Calc();
    }
    m_Delay = Delay();
}

FxSurround::~FxSurround() { m_Filters.reset(nullptr); }

FxSurround::BiQuad4::BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(new (snd::Alloc(sizeof(snd::coef::BiQuadCoef), 0x20)) snd::coef::BiQuadCoef());
    }
    SetSampleRate(snd::g_Proxy->GetRendererSampleRate());
}

FxSurround::BiQuad4::~BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(nullptr);
    }
}

void FxSurround::SetActive(bool active) { m_IsActive = active; }

static inline int ClampDelay(uint32_t delay) { return std::max<int>(std::min<uint32_t>(delay, FxSurround::DELAY_MAX), 1); }

static inline int ClampGain(int gain) { return std::max(std::min(gain, static_cast<int>(FxSurround::GAIN_MAX)), 0); }

void FxSurround::SetFrontDelay(uint32_t delay) {
    m_Mutex.Lock();
    m_FrontDelay = ClampDelay(delay);
    m_Mutex.Unlock();
}

void FxSurround::SetFrontGain(int gain) {
    m_Mutex.Lock();
    m_FrontGain = ClampGain(gain);
    m_Mutex.Unlock();
}

void FxSurround::SetSideGain(int gain) {
    m_Mutex.Lock();
    m_SideGain = ClampGain(gain);
    m_Mutex.Unlock();
}

void FxSurround::SetMidGain(int gain) {
    m_Mutex.Lock();
    m_MidGain = ClampGain(gain);
    m_Mutex.Unlock();
}

void FxSurround::SetRearDelay(uint32_t delay) {
    m_Mutex.Lock();
    m_RearDelay = ClampDelay(delay);
    m_Mutex.Unlock();
}

void FxSurround::SetRearGain(int gain) {
    m_Mutex.Lock();
    m_RearGain = ClampGain(gain);
    m_Mutex.Unlock();
}

// Applies equaliser `index`'s frequency, Q and gain to its filter.
inline void FxSurround::UpdateFilter(int index) {
    snd::coef::PeakingEQ* filter = static_cast<snd::coef::PeakingEQ*>(m_Filters->m_Coefs[index]->GetFilter());
    filter->m_Frequency = m_Frequency[index];
    filter->m_Q = m_Q[index];
    filter->m_Gain = m_Gain[index];
    filter->Calc();
}

void FxSurround::SetQ(int index, float q) {
    m_Mutex.Lock();
    m_Q[index] = std::max(std::min(q, 100.0f), 0.1f);
    UpdateFilter(index);
    m_Mutex.Unlock();
}

void FxSurround::SetFrequency(int index, uint16_t frequency) {
    m_Mutex.Lock();
    m_Frequency[index] = std::max<uint16_t>(std::min<uint16_t>(frequency, 23999), 100);
    UpdateFilter(index);
    m_Mutex.Unlock();
}

void FxSurround::SetGain(int index, float gain) {
    m_Mutex.Lock();
    m_Gain[index] = std::max(std::min(gain, 10.0f), -10.0f);
    UpdateFilter(index);
    m_Mutex.Unlock();
}

void FxSurround::SetCenterDelay(uint32_t delay) {
    m_Mutex.Lock();
    m_CenterDelay = ClampDelay(delay);
    m_Mutex.Unlock();
}

}  // namespace atk
}  // namespace nn
