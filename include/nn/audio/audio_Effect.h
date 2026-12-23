#pragma once

// nn::audio user ("aux") effects from the NintendoSDK (imports from nnSdk): effects that run on the
// CPU over the samples of an aux bus. The *Type structures are opaque; the parameter sets follow
// the SDK's layout.

#include <stddef.h>
#include <stdint.h>

#include "nn/os/os_Tick.h"

namespace nn {
namespace audio {

struct AuxReverbType {
    uint8_t storage[0x10];
};

struct ReverbParameterSet {
    int32_t earlyMode;
    float earlyGain;
    float predelayTimeMilliSeconds;
    int32_t lateMode;
    float lateGain;
    float decayTimeSeconds;
    float highFreqDecayRatio;
    float coloration;
    float reverbGain;
    float outGain;
    float dryGain;
};

void ProcessAuxReverb(AuxReverbType* reverb, int32_t* output, const int32_t* input, uint32_t sampleCount);
size_t GetRequiredBufferSizeForAuxReverb(int sampleRate, int channelCountMax);
void InitializeAuxReverb(AuxReverbType* reverb, void* buffer, size_t size, int sampleRate, int channelCountMax);
void SetAuxReverbInputOutput(AuxReverbType* reverb, const int8_t* input, const int8_t* output, int count);
void SetAuxReverbParameters(AuxReverbType* reverb, const ReverbParameterSet* parameters);

struct AuxI3dl2ReverbType {
    uint8_t storage[0x10];
};

/** The I3DL2 reverb parameters (the SDK's names). */
struct I3dl2ReverbType {
    /** The first preset is the one the game loads (value names not known). */
    enum Preset {
        Preset_0,
    };
};

struct I3dl2ReverbParameterSet {
    float roomGain;
    float roomHfGain;
    float lateReverbDecayTime;
    float lateReverbHfDecayRatio;
    float reflectionsGain;
    float reflectionsDelayTime;
    float reverbGain;
    float reverbDelayTime;
    float diffusion;
    float density;
    float hfReference;
    float dryGain;
};

void ProcessAuxI3dl2Reverb(AuxI3dl2ReverbType* reverb, int32_t* output, const int32_t* input, uint32_t sampleCount);
size_t GetRequiredBufferSizeForAuxI3dl2Reverb(int sampleRate, int channelCountMax);
void InitializeAuxI3dl2Reverb(AuxI3dl2ReverbType* reverb, void* buffer, size_t size, int sampleRate,
                              int channelCountMax);
void SetAuxI3dl2ReverbInputOutput(AuxI3dl2ReverbType* reverb, const int8_t* input, const int8_t* output, int count);
void LoadI3dl2ReverbPreset(I3dl2ReverbParameterSet* parameters, I3dl2ReverbType::Preset preset);
void SetAuxI3dl2ReverbParameters(AuxI3dl2ReverbType* reverb, const I3dl2ReverbParameterSet* parameters);

struct AuxDelayType {
    uint8_t storage[0x10];
};

struct DelayParameterSet {
    TimeSpan delayTime;
    float inGain;
    float feedbackGain;
    float dryGain;
    float lowPassAmount;
    float channelSpread;
};

void ProcessAuxDelay(AuxDelayType* delay, int32_t* output, const int32_t* input, uint32_t sampleCount);
size_t GetRequiredBufferSizeForAuxDelay(TimeSpan delayTimeMax, int sampleRate, int channelCountMax);
void InitializeAuxDelay(AuxDelayType* delay, void* buffer, size_t size, TimeSpan delayTimeMax, int sampleRate,
                        int channelCountMax);
void SetAuxDelayInputOutput(AuxDelayType* delay, const int8_t* input, const int8_t* output, int count);
void SetAuxDelayParameters(AuxDelayType* delay, const DelayParameterSet* parameters);

struct AuxLimiterType {
    uint8_t storage[0x10];
};

struct LimiterParameterSet {
    TimeSpan attackTime;
    TimeSpan releaseTime;
    int32_t threshold;
};

void ProcessAuxLimiter(AuxLimiterType* limiter, int32_t* output, const int32_t* input, uint32_t sampleCount);
size_t GetRequiredBufferSizeForAuxLimiter(TimeSpan attackTimeMax, int sampleRate, int channelCountMax);
void InitializeAuxLimiter(AuxLimiterType* limiter, void* buffer, size_t size, TimeSpan attackTimeMax,
                          TimeSpan releaseTimeMax, int sampleRate, int channelCountMax);
void SetAuxLimiterInputOutput(AuxLimiterType* limiter, const int8_t* input, const int8_t* output, int count);
void SetAuxLimiterParameters(AuxLimiterType* limiter, const LimiterParameterSet* parameters);

struct AuxLightLimiterType {
    uint8_t storage[0x10];
};

struct LightLimiterParameterSet {
    TimeSpan attackTime;
    TimeSpan releaseTime;
    TimeSpan lookAheadTime;
    float threshold;
    float inGain;
    float outGain;
};

void ProcessAuxLightLimiter(AuxLightLimiterType* limiter, int32_t* output, const int32_t* input,
                            uint32_t sampleCount);
size_t GetRequiredBufferSizeForAuxLightLimiter(TimeSpan lookAheadTimeMax, int sampleRate, int channelCountMax);
void InitializeAuxLightLimiter(AuxLightLimiterType* limiter, void* buffer, size_t size, TimeSpan lookAheadTimeMax,
                               int sampleRate, int channelCountMax);
void SetAuxLightLimiterInputOutput(AuxLightLimiterType* limiter, const int8_t* input, const int8_t* output,
                                   int count);
void SetAuxLightLimiterParameters(AuxLightLimiterType* limiter, const LightLimiterParameterSet* parameters);

}  // namespace audio
}  // namespace nn
