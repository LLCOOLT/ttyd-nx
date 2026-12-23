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

// Runs `count` samples (`first`, plus `second` when MIX_SECOND) through filter `index` of
// `channel` and moves `level` half way to the band's level, from 0 (silent) to 1 (full scale).
// The body is spelled out at each use: as a function, even an always_inline one, it is
// simplified on its own before inlining and the -100 percent and zero average fold differently.
// FAKE: `sampleCount` and the `last*` history references only add five single-store locals per
// use. mem2reg refills the slot of each promoted single-store local with the last local in its
// list, so their count decides which uses get their phis in reverse order; with them the stereo
// branch's second use gets main's phi order (and register assignment), the others keep theirs.
#define FX_VIB_MEASURE_LEVEL(MIX_SECOND, channel, index, first, second, count, level)                 \
    do {                                                                                              \
        snd::coef::BiQuadHistory& history = m_Filters->m_History[channel][index];                     \
        float gain = m_Filters->m_Coefs[index]->m_Mix;                                                \
        float x1 = history.x1;                                                                        \
        float x2 = history.x2;                                                                        \
        float y1 = history.y1;                                                                        \
        float y2 = history.y2;                                                                        \
        float average = 0.0f;                                                                         \
        m_Mutex.Lock();                                                                               \
        snd::coef::BiQuadCoef* coef = m_Filters->m_Coefs[index].get();                                \
        m_Mutex.Unlock();                                                                             \
        snd::coef::Coefficients c = coef->m_Coef;                                                     \
        const int& sampleCount = (count);                                                             \
        float& lastX1 = history.x1;                                                                   \
        float& lastX2 = history.x2;                                                                   \
        float& lastY1 = history.y1;                                                                   \
        float& lastY2 = history.y2;                                                                   \
        for (int i = 0; i < sampleCount; i++) {                                                       \
            float x = static_cast<float>(MIX_SECOND ? (first)[i] + (second)[i] : (first)[i]);         \
            float y = c.b0 * x + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2;                       \
            x2 = x1;                                                                                  \
            x1 = x;                                                                                   \
            y2 = y1;                                                                                  \
            y1 = y;                                                                                   \
            average = (average + std::fabs(gain * y)) * 0.5f;                                         \
        }                                                                                             \
        /* The average on a log scale, as a percentage from -100 (silent) to 0 (full scale) */        \
        float logLevel = log10f(std::fabs(static_cast<float>(static_cast<int>(average))));            \
        int percent = -100;                                                                           \
        if (!(logLevel <= 0.0f)) {                                                                    \
            float value = (logLevel - LEVEL_LOG_FULL) / LEVEL_LOG_FULL * 100.0f;                      \
            if (value > 0.0f) {                                                                       \
                value = 0.0f;                                                                         \
            } else if (value < -100.0f) {                                                             \
                value = -100.0f;                                                                      \
            }                                                                                         \
            percent = static_cast<int>(value);                                                        \
        }                                                                                             \
        (level) = ((static_cast<float>(percent) + 100.0f) / 100.0f + (level)) * 0.5f;                 \
        lastX1 = x1;                                                                                  \
        lastX2 = x2;                                                                                  \
        lastY1 = y1;                                                                                  \
        lastY2 = y2;                                                                                  \
    } while (0)

// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void FxVib::MeasureLevel(int channel, int index, const int32_t* first,
                                                             const int32_t* second, int count, float& level) {
    if (second != nullptr) {
        FX_VIB_MEASURE_LEVEL(true, channel, index, first, second, count, level);
    } else {
        FX_VIB_MEASURE_LEVEL(false, channel, index, first, first, count, level);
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
            FX_VIB_MEASURE_LEVEL(true, 0, 0, left, rearLeft, arg.sampleCountPerAudioFrame, m_Levels[0].low);
            FX_VIB_MEASURE_LEVEL(true, 0, 1, left, rearLeft, arg.sampleCountPerAudioFrame, m_Levels[0].high);
            FX_VIB_MEASURE_LEVEL(true, 1, 0, right, rearRight, arg.sampleCountPerAudioFrame, m_Levels[1].low);
            FX_VIB_MEASURE_LEVEL(true, 1, 1, right, rearRight, arg.sampleCountPerAudioFrame, m_Levels[1].high);
        }
    } else {
        for (int frame = 0; frame < frameCount; frame++) {
            int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
            int32_t* left = frameSamples;
            int32_t* right = frameSamples + arg.sampleCountPerAudioFrame;
            FX_VIB_MEASURE_LEVEL(false, 0, 0, left, left, arg.sampleCountPerAudioFrame, m_Levels[0].low);
            FX_VIB_MEASURE_LEVEL(false, 0, 1, left, left, arg.sampleCountPerAudioFrame, m_Levels[0].high);
            FX_VIB_MEASURE_LEVEL(false, 1, 0, right, right, arg.sampleCountPerAudioFrame, m_Levels[1].low);
            FX_VIB_MEASURE_LEVEL(false, 1, 1, right, right, arg.sampleCountPerAudioFrame, m_Levels[1].high);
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
