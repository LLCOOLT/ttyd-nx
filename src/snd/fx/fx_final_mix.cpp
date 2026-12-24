#include "snd/fx/fx_final_mix.h"

#include <new>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_final_mix.h"

namespace snd {
namespace fx {

/**
 * A filter effect of the final mix called `name` for `type` channels; the back end's class adds
 * the toolkit's effect.
 */
FxFinalMix::FxFinalMix(Manager* owner, const char* name, s32 type, s32 option) : FxBase(owner, name, type, option) {}

/** Gives the effect back to its manager. */
void FxFinalMix::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** Makes the filters; they do nothing until SetActive switches them on. */
FxFinalMix::FxFinalMix() : m_IsActive(false) {
    m_Filters.reset(new (snd::Alloc(sizeof(BiQuad4), 0x20)) BiQuad4());
}

/** Frees the filters. */
FxFinalMix::~FxFinalMix() {
    m_Filters.reset(nullptr);
}

/** Runs one block of the finished mix through the filters, while they are switched on. */
void FxFinalMix::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    if (!m_IsActive) {
        return;
    }
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    int filteredCount = arg.channelCount < CHANNEL_COUNT ? arg.channelCount : CHANNEL_COUNT;
    for (int frame = 0; frame < frameCount; frame++) {
        int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * frame * arg.channelCount;
        for (int channel = 0; channel < filteredCount; channel++) {
            int32_t* channelSamples = frameSamples + arg.sampleCountPerAudioFrame * channel;
            for (int index = 0; index < FILTER_COUNT; index++) {
                if (m_Filters->m_Coefs[index]->m_Type == snd::coef::FILTER_TYPE_NONE) {
                    continue;
                }
                snd::coef::BiQuadHistory& history = m_Filters->m_History[channel][index];
                float* px1 = &history.x1;
                float* px2 = &history.x2;
                float* py1 = &history.y1;
                float* py2 = &history.y2;
                float x1 = *px1;
                float x2 = *px2;
                float y2 = *py2;
                float y1 = *py1;
                m_Mutex.Lock();
                snd::coef::BiQuadCoef* coef = m_Filters->m_Coefs[index].get();
                m_Mutex.Unlock();
                float a1 = coef->m_Coef.a1;
                float a2 = coef->m_Coef.a2;
                float b0 = coef->m_Coef.b0;
                float b1 = coef->m_Coef.b1;
                float b2 = coef->m_Coef.b2;
                int32_t* sample = channelSamples;
                for (uint16_t i = 0; i < arg.sampleCountPerAudioFrame; i++) {
                    float x = static_cast<float>(*sample);
                    float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                    x2 = x1;
                    x1 = x;
                    y2 = y1;
                    y1 = y;
                    *sample = static_cast<int>(y);
                    sample++;
                }
                *px1 = x1;
                *px2 = x2;
                *py1 = y1;
                *py2 = y2;
            }
        }
    }
}

/** Makes a filter for each band and gives it the renderer's sample rate. */
FxFinalMix::BiQuad4::BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(new (snd::Alloc(sizeof(snd::coef::BiQuadCoef), 0x20)) snd::coef::BiQuadCoef());
    }
    SetSampleRate(snd::g_Proxy->GetRendererSampleRate());
}

/** Sets the sample rate of every band. */
void FxFinalMix::BiQuad4::SetSampleRate(uint16_t rate) {
    for (int i = 0; i < FILTER_COUNT; i++) {
        for (int type = 0; type < snd::coef::FILTER_TYPE_COUNT; type++) {
            m_Coefs[i]->m_Filters[type]->m_SampleRate = rate;
        }
    }
}

/** Frees the filters of the bands. */
FxFinalMix::BiQuad4::~BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(nullptr);
    }
}

/** Switches the filtering on or off. */
void FxFinalMix::SetActive(bool active) {
    m_IsActive = active;
}

}  // namespace atk
}  // namespace nn
