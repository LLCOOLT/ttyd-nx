#include "snd/fx/fx_sample.h"

#include <cmath>
#include <new>

#include "nn/diag/diag_Abort.h"
#include "nn/util/util_MathEst.h"
#include "snd/handle_ptr.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace fx {

/** A mono effect called `name`, with the toolkit's effect for `type` channels, switched on. */
FxSample::FxSample(Manager* owner, const char* name, s32 type, s32 option) : FxBase(owner, name, type, option) {
    m_Target = new (snd::Alloc(sizeof(target::FxBase), 0x20)) target::FxBase();
    m_Target->m_Aux.reset(new (snd::Alloc(sizeof(nn::atk::FxSample), 0x20)) nn::atk::FxSample());
    m_Target->m_Aux->SetAudioFrameCount(option);
    m_Target->m_Aux->SetChannelCount(type);
    m_Target->m_Aux->SetEnabled(true);
    m_WorkSize = m_Target->m_Aux->GetRequiredMemSize();
    m_Work = g_Target->AllocFxBuffer(m_WorkSize, 0);
    NN_ABORT_UNLESS_NOT_NULL(m_Work);
    m_Target->m_Aux->SetEffectBuffer(m_Work, m_WorkSize);
}

/** Frees the toolkit's effect and the memory the back end gave it. */
FxSample::~FxSample() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        g_Target->FreeFxBuffer(m_Work);
    }
}

/** Gives the effect back to its manager. */
void FxSample::Release() {
    FxBase::Release();
}

/** Has no work once a frame. */
void FxSample::Update() {}

/** Switches the effect on if it is off. */
void FxSample::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

/** Switches the effect off if it is on. */
void FxSample::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

/** Whether the audio renderer has let go of the effect, so that it can be deleted. */
bool FxSample::IsRemovable() {
    return m_Target->m_Aux.get()->IsRemovable();
}

/**
 * The mono effect `handle` names, or null when it names none, for the script functions snd::effect::SetMonoEffectParam
 * (src/script/snd/effect.cpp, which declares it).
 */
// FAKE: in another file than its callers, so that their code is joined with it only at the last step of the build.
FxSample* GetMonoEffect(Handle& handle) {
    Handle copy = handle;
    return copy.DynamicCast<FxSample>();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** Makes the filter, switched off. */
FxSample::FxSample() : m_Work(nullptr) {
    m_BiQuad.reset(new (snd::Alloc(sizeof(BiQuad4), 0x20)) BiQuad4());
    m_BiQuad->m_Coef->SetType(snd::coef::FILTER_TYPE_NONE);
}

/** Frees the filters. */
FxSample::~FxSample() {
    m_BiQuad.reset(nullptr);
}

/** Runs one sample of the pair (`a`, `b`) through the history `history` of the filter. */
static inline float FilterSample(snd::coef::BiQuadHistory& history, const snd::coef::BiQuadCoef* coef, float x, float wet) {
    float x1 = history.x1;
    float x2 = history.x2;
    float y1 = history.y1;
    float y2 = history.y2;
    float a1 = coef->m_Coef.a1;
    float a2 = coef->m_Coef.a2;
    float b0 = coef->m_Coef.b0;
    float b1 = coef->m_Coef.b1;
    float b2 = coef->m_Coef.b2;
    float tx2 = b2 * x2;
    float tx0 = b0 * x;
    float ty1 = a1 * y1;
    float y = tx0 + b1 * x1 + tx2 - ty1 - a2 * y2;
    float out = (1.0f - wet) * x + wet * y;
    history.x1 = x;
    history.x2 = x1;
    history.y1 = y;
    history.y2 = y1;
    return out;
}

/** Crossfeeds the channel pairs (0, 1) and (2, 3) and mixes in their filtered signal. */
void FxSample::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    int frameSize = arg.sampleCountPerAudioFrame * arg.channelCount;
    int frameCount = arg.readSampleCount / frameSize;
    NN_ABORT_UNLESS(arg.readSampleCount % frameSize == 0 && frameCount <= arg.audioFrameCount);
    if (m_Crossfeed == 0.0f) {
        return;
    }
    float wet = m_Crossfeed * m_Wet;
    for (int frame = 0; frame < frameCount; frame++) {
        int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
        int32_t* channels[4] = {frameSamples, frameSamples + arg.sampleCountPerAudioFrame,
                                frameSamples + arg.sampleCountPerAudioFrame * 2,
                                frameSamples + arg.sampleCountPerAudioFrame * 3};
        for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
            float gain = nn::util::CosEst(m_Crossfeed * 60.0f * 3.14159274f / 180.0f);
            for (int pair = 0; pair < 2; pair++) {
                float a = static_cast<float>(channels[pair * 2][i]);
                float b = static_cast<float>(channels[pair * 2 + 1][i]);
                float xa = static_cast<float>(static_cast<int>((m_Crossfeed * b + a) * gain));
                float xb = static_cast<float>(static_cast<int>((m_Crossfeed * a + b) * gain));
                int32_t outA = static_cast<int32_t>(FilterSample(m_BiQuad->m_History[pair * 2], m_BiQuad->m_Coef.get(), xa, wet));
                int32_t outB = static_cast<int32_t>(FilterSample(m_BiQuad->m_History[pair * 2 + 1], m_BiQuad->m_Coef.get(), xb, wet));
                channels[pair * 2][i] = outA;
                channels[pair * 2 + 1][i] = outB;
            }
        }
    }
}

/** Makes the filter and gives it the renderer's sample rate. */
FxSample::BiQuad4::BiQuad4() {
    m_Coef.reset(new (snd::Alloc(sizeof(snd::coef::BiQuadCoef), 0x20)) snd::coef::BiQuadCoef());
    uint16_t rate = snd::g_Proxy->GetRendererSampleRate();
    for (int type = 0; type < snd::coef::FILTER_TYPE_COUNT; type++) {
        m_Coef->m_Filters[type]->m_SampleRate = rate;
    }
    m_Coef->GetFilter()->Calc();
}

}  // namespace atk
}  // namespace nn
