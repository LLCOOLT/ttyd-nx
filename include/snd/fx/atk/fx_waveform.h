#pragma once

// nn::atk::FxWaveform: the sound library's waveform capture as a user effect (class name from RTTI;
// the library puts it in the audio toolkit's namespace). It keeps the samples that pass through it,
// per channel, until snd::target::FxWaveformNX reads them.

#include "snd/fnd/mutex.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxWaveform : public FxBase {
public:
    // The channels kept and the samples kept of each.
    static const int CHANNEL_COUNT = 6;
    static const int SAMPLE_COUNT = 0x2000;

    FxWaveform();
    ~FxWaveform() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    int32_t m_Samples[CHANNEL_COUNT][SAMPLE_COUNT];
    // The samples kept so far of each channel.
    int m_Count;
    snd::fnd::Mutex m_Mutex;
};

}  // namespace atk
}  // namespace nn
