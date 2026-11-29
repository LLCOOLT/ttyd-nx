#pragma once

// nn::atk::FxSurround: the sound library's surround mix as a user effect (class name from RTTI; the
// library puts it in the audio toolkit's namespace). It builds the rear and centre channels from the
// front pair through delay lines, scaled in 128ths, with two peaking equalisers on the way.

#include "snd/coef/bi_quad_coef.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxSurround : public FxBase {
public:
    static const int CHANNEL_COUNT = 6;
    static const int FILTER_COUNT = 2;
    // The longest delay, in samples.
    static const int DELAY_MAX = 1023;
    // The gains are in 128ths.
    static const int GAIN_MAX = 128;
    // The delay lines: the front pair, the rear pair and the centre (input) pair.
    enum DelayLine {
        DELAY_FRONT_L,
        DELAY_FRONT_R,
        DELAY_REAR_L,
        DELAY_REAR_R,
        DELAY_CENTER_L,
        DELAY_CENTER_R,
    };

    FxSurround();
    ~FxSurround() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    void SetActive(bool active);
    void SetFrontDelay(uint32_t delay);
    void SetFrontGain(int gain);
    void SetSideGain(int gain);
    void SetMidGain(int gain);
    void SetRearDelay(uint32_t delay);
    void SetRearGain(int gain);
    // Set the Q (0.1 - 100), frequency (100 - 23999 Hz) and gain (-10 - 10 dB) of equaliser `index`.
    void SetQ(int index, float q);
    void SetFrequency(int index, uint16_t frequency);
    void SetGain(int index, float gain);
    void SetCenterDelay(uint32_t delay);
    // Applies equaliser `index`'s frequency, Q and gain to its filter.
    void UpdateFilter(int index);
    // Writes `value` into delay line `line` and returns the line's oldest sample.
    int32_t PushDelay(int line, int32_t value);

    // The equalisers and their state (class name from RTTI).
    class BiQuad4 {
    public:
        BiQuad4();
        virtual ~BiQuad4();

        // Sets the sample rate of every filter.
        void SetSampleRate(uint16_t rate) {
            for (int i = 0; i < FILTER_COUNT; i++) {
                for (int type = 0; type < snd::coef::FILTER_TYPE_COUNT; type++) {
                    m_Coefs[i]->m_Filters[type]->m_SampleRate = rate;
                }
                m_Coefs[i]->GetFilter()->Calc();
            }
        }

        snd::coef::BiQuadHistory m_History[CHANNEL_COUNT][FILTER_COUNT];
        snd::fnd::UniquePtr<snd::coef::BiQuadCoef> m_Coefs[FILTER_COUNT];
    };

    // One delay line per channel, with its write position and its length.
    struct Delay {
        int32_t lines[CHANNEL_COUNT][DELAY_MAX + 1];
        int positions[CHANNEL_COUNT];
        int lengths[CHANNEL_COUNT];
    };

    bool m_IsActive;
    int m_FrontDelay;
    int m_FrontGain;
    int m_SideGain;
    int m_MidGain;
    int m_RearDelay;
    int m_RearGain;
    int m_CenterDelay;
    Delay m_Delay;
    snd::fnd::UniquePtr<BiQuad4> m_Filters;
    snd::fnd::Mutex m_Mutex;
    uint16_t m_Frequency[FILTER_COUNT];
    float m_Q[FILTER_COUNT];
    float m_Gain[FILTER_COUNT];
};

}  // namespace atk
}  // namespace nn
