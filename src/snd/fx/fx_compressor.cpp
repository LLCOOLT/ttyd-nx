#include "snd/fx/fx_compressor.h"

#include <string.h>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/effect_compressor.h"
#include "snd/target/audio_system.h"

namespace snd {
namespace fx {

FxCompressor::FxCompressor(Manager* owner, const char* name, s32 type) : FxBase(owner, name, type, 6) {}

void FxCompressor::Release() { FxBase::Release(); }

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

namespace {

inline nn::os::MutexType* GetAudioMutex() { return &snd::target::AudioSystem::GetInstance()->m_Mutex; }

}  // namespace

// 0x71000a89e4
EffectCompressor::EffectCompressor()
    : EffectBase(), m_AttackTime(TimeSpan::FromNanoSeconds(20000)), m_ReleaseTime(TimeSpan::FromMilliSeconds(300)),
      m_Threshold(0.0f), m_Ratio(1.0f), m_OutGain(0.0f), m_IsMakeupGainEnabled(false), m_IsEnabled(false),
      m_AddedFrame(0), m_ChannelMode(ChannelMode_6Ch) {
    for (int i = 0; i < 6; i++) {
        m_Channels[i] = i;
    }
}

// 0x71000a8a5c
EffectCompressor::~EffectCompressor() {}

// 0x71000a8a84
size_t EffectCompressor::GetRequiredMemSize() const {
    int channels = ConvertChannelModeToInt(m_ChannelMode);
    int sampleRate;
    switch (m_SampleRate) {
    case SampleRate_32000:
        sampleRate = 32000;
        break;
    case SampleRate_48000:
        sampleRate = 48000;
        break;
    default:
        NN_UNEXPECTED_DEFAULT;
    }
    return static_cast<size_t>(sampleRate * channels) * sizeof(int32_t);
}

// 0x71000a8ae0
bool EffectCompressor::AddEffect(void* config, void* mixer) {
    if (m_IsActive) {
        return false;
    }
    int channels = ConvertChannelModeToInt(m_ChannelMode);
    if (m_SampleRate != SampleRate_32000 && m_SampleRate != SampleRate_48000) {
        NN_UNEXPECTED_DEFAULT;
    }
    m_AddedFrame = snd::target::AudioSystem::GetInstance()->GetFrameCount();
    nn::audio::AudioRendererConfig* renderer = static_cast<nn::audio::AudioRendererConfig*>(config);
    OutputMixer* output = static_cast<OutputMixer*>(mixer);
    int result;
    switch (output->GetReceiverType()) {
    case 0:
        result = nn::audio::AddCompressor(renderer, &m_Compressor,
                                          &static_cast<SubMix*>(output)->m_SubMixType, channels);
        break;
    case 1:
        result = nn::audio::AddCompressor(renderer, &m_Compressor,
                                          &static_cast<FinalMix*>(output)->m_FinalMixType, channels);
        break;
    default:
        NN_UNEXPECTED_DEFAULT;
    }
    if (result != 0) {
        return false;
    }
    m_IsActive = true;
    nn::os::LockMutex(GetAudioMutex());
    nn::audio::SetCompressorAttackTime(&m_Compressor, m_AttackTime);
    nn::audio::SetCompressorReleaseTime(&m_Compressor, m_ReleaseTime);
    nn::audio::SetCompressorThreshold(&m_Compressor, m_Threshold);
    nn::audio::SetCompressorOutGain(&m_Compressor, m_OutGain);
    nn::audio::SetCompressorEnabled(&m_Compressor, m_IsEnabled);
    nn::os::UnlockMutex(GetAudioMutex());
    return true;
}

// 0x71000a8c24
void EffectCompressor::SetEffectInputOutput(const int8_t* input, const int8_t* output, int input_count,
                                            int output_count) {
    int8_t channels[8];
    int count = ConvertChannelModeToInt(m_ChannelMode);
    for (int i = 0; i < count; i++) {
        channels[i] = input[m_Channels[i]];
    }
    nn::os::LockMutex(GetAudioMutex());
    nn::audio::SetCompressorInputOutput(&m_Compressor, channels, channels, count);
    nn::os::UnlockMutex(GetAudioMutex());
}

// 0x71000a8cf0
void EffectCompressor::RemoveEffect(void* config, void* mixer) {
    if (!m_IsActive) {
        return;
    }
    nn::audio::AudioRendererConfig* renderer = static_cast<nn::audio::AudioRendererConfig*>(config);
    OutputMixer* output = static_cast<OutputMixer*>(mixer);
    switch (output->GetReceiverType()) {
    case 0:
        nn::audio::RemoveCompressor(renderer, &m_Compressor, &static_cast<SubMix*>(output)->m_SubMixType);
        break;
    case 1:
        nn::audio::RemoveCompressor(renderer, &m_Compressor,
                                    &static_cast<FinalMix*>(output)->m_FinalMixType);
        break;
    default:
        NN_UNEXPECTED_DEFAULT;
    }
    m_IsActive = false;
}

// 0x71000a8d6c
bool EffectCompressor::IsRemovable() const {
    if (!m_IsActive || m_AddedFrame >= snd::target::AudioSystem::GetInstance()->GetFrameCount()) {
        return false;
    }
    nn::os::LockMutex(GetAudioMutex());
    bool removable = false;
    if (nn::audio::IsCompressorRemovable(const_cast<nn::audio::CompressorType*>(&m_Compressor))) {
        removable = m_AddedFrame < snd::target::AudioSystem::GetInstance()->GetFrameCount();
    }
    nn::os::UnlockMutex(GetAudioMutex());
    return removable;
}

// 0x71000a8e0c
bool EffectCompressor::SetChannelMode(ChannelMode mode) {
    unsigned int channels[6];
    channels[0] = 0;
    channels[1] = 1;
    channels[2] = 2;
    channels[3] = 3;
    channels[4] = 4;
    channels[5] = 5;
    int count = ConvertChannelModeToInt(mode);
    bool ok = !m_IsActive && static_cast<unsigned int>(mode) < 4;
    if (ok) {
        m_ChannelMode = mode;
        if (count >= 1) {
            size_t bytes = count * sizeof(unsigned int);
            memcpy(m_Channels, channels, bytes);
        }
    }
    return ok;
}

// 0x71000a8ea4
void EffectCompressor::GetChannelIndices(int* out) const {
    int count = ConvertChannelModeToInt(m_ChannelMode);
    for (int i = 0; i < count; i++) {
        out[i] = m_Channels[i];
    }
}

// 0x71000a8f28
void EffectCompressor::SetAttackTime(TimeSpan time) {
    int64_t ns = time.GetNanoSeconds();
    if (ns < 0) {
        ns = 0;
    }
    if (ns > 999999999) {
        ns = 1000000000;
    }
    m_AttackTime = TimeSpan::FromNanoSeconds(ns);
    if (m_IsActive) {
        nn::os::LockMutex(GetAudioMutex());
        nn::audio::SetCompressorAttackTime(&m_Compressor, m_AttackTime);
        nn::os::UnlockMutex(GetAudioMutex());
    }
}

// 0x71000a8f90
void EffectCompressor::SetReleaseTime(TimeSpan time) {
    int64_t ns = time.GetNanoSeconds();
    if (ns < 0) {
        ns = 0;
    }
    if (ns >= 5000000000LL) {
        ns = 5000000000LL;
    }
    m_ReleaseTime = TimeSpan::FromNanoSeconds(ns);
    if (m_IsActive) {
        nn::os::LockMutex(GetAudioMutex());
        nn::audio::SetCompressorReleaseTime(&m_Compressor, m_ReleaseTime);
        nn::os::UnlockMutex(GetAudioMutex());
    }
}

// 0x71000a8ffc
void EffectCompressor::SetThreshold(float threshold) {
    m_Threshold = threshold > 0.0f ? 0.0f : (threshold < -50.0f ? -50.0f : threshold);
    if (m_IsActive) {
        nn::os::LockMutex(GetAudioMutex());
        nn::audio::SetCompressorThreshold(&m_Compressor, m_Threshold);
        nn::os::UnlockMutex(GetAudioMutex());
    }
}

// 0x71000a9068
void EffectCompressor::SetRatio(float ratio) {
    m_Ratio = ratio > 30.0f ? 30.0f : (ratio < 1.0f ? 1.0f : ratio);
    if (m_IsActive) {
        nn::os::LockMutex(GetAudioMutex());
        nn::audio::SetCompressorRatio(&m_Compressor, m_Ratio);
        nn::os::UnlockMutex(GetAudioMutex());
    }
}

// 0x71000a90d0
void EffectCompressor::SetOutGain(float gain) {
    m_OutGain = gain > 10.0f ? 10.0f : (gain < -30.0f ? -30.0f : gain);
    if (m_IsActive) {
        nn::os::LockMutex(GetAudioMutex());
        nn::audio::SetCompressorOutGain(&m_Compressor, m_OutGain);
        nn::os::UnlockMutex(GetAudioMutex());
    }
}

// 0x71000a9138
// As in the game, `enabled` is not kept: the renderer gets the stored flag.
void EffectCompressor::SetMakeupGainEnabled(bool enabled) {
    if (m_IsActive) {
        nn::os::LockMutex(GetAudioMutex());
        nn::audio::SetCompressorMakeupGainEnabled(&m_Compressor, m_IsMakeupGainEnabled);
        nn::os::UnlockMutex(GetAudioMutex());
    }
}

// 0x71000a9188
bool EffectCompressor::IsEnabled() const { return m_IsEnabled; }

// 0x71000a9190
void EffectCompressor::SetEnabled(bool enabled) {
    m_IsEnabled = enabled;
    if (m_IsActive) {
        nn::os::LockMutex(GetAudioMutex());
        nn::audio::SetCompressorEnabled(&m_Compressor, m_IsEnabled);
        nn::os::UnlockMutex(GetAudioMutex());
    }
}

// 0x71000a91e8
int EffectCompressor::GetEffectType() const { return 6; }

}  // namespace atk
}  // namespace nn
