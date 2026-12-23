#pragma once

// nn::atk::FxCpuI3dl2Reverb: the sound library's I3DL2 reverb on the CPU (class name from RTTI; the
// library puts it in the audio toolkit's namespace): nn::audio's AuxI3dl2Reverb run over the
// samples of an aux bus, under the audio system's mutex. It mirrors nn::atk::FxCpuReverb.

#include "nn/audio/audio_Effect.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxCpuI3dl2Reverb : public FxBase {
public:
    FxCpuI3dl2Reverb();
    ~FxCpuI3dl2Reverb() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    /** The size of the work buffer the effect needs. */
    size_t GetRequiredBufferSize();
    /** Starts the effect on its work buffer with the default preset. */
    void Setup(void* buffer, size_t size);
    /** Passes m_Param on to the running effect. */
    void ApplyParam();

    nn::audio::AuxI3dl2ReverbType m_Reverb;
    nn::audio::I3dl2ReverbParameterSet m_Param;
    // The channels the effect reads and writes.
    int8_t m_Channels[6];
    void* m_Buffer;
    size_t m_BufferSize;
    int m_ChannelCount;
    int m_SampleRate;
};

}  // namespace atk
}  // namespace nn
