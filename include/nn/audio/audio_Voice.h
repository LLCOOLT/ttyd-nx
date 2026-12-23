#pragma once

// nn::audio voice functions from the NintendoSDK (imports from nnSdk). The game only passes the
// types to the imports; VoiceType is the 8 bytes snd::target::SoundVoiceNX keeps between its
// flag and its wave buffers.

#include <stddef.h>

#include "types.h"

namespace nn {
namespace audio {

/**
 * Sized to the distance between the renderer config and the output event in
 * snd::target::AudioSystem.
 */
struct AudioRendererConfig {
    u8 storage[0x78];
};

struct VoiceType {
    enum PlayState : s32 {
        PlayState_Play = 0,
        PlayState_Stop = 1,
    };

    u8 storage[8];
};

struct SubMixType {
    u8 storage[8];
};
/** A buffer of samples a voice plays (0x40 bytes). */
struct WaveBuffer {
    const void* buffer;
    size_t size;
    s32 startSampleOffset;
    s32 endSampleOffset;
    bool loop;
    bool isEndOfStream;
    u8 pad_1a[6];
    const void* pContext;
    size_t contextSize;
    u8 pad_30[0x10];
};
static_assert(sizeof(WaveBuffer) == 0x40, "WaveBuffer layout");

enum SampleFormat : s32 {
    SampleFormat_Invalid = 0,
    SampleFormat_PcmInt8 = 1,
    SampleFormat_PcmInt16 = 2,
    SampleFormat_Adpcm = 6,
};

bool AcquireVoiceSlot(AudioRendererConfig* config, VoiceType* voice, s32 sampleRate, s32 channelCount,
                      SampleFormat format, s32 priority, const void* parameter, u64 size);
void ReleaseVoiceSlot(AudioRendererConfig* config, VoiceType* voice);
void SetVoiceDestination(AudioRendererConfig* config, VoiceType* voice, SubMixType* destination);
void SetVoicePriority(VoiceType* voice, s32 priority);
void SetVoicePitch(VoiceType* voice, f32 pitch);
void SetVoiceVolume(VoiceType* voice, f32 volume);
bool IsVoiceValid(const VoiceType* voice);
bool AppendWaveBuffer(VoiceType* voice, const WaveBuffer* waveBuffer);
const WaveBuffer* GetReleasedWaveBuffer(VoiceType* voice);
s32 GetWaveBufferCount(const VoiceType* voice);
u64 GetVoicePlayedSampleCount(const VoiceType* voice);
void SetVoiceMixVolume(VoiceType* voice, SubMixType* destination, f32 volume, s32 sourceIndex, s32 destinationIndex);
void SetVoicePlayState(VoiceType* voice, VoiceType::PlayState state);
VoiceType::PlayState GetVoicePlayState(const VoiceType* voice);

}  // namespace audio
}  // namespace nn
