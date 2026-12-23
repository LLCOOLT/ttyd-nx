#pragma once

// nn::atk::FxEQ: the sound library's equaliser as a user effect (class name from RTTI; the library
// puts it in the audio toolkit's namespace). It runs up to eight filters over the front pair, each
// mixed in at its own share; the back end fades the bands in and out.

#include "snd/coef/bi_quad_coef.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxEQ : public FxBase {
public:
    // The channels the history has room for, and the bands.
    static const int CHANNEL_COUNT = 6;
    static const int BAND_COUNT = 8;

    FxEQ();
    ~FxEQ() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    /** Passes the signal through untouched. */
    void SetBypass(bool bypass);
    bool IsBypassed() const;

    /** The bands and their state (class name from RTTI). */
    class BiQuad4 {
    public:
        BiQuad4();
        virtual ~BiQuad4();

        /** Sets the sample rate of every band and switches the bands off. */
        void SetSampleRate(uint16_t rate) {
            for (int i = 0; i < BAND_COUNT; i++) {
                for (int type = 0; type < snd::coef::FILTER_TYPE_COUNT; type++) {
                    m_Coefs[i]->m_Filters[type]->m_SampleRate = rate;
                }
                m_Coefs[i]->GetFilter()->Calc();
                m_Coefs[i]->m_FadeInTime = 0.0f;
                m_Coefs[i]->m_On = 0.0f;
                m_Coefs[i]->m_HoldTime = 0.0f;
                m_Coefs[i]->m_FadeOutTime = 0.0f;
                m_Coefs[i]->m_Mix = 0.0f;
            }
        }

        snd::coef::BiQuadHistory m_History[CHANNEL_COUNT][BAND_COUNT];
        snd::fnd::UniquePtr<snd::coef::BiQuadCoef> m_Coefs[BAND_COUNT];
    };

    snd::fnd::UniquePtr<BiQuad4> m_Filters;
    snd::fnd::Mutex m_Mutex;
    bool m_IsBypassed;
};

}  // namespace atk
}  // namespace nn
