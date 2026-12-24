#include "snd/fx/fx_simple_limiter.h"

#include <cmath>
#include <cstring>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_simple_limiter.h"

namespace snd {
namespace fx {

/**
 * A simple limiter called `name` for `type` channels; the back end's class adds the toolkit's
 * effect.
 */
FxSimpleLimiter::FxSimpleLimiter(Manager* owner, const char* name, s32 type, s32 option) : FxBase(owner, name, type, option) {}

/** Gives the effect back to its manager. */
void FxSimpleLimiter::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** Clears the level's history. The limiting starts with Start. */
FxSimpleLimiter::FxSimpleLimiter() : m_IsActive(false) {
    for (int i = 0; i < HISTORY_COUNT; i++) {
        m_State.history[i] = 0.0f;
    }
    m_State.position = 0;
    m_State.level = 0.0f;
    m_State.reduction = 0;
}

/** Has nothing to free. */
FxSimpleLimiter::~FxSimpleLimiter() {}

/** The level of the history in decibels. */
inline float FxSimpleLimiter::CalcLevel() const {
    float power = m_State.history[0] * m_State.history[0];
    for (int i = 1; i < HISTORY_COUNT; i++) {
        power = (power + m_State.history[i] * m_State.history[i]) * 0.5f;
    }
    float amplitude = std::sqrt(power);
    return amplitude == 0.0f ? -100.0f : std::log10(amplitude) * 20.0f;
}

/**
 * Turns down one 5.1 block of sound as far as its recent level asks for, and measures the level. Other formats are
 * left alone.
 */
void FxSimpleLimiter::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    if (arg.channelCount != 6) {
        return;
    }
    int position = m_State.position;
    for (int frame = 0; frame < frameCount; frame++) {
        int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
        int32_t* channels[6] = {frameSamples,
                                frameSamples + arg.sampleCountPerAudioFrame,
                                frameSamples + arg.sampleCountPerAudioFrame * 2,
                                frameSamples + arg.sampleCountPerAudioFrame * 3,
                                frameSamples + arg.sampleCountPerAudioFrame * 4,
                                frameSamples + arg.sampleCountPerAudioFrame * 5};
        for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
            AddHistory(channels[0][i], channels[1][i], channels[2][i], channels[3][i], channels[4][i],
                       channels[5][i]);
        }
    }
    m_State.level = CalcLevel();
    if (!m_IsActive) {
        return;
    }
    if (m_State.level <= -80.0f) {
        if (m_State.reduction > 0) {
            m_State.reduction -= 30;
            if (m_State.reduction < 0) {
                m_State.reduction = 0;
            }
        }
    } else if (m_State.level <= -60.0f) {
        if (m_State.reduction > 0) {
            m_State.reduction -= 20;
            if (m_State.reduction < 0) {
                m_State.reduction = 0;
            }
        }
    } else if (m_State.level <= -40.0f) {
        if (m_State.reduction > 0) {
            m_State.reduction -= 10;
            if (m_State.reduction < 0) {
                m_State.reduction = 0;
            }
        }
    } else if (m_State.level <= -30.0f) {
        if (m_State.reduction > 0) {
            m_State.reduction -= 5;
            if (m_State.reduction < 0) {
                m_State.reduction = 0;
            }
        }
    } else if (m_State.level <= -22.0f) {
        if (m_State.reduction > 0) {
            m_State.reduction -= 1;
            if (m_State.reduction < 0) {
                m_State.reduction = 0;
            }
        }
    } else if (m_State.level >= -10.0f) {
        if (m_State.reduction < REDUCTION_MAX) {
            m_State.reduction += 20;
            if (m_State.reduction > REDUCTION_MAX) {
                m_State.reduction = REDUCTION_MAX;
            }
        }
    } else {
        if (m_State.reduction < REDUCTION_MAX) {
            m_State.reduction += 10;
            if (m_State.reduction > REDUCTION_MAX) {
                m_State.reduction = REDUCTION_MAX;
            }
        }
    }
    if (m_State.reduction == 0) {
        return;
    }
    m_State.position = position;
    int gain = REDUCTION_MAX - m_State.reduction;
    for (int frame = 0; frame < frameCount; frame++) {
        int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
        int32_t* channels[6] = {frameSamples,
                                frameSamples + arg.sampleCountPerAudioFrame,
                                frameSamples + arg.sampleCountPerAudioFrame * 2,
                                frameSamples + arg.sampleCountPerAudioFrame * 3,
                                frameSamples + arg.sampleCountPerAudioFrame * 4,
                                frameSamples + arg.sampleCountPerAudioFrame * 5};
        for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
            channels[0][i] = channels[0][i] * gain / REDUCTION_MAX;
            channels[1][i] = channels[1][i] * gain / REDUCTION_MAX;
            channels[2][i] = channels[2][i] * gain / REDUCTION_MAX;
            channels[3][i] = channels[3][i] * gain / REDUCTION_MAX;
            channels[4][i] = channels[4][i] * gain / REDUCTION_MAX;
            channels[5][i] = channels[5][i] * gain / REDUCTION_MAX;
            AddHistory(channels[0][i], channels[1][i], channels[2][i], channels[3][i], channels[4][i],
                       channels[5][i]);
        }
    }
    m_State.level = CalcLevel();
}

/** The reduction in percent. */
int FxSimpleLimiter::GetReduction() const {
    return m_State.reduction / 10;
}

/** Starts the limiting. The level is measured even without it. */
void FxSimpleLimiter::Start() {
    m_IsActive = true;
}

/** Stops the limiting. */
void FxSimpleLimiter::Stop() {
    m_IsActive = false;
}

}  // namespace atk
}  // namespace nn
