#include "snd/fx/fx_eq.h"

#include <new>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_eq.h"

namespace snd {
namespace fx {

/**
 * An equaliser called `name` for `type` channels; the back end's class adds the toolkit's effect.
 */
FxEQ::FxEQ(Manager* owner, const char* name, s32 type, s32 option) : FxBase(owner, name, type, option) {}

/** Gives the effect back to its manager. */
void FxEQ::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** Makes the filters of the bands. */
FxEQ::FxEQ() : m_IsBypassed(false) {
    m_Filters.reset(new (snd::Alloc(sizeof(BiQuad4), 0x20)) BiQuad4());
}

/** Frees the filters. */
FxEQ::~FxEQ() {
    m_Filters.reset(nullptr);
}

/**
 * Runs the front pair of one block of sound through the equaliser's bands. A band is left out while it is mixed in
 * at 0.
 */
void FxEQ::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    if (m_IsBypassed) {
        return;
    }
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    for (int frame = 0; frame < frameCount; frame++) {
        int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * frame * arg.channelCount;
        for (int channel = 0; channel < 2; channel++) {
            int32_t* channelSamples = frameSamples + arg.sampleCountPerAudioFrame * channel;
            for (int index = 0; index < BAND_COUNT; index++) {
                snd::coef::BiQuadCoef* band = m_Filters->m_Coefs[index].get();
                float mix = band->m_Mix;
                if (mix == 0.0f || band->m_Type == snd::coef::FILTER_TYPE_NONE) {
                    continue;
                }
                snd::coef::BiQuadHistory& history = m_Filters->m_History[channel][index];
                float x1 = history.x1;
                float x2 = history.x2;
                float y1 = history.y1;
                float y2 = history.y2;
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
                    *sample = static_cast<int>((1.0f - mix) * x + mix * y);
                    sample++;
                }
                history.x1 = x1;
                history.x2 = x2;
                history.y1 = y1;
                history.y2 = y2;
            }
        }
    }
}

/** Passes the signal through untouched. */
void FxEQ::SetBypass(bool bypass) {
    m_Mutex.Lock();
    m_IsBypassed = bypass;
    m_Mutex.Unlock();
}

/** Whether the signal passes through untouched. */
bool FxEQ::IsBypassed() const {
    return m_IsBypassed;
}

/** Makes a filter for each band and gives it the renderer's sample rate. */
FxEQ::BiQuad4::BiQuad4() {
    for (int i = 0; i < BAND_COUNT; i++) {
        m_Coefs[i].reset(new (snd::Alloc(sizeof(snd::coef::BiQuadCoef), 0x20)) snd::coef::BiQuadCoef());
    }
    SetSampleRate(snd::g_Proxy->GetRendererSampleRate());
}

/** Frees the filters of the bands. */
FxEQ::BiQuad4::~BiQuad4() {
    for (int i = 0; i < BAND_COUNT; i++) {
        m_Coefs[i].reset(nullptr);
    }
}

}  // namespace atk
}  // namespace nn
