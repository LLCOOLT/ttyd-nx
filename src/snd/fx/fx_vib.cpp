#include "snd/fx/fx_vib.h"

#include <cmath>
#include <new>

#include "nn/diag/diag_Abort.h"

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

// Moves `value` half way to `target`, or onto it once the step is below 0.1.
static inline void Approach(float& value, float target) {
    float step = (target - value) * 0.5f;
    if (std::fabs(step) < 0.1f) {
        value = target;
    } else {
        value += step;
    }
}

// log10 of the average sample that counts as a full-scale band.
static const float LEVEL_LOG_FULL = 4.516f;

template <bool HasSecond>
__attribute__((always_inline)) static inline void MeasureLevelImpl(
    FxVib* self, int channel, int index, const int32_t* first, const int32_t* second, int count, float& level) {
    snd::coef::BiQuadHistory& history = self->m_Filters->m_History[channel][index];
    float gain = self->m_Filters->m_Coefs[index]->m_Mix;
    float x1 = history.x1;
    float x2 = history.x2;
    float y1 = history.y1;
    float y2 = history.y2;
    self->m_Mutex.Lock();
    snd::coef::BiQuadCoef* coef = self->m_Filters->m_Coefs[index].get();
    self->m_Mutex.Unlock();
    float average = 0.0f;
    for (int i = 0; i < count; i++) {
        float x = static_cast<float>(HasSecond ? first[i] + second[i] : first[i]);
        float y = coef->m_Coef.b2 * x2 + coef->m_Coef.b1 * x1 + coef->m_Coef.b0 * x - coef->m_Coef.a1 * y1 -
                  coef->m_Coef.a2 * y2;
        x2 = x1;
        x1 = x;
        y2 = y1;
        y1 = y;
        average = (average + std::fabs(gain * y)) * 0.5f;
    }
    // The average on a log scale, as a percentage from -100 (silent) to 0 (full scale)
    float logLevel = log10f(std::fabs(static_cast<float>(static_cast<int>(average))));
    int percent = -100;
    if (logLevel > 0.0f) {
        float value = (logLevel - LEVEL_LOG_FULL) / LEVEL_LOG_FULL * 100.0f;
        if (value > 0.0f) {
            value = 0.0f;
        } else if (value < -100.0f) {
            value = -100.0f;
        }
        percent = static_cast<int>(value);
    }
    level = (level + (static_cast<float>(percent) + 100.0f) / 100.0f) * 0.5f;
    history.x1 = x1;
    history.x2 = x2;
    history.y1 = y1;
    history.y2 = y2;
}

__attribute__((always_inline)) inline void FxVib::MeasureLevel(int channel, int index, const int32_t* first,
                                                             const int32_t* second, int count, float& level) {
    if (second != nullptr) {
        MeasureLevelImpl<true>(this, channel, index, first, second, count, level);
    } else {
        MeasureLevelImpl<false>(this, channel, index, first, second, count, level);
    }
}

// Measures the low and high band of the left (FL + RL) and right (FR + RR) mix, or of the two
// channels of a stereo mix, then calls the callback. The samples pass through unchanged.
// 0x71000aeaf0
void FxVib::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    if (arg.channelCount < 2) {
        return;
    }
    Approach(m_HighGain, m_TargetHighGain);
    Approach(m_LowGain, m_TargetLowGain);
    m_Filters->m_Coefs[0]->m_Mix = m_LowGain;
    m_Filters->m_Coefs[1]->m_Mix = m_HighGain;
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    if (arg.channelCount == 4 || arg.channelCount == 6) {
        for (int frame = 0; frame < frameCount; frame++) {
            int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
            int32_t* left = frameSamples;
            int32_t* right = frameSamples + arg.sampleCountPerAudioFrame;
            int32_t* rearLeft = frameSamples + arg.sampleCountPerAudioFrame * 2;
            int32_t* rearRight = frameSamples + arg.sampleCountPerAudioFrame * 3;
            MeasureLevelImpl<true>(this, 0, 0, left, rearLeft, arg.sampleCountPerAudioFrame, m_Levels[0].low);
            MeasureLevelImpl<true>(this, 0, 1, left, rearLeft, arg.sampleCountPerAudioFrame, m_Levels[0].high);
            MeasureLevelImpl<true>(this, 1, 0, right, rearRight, arg.sampleCountPerAudioFrame, m_Levels[1].low);
            MeasureLevelImpl<true>(this, 1, 1, right, rearRight, arg.sampleCountPerAudioFrame, m_Levels[1].high);
        }
    } else {
        for (int frame = 0; frame < frameCount; frame++) {
            int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
            int32_t* left = frameSamples;
            int32_t* right = frameSamples + arg.sampleCountPerAudioFrame;
            MeasureLevelImpl<false>(this, 0, 0, left, nullptr, arg.sampleCountPerAudioFrame, m_Levels[0].low);
            MeasureLevelImpl<false>(this, 0, 1, left, nullptr, arg.sampleCountPerAudioFrame, m_Levels[0].high);
            MeasureLevelImpl<false>(this, 1, 0, right, nullptr, arg.sampleCountPerAudioFrame, m_Levels[1].low);
            MeasureLevelImpl<false>(this, 1, 1, right, nullptr, arg.sampleCountPerAudioFrame, m_Levels[1].high);
        }
    }
    m_Mutex.Lock();
    if (m_Callback != nullptr) {
        m_Callback(m_CallbackUser);
    }
    m_Mutex.Unlock();
}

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
