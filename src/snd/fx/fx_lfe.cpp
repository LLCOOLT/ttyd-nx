#include "snd/fx/fx_lfe.h"

#include <cmath>
#include <new>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_lfe.h"

namespace snd {
namespace fx {

FxLFE::FxLFE(Manager* owner, const char* name, s32 type, s32 option) : FxBase(owner, name, type, option) {}

void FxLFE::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

FxLFE::FxLFE()
    : m_LfeVolume(0.0f), m_TargetLfeVolume(0.0f), m_CenterVolume(0.0f), m_TargetCenterVolume(0.0f),
      m_IsMuteOthers(false) {
    m_Filters.reset(new (snd::Alloc(sizeof(BiQuad4), 0x20)) BiQuad4());
    m_Filters->m_Coefs[0]->SetType(snd::coef::FILTER_TYPE_LPF);
    snd::coef::Lpf* filter = static_cast<snd::coef::Lpf*>(m_Filters->m_Coefs[0]->GetFilter());
    filter->m_Frequency = 100;
    filter->m_Q = 50.0f;
    filter->Calc();
}

FxLFE::~FxLFE() { m_Filters.reset(nullptr); }

// Moves `value` half way to `target`, or onto it once the step is below 0.1.
static inline void Approach(float& value, float target) {
    float step = (target - value) * 0.5f;
    if (std::fabs(step) < 0.1f) {
        value = target;
    } else {
        value += step;
    }
}

// 0x71000b24cc
void FxLFE::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    if (arg.channelCount != 6) {
        return;
    }
    Approach(m_LfeVolume, m_TargetLfeVolume);
    Approach(m_CenterVolume, m_TargetCenterVolume);
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    for (int frame = 0; frame < frameCount; frame++) {
        int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
        int32_t* channels[6] = {frameSamples,
                                frameSamples + arg.sampleCountPerAudioFrame,
                                frameSamples + arg.sampleCountPerAudioFrame * 2,
                                frameSamples + arg.sampleCountPerAudioFrame * 3,
                                frameSamples + arg.sampleCountPerAudioFrame * 4,
                                frameSamples + arg.sampleCountPerAudioFrame * 5};
        BiQuad4* filters = m_Filters.get();
        if (filters->m_Coefs[0]->m_Type != snd::coef::FILTER_TYPE_NONE) {
            snd::coef::BiQuadHistory& history = filters->m_History[0];
            float x1 = history.x1;
            float x2 = history.x2;
            float y1 = history.y1;
            float y2 = history.y2;
            m_Mutex.Lock();
            snd::coef::BiQuadCoef* coef = m_Filters->m_Coefs[0].get();
            m_Mutex.Unlock();
            float a1 = coef->m_Coef.a1;
            float a2 = coef->m_Coef.a2;
            float b0 = coef->m_Coef.b0;
            float b1 = coef->m_Coef.b1;
            float b2 = coef->m_Coef.b2;
            for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
                float x = static_cast<float>((channels[0][i] + channels[1][i] + channels[2][i] + channels[3][i]) / 2);
                channels[4][i] += static_cast<int>(m_CenterVolume * x);
                float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                x2 = x1;
                x1 = x;
                y2 = y1;
                y1 = y;
                channels[5][i] = static_cast<int>(m_LfeVolume * y);
                if (m_IsMuteOthers) {
                    channels[0][i] = 0;
                    channels[1][i] = 0;
                    channels[2][i] = 0;
                    channels[3][i] = 0;
                }
            }
            history.x1 = x1;
            history.x2 = x2;
            history.y1 = y1;
            history.y2 = y2;
        }
    }
}

FxLFE::BiQuad4::BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(new (snd::Alloc(sizeof(snd::coef::BiQuadCoef), 0x20)) snd::coef::BiQuadCoef());
    }
    SetSampleRate(snd::g_Proxy->GetRendererSampleRate());
}

FxLFE::BiQuad4::~BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(nullptr);
    }
}

void FxLFE::ResetFilter(int index) { m_Filters->m_Coefs[index]->SetType(snd::coef::FILTER_TYPE_NONE); }

void FxLFE::SetFilterParam(int index, uint16_t frequency, float q, float bandwidth, bool use_bandwidth) {
    snd::coef::Lpf* filter = static_cast<snd::coef::Lpf*>(m_Filters->m_Coefs[index]->GetFilter());
    filter->m_Frequency = frequency;
    filter->m_Q = q;
    filter->m_Bandwidth = bandwidth;
    filter->m_UseBandwidth = use_bandwidth;
    m_Mutex.Lock();
    filter->Calc();
    m_Mutex.Unlock();
}

}  // namespace atk
}  // namespace nn
