#pragma once

// nn::atk::FxFinalMix: the sound library's final mix filters as a user effect (class name from
// RTTI; the library puts it in the audio toolkit's namespace). While active it runs a filter over
// each of five channels.

#include "snd/coef/bi_quad_coef.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxFinalMix : public FxBase {
public:
    // The channels filtered (front left, front right, rear left, rear right), the channels the
    // history has room for, and the filters run over each of them.
    static const int CHANNEL_COUNT = 4;
    static const int HISTORY_CHANNEL_COUNT = 6;
    static const int FILTER_COUNT = 4;

    // The filters and their state (class name from RTTI).
    class BiQuad4 {
    public:
        BiQuad4();
        virtual ~BiQuad4();

        // Sets the sample rate of every filter (0x71000b05c0).
        void SetSampleRate(uint16_t rate);

        snd::coef::BiQuadHistory m_History[HISTORY_CHANNEL_COUNT][FILTER_COUNT];
        snd::fnd::UniquePtr<snd::coef::BiQuadCoef> m_Coefs[FILTER_COUNT];
    };

    FxFinalMix();
    ~FxFinalMix() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    // (0x71000b0970)
    void SetActive(bool active);

    snd::fnd::UniquePtr<BiQuad4> m_Filters;
    bool m_IsActive;
    snd::fnd::Mutex m_Mutex;
};

}  // namespace atk
}  // namespace nn
