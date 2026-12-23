#pragma once

// nn::audio's compressor effect of the audio renderer (the SDK's names). The *Type structures are
// opaque.

#include <stdint.h>

#include "nn/audio/audio_Voice.h"
#include "nn/os/os_Tick.h"

namespace nn {
namespace audio {

struct FinalMixType {
    uint8_t storage[0x10];
};

struct CompressorType {
    uint8_t storage[8];
};

int AddCompressor(AudioRendererConfig* config, CompressorType* compressor, FinalMixType* mix, int channelCount);
int AddCompressor(AudioRendererConfig* config, CompressorType* compressor, SubMixType* mix, int channelCount);
void RemoveCompressor(AudioRendererConfig* config, CompressorType* compressor, FinalMixType* mix);
void RemoveCompressor(AudioRendererConfig* config, CompressorType* compressor, SubMixType* mix);
bool IsCompressorRemovable(const CompressorType* compressor);
void SetCompressorInputOutput(CompressorType* compressor, const int8_t* input, const int8_t* output, int count);
void SetCompressorAttackTime(CompressorType* compressor, TimeSpan time);
void SetCompressorReleaseTime(CompressorType* compressor, TimeSpan time);
void SetCompressorThreshold(CompressorType* compressor, float threshold);
void SetCompressorRatio(CompressorType* compressor, float ratio);
void SetCompressorOutGain(CompressorType* compressor, float gain);
void SetCompressorMakeupGainEnabled(CompressorType* compressor, bool enabled);
void SetCompressorEnabled(CompressorType* compressor, bool enabled);

}  // namespace audio
}  // namespace nn
