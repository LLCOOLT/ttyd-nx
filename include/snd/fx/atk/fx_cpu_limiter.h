#pragma once

// nn::atk::FxCpuLimiter: the sound library's limiter on the CPU (class name from RTTI; the library puts it
// in the audio toolkit's namespace): nn::audio's AuxLimiter run over the samples of an aux bus, under
// the audio system's mutex.

#include "nn/audio/audio_Effect.h"
#include "snd/fx/atk/fx_base.h"

namespace nn {
namespace atk {

class FxCpuLimiter : public FxBase {
public:
    FxCpuLimiter();
    ~FxCpuLimiter() override;

    void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) override;

    /** The size of the work buffer the effect needs for times up to `timeMax` milliseconds. */
    size_t GetRequiredBufferSize(int timeMax);
    /** The rate the effect renders at. */
    void SetSampleRate(int sample_rate) { m_SampleRate = sample_rate; }
    /** Starts the effect on its work buffer. */
    void Setup(void* buffer, size_t size);
    /** Passes m_Param on to the running effect. */
    void ApplyParam();

    nn::audio::AuxLimiterType m_Limiter;
    nn::audio::LimiterParameterSet m_Param;
    // The channels the effect reads and writes.
    int8_t m_Channels[6];
    void* m_Buffer;
    size_t m_BufferSize;
    int m_ChannelCount;
    int m_SampleRate;
    // The longest time the effect is set up for, in milliseconds.
    int m_AttackTimeMax;
};

}  // namespace atk
}  // namespace nn
