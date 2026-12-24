#include "snd/fx/fx_ms.h"

#include <new>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_ms.h"

namespace snd {
namespace fx {

/**
 * A mid-side filter called `name` for `type` channels; the back end's class adds the toolkit's
 * effect.
 */
FxMS::FxMS(Manager* owner, const char* name, s32 type, s32 option) : FxBase(owner, name, type, option), m_IsBypassed(false) {}

/** Gives the effect back to its manager. */
void FxMS::Release() {
    FxBase::Release();
}

/**
 * Sets filter i from band i of the entry named `name`: a peaking equaliser, or off if its type
 * is none.
 */
void FxMS::SetData(const char* name) {
    const data::FinalMixData* data = data::FindFinalMixData(name);
    for (s32 i = 0; i < 2; i++) {
        if (data->bands[i].type != coef::FILTER_TYPE_NONE) {
            SetPeakingEQ(i, data->bands[i].frequency, data->bands[i].q, data->bands[i].gain);
        } else {
            ResetFilter(i);
        }
    }
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** Makes the filters, all of them off. */
FxMS::FxMS() : m_Rate(0.0f), m_TargetRate(0.0f), m_IsBypassed(false) {
    m_Filters.reset(new (snd::Alloc(sizeof(BiQuad4), 0x20)) BiQuad4());
    for (int i = 0; i < FILTER_COUNT; i++) {
        ResetFilter(i);
    }
}

/** Frees the filters. */
FxMS::~FxMS() {
    m_Filters.reset(nullptr);
}

/**
 * Every channel pair goes through both filters: the mid signal is filtered and mixed back in at the
 * filter's share, the side signal passes.
 */
void FxMS::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    if (arg.channelCount < 2 || m_IsBypassed) {
        return;
    }
    m_Rate += (m_TargetRate - m_Rate) * (1.0f / 32.0f);
    m_Filters->m_Coefs[0]->m_Mix = m_Rate;
    m_Filters->m_Coefs[1]->m_Mix = m_Rate;
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    for (int frame = 0; frame < frameCount; frame++) {
        int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
        int32_t* channels[4];
        for (int ch = 0; ch < 4; ch++) {
            channels[ch] = frameSamples + arg.sampleCountPerAudioFrame * ch;
        }
        for (int index = 0; index < FILTER_COUNT; index++) {
            snd::coef::BiQuadCoef* coef = m_Filters->m_Coefs[index].get();
            float mix = coef->m_Mix;
            if (mix != 0.0f && coef->m_Type != snd::coef::FILTER_TYPE_NONE) {
                {
                    // The front pair.
                    int32_t* left = channels[0];
                    int32_t* right = channels[1];
                    snd::coef::BiQuadHistory& history = m_Filters->m_History[0][index];
                    float x1 = history.x1;
                    float x2 = history.x2;
                    float y1 = history.y1;
                    float y2 = history.y2;
                    m_Mutex.Lock();
                    snd::coef::BiQuadCoef* filter = m_Filters->m_Coefs[index].get();
                    m_Mutex.Unlock();
                    float a1 = filter->m_Coef.a1;
                    float a2 = filter->m_Coef.a2;
                    float b0 = filter->m_Coef.b0;
                    float b1 = filter->m_Coef.b1;
                    float b2 = filter->m_Coef.b2;
                    for (uint32_t i = 0; static_cast<int>(i) < arg.sampleCountPerAudioFrame; i++) {
                        int32_t& l = left[i];
                        int32_t& r = right[i];
                        int side = l - r;
                        float mid = static_cast<float>(r + l);
                        float out = b0 * mid + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                        x2 = x1;
                        x1 = mid;
                        y2 = y1;
                        y1 = out;
                        int filtered = static_cast<int>((1.0f - mix) * mid + mix * out);
                        l = (side + filtered) / 2;
                        r = (filtered - side) / 2;
                    }
                    history.x1 = x1;
                    history.x2 = x2;
                    history.y1 = y1;
                    history.y2 = y2;
                }
                {
                    // The rear pair.
                    int32_t* left = channels[2];
                    int32_t* right = channels[3];
                    snd::coef::BiQuadHistory& history = m_Filters->m_History[1][index];
                    float x1 = history.x1;
                    float x2 = history.x2;
                    float y1 = history.y1;
                    float y2 = history.y2;
                    m_Mutex.Lock();
                    snd::coef::BiQuadCoef* filter = m_Filters->m_Coefs[index].get();
                    m_Mutex.Unlock();
                    float a1 = filter->m_Coef.a1;
                    float a2 = filter->m_Coef.a2;
                    float b0 = filter->m_Coef.b0;
                    float b1 = filter->m_Coef.b1;
                    float b2 = filter->m_Coef.b2;
                    for (uint32_t i = 0; static_cast<int>(i) < arg.sampleCountPerAudioFrame; i++) {
                        int32_t& l = left[i];
                        int32_t& r = right[i];
                        int side = l - r;
                        float mid = static_cast<float>(r + l);
                        float out = b0 * mid + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                        x2 = x1;
                        x1 = mid;
                        y2 = y1;
                        y1 = out;
                        int filtered = static_cast<int>((1.0f - mix) * mid + mix * out);
                        l = (side + filtered) / 2;
                        r = (filtered - side) / 2;
                    }
                    history.x1 = x1;
                    history.x2 = x2;
                    history.y1 = y1;
                    history.y2 = y2;
                }
            }
        }
    }
}

/** Makes a filter for each band and gives it the renderer's sample rate. */
FxMS::BiQuad4::BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(new (snd::Alloc(sizeof(snd::coef::BiQuadCoef), 0x20)) snd::coef::BiQuadCoef());
    }
    SetSampleRate(snd::g_Proxy->GetRendererSampleRate());
}

/** Frees the filters of the bands. */
FxMS::BiQuad4::~BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(nullptr);
    }
}

/** Switches filter `index` off. */
void FxMS::ResetFilter(int index) {
    m_Filters->m_Coefs[index]->SetType(snd::coef::FILTER_TYPE_NONE);
}

/** Makes filter `index` a peaking equaliser. */
void FxMS::SetPeakingEQ(int index, uint16_t frequency, float q, float gain) {
    m_Filters->m_Coefs[index]->SetType(snd::coef::FILTER_TYPE_PEAKING_EQ);
    snd::coef::PeakingEQ* filter = static_cast<snd::coef::PeakingEQ*>(m_Filters->m_Coefs[index]->GetFilter());
    filter->m_Frequency = frequency;
    filter->m_Q = q;
    filter->m_Gain = gain;
    m_Mutex.Lock();
    filter->Calc();
    m_Mutex.Unlock();
}

}  // namespace atk
}  // namespace nn
