#pragma once

// nn::atk::FxSpectrum: the sound library's spectrum meter as a user effect (class name from RTTI; the
// library puts it in the audio toolkit's namespace). It collects the sum of the front pair (with
// four or six channels, the mean of the front and rear pairs) for the front end to take.

#include "snd/fnd/mutex.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxSpectrum : public FxBase {
public:
    static const int SAMPLE_COUNT = 0x800;

    FxSpectrum();
    ~FxSpectrum() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    int32_t m_Samples[SAMPLE_COUNT];
    // The samples collected since the front end last took them.
    int m_Count;
    // The back end's sample rate; not read here.
    uint32_t m_SampleRate;
    snd::fnd::Mutex m_Mutex;
};

}  // namespace atk
}  // namespace nn
