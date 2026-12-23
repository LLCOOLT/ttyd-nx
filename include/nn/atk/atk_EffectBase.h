#pragma once

// nn::atk::EffectBase and nn::atk::EffectAux from the NintendoSDK's audio toolkit (statically linked
// into the game): the device effects (reverb, delay, ...) and the user (AUX) effects that the sound
// library's back end puts on a bus. Only the parts the game's code uses are declared; the virtual
// functions after the destructor follow the SDK's order as far as the game needs it.

#include <stddef.h>
#include <stdint.h>

namespace nn {
namespace atk {

enum SampleFormat : int;
enum OutputMode : int;

class EffectBase {
public:
    enum SampleRate {
        SampleRate_32000,
        SampleRate_48000,
    };
    enum ChannelMode {
        ChannelMode_1Ch,
        ChannelMode_2Ch,
        ChannelMode_4Ch,
        ChannelMode_6Ch,
    };

    EffectBase();
    virtual ~EffectBase();
    /** The memory the effect needs on its bus. */
    virtual size_t GetRequiredMemSize() const;
    virtual bool AddEffect(void* config, void* mixer);
    virtual void SetEffectInputOutput(const int8_t* input, const int8_t* output, int input_count, int output_count);
    virtual void RemoveEffect(void* config, void* mixer);
    /** Whether the effect has finished and can be taken off the bus. */
    virtual bool IsRemovable() const;
    /** Slots 7-11. The names of 8 and 9 are invented: the bus channels of the effect, and its kind. */
    virtual void UpdateBuffer(int channelCount, void** buffer, unsigned long bufferSize, SampleFormat format,
                              int sampleRate, OutputMode outputMode);
    virtual void GetChannelIndices(int* out) const;
    virtual int GetEffectType() const;
    virtual void OnChangeOutputMode();
    virtual void SetEffectBuffer(void* buffer, unsigned long size);

    /** Fails (false) while the effect is on a bus. */
    bool SetSampleRate(SampleRate rate);
    /** The channel count of `mode`. */
    static int ConvertChannelModeToInt(ChannelMode mode);

    void* pad_08[2];
    bool m_IsActive;
    SampleRate m_SampleRate;
};

class EffectAux {
public:
    /** What UpdateSamples is told about the samples it gets. */
    struct UpdateSamplesArg {
        int sampleCountPerAudioFrame;
        int sampleRate;
        int audioFrameCount;
        int channelCount;
        int readSampleCount;
    };

    EffectAux();
    virtual ~EffectAux();
    virtual bool Initialize();
    virtual void Finalize();
    virtual void OnChangeOutputMode();
    /** Processes `arg.readSampleCount` interleaved samples in place. */
    virtual void UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) = 0;

    /** Fail (false) while the effect is on a bus. */
    bool SetAudioFrameCount(int count);
    bool SetChannelCount(int count);
    /** The memory the effect needs on its bus. */
    size_t GetRequiredMemSize() const;
    bool IsRemovable() const;
    bool IsEnabled() const;
    void SetEnabled(bool enabled);
    void SetEffectBuffer(void* buffer, size_t size);

    uint8_t pad_08[0x68 - 0x08];
};

}  // namespace atk
}  // namespace nn
