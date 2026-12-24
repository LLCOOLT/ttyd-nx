#include "snd/fx/fx_speaker.h"

#include <cmath>
#include <new>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_speaker.h"

namespace snd {
namespace fx {

/**
 * A speaker filter called `name` for `type` channels; the back end's class adds the toolkit's
 * effect.
 */
FxSpeaker::FxSpeaker(Manager* owner, const char* name, s32 type, s32 option) : FxBase(owner, name, type, option) {}

/** Gives the effect back to its manager. */
void FxSpeaker::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** Makes the filters: the first one off, the others band-passes at 2000 and 4000 Hz. */
FxSpeaker::FxSpeaker() : m_Meters() {
    m_Filters.reset(new (snd::Alloc(sizeof(BiQuad4), 0x20)) BiQuad4());
    snd::coef::BiQuadCoef* coef = m_Filters->m_Coefs[0].get();
    coef->SetType(snd::coef::FILTER_TYPE_NONE);
    coef->GetFilter()->Calc();
    coef = m_Filters->m_Coefs[1].get();
    coef->SetType(snd::coef::FILTER_TYPE_BPF);
    snd::coef::Bpf* filter = static_cast<snd::coef::Bpf*>(coef->GetFilter());
    filter->m_Frequency = 2000;
    filter->m_Q = 20.0f;
    filter->Calc();
    coef = m_Filters->m_Coefs[2].get();
    coef->SetType(snd::coef::FILTER_TYPE_BPF);
    filter = static_cast<snd::coef::Bpf*>(coef->GetFilter());
    filter->m_Frequency = 4000;
    filter->m_Q = 20.0f;
    filter->Calc();
}

/** Frees the filters. */
FxSpeaker::~FxSpeaker() {
    m_Filters.reset(nullptr);
}

/** Runs one block of sound through the speaker's filters and measures the level of each band. */
void FxSpeaker::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    m_Mutex.Lock();
    for (int index = 0; index < FILTER_COUNT; index++) {
        for (int frame = 0; frame < frameCount; frame++) {
            int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
            for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
                int32_t* channelSamples = frameSamples + arg.sampleCountPerAudioFrame * channel;
                for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
                    int32_t sample = channelSamples[i];
                    snd::coef::BiQuadHistory& history = m_Filters->m_History[channel][index];
                    float x1 = history.x1;
                    float x2 = history.x2;
                    float y1 = history.y1;
                    float y2 = history.y2;
                    snd::coef::BiQuadCoef* coef = m_Filters->m_Coefs[index].get();
                    float a1 = coef->m_Coef.a1;
                    float a2 = coef->m_Coef.a2;
                    float b0 = coef->m_Coef.b0;
                    float b1 = coef->m_Coef.b1;
                    float b2 = coef->m_Coef.b2;
                    float x = static_cast<float>(sample);
                    float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                    Meter& meter = m_Meters[channel][index];
                    meter.samples[meter.position] = static_cast<float>(static_cast<int>(y)) / 32768.0f;
                    meter.position = meter.position >= SAMPLE_COUNT - 1 ? 0 : meter.position + 1;
                    history.x1 = x;
                    history.x2 = x1;
                    history.y1 = y;
                    history.y2 = y1;
                }
            }
        }
    }
    for (int index = 0; index < FILTER_COUNT; index++) {
        for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
            Meter& meter = m_Meters[channel][index];
            float power = meter.samples[0] * meter.samples[0];
            for (int i = 1; i < SAMPLE_COUNT; i++) {
                power = (power + meter.samples[i] * meter.samples[i]) / 2.0f;
            }
            float rms = std::sqrt(power);
            meter.level = rms == 0.0f ? -100.0f : 20.0f * std::log10(rms);
        }
    }
    m_Mutex.Unlock();
}

/** Makes a filter for each band and gives it the renderer's sample rate. */
FxSpeaker::BiQuad4::BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(new (snd::Alloc(sizeof(snd::coef::BiQuadCoef), 0x20)) snd::coef::BiQuadCoef());
    }
    SetSampleRate(snd::g_Proxy->GetRendererSampleRate());
}

/** Sets the sample rate of every band and switches the bands off. */
void FxSpeaker::BiQuad4::SetSampleRate(uint16_t rate) {
    for (int i = 0; i < FILTER_COUNT; i++) {
        for (int type = 0; type < snd::coef::FILTER_TYPE_COUNT; type++) {
            m_Coefs[i]->m_Filters[type]->m_SampleRate = rate;
        }
        m_Coefs[i]->GetFilter()->Calc();
        m_Coefs[i]->m_Mix = 0.0f;
    }
}

/** Frees the filters of the bands. */
FxSpeaker::BiQuad4::~BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(nullptr);
    }
}

/** The level of filter `index` on channel `channel`, in decibels. */
float FxSpeaker::GetLevel(int index, int channel) {
    m_Mutex.Lock();
    float level = m_Meters[channel][index].level;
    m_Mutex.Unlock();
    return level;
}

}  // namespace atk
}  // namespace nn
