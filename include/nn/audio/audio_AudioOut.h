#pragma once

// nn::audio's audio output and memory pools from the NintendoSDK (imports), as far as the sound
// back end (snd::target::BaseNX) drives them. The sizes are those BaseNX's layout gives.

#include <stddef.h>
#include <stdint.h>

#include "nn/audio/audio_Voice.h"
#include "nn/os/os_SystemEvent.h"
#include "nn/nn_Result.h"

namespace nn {
namespace audio {

struct AudioOutParameter {
    uint32_t sampleRate;
    uint16_t channelCount;
    uint16_t _reserved;
};

struct AudioOutBuffer {
    uint8_t storage[0x28];
};

struct AudioOut {
    uint8_t storage[0x115] = {};
    uint64_t reserved_118 = 0;
    uint64_t reserved_120[9] = {};
};

void InitializeAudioOutParameter(AudioOutParameter* parameter);
Result OpenDefaultAudioOut(AudioOut* audioOut, os::SystemEvent* event,
                           const AudioOutParameter& parameter);
void CloseAudioOut(AudioOut* audioOut);
Result StartAudioOut(AudioOut* audioOut);
void StopAudioOut(AudioOut* audioOut);
bool AppendAudioOutBuffer(AudioOut* audioOut, AudioOutBuffer* buffer);
AudioOutBuffer* GetReleasedAudioOutBuffer(AudioOut* audioOut);
int GetAudioOutBufferCount(const AudioOut* audioOut);
void SetAudioOutBufferInfo(AudioOutBuffer* buffer, void* data, size_t bufferSize, size_t dataSize);
void* GetAudioOutBufferDataPointer(const AudioOutBuffer* buffer);
size_t GetAudioOutBufferBufferSize(const AudioOutBuffer* buffer);

struct MemoryPoolType {
    void* _pMemoryPoolInfo;
};

bool AcquireMemoryPool(AudioRendererConfig* config, MemoryPoolType* pool, void* address,
                       size_t size);
void ReleaseMemoryPool(AudioRendererConfig* config, MemoryPoolType* pool);
bool RequestAttachMemoryPool(MemoryPoolType* pool);
bool RequestDetachMemoryPool(MemoryPoolType* pool);
bool IsMemoryPoolAttached(const MemoryPoolType* pool);

/**
 * The audio output without its buffer event, and what the movie player's audio output reads of
 * it (imports).
 */
Result OpenDefaultAudioOut(AudioOut* audioOut, const AudioOutParameter& parameter);
int GetAudioOutChannelCount(const AudioOut* audioOut);
int GetAudioOutSampleRate(const AudioOut* audioOut);
SampleFormat GetAudioOutSampleFormat(const AudioOut* audioOut);
void SetAudioOutVolume(AudioOut* audioOut, float volume);
size_t GetAudioOutBufferDataSize(const AudioOutBuffer* buffer);
size_t GetSampleByteSize(SampleFormat format);

/** The sample rate converter (imports). */
struct ResamplerType {
    uint8_t storage[0x20];
};
size_t GetRequiredBufferSizeForResampler(int channelCount);
Result InitializeResampler(ResamplerType* resampler, void* buffer, size_t bufferSize,
                           int inputSampleRate, int outputSampleRate, int channelCount);
int GetResamplerOutputSampleCount(const ResamplerType* resampler, int inputSampleCount);
Result ProcessResamplerBuffer(ResamplerType* resampler, int* outputSampleCount, int16_t* output,
                              size_t outputSize, const int16_t* input, int inputSampleCount);

}  // namespace audio
}  // namespace nn
