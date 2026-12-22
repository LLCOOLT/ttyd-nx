#include "snd/fx/fx_sample.h"

#include <cmath>
#include <new>

#include "nn/diag/diag_Abort.h"
#include "nn/util/util_MathEst.h"
#include "snd/fx/atk/fx_sample.h"
#include "snd/handle_ptr.h"
#include "snd/target/base_nx.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace fx {

// 0x7100866ddc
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

// 0x7100866f44
FxSample::~FxSample() {
    if (m_Target != nullptr) {
        fnd::Delete(m_Target);
        m_Target = nullptr;
    }
    if (m_Work != nullptr) {
        g_Target->FreeFxBuffer(m_Work);
    }
}

// 0x7100867354
void FxSample::Release() { FxBase::Release(); }

// 0x7100867358
void FxSample::Update() {}

// 0x710086735c
void FxSample::Enable() {
    if (!m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(true);
    }
}

// 0x71008673a0
void FxSample::Disable() {
    if (m_Target->m_Aux.get()->IsEnabled()) {
        m_Target->m_Aux.get()->SetEnabled(false);
    }
}

// 0x71008673e4
bool FxSample::IsRemovable() { return m_Target->m_Aux.get()->IsRemovable(); }

// The mono effect `handle` names, through a copy of the handle, or null when it names none (the
// natives snd::effect::SetMonoEffectParam, src/script/snd/effect.cpp, which declares it; inlined
// there after the link, so the copy's escape does not untail their closing done()).
FxSample* GetMonoEffect(Handle& handle) {
    Handle copy = handle;
    return copy.DynamicCast<FxSample>();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

// 0x7100867a10
FxSample::FxSample() : m_Work(nullptr) {
    m_BiQuad.reset(new (snd::Alloc(sizeof(BiQuad4), 0x20)) BiQuad4());
    m_BiQuad->m_Coef->SetType(snd::coef::FILTER_TYPE_NONE);
}

// 0x7100867ac0
FxSample::~FxSample() {
    m_BiQuad.reset(nullptr);
}

// Runs one sample of the pair (`a`, `b`) through the history `history` of the filter.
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

// Crossfeeds the channel pairs (0, 1) and (2, 3) and mixes in their filtered signal.
// 0x7100867c30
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

// 0x710086800c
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
