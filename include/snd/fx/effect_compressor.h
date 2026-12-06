#pragma once

// nn::atk::EffectCompressor: the sound library's compressor for the audio renderer (class name
// from RTTI; the library puts it in the audio toolkit's namespace). Only the parts decompiled so
// far are declared.

#include <atomic>

#include "nn/atk/atk_EffectBase.h"
#include "nn/audio/audio_Compressor.h"
#include "nn/os/os_Tick.h"

namespace nn {
namespace atk {

// The mixer that AddEffect and RemoveEffect are given: its kind (0 a sub mix, 1 the final mix)
// and the renderer's mixes. The class name is invented; only these parts are read.
class OutputMixer {
public:
    virtual int GetMixType() const;

    uint8_t pad_08[0x48 - 0x08];
    nn::audio::FinalMixType m_FinalMix;
    nn::audio::SubMixType m_SubMix;
};

class EffectCompressor : public EffectBase {
public:
    EffectCompressor();
    ~EffectCompressor() override;

    size_t GetRequiredMemSize() const override;
    bool AddEffect(void* config, void* mixer) override;
    void SetEffectInputOutput(const int8_t* input, const int8_t* output, int input_count,
                              int output_count) override;
    void RemoveEffect(void* config, void* mixer) override;
    bool IsRemovable() const override;
    // Vtable slots 8 and 9 (names invented): the bus channels of the effect, and its kind.
    virtual void GetChannelIndices(int* out) const;
    virtual int GetEffectType() const;

    // Fails (false) while the effect is on a bus.
    bool SetChannelMode(ChannelMode mode);
    // Each setter clamps its value, keeps it, and passes it to the renderer if the effect is on
    // a bus (0x71000a8f28 - 0x71000a9138).
    void SetAttackTime(TimeSpan time);
    void SetReleaseTime(TimeSpan time);
    void SetThreshold(float threshold);
    void SetRatio(float ratio);
    void SetOutGain(float gain);
    void SetMakeupGainEnabled(bool enabled);
    // (0x71000a9188, 0x71000a9190)
    bool IsEnabled() const;
    void SetEnabled(bool enabled);

    uint8_t pad_20[0x30 - 0x20];
    TimeSpan m_AttackTime;
    TimeSpan m_ReleaseTime;
    float m_Threshold;
    float m_Ratio;
    float m_OutGain;
    bool m_IsMakeupGainEnabled;
    bool m_IsEnabled;
    // The audio frame the effect was added in (snd::target::AudioSystem's frame count).
    std::atomic<uint64_t> m_AddedFrame;
    nn::audio::CompressorType m_Compressor;
    ChannelMode m_ChannelMode;
    unsigned int m_Channels[6];
};

}  // namespace atk
}  // namespace nn
