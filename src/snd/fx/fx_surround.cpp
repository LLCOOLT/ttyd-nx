#include "snd/fx/fx_surround.h"

#include <algorithm>
#include <cstring>
#include <new>

#include "nn/diag/diag_Abort.h"

#include "snd/fx/atk/fx_surround.h"

namespace snd {
namespace fx {

/** The surround mix always works on six channels. */
FxSurround::FxSurround(Manager* owner, const char* name, s32 type, s32 option)
    : FxBase(owner, name, type, nn::atk::FxSurround::CHANNEL_COUNT) {}

/** Gives the effect back to its manager. */
void FxSurround::Release() {
    FxBase::Release();
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/**
 * Starts switched off, with the shortest delays, and makes the two peaking equalisers, at 1000 and
 * 4000 Hz.
 */
FxSurround::FxSurround()
    : m_IsActive(false), m_FrontDelay(1), m_FrontGain(20), m_SideGain(GAIN_MAX), m_MidGain(20), m_RearDelay(1), m_RearGain(10), m_CenterDelay(1), m_Delay(), m_Frequency{1000, 4000}, m_Q{0.1f, 0.1f}, m_Gain{10.0f, 10.0f} {
    m_Filters.reset(new (snd::Alloc(sizeof(BiQuad4), 0x20)) BiQuad4());
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Filters->m_Coefs[i]->SetType(snd::coef::FILTER_TYPE_PEAKING_EQ);
        snd::coef::PeakingEQ* filter = static_cast<snd::coef::PeakingEQ*>(m_Filters->m_Coefs[i]->GetFilter());
        filter->m_Frequency = m_Frequency[i];
        filter->m_Q = m_Q[i];
        filter->m_UseBandwidth = false;
        filter->m_Gain = m_Gain[i];
        filter->Calc();
    }
    m_Delay = Delay();
}

/** Frees the filters. */
FxSurround::~FxSurround() {
    m_Filters.reset(nullptr);
}

/** Runs one sample through a biquad section and its history. */
static inline float RunBiQuad(snd::coef::BiQuadHistory& history, const snd::coef::Coefficients& coef,
                              int32_t sample) {
    float x1 = history.x1;
    float x2 = history.x2;
    float y1 = history.y1;
    float y2 = history.y2;
    float a1 = coef.a1;
    float a2 = coef.a2;
    float b0 = coef.b0;
    float b1 = coef.b1;
    float b2 = coef.b2;
    float x = static_cast<float>(sample);
    float y = b2 * x2 + (b0 * x + b1 * x1) - a1 * y1 - a2 * y2;
    history.x1 = x;
    history.x2 = x1;
    history.y1 = y;
    history.y2 = y1;
    return y;
}

/**
 * Mixes the front pair (left = FL + RL, right = FR + RR) into delayed front and rear pairs and
 * writes the result to the front channels; the other four are cleared. Four or six channels.
 */
void FxSurround::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    if (arg.channelCount != 4 && arg.channelCount != 6) {
        return;
    }
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    if (!m_IsActive) {
        return;
    }
    m_Mutex.Lock();
    m_Delay.lengths[DELAY_FRONT_L] = m_FrontDelay;
    m_Delay.lengths[DELAY_FRONT_R] = m_FrontDelay;
    m_Delay.lengths[DELAY_REAR_L] = m_RearDelay;
    m_Delay.lengths[DELAY_REAR_R] = m_RearDelay;
    m_Delay.lengths[DELAY_CENTER_L] = m_CenterDelay;
    m_Delay.lengths[DELAY_CENTER_R] = m_CenterDelay;
    // Writes a sample at a line's position and steps the position on; reads the sample there.
    auto write = [this](int line, int32_t value) {
        m_Delay.lines[line][m_Delay.positions[line]] = value;
        m_Delay.positions[line] =
            m_Delay.positions[line] + 1 < m_Delay.lengths[line] ? m_Delay.positions[line] + 1 : 0;
    };
    auto read = [this](int line) { return m_Delay.lines[line][m_Delay.positions[line]]; };
    for (int frame = 0; frame < frameCount; frame++) {
        int32_t* frameSamples = samples + arg.sampleCountPerAudioFrame * arg.channelCount * frame;
        int32_t* channels[6] = {frameSamples,
                                frameSamples + arg.sampleCountPerAudioFrame,
                                frameSamples + arg.sampleCountPerAudioFrame * 2,
                                frameSamples + arg.sampleCountPerAudioFrame * 3,
                                frameSamples + arg.sampleCountPerAudioFrame * 4,
                                frameSamples + arg.sampleCountPerAudioFrame * 5};
        for (int i = 0; i < arg.sampleCountPerAudioFrame; i++) {
            int32_t left = channels[0][i] + channels[2][i];
            int32_t right = channels[1][i] + channels[3][i];

            // The front pair: equaliser 0, then mid and side scaled into two delay lines
            int32_t eqLeft = left;
            int32_t eqRight = right;
            if (m_Filters->m_Coefs[0]->m_Type != snd::coef::FILTER_TYPE_NONE) {
                eqLeft = static_cast<int32_t>(RunBiQuad(m_Filters->m_History[0][0], m_Filters->m_Coefs[0]->m_Coef,
                                                        left));
                if (m_Filters->m_Coefs[0]->m_Type != snd::coef::FILTER_TYPE_NONE) {
                    eqRight = static_cast<int32_t>(RunBiQuad(m_Filters->m_History[1][0],
                                                             m_Filters->m_Coefs[0]->m_Coef, right));
                }
            }
            int32_t mid = (eqLeft + eqRight) * m_MidGain / GAIN_MAX;
            int32_t side = m_SideGain * (eqLeft - eqRight) / GAIN_MAX;
            int32_t frontSum = side + mid;
            int32_t frontDiff = mid - side;
            write(DELAY_FRONT_L, frontDiff * m_FrontGain / GAIN_MAX);
            write(DELAY_FRONT_R, m_FrontGain * frontSum / GAIN_MAX);
            int32_t frontLeft = read(DELAY_FRONT_L);
            int32_t frontRight = read(DELAY_FRONT_R);

            // The rear pair: the delayed input through equaliser 1, then the same mix
            write(DELAY_CENTER_L, left);
            write(DELAY_CENTER_R, right);
            // centerRight is declared first, which only fixes the order of the sum.
            int32_t centerRight;
            int32_t centerLeft = read(DELAY_CENTER_L);
            centerRight = read(DELAY_CENTER_R);
            if (m_Filters->m_Coefs[1]->m_Type != snd::coef::FILTER_TYPE_NONE) {
                centerLeft = static_cast<int32_t>(RunBiQuad(m_Filters->m_History[0][1],
                                                            m_Filters->m_Coefs[1]->m_Coef, centerLeft));
                if (m_Filters->m_Coefs[1]->m_Type != snd::coef::FILTER_TYPE_NONE) {
                    centerRight = static_cast<int32_t>(RunBiQuad(m_Filters->m_History[1][1],
                                                                 m_Filters->m_Coefs[1]->m_Coef,
                                                                 centerRight));
                }
            }
            int32_t rearSum = (centerLeft + centerRight) * m_SideGain / GAIN_MAX;
            int32_t rearDiff = m_MidGain * (centerLeft - centerRight) / GAIN_MAX;
            write(DELAY_REAR_L, (rearDiff + rearSum) * m_RearGain / GAIN_MAX);
            write(DELAY_REAR_R, m_RearGain * (rearSum - rearDiff) / GAIN_MAX);

            int32_t rearLeft = read(DELAY_REAR_L);
            int32_t rearRight = read(DELAY_REAR_R);
            channels[0][i] = frontLeft + left + rearLeft;
            channels[1][i] = frontRight + right + rearRight;
            channels[2][i] = 0;
            channels[3][i] = 0;
            channels[4][i] = 0;
            channels[5][i] = 0;
        }
    }
    m_Mutex.Unlock();
}

/** Makes a filter for each band and gives it the renderer's sample rate. */
FxSurround::BiQuad4::BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(new (snd::Alloc(sizeof(snd::coef::BiQuadCoef), 0x20)) snd::coef::BiQuadCoef());
    }
    SetSampleRate(snd::g_Proxy->GetRendererSampleRate());
}

/** Frees the filters of the bands. */
FxSurround::BiQuad4::~BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(nullptr);
    }
}

/** Switches the surround mix on or off. */
void FxSurround::SetActive(bool active) {
    m_IsActive = active;
}

/** A delay kept within 1 and the longest one, in samples. */
static inline int ClampDelay(uint32_t delay) {
    return std::max<int>(std::min<uint32_t>(delay, FxSurround::DELAY_MAX), 1);
}

/** A gain kept within 0 and the largest one. */
static inline int ClampGain(int gain) {
    return std::max(std::min(gain, static_cast<int>(FxSurround::GAIN_MAX)), 0);
}

/** Sets the delay of the front channels, in samples. */
void FxSurround::SetFrontDelay(uint32_t delay) {
    m_Mutex.Lock();
    m_FrontDelay = ClampDelay(delay);
    m_Mutex.Unlock();
}

/** Sets the gain of the front channels. */
void FxSurround::SetFrontGain(int gain) {
    m_Mutex.Lock();
    m_FrontGain = ClampGain(gain);
    m_Mutex.Unlock();
}

/** Sets the gain of the side signal. */
void FxSurround::SetSideGain(int gain) {
    m_Mutex.Lock();
    m_SideGain = ClampGain(gain);
    m_Mutex.Unlock();
}

/** Sets the gain of the mid signal. */
void FxSurround::SetMidGain(int gain) {
    m_Mutex.Lock();
    m_MidGain = ClampGain(gain);
    m_Mutex.Unlock();
}

/** Sets the delay of the rear channels. */
void FxSurround::SetRearDelay(uint32_t delay) {
    m_Mutex.Lock();
    m_RearDelay = ClampDelay(delay);
    m_Mutex.Unlock();
}

/** Sets the gain of the rear channels. */
void FxSurround::SetRearGain(int gain) {
    m_Mutex.Lock();
    m_RearGain = ClampGain(gain);
    m_Mutex.Unlock();
}

/** Applies equaliser `index`'s frequency, Q and gain to its filter. */
inline void FxSurround::UpdateFilter(int index) {
    snd::coef::PeakingEQ* filter = static_cast<snd::coef::PeakingEQ*>(m_Filters->m_Coefs[index]->GetFilter());
    filter->m_Frequency = m_Frequency[index];
    filter->m_Q = m_Q[index];
    filter->m_Gain = m_Gain[index];
    filter->Calc();
}

/** Sets the Q of equaliser `index`, from 0.1 to 100. */
void FxSurround::SetQ(int index, float q) {
    m_Mutex.Lock();
    m_Q[index] = std::max(std::min(q, 100.0f), 0.1f);
    UpdateFilter(index);
    m_Mutex.Unlock();
}

/** Sets the frequency of equaliser `index`, from 100 to 23999 Hz. */
void FxSurround::SetFrequency(int index, uint16_t frequency) {
    m_Mutex.Lock();
    m_Frequency[index] = std::max<uint16_t>(std::min<uint16_t>(frequency, 23999), 100);
    UpdateFilter(index);
    m_Mutex.Unlock();
}

/** Sets the gain of equaliser `index`, from -10 to 10 dB. */
void FxSurround::SetGain(int index, float gain) {
    m_Mutex.Lock();
    m_Gain[index] = std::max(std::min(gain, 10.0f), -10.0f);
    UpdateFilter(index);
    m_Mutex.Unlock();
}

/** Sets the delay of the center channel. */
void FxSurround::SetCenterDelay(uint32_t delay) {
    m_Mutex.Lock();
    m_CenterDelay = ClampDelay(delay);
    m_Mutex.Unlock();
}

}  // namespace atk
}  // namespace nn
