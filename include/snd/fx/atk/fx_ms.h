#pragma once

// nn::atk::FxMS: the sound library's mid/side filter as a user effect (class name from RTTI; the
// library puts it in the audio toolkit's namespace). It splits the front pair into mid and side,
// runs a filter over each and mixes the filtered signal back in at a rate that moves a step each
// frame towards the one set.

#include "snd/coef/bi_quad_coef.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxMS : public FxBase {
public:
    // The filters: 0 on the mid signal, 1 on the side signal.
    static const int FILTER_COUNT = 2;

    FxMS();
    ~FxMS() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    // Switches filter `index` off (0x71000ac86c).
    void ResetFilter(int index);
    // Makes filter `index` a peaking equaliser (0x71000ac880).
    void SetPeakingEQ(int index, uint16_t frequency, float q, float gain);

    // Runs one channel pair through filter `index`.
    void FilterPair(int32_t* left, int32_t* right, const UpdateSamplesArg& arg, int pair, int index, float mix);

    // The two filters and their state (class name from RTTI).
    class BiQuad4 {
    public:
        BiQuad4();
        virtual ~BiQuad4();

        // Sets the sample rate of every filter and switches the filtered signal off.
        void SetSampleRate(uint16_t rate) {
            for (int i = 0; i < FILTER_COUNT; i++) {
                for (int type = 0; type < snd::coef::FILTER_TYPE_COUNT; type++) {
                    m_Coefs[i]->m_Filters[type]->m_SampleRate = rate;
                }
                m_Coefs[i]->GetFilter()->Calc();
                m_Coefs[i]->m_Mix = 0.0f;
            }
        }

        // The history of each filter on the front pair (0) and the rear pair (1).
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
