#pragma once

// nn::atk::FxSpeaker: the sound library's speaker level meter as a user effect (class name from RTTI;
// the library puts it in the audio toolkit's namespace). It runs the front pair through three
// filters (the plain signal, and band passes at 2 and 4 kHz), keeps the last 256 filtered samples of
// each, and measures their level in decibels every frame.

#include "snd/coef/bi_quad_coef.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/unique_ptr.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxSpeaker : public FxBase {
public:
    // The filters, and the channels they run on (the front pair).
    static const int FILTER_COUNT = 3;
    static const int CHANNEL_COUNT = 2;
    // The filtered samples each meter keeps.
    static const int SAMPLE_COUNT = 256;

    FxSpeaker();
    ~FxSpeaker() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    // The level of filter `index` on channel `channel`, in decibels (0x71000b4468).
    float GetLevel(int index, int channel);

    // The filters and their state (class name from RTTI).
    class BiQuad4 {
    public:
        BiQuad4();
        virtual ~BiQuad4();

        // Sets the sample rate of every filter and switches the filtered signal off (0x71000b40fc).
        void SetSampleRate(uint16_t rate);

        // The history of each filter on each channel.
        snd::coef::BiQuadHistory m_History[CHANNEL_COUNT][FILTER_COUNT];
        snd::fnd::UniquePtr<snd::coef::BiQuadCoef> m_Coefs[FILTER_COUNT];
    };

    // The last filtered samples of one filter on one channel (scaled to -1 - 1, written round), and
    // their level.
    struct Meter {
        float samples[SAMPLE_COUNT];
        int position;
        float level;
    };

    snd::fnd::UniquePtr<BiQuad4> m_Filters;
    Meter m_Meters[CHANNEL_COUNT][FILTER_COUNT];
    snd::fnd::Mutex m_Mutex;
};

}  // namespace atk
}  // namespace nn
