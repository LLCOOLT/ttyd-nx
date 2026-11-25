#pragma once

// nn::atk::FxMSEQ: the sound library's mid/side equaliser as a user effect (class name from RTTI; the
// library puts it in the audio toolkit's namespace). It splits the front pair into mid and side,
// runs four equaliser bands over them and mixes the filtered signal back in at a rate that moves a
// step each frame towards the one set.

#include "snd/coef/bi_quad_coef.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxMSEQ : public FxBase {
public:
    // The bands.
    static const int FILTER_COUNT = 4;

    FxMSEQ();
    ~FxMSEQ() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    // Switches band `index` off (0x71000ad994).
    void ResetFilter(int index);
    // Makes band `index` a peaking equaliser (0x71000ad9a8).
    void SetPeakingEQ(int index, uint16_t frequency, float q, float gain);

    // Runs one channel pair through band `index`.
    void FilterPair(int32_t* left, int32_t* right, const UpdateSamplesArg& arg, int pair, int index, float mix);

    // The bands and their state (class name from RTTI).
    class BiQuad4 {
    public:
        BiQuad4();
        virtual ~BiQuad4();

        // Sets the sample rate of every filter and switches the filtered signal off.
        void SetSampleRate(uint16_t rate);

        // The history of each band on the front pair (0) and the rear pair (1).
        snd::coef::BiQuadHistory m_History[2][FILTER_COUNT];
        snd::fnd::UniquePtr<snd::coef::BiQuadCoef> m_Coefs[FILTER_COUNT];
    };
    snd::fnd::UniquePtr<BiQuad4> m_Filters;
    // The rate the filtered signal is mixed in at, and the one it moves towards.
    float m_Rate;
    float m_TargetRate;
    bool m_IsBypassed;
    snd::fnd::Mutex m_Mutex;
};

}  // namespace atk
}  // namespace nn
