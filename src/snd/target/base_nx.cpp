#include "snd/target/base_nx.h"

#include "snd/fnd/fast_alloc.h"
#include "snd/target/audio_system.h"

namespace snd {
namespace target {

Sound3DEngineNX::~Sound3DEngineNX() {}

StartInfoNX::~StartInfoNX() {}

void StartInfoNX::SetFlags(u32 flags) { m_Flags = flags; }
void StartInfoNX::AddFlags(u32 flags) { m_Flags |= flags; }
void StartInfoNX::SetPriority(s32 priority) { m_Priority = priority; }
void StartInfoNX::SetActorPlayerId(s32 id) { m_ActorPlayerId = id; }
s32 StartInfoNX::GetActorPlayerId() { return m_ActorPlayerId; }

void StartInfoNX::SetSoundId(const char* name) {
    s32 id = BaseNX::GetInstance()->GetItemId(name);
    if (id != -1) {
        m_SoundId = id;
    }
}

// The back end, set when it is built (0x71024f48d0).
// FAKE: file-local (`static`) in the original, where the constructor stores it; hidden until that
// constructor is written, so the reads are not folded to null.
__attribute__((visibility("hidden"))) BaseNX* s_Instance;

BaseNX* BaseNX::GetInstance() { return s_Instance; }

s32 StartInfoNX::GetSoundId() { return m_SoundId; }

void StartInfoNX::SetListener(s32 index) {
    m_Listener = &BaseNX::GetInstance()->m_Listeners[index];
}
void StartInfoNX::SetDelayTime(s32 time) { m_DelayTime = time; }
s32 StartInfoNX::GetDelayTime() { return m_DelayTime; }

void StartInfoNX::ResetFade() {
    m_FadeMode = 1;
    m_FadeHold = false;
}

SoundVoice::~SoundVoice() { Release(); }

SoundVoiceNX::~SoundVoiceNX() { Release(); }

void SoundVoiceNX::Acquire(s32 id, s32 channelCount) {
    if (m_Acquired) {
        return;
    }
    nn::audio::AudioRendererConfig* config = &AudioSystem::GetInstance()->m_RendererConfig;
    s32 bytes;
    nn::audio::SampleFormat format;
    switch (m_Format) {
    case FORMAT_PCM8:
        format = nn::audio::SampleFormat_PcmInt8;
        bytes = 1;
        break;
    case FORMAT_PCM16:
        format = nn::audio::SampleFormat_PcmInt16;
        bytes = 2;
        break;
    case FORMAT_ADPCM:
        format = nn::audio::SampleFormat_Adpcm;
        bytes = 1;
        break;
    default:
        format = nn::audio::SampleFormat_Invalid;
        bytes = m_FrameSize;
        break;
    }
    m_ChannelCount = channelCount;
    s32 priority = m_Priority == -1 ? 0 : m_Priority;
    m_FrameSize = bytes * channelCount;
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    bool acquired = nn::audio::AcquireVoiceSlot(config, &m_Voice, m_SampleRate, m_ChannelCount,
                                                format, priority, nullptr, 0);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    if (acquired) {
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::SetVoiceDestination(config, &m_Voice,
                                       &AudioSystem::GetInstance()->GetBus(0)->m_SubMix);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::SetVoicePriority(&m_Voice, priority);
        nn::audio::SetVoicePitch(&m_Voice, 1.0f);
        nn::audio::SetVoiceVolume(&m_Voice, 1.0f);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
        SetPan(0.0f);
        m_Acquired = true;
    }
}

void SoundVoiceNX::SetPan(f32 pan) {
    if (m_Acquired) {
        m_Pan = pan;
        UpdateMixVolume();
    }
}

void SoundVoiceNX::SetChannelPan(s32 channel, f32 pan) {
    if (m_Acquired) {
        m_ChannelPan[channel] = pan;
        UpdateMixVolume();
    }
}

void SoundVoiceNX::UpdateMixVolume() {
    AudioBus* bus = AudioSystem::GetInstance()->GetBus(0);
    switch (m_ChannelCount) {
    case 1:
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::SetVoiceMixVolume(&m_Voice, &bus->m_SubMix, (1.0f - m_Pan) * 0.5f, 0, 0);
        nn::audio::SetVoiceMixVolume(&m_Voice, &bus->m_SubMix, (m_Pan + 1.0f) * 0.5f, 0, 1);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
        break;
    case 2:
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::SetVoiceMixVolume(&m_Voice, &bus->m_SubMix, (1.0f - m_Pan) * 0.5f, 0, 0);
        nn::audio::SetVoiceMixVolume(&m_Voice, &bus->m_SubMix, (m_Pan + 1.0f) * 0.5f, 1, 1);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
        break;
    }
}

void SoundVoiceNX::Release() {
    if (m_Acquired) {
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::ReleaseVoiceSlot(&AudioSystem::GetInstance()->m_RendererConfig, &m_Voice);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
        m_Acquired = false;
    }
}

bool SoundVoiceNX::IsValid() {
    if (!m_Acquired) {
        return false;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    bool valid = nn::audio::IsVoiceValid(&m_Voice);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    return valid;
}

s32 SoundVoiceNX::GetWaveBufferCount() {
    if (!m_Acquired) {
        return 0;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    bool valid = nn::audio::IsVoiceValid(&m_Voice);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    if (!valid) {
        return 0;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    s32 count = nn::audio::GetWaveBufferCount(&m_Voice);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    return count;
}

u64 SoundVoiceNX::GetPlayedSampleCount() {
    if (!m_Acquired) {
        return 0;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    bool valid = nn::audio::IsVoiceValid(&m_Voice);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    if (!valid) {
        return 0;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    u64 count = nn::audio::GetVoicePlayedSampleCount(&m_Voice);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    return count;
}

void SoundVoiceNX::SetVolume(f32 volume) {
    if (m_Acquired) {
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::SetVoiceVolume(&m_Voice, volume);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    }
}

void SoundVoiceNX::Play() {
    if (m_Acquired) {
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::SetVoicePlayState(&m_Voice, nn::audio::VoiceType::PlayState_Play);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    }
}

void SoundVoiceNX::Stop() {
    if (m_Acquired) {
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::SetVoicePlayState(&m_Voice, nn::audio::VoiceType::PlayState_Stop);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    }
}

bool SoundVoiceNX::IsPlaying() {
    if (!m_Acquired) {
        return false;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    bool valid = nn::audio::IsVoiceValid(&m_Voice);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    if (!valid) {
        return false;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    bool playing = nn::audio::GetVoicePlayState(&m_Voice) == nn::audio::VoiceType::PlayState_Play;
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    return playing;
}

bool SoundHandleNX::IsDurationKnown() { return m_DurationKnown; }

void SoundHandleNX::ResetDuration() {
    m_DurationKnown = false;
    m_Duration = 0.0f;
}

f32 SoundHandleNX::GetPlayTime() { return m_PlayTime; }

void BaseNX::SetSwitch0(bool on) { m_Switches[0] = on; }
bool BaseNX::GetSwitch0() { return m_Switches[0]; }
bool* BaseNX::GetSwitch0Address() { return &m_Switches[0]; }

void BaseNX::SetSwitch1(bool on) { m_Switches[1] = on; }
bool BaseNX::GetSwitch1() { return m_Switches[1]; }
bool* BaseNX::GetSwitch1Address() { return &m_Switches[1]; }

void BaseNX::SetSwitch2(bool on) { m_Switches[2] = on; }
bool BaseNX::GetSwitch2() { return m_Switches[2]; }
bool* BaseNX::GetSwitch2Address() { return &m_Switches[2]; }

void BaseNX::SetSwitch3(bool on) { m_Switches[3] = on; }
bool BaseNX::GetSwitch3() { return m_Switches[3]; }
bool* BaseNX::GetSwitch3Address() { return &m_Switches[3]; }

void BaseNX::SetSwitch4(bool on) { m_Switches[4] = on; }
bool BaseNX::GetSwitch4() { return m_Switches[4]; }
bool* BaseNX::GetSwitch4Address() { return &m_Switches[4]; }

}  // namespace target

namespace fnd {

template class FastAlloc<target::SoundVoiceNX, 0>;
template class FastAlloc<target::Sound3DActorNX, 0>;
template class FastAlloc<target::Sound3DListenerNX, 0>;
template class FastAlloc<target::SoundHandleNX, 0>;
template class FastAlloc<target::StartInfoNX, 0>;

}  // namespace fnd
}  // namespace snd
