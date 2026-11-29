#include "snd/fx/fx_surround.h"

#include <algorithm>
#include <cstring>
#include <new>

#include "nn/diag/diag_Abort.h"

#include "snd/fx/atk/fx_surround.h"

namespace snd {
namespace fx {

// The surround mix always works on six channels.
FxSurround::FxSurround(Manager* owner, const char* name, s32 type, s32 option)
    : FxBase(owner, name, type, nn::atk::FxSurround::CHANNEL_COUNT) {}

void FxSurround::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

FxSurround::FxSurround()
    : m_IsActive(false), m_FrontDelay(1), m_FrontGain(20), m_SideGain(GAIN_MAX), m_MidGain(20), m_RearDelay(1),
      m_RearGain(10), m_CenterDelay(1), m_Delay(), m_Frequency{1000, 4000}, m_Q{0.1f, 0.1f}, m_Gain{10.0f, 10.0f} {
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

FxSurround::~FxSurround() { m_Filters.reset(nullptr); }

// Runs one sample through a biquad section and its history.
static inline float RunBiQuad(snd::coef::BiQuadHistory& history, const snd::coef::Coefficients& coef, float x) {
    float y = coef.b2 * history.x2 + coef.b0 * x + coef.b1 * history.x1 - coef.a1 * history.y1 - coef.a2 * history.y2;
    history.x2 = history.x1;
    history.x1 = x;
    history.y2 = history.y1;
    history.y1 = y;
    return y;
}

// Writes `value` at the line's position and steps the position on, wrapping at the line's length.
// Returns the oldest sample, now at the new position.
inline int32_t FxSurround::PushDelay(int line, int32_t value) {
    m_Delay.lines[line][m_Delay.positions[line]] = value;
    m_Delay.positions[line] = m_Delay.positions[line] + 1 < m_Delay.lengths[line] ? m_Delay.positions[line] + 1 : 0;
    return m_Delay.lines[line][m_Delay.positions[line]];
}

// Mixes the front pair (left = FL + RL, right = FR + RR) into delayed front and rear pairs and
// writes the result to the front channels; the other four are cleared. Four or six channels.
// 0x71000b13e4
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
                                                        static_cast<float>(left)));
                if (m_Filters->m_Coefs[0]->m_Type != snd::coef::FILTER_TYPE_NONE) {
                    eqRight = static_cast<int32_t>(RunBiQuad(m_Filters->m_History[1][0],
                                                             m_Filters->m_Coefs[0]->m_Coef, static_cast<float>(right)));
                }
            }
            int32_t mid = (eqLeft + eqRight) * m_MidGain / GAIN_MAX;
            int32_t side = m_SideGain * (eqLeft - eqRight) / GAIN_MAX;
            int32_t frontLeft = PushDelay(DELAY_FRONT_L, (mid - side) * m_FrontGain / GAIN_MAX);
            int32_t frontRight = PushDelay(DELAY_FRONT_R, m_FrontGain * (side + mid) / GAIN_MAX);

            // The rear pair: the delayed input through equaliser 1, then the same mix
            int32_t centerLeft = PushDelay(DELAY_CENTER_L, left);
            int32_t centerRight = PushDelay(DELAY_CENTER_R, right);
            if (m_Filters->m_Coefs[1]->m_Type != snd::coef::FILTER_TYPE_NONE) {
                centerLeft = static_cast<int32_t>(RunBiQuad(m_Filters->m_History[0][1],
                                                            m_Filters->m_Coefs[1]->m_Coef, static_cast<float>(centerLeft)));
                if (m_Filters->m_Coefs[1]->m_Type != snd::coef::FILTER_TYPE_NONE) {
                    centerRight = static_cast<int32_t>(RunBiQuad(m_Filters->m_History[1][1],
                                                                 m_Filters->m_Coefs[1]->m_Coef,
                                                                 static_cast<float>(centerRight)));
                }
            }
            int32_t rearSum = (centerLeft + centerRight) * m_SideGain / GAIN_MAX;
            int32_t rearDiff = m_MidGain * (centerLeft - centerRight) / GAIN_MAX;
            int32_t rearLeft = PushDelay(DELAY_REAR_L, (rearDiff + rearSum) * m_RearGain / GAIN_MAX);
            int32_t rearRight = PushDelay(DELAY_REAR_R, m_RearGain * (rearSum - rearDiff) / GAIN_MAX);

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

FxSurround::BiQuad4::BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(new (snd::Alloc(sizeof(snd::coef::BiQuadCoef), 0x20)) snd::coef::BiQuadCoef());
    }
    SetSampleRate(snd::g_Proxy->GetRendererSampleRate());
}

FxSurround::BiQuad4::~BiQuad4() {
    for (int i = 0; i < FILTER_COUNT; i++) {
        m_Coefs[i].reset(nullptr);
    }
}

void FxSurround::SetActive(bool active) { m_IsActive = active; }

static inline int ClampDelay(uint32_t delay) { return std::max<int>(std::min<uint32_t>(delay, FxSurround::DELAY_MAX), 1); }

static inline int ClampGain(int gain) { return std::max(std::min(gain, static_cast<int>(FxSurround::GAIN_MAX)), 0); }

void FxSurround::SetFrontDelay(uint32_t delay) {
    m_Mutex.Lock();
    m_FrontDelay = ClampDelay(delay);
    m_Mutex.Unlock();
}

void FxSurround::SetFrontGain(int gain) {
    m_Mutex.Lock();
    m_FrontGain = ClampGain(gain);
    m_Mutex.Unlock();
}

void FxSurround::SetSideGain(int gain) {
    m_Mutex.Lock();
    m_SideGain = ClampGain(gain);
    m_Mutex.Unlock();
}

void FxSurround::SetMidGain(int gain) {
    m_Mutex.Lock();
    m_MidGain = ClampGain(gain);
    m_Mutex.Unlock();
}

void FxSurround::SetRearDelay(uint32_t delay) {
    m_Mutex.Lock();
    m_RearDelay = ClampDelay(delay);
    m_Mutex.Unlock();
}

void FxSurround::SetRearGain(int gain) {
    m_Mutex.Lock();
    m_RearGain = ClampGain(gain);
    m_Mutex.Unlock();
}

// Applies equaliser `index`'s frequency, Q and gain to its filter.
inline void FxSurround::UpdateFilter(int index) {
    snd::coef::PeakingEQ* filter = static_cast<snd::coef::PeakingEQ*>(m_Filters->m_Coefs[index]->GetFilter());
    filter->m_Frequency = m_Frequency[index];
    filter->m_Q = m_Q[index];
    filter->m_Gain = m_Gain[index];
    filter->Calc();
}

void FxSurround::SetQ(int index, float q) {
    m_Mutex.Lock();
    m_Q[index] = std::max(std::min(q, 100.0f), 0.1f);
    UpdateFilter(index);
    m_Mutex.Unlock();
}

void FxSurround::SetFrequency(int index, uint16_t frequency) {
    m_Mutex.Lock();
    m_Frequency[index] = std::max<uint16_t>(std::min<uint16_t>(frequency, 23999), 100);
    UpdateFilter(index);
    m_Mutex.Unlock();
}

void FxSurround::SetGain(int index, float gain) {
    m_Mutex.Lock();
    m_Gain[index] = std::max(std::min(gain, 10.0f), -10.0f);
    UpdateFilter(index);
    m_Mutex.Unlock();
}

void FxSurround::SetCenterDelay(uint32_t delay) {
    m_Mutex.Lock();
    m_CenterDelay = ClampDelay(delay);
    m_Mutex.Unlock();
}

}  // namespace atk
}  // namespace nn
