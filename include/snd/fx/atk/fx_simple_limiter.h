#pragma once

// nn::atk::FxSimpleLimiter: the sound library's simple limiter as a user effect (class name from RTTI;
// the library puts it in the audio toolkit's namespace). It measures the level of the six channels'
// mix over the last 1024 samples and, while it is active, turns the output down by steps as the
// level rises.

#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxSimpleLimiter : public FxBase {
public:
    // The samples of the mix the level is measured over.
    static const int HISTORY_COUNT = 1024;
    // The reduction that silences the output; the reduction is in thousandths.
    static const int REDUCTION_MAX = 1000;

    FxSimpleLimiter();
    ~FxSimpleLimiter() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    /** The reduction in percent. */
    int GetReduction() const;
    void Start();
    void Stop();

    /** Adds one sample of the six channels' mix to the history. */
    void AddHistory(const int32_t& front_left, const int32_t& front_right, const int32_t& rear_left,
                    const int32_t& rear_right, const int32_t& front_center, const int32_t& low_frequency) {
        int mix = ((front_left + front_right) / 2 + (rear_left + rear_right) / 2) / 2 +
                  (front_center / 2 + low_frequency / 2);
        m_State.history[m_State.position] = static_cast<float>(mix) * (1.0f / 32768.0f);
        m_State.position++;
        if (m_State.position >= HISTORY_COUNT) {
            m_State.position = 0;
        }
    }
    /** The level of the history in decibels. */
    float CalcLevel() const;

    struct State {
        float history[HISTORY_COUNT];
        int position;
        // In decibels.
        float level;
        // In thousandths.
        int reduction;
    };

    bool m_IsActive;
    State m_State;
};

}  // namespace atk
}  // namespace nn
