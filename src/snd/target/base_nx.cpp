#include "snd/target/base_nx.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "nn/audio/audio_AudioOut.h"
#include "nn/audio/audio_Device.h"
#include "nn/os/os_SystemEvent.h"
#include "nn/os/os_Thread.h"
#include "snd/group.h"
#include "nn/os/os_Tick.h"
#include "nn/os/os_TimerEvent.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "snd/data/data.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/fnd/vec3.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "nn/os/os_Tick.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/proxy.h"
#include "snd/file_stream_manager.h"
#include "snd/target_file.h"
#include "snd/vib_voice.h"
#include "snd/voice.h"
#include "snd/target/audio_system.h"
#include "snd/target/fx_compressor_nx.h"
#include "snd/target/fx_cpu_delay_nx.h"
#include "snd/target/fx_cpu_i3dl2_reverb_nx.h"
#include "snd/target/fx_cpu_light_limiter_nx.h"
#include "snd/target/fx_cpu_limiter_nx.h"
#include "snd/target/fx_cpu_reverb_nx.h"
#include "snd/target/fx_delay_nx.h"
#include "snd/target/fx_eq_nx.h"
#include "snd/target/fx_fft_nx.h"
#include "snd/target/fx_final_mix_nx.h"
#include "snd/target/fx_i3dl2_reverb_nx.h"
#include "snd/target/fx_lfe_nx.h"
#include "snd/target/fx_light_limiter_nx.h"
#include "snd/target/fx_ms_ctrl_nx.h"
#include "snd/target/fx_ms_nx.h"
#include "snd/target/fx_mseq_nx.h"
#include "snd/target/fx_multi_bridge_nx.h"
#include "snd/target/fx_mute_nx.h"
#include "snd/target/fx_none_nx.h"
#include "snd/target/fx_reverb_nx.h"
#include "snd/target/fx_simple_limiter_nx.h"
#include "snd/target/fx_speaker_nx.h"
#include "snd/target/fx_spectrum_nx.h"
#include "snd/target/fx_surround_nx.h"
#include "snd/target/fx_vib_nx.h"
#include "snd/target/fx_waveform_nx.h"

namespace nn::atk::detail::driver {
/**
 * The opus decoder pools of the toolkit (software for the wave sounds, hardware for the output
 * lines).
 */
struct OpusDecoderManager {
    static size_t GetRequiredMemSize(s32 count);
    static void Initialize(void* buffer, size_t size, s32 count);
    static void Finalize();
};
struct HardwareOpusDecoderManager {
    static size_t GetRequiredMemSize(s32 count);
    static void Initialize(void* buffer, size_t size, s32 count);
    static void Finalize();
};
}  // namespace nn::atk::detail::driver

namespace snd {
namespace target {

/** Has nothing to free. */
Sound3DEngineNX::~Sound3DEngineNX() {}

/** Has nothing to free. */
StartInfoNX::~StartInfoNX() {}

/** Sets all flags of the start. */
void StartInfoNX::SetFlags(u32 flags) {
    m_Flags = flags;
}
/** Turns flags of the start on. */
void StartInfoNX::AddFlags(u32 flags) {
    m_Flags |= flags;
}
/** Says what the start offset counts. The game only gives 0, for milliseconds. */
void StartInfoNX::SetStartOffsetType(s32 type) {
    m_StartOffsetType = type;
}
/** Sets how many milliseconds into the sound it starts. */
void StartInfoNX::SetStartOffset(s32 offset) {
    m_StartOffset = offset;
}
/** How many milliseconds into the sound it starts. */
s32 StartInfoNX::GetStartOffset() {
    return m_StartOffset;
}

/** Chooses the archive's player called `name` for the sound; no change if there is none. */
void StartInfoNX::SetPlayerId(const char* name) {
    s32 id = BaseNX::GetInstance()->GetItemId(name);
    if (id != -1) {
        m_PlayerId = id;
    }
}

// The back end, set by BaseNX::Create.
static BaseNX* s_Instance;

/** The back end. */
BaseNX* BaseNX::GetInstance() {
    return s_Instance;
}

/** The id of the archive's player that plays the sound. */
s32 StartInfoNX::GetPlayerId() {
    return m_PlayerId;
}

/** Plays the sound for the back end's listener `index`. */
void StartInfoNX::SetListener(s32 index) {
    m_Listener = &BaseNX::GetInstance()->m_Listeners[index];
}
/** Sets the number of the actor's player that plays the sound. */
void StartInfoNX::SetActorPlayerId(s32 id) {
    m_ActorPlayerId = id;
}
/** The number of the actor's player that plays the sound. */
s32 StartInfoNX::GetActorPlayerId() {
    return m_ActorPlayerId;
}

/**
 * Fills in what goes with START_FLAG_FADE, for a sound with OPTION_FRONT_BYPASS. Unknown: what the toolkit does with
 * it; the names are guesses.
 */
void StartInfoNX::ResetFade() {
    m_FadeMode = 1;
    m_FadeHold = false;
}

/** Gives the renderer's voice back. */
SoundVoice::~SoundVoice() {
    Release();
}

/** Gives the renderer's voice back. */
SoundVoiceNX::~SoundVoiceNX() {
    Release();
}

/** Takes a voice of the renderer for sound with `channelCount` channels. */
void SoundVoiceNX::Acquire(s32 id, s32 channelCount) {
    if (m_Acquired) {
        return;
    }
    nn::audio::AudioRendererConfig* config = &AudioSystem::GetInstance()->m_RendererConfig;
    nn::audio::SampleFormat format;
    s32 bytes;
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

/** Sets the pan of the voice. */
void SoundVoiceNX::SetPan(f32 pan) {
    if (m_Acquired) {
        m_Pan = pan;
        UpdateMixVolume();
    }
}

/** Sets the pan of one channel of the voice. */
void SoundVoiceNX::SetChannelPan(s32 channel, f32 pan) {
    if (m_Acquired) {
        m_ChannelPan[channel] = pan;
        UpdateMixVolume();
    }
}

/** Sets the voice's mix volumes from m_Pan. */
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

/** Gives the renderer's voice back. */
void SoundVoiceNX::Release() {
    if (m_Acquired) {
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::ReleaseVoiceSlot(&AudioSystem::GetInstance()->m_RendererConfig, &m_Voice);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
        m_Acquired = false;
    }
}

/** Whether the renderer has the voice. */
bool SoundVoiceNX::IsValid() {
    if (!m_Acquired) {
        return false;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    bool valid = nn::audio::IsVoiceValid(&m_Voice);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    return valid;
}

/** How many buffers of samples wait to be played. */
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

/** How many samples the voice has played. */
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

/** Sets the volume of the voice. */
void SoundVoiceNX::SetVolume(f32 volume) {
    if (m_Acquired) {
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::SetVoiceVolume(&m_Voice, volume);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    }
}

/** Starts to play the buffers of samples. */
void SoundVoiceNX::Play() {
    if (m_Acquired) {
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::SetVoicePlayState(&m_Voice, nn::audio::VoiceType::PlayState_Play);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    }
}

/** Stops playing. */
void SoundVoiceNX::Stop() {
    if (m_Acquired) {
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::audio::SetVoicePlayState(&m_Voice, nn::audio::VoiceType::PlayState_Stop);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    }
}

/** Whether the voice plays. */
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

/** Whether the play position has gone back since the sound started, that is the sound has looped. */
bool SoundHandleNX::HasLooped() {
    return m_HasLooped;
}

/** Forgets that the sound has looped. */
void SoundHandleNX::ResetLooped() {
    m_HasLooped = false;
    m_LastPosition = 0.0f;
}

/** How many milliseconds the sound has played so far. */
f32 SoundHandleNX::GetPlayTime() {
    return m_PlayTime;
}

/**
 * Turns the first switch on or off: the voices whose own first switch is fixed leave the main bus and go at full
 * to the first effect bus.
 */
void BaseNX::SetSwitch0(bool on) {
    m_Switches[0] = on;
}
/** Whether the first switch is on. */
bool BaseNX::GetSwitch0() {
    return m_Switches[0];
}
/** Where the first switch is kept. */
bool* BaseNX::GetSwitch0Address() {
    return &m_Switches[0];
}

/**
 * Turns the second switch on or off: the voices whose own second switch is fixed leave the main bus and go at full
 * to the second effect bus.
 */
void BaseNX::SetSwitch1(bool on) {
    m_Switches[1] = on;
}
/** Whether the second switch is on. */
bool BaseNX::GetSwitch1() {
    return m_Switches[1];
}
/** Where the second switch is kept. */
bool* BaseNX::GetSwitch1Address() {
    return &m_Switches[1];
}

/** Turns the third switch on or off. The mixing never reads it, only the voice's own. */
void BaseNX::SetSwitch2(bool on) {
    m_Switches[2] = on;
}
/** Whether the third switch is on. */
bool BaseNX::GetSwitch2() {
    return m_Switches[2];
}
/** Where the third switch is kept. */
bool* BaseNX::GetSwitch2Address() {
    return &m_Switches[2];
}

/**
 * Turns the fourth switch on or off: the voices whose own fourth switch is fixed leave the main bus and go at full
 * to the first sub mix bus.
 */
void BaseNX::SetSwitch3(bool on) {
    m_Switches[3] = on;
}
/** Whether the fourth switch is on. */
bool BaseNX::GetSwitch3() {
    return m_Switches[3];
}
/** Where the fourth switch is kept. */
bool* BaseNX::GetSwitch3Address() {
    return &m_Switches[3];
}

/**
 * Turns the fifth switch on or off: the voices whose own fifth switch is fixed leave the main bus and go at full
 * to the second sub mix bus.
 */
void BaseNX::SetSwitch4(bool on) {
    m_Switches[4] = on;
}
/** Whether the fifth switch is on. */
bool BaseNX::GetSwitch4() {
    return m_Switches[4];
}
/** Where the fifth switch is kept. */
bool* BaseNX::GetSwitch4Address() {
    return &m_Switches[4];
}

namespace {

/** The add-on archive of `archive` called `name`, or the archive itself. */
nn::atk::SoundArchive* FindSoundArchive(BaseNX::Archive& archive, const char* name) {
    if (name != nullptr) {
        for (s32 i = 0; i < g_Proxy->GetAddonArchiveCount(); i++) {
            BaseNX::Archive::Addon& addon = archive.m_Addons[i];
            if (addon.m_IsOpen && strcmp(addon.m_Name, name) == 0) {
                return &addon.m_Archive;
            }
        }
    }
    return archive.GetSoundArchive();
}

/** Gives back what one of the buffers held, if anything. */
void FreeBuffer(fnd::UniquePtr<u8>& buffer) {
    buffer.reset(nullptr);
}

/** Replaces a buffer with a new one of `size` bytes. */
void* ReplaceBuffer(fnd::UniquePtr<u8>& buffer, size_t size, s32 alignment) {
    buffer.reset(static_cast<u8*>(snd::Alloc(size, alignment)));
    return buffer.get();
}

/** The flag `flag`. */
// FAKE: a volatile read, so that the flag is tested with a branch.
inline u8 ReadFlag(const u8& flag) {
    return *const_cast<const volatile u8*>(&flag);
}

// The text buffer AddArchive builds the archive's path in.
char s_PathBuffer[0x400];

// The fraction of a frame UpdateFrameTime carries over.
f32 s_FrameRemainder;

/** Sends every one of the sub mix's `busCount` buses at full volume to the receiver's first bus. */
void ConnectSubMix(nn::atk::SubMix& subMix, nn::atk::OutputReceiver* receiver, s32 busCount) {
    subMix.SetDestination(receiver);
    subMix.SetBusVolume(0, 1.0f);
    for (s32 bus = 0; bus < busCount; bus++) {
        subMix.SetSend(bus, 0, 1.0f);
    }
}

// Renders a frame while waiting for the renderer, when the back end drives the audio output.
#define RenderWhileWaiting(base)                                       \
    do {                                                               \
        (base)->Sleep(5);                                              \
        if (g_Proxy->IsAudioOutEnabled()) {                            \
            nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);   \
            nn::atk::SoundSystem::ExecuteRendering();                  \
            nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex); \
        }                                                              \
    } while (0)

// Attaches an audio memory pool on `buffer` to the renderer and waits until it is.
#define AttachMemoryPool(base, pool, buffer, size)                                                             \
    do {                                                                                                       \
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);                                               \
        nn::audio::AcquireMemoryPool(&AudioSystem::GetInstance()->m_RendererConfig, (pool), (buffer), (size)); \
        nn::audio::RequestAttachMemoryPool(pool);                                                              \
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);                                             \
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);                                               \
        bool attached = nn::audio::IsMemoryPoolAttached(pool);                                                 \
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);                                             \
        while (!attached) {                                                                                    \
            (base)->Sleep(5);                                                                                  \
            nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);                                           \
            attached = nn::audio::IsMemoryPoolAttached(pool);                                                  \
            nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);                                         \
        }                                                                                                      \
    } while (0)

// Detaches an audio memory pool, waits until it is, and gives it back to the renderer.
#define DetachMemoryPool(base, pool)                                                         \
    do {                                                                                     \
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);                             \
        nn::audio::RequestDetachMemoryPool(pool);                                            \
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);                           \
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);                             \
        bool attached = nn::audio::IsMemoryPoolAttached(pool);                               \
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);                           \
        while (attached) {                                                                   \
            RenderWhileWaiting(base);                                                        \
            nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);                         \
            attached = nn::audio::IsMemoryPoolAttached(pool);                                \
            nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);                       \
        }                                                                                    \
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);                             \
        nn::audio::ReleaseMemoryPool(&AudioSystem::GetInstance()->m_RendererConfig, (pool)); \
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);                           \
    } while (0)

/** Where each channel of the circular buffer sink goes in an interleaved frame of six samples. */
const s32 s_OutputChannelOrder[6] = {0, 1, 4, 5, 2, 3};

/** `value` kept to the range of the mixed 15-bit samples. */
inline s32 ClampSample(s32 value) {
    if (value > 0x3ffe) {
        value = 0x3fff;
    }
    if (value < -0x3fff) {
        value = -0x4000;
    }
    return value;
}

}  // namespace

}  // namespace target
}  // namespace snd

namespace nn {
namespace atk {
namespace detail {
// The toolkit's switch for the capture of the final output. The name is a guess.
extern bool g_IsCaptureEnabled;
}  // namespace detail
}  // namespace atk
}  // namespace nn

namespace snd {
namespace target {

/** Makes sub mix `index`, which mixes `busCount` buses of `channelCount` channels into `receiver`, in a new buffer. */
void BaseNX::InitializeSubMix(s32 index, s32 busCount, s32 channelCount,
                              nn::atk::OutputReceiver* receiver) {
    size_t size = nn::atk::SubMix::GetRequiredMemorySize(
        busCount, channelCount, receiver->GetBusCount(), receiver->GetChannelCount());
    m_SubMixBuffers[index].reset(static_cast<u8*>(snd::Alloc(size, 4)));
    m_Listeners[index].Initialize(busCount, channelCount, receiver->GetBusCount(),
                                  receiver->GetChannelCount(), m_SubMixBuffers[index].get(), size);
}

/** Sets up the toolkit's sound system and the sub mixes. */
void BaseNX::InitializeSoundSystem() {
    nn::atk::SoundSystem::SoundSystemParam param;
    if (g_Proxy->IsAuxBusEnabled()) {
        param.enableSubMix = true;
        param.effectCountMax = g_Proxy->GetEffectCountMax();
        param.subMixChannelCount = g_Proxy->GetSubMixChannelCount();
        param.subMixCount = g_Proxy->GetSubMixCount();
        param.enableSubMixOutput = true;
    }
    param.soundThreadCoreNumber = g_Proxy->GetSoundThreadCoreNumber();
    param.taskThreadCoreNumber = g_Proxy->GetTaskThreadCoreNumber();
    param.soundThreadPriority = g_Proxy->GetSoundThreadPriority();
    param.taskThreadPriority = g_Proxy->GetTaskThreadPriority();
    param.soundThreadCommandQueueCount = g_Proxy->GetSoundThreadCommandQueueCount();
    param.taskThreadCommandQueueCount = g_Proxy->GetTaskThreadCommandQueueCount();
    param.taskThreadFsPriority = g_Proxy->GetTaskThreadFsPriority();
    param.rendererSampleRate = g_Proxy->GetRendererSampleRate();
    param.voiceCountMax = g_Proxy->GetVoiceCountMax();
    param.enableVoiceDrop = g_Proxy->IsVoiceDropEnabled();
    param.enableSoundThread = true;
    param.enableProfiler = false;
    // The sink feeds the back end's own audio output (and the debug capture); the renderer then
    // neither outputs to the device nor renders on its own.
    param.enableCircularBufferSink =
        g_Proxy->IsCircularBufferEnabled() ? true
        : g_Proxy->IsAudioOutEnabled()     ? ReadFlag(m_AudioOutFailed) == 0
                                           : false;
    param.enableRendererOutput =
        g_Proxy->IsRendererOutputEnabled() ? (g_Proxy->IsAudioOutEnabled() ? ReadFlag(m_AudioOutFailed) != 0 : true)
                                           : false;
    param.enableUserRendering = g_Proxy->IsAudioOutEnabled() ? ReadFlag(m_AudioOutFailed) == 0 : false;

    size_t size = nn::atk::SoundSystem::GetRequiredMemSize(param);
    m_SoundSystemBuffer.reset(static_cast<u8*>(snd::Alloc(size, 4)));
    nn::atk::SoundSystem::InitializeBufferSet buffers;
    buffers.workMem = m_SoundSystemBuffer.get();
    buffers.workMemSize = size;
    if (!nn::atk::SoundSystem::Initialize(param, buffers)) {
        m_Finalized = true;
    }
    if (g_Proxy->IsCaptureEnabled()) {
        nn::atk::detail::g_IsCaptureEnabled = true;
    }
    if (!g_Proxy->IsAuxBusEnabled() || m_Finalized) {
        return;
    }

    // The sub mixes by the layout the game asks for, all into the final mix.
    nn::atk::OutputReceiver* finalMix = AudioSystem::GetInstance()->GetFinalMix();
    switch (g_Proxy->GetSubMixBusCount()) {
    case 1: {
        nn::atk::SubMix& first = m_Listeners[0];
        InitializeSubMix(0, 4, 6, finalMix);
        InitializeSubMix(1, 4, 6, finalMix);
        ConnectSubMix(first, finalMix, 4);
        ConnectSubMix(m_Listeners[1], finalMix, 4);
        break;
    }
    case 2:
        InitializeSubMix(0, 12, 2, finalMix);
        ConnectSubMix(m_Listeners[0], finalMix, 12);
        break;
    case 3:
        InitializeSubMix(0, 6, 4, finalMix);
        ConnectSubMix(m_Listeners[0], finalMix, 6);
        break;
    case 9:
        g_Proxy->SetupSubMix();
        break;
    default:
        InitializeSubMix(0, 4, 6, finalMix);
        ConnectSubMix(m_Listeners[0], finalMix, 4);
        break;
    }
}

/**
 * Writes the `size` bytes of a sink buffer (blocks of each of the six channels' frames) as interleaved
 * samples of `outChannels` channels; returns the bytes written.
 */
static size_t InterleaveChannels(s16* out, const s16* sink, s32 size, s32 outChannels,
                                 size_t frameSamples) {
    size_t sampleCount = static_cast<size_t>(size) / 12;
    // The sink's sample `i` of channel `channel`.
    auto sinkSample = [&](size_t i, size_t channel) {
        size_t block = i / frameSamples;
        return sink[(block * 6 + channel) * frameSamples + i % frameSamples];
    };
    s32 channelOrder[6];
    channelOrder[0] = 0;
    channelOrder[1] = 1;
    channelOrder[2] = 4;
    channelOrder[3] = 5;
    channelOrder[4] = 2;
    channelOrder[5] = 3;
    size_t dataSize = 0;
    if (outChannels == 6) {
        for (s32 channel = 0; channel < 6; channel++) {
            for (size_t i = 0; i < sampleCount; i++) {
                out[i * 6 + channelOrder[channel]] = sinkSample(i, channel);
                dataSize += 2;
            }
        }
    } else {
        for (s32 channel = 0; channel < outChannels; channel++) {
            for (size_t i = 0; i < sampleCount; i++) {
                out[i * outChannels + channelOrder[channel]] = sinkSample(i, channel);
                dataSize += 2;
            }
        }
        // Fewer channels: the centre and the rear ones are mixed down into the front pair.
        for (s32 channel = outChannels; channel < 6; channel++) {
            size_t sinkChannel = channel;
            for (size_t i = 0; i < sampleCount; i++) {
                s16* frame = &out[i * outChannels];
                if (channel == 2) {
                    frame[0] = ClampSample(frame[0] + sinkSample(i, sinkChannel));
                } else if (channel == 3) {
                    frame[1] = ClampSample(frame[1] + sinkSample(i, sinkChannel));
                } else if (channel == 4) {
                    frame[0] = ClampSample(frame[0] + sinkSample(i, sinkChannel) / 2);
                    frame[1] = ClampSample(frame[1] + sinkSample(i, sinkChannel) / 2);
                }
            }
        }
    }
    return dataSize;
}

/**
 * The toolkit's sound frame callback while the back end drives the audio output itself: moves
 * the rendered samples from the circular buffer sink to the audio output.
 */
void BaseNX::OnSoundFrame(uintptr_t arg) {
    BaseNX* base = s_Instance;
    if (base->m_AudioOutStopping) {
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        nn::atk::SoundSystem::ExecuteRendering();
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
        return;
    }
    AudioSystem* audioSystem = AudioSystem::GetInstance();

    // Reads the rendered samples up to a buffer of six channels' frames, then renders the next
    // frame.
    s32 frameSampleCount = audioSystem->GetFrameSampleCount();
    s32 channelCount = base->m_AudioOutChannelCount;
    s32 frameBytes = frameSampleCount * channelCount * 2;
    s32 frames = 6 / channelCount;
    s32 used = base->m_SinkBufferUsed;
    s16* sink = reinterpret_cast<s16*>(base->m_SinkBuffer.get());
    base->m_SinkBufferUsed +=
        nn::atk::SoundSystem::ReadCircularBufferSink(&sink[used / 2], frameBytes * frames - used);
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    nn::atk::SoundSystem::ExecuteRendering();
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);

    s32 size = base->m_SinkBufferUsed;
    if (size < frameBytes * frames) {
        // Not a whole buffer yet: an idle output gets a frame of silence.
        if (!base->m_AudioOutFailed && nn::audio::GetAudioOutBufferCount(&base->m_AudioOut) == 0) {
            nn::audio::AudioOutBuffer* buffer = nn::audio::GetReleasedAudioOutBuffer(&base->m_AudioOut);
            if (buffer != nullptr) {
                size_t bufferSize = nn::audio::GetAudioOutBufferBufferSize(buffer);
                void* data = nn::audio::GetAudioOutBufferDataPointer(buffer);
                memset(data, 0, frameBytes);
                nn::audio::SetAudioOutBufferInfo(buffer, data, bufferSize, frameBytes);
                nn::audio::AppendAudioOutBuffer(&base->m_AudioOut, buffer);
            }
        }
        return;
    }

    // A whole buffer: the sink holds blocks of each channel's frame; the output takes the
    // samples interleaved.
    nn::audio::AudioOutBuffer* buffer = nullptr;
    while (buffer == nullptr && !base->m_AudioOutFailed) {
        buffer = nn::audio::GetReleasedAudioOutBuffer(&base->m_AudioOut);
        if (buffer != nullptr) {
            size_t bufferSize = nn::audio::GetAudioOutBufferBufferSize(buffer);
            s16* out = static_cast<s16*>(nn::audio::GetAudioOutBufferDataPointer(buffer));
            s16* sink = reinterpret_cast<s16*>(base->m_SinkBuffer.get());
            size_t dataSize = InterleaveChannels(out, sink, size, base->m_AudioOutChannelCount,
                                                 AudioSystem::GetInstance()->GetFrameSampleCount());
            nn::audio::SetAudioOutBufferInfo(buffer, out, bufferSize, dataSize);
            nn::audio::AppendAudioOutBuffer(&base->m_AudioOut, buffer);
        } else {
            nn::os::TimedWaitSystemEvent(base->m_AudioOutEvent.GetBase(),
                                         nn::TimeSpan::FromMilliSeconds(1));
        }
    }

    // Keeps the last samples sent for the capture, dropping the oldest.
    base->m_CaptureMutex.Lock();
    if (base->m_CaptureUsed + size > base->m_CaptureSize) {
        size_t excess = base->m_CaptureUsed + size - base->m_CaptureSize;
        // The two ranges can overlap, which memcpy does not promise to handle.
        memcpy(base->m_CaptureBuffer.get(), base->m_CaptureBuffer.get() + excess, base->m_CaptureUsed - excess);
        base->m_CaptureUsed -= excess;
    }
    memcpy(base->m_CaptureBuffer.get() + base->m_CaptureUsed, base->m_SinkBuffer.get(), size);
    base->m_CaptureUsed += size;
    base->m_CaptureMutex.Unlock();
    base->m_SinkBufferUsed = 0;
}

/** The thread that loads the sound groups ("SND_Load"). `arg` is the back end. */
void BaseNX::RunLoadThread(void* arg) {
    BaseNX* base = static_cast<BaseNX*>(arg);
    Group* group = base->m_Manager->m_Group;
    while (!base->m_LoadThreadExit) {
        group->Update();
        base->Sleep(16);
    }
}

/** The thread that runs the library's frames ("SND_Update"). `arg` is the back end. */
void BaseNX::RunUpdateThread(void* arg) {
    BaseNX* base = static_cast<BaseNX*>(arg);
    Manager* manager = base->m_Manager;
    s32 frameMicroSeconds = g_Proxy->GetFrameMicroSeconds();
    f32 frameMilliSeconds = g_Proxy->GetFrameMilliSeconds();
    nn::os::TimerEventType timer;
    nn::os::InitializeTimerEvent(&timer, nn::os::EventClearMode_AutoClear);
    // The microseconds of frames to run this time round.
    s32 budget = frameMicroSeconds;
    s64 frameMicroSeconds64 = frameMicroSeconds;
    s32 maxBudget = frameMicroSeconds * 10;
    while (!base->m_UpdateThreadExit) {
        nn::os::Tick start = nn::os::GetSystemTick();
        s32 skipped = 0;
        if (!manager->m_Finalized) {
            for (; budget > 0; budget -= frameMicroSeconds) {
                if (!manager->m_Mutex.TryLock()) {
                    // The game holds the manager: the frame is made up next time round.
                    skipped += frameMicroSeconds;
                    continue;
                }
                manager->UpdateParams(frameMilliSeconds);
                if (g_Proxy->IsSlotUpdateOnThread()) {
                    manager->UpdateSlots();
                }
                if (g_Proxy->IsObjectUpdateOnThread()) {
                    manager->UpdateObjects();
                }
                if (g_Proxy->IsApplyOnThread()) {
                    manager->Apply();
                    if (g_Target->IsArchiveOpen(0)) {
                        nn::atk::SoundThreadLock lock;
                        base->m_Archives[0].m_Player.Update();
                    }
                    if (g_Target->IsArchiveOpen(1)) {
                        nn::atk::SoundThreadLock lock;
                        base->m_Archives[1].m_Player.Update();
                    }
                }
                manager->m_Mutex.Unlock();
            }
        }
        nn::os::Tick elapsed = {nn::os::GetSystemTick().m_Value - start.m_Value};
        s64 remaining = frameMicroSeconds64 - nn::os::ConvertToTimeSpan(elapsed).m_NanoSeconds / 1000;
        if (remaining > 0) {
            s64 wait = g_Proxy->IsLateFrameSkipped() ? frameMicroSeconds : remaining;
            nn::os::StartOneShotTimerEvent(&timer, nn::TimeSpan::FromNanoSeconds(wait * 1000));
            nn::os::WaitTimerEvent(&timer);
        } else if (remaining < 0 && !g_Proxy->IsLateFrameSkipped()) {
            budget += remaining;
        }
        // Up to ten frames are caught up at once.
        skipped += frameMicroSeconds + budget;
        budget = skipped <= maxBudget ? skipped : frameMicroSeconds;
        if (budget > frameMicroSeconds) {
            g_Proxy->Print("#SoundLibrary : _sndUpdateThread usec times = %d\n",
                           budget / frameMicroSeconds);
        }
    }
    nn::os::FinalizeTimerEvent(&timer);
}

/** Makes room for all voices, listeners and actors that the game may use. */
BaseNX::BaseNX(Manager* owner)
    : Base(owner), m_ArchiveCount(0), m_FxMemoryPool(), m_DataMemoryPool(), m_LoadThreadExit(false), m_LoadThread(nullptr), m_UpdateThreadExit(false), m_UpdateThread(nullptr), m_AudioOutBuffers(), m_AudioOutParameter(), m_AudioOutFailed(false), m_AudioOut{}, m_AudioOutStopping(false), m_SinkBufferUsed(0), m_AudioOutChannelCount(6), m_CaptureSize(0), m_CaptureUsed(0), m_LastTick(0), m_FrameTime(0.0f), m_FrameCount(0.0f) {
    m_StartInfos.Setup(g_ProxyMem->GetVoiceCount());
    m_SoundHandles.Setup(static_cast<u16>(g_ProxyMem->GetVoiceCount() * 2));
    m_Sound3DListeners.Setup(g_ProxyMem->GetListenerCount());
    m_Sound3DActors.Setup(g_ProxyMem->GetActorCount());
    m_SoundVoices.Setup(g_ProxyMem->GetVoiceCount());
    m_Archives[0].m_Index = 0;
    m_Archives[1].m_Index = 1;
}

/** Stops the threads, takes everything down and frees the pools. */
BaseNX::~BaseNX() {
    Stop();
    Finalize();
    m_StartInfos.Finalize();
    m_SoundHandles.Finalize();
    m_Sound3DListeners.Finalize();
    m_Sound3DActors.Finalize();
    m_SoundVoices.Finalize();
}

/** Makes the back end for `owner`. */
BaseNX* BaseNX::Create(Manager* owner) {
    s_Instance = new (snd::Alloc(sizeof(BaseNX), 0x20)) BaseNX(owner);
    return s_Instance;
}

/** Destroys the back end. */
void BaseNX::Destroy() {
    s_Instance->~BaseNX();
    snd::Free(s_Instance);
    s_Instance = nullptr;
}

/**
 * Opens the audio output and sets up the sound system, the sound heap and the memory for the
 * effects and the wave data.
 */
void BaseNX::Initialize() {
    if (m_Initialized) {
        return;
    }
    if (g_Proxy->IsAudioOutEnabled()) {
        // Six channels if the output takes them, else two.
        m_AudioOutChannelCount = 6;
        nn::audio::InitializeAudioOutParameter(&m_AudioOutParameter);
        m_AudioOutParameter.sampleRate = g_Proxy->GetRendererSampleRate();
        m_AudioOutParameter.channelCount = m_AudioOutChannelCount;
        if (nn::audio::OpenDefaultAudioOut(&m_AudioOut, &m_AudioOutEvent, m_AudioOutParameter)
                .IsFailure()) {
            nn::audio::CloseAudioOut(&m_AudioOut);
            m_AudioOutChannelCount = 2;
            nn::audio::InitializeAudioOutParameter(&m_AudioOutParameter);
            m_AudioOutParameter.sampleRate = g_Proxy->GetRendererSampleRate();
            m_AudioOutParameter.channelCount = m_AudioOutChannelCount;
            nn::Result result =
                nn::audio::OpenDefaultAudioOut(&m_AudioOut, &m_AudioOutEvent, m_AudioOutParameter);
            bool failed = result.IsFailure();
            m_AudioOutFailed = failed;
            if (failed) {
                nn::audio::CloseAudioOut(&m_AudioOut);
            }
        }
    }
    InitializeSoundSystem();
    if (m_Finalized) {
        return;
    }

    m_SoundHeapBuffer.reset(static_cast<u8*>(snd::Alloc(g_Proxy->GetSoundHeapSize(), 0x1000)));
    m_SoundHeap.Create(m_SoundHeapBuffer.get(), g_Proxy->GetSoundHeapSize());

    // The effects' and the data's memory, each in an audio memory pool.
    size_t fxSize = (g_Proxy->GetMemoryPoolSize() + 0xfff) & ~static_cast<size_t>(0xfff);
    m_FxHeapBuffer.reset(static_cast<u8*>(snd::Alloc(fxSize, 0x1000)));
    AttachMemoryPool(this, &m_FxMemoryPool, m_FxHeapBuffer.get(), fxSize);
    m_FxHeap.Initialize(m_FxHeapBuffer.get(), fxSize);
    size_t dataSize = (g_Proxy->GetDataHeapSize() + 0xfff) & ~static_cast<size_t>(0xfff);
    m_DataHeapBuffer.reset(static_cast<u8*>(snd::Alloc(dataSize, 0x1000)));
    AttachMemoryPool(this, &m_DataMemoryPool, m_DataHeapBuffer.get(), dataSize);
    m_DataHeap.Initialize(m_DataHeapBuffer.get(), dataSize);

    nn::atk::SoundSystem::SetPlayerHeapLoadFailedCallback(OnPlayerHeapLoadFailed);
    m_Initialized = true;
}

/** Reports a wave file a player heap could not load. */
void BaseNX::OnPlayerHeapLoadFailed(s32 error, u32* id) {
    // Errors 1001 and 1002: a wave file could not be loaded.
    if (static_cast<u32>(error - 1001) < 2) {
        const char* label = s_Instance->m_Archives[0].GetSoundArchive()->GetItemLabel(*id);
        g_Proxy->PrintError("#SoundLibrary error : Failed to PlayerHeap ... WaveFileLoadFailed : %s\n", label);
    }
}

/**
 * Starts the audio output, if the library feeds it itself, and the threads that load the groups
 * and run the frames.
 */
void BaseNX::Start() {
    if (!m_Initialized) {
        return;
    }
    if (g_Proxy->IsAudioOutEnabled() && !m_AudioOutFailed) {
        // Three buffers of one frame of six channels of 16-bit samples, silent to begin with.
        u32 frameSamples = AudioSystem::GetInstance()->GetFrameSampleCount();
        s32 dataSize = frameSamples * 12;
        s32 bufferSize = (dataSize + 0xfff) & 0xfffff000;
        for (s32 i = 0; i < 3; i++) {
            void* data = AllocFxBuffer(bufferSize, 0x1000);
            memset(data, 0, bufferSize);
            nn::audio::SetAudioOutBufferInfo(&m_AudioOutBuffers[i], data, bufferSize, dataSize);
            nn::audio::AppendAudioOutBuffer(&m_AudioOut, &m_AudioOutBuffers[i]);
        }
        m_SinkBuffer.reset(static_cast<u8*>(
            snd::Alloc(nn::atk::SoundSystem::GetCircularBufferSinkBufferSize(), 0x20)));
        m_CaptureSize = nn::atk::SoundSystem::GetCircularBufferSinkBufferSize();
        m_CaptureBuffer.reset(static_cast<u8*>(snd::Alloc(m_CaptureSize, 0x20)));
        {
            nn::atk::SoundThreadLock lock;
            nn::atk::SoundSystem::SetSoundFrameUserCallback(OnSoundFrame, 0);
            OnSoundFrame(0);
        }
        nn::audio::StartAudioOut(&m_AudioOut);
    }
    if (g_Proxy->IsLoadThreadEnabled()) {
        m_LoadThreadExit = false;
        m_LoadThread =
            static_cast<nn::os::ThreadType*>(snd::Alloc(sizeof(nn::os::ThreadType), 0x1000));
        m_LoadThreadStack.reset(static_cast<u8*>(snd::Alloc(0x10000, 0x1000)));
        nn::os::CreateThread(m_LoadThread, RunLoadThread, this, m_LoadThreadStack.get(), 0x10000,
                             g_Proxy->GetLoadThreadPriority(), g_Proxy->GetLoadThreadCoreNumber());
        nn::os::SetThreadName(m_LoadThread, "SND_Load");
        nn::os::StartThread(m_LoadThread);
    }
    if (g_Proxy->IsUpdateThreadEnabled()) {
        m_UpdateThreadExit = false;
        m_UpdateThread =
            static_cast<nn::os::ThreadType*>(snd::Alloc(sizeof(nn::os::ThreadType), 0x1000));
        m_UpdateThreadStack.reset(static_cast<u8*>(snd::Alloc(0x10000, 0x1000)));
        nn::os::CreateThread(m_UpdateThread, RunUpdateThread, this, m_UpdateThreadStack.get(),
                             0x10000, g_Proxy->GetUpdateThreadPriority(),
                             g_Proxy->GetUpdateThreadCoreNumber());
        nn::os::SetThreadName(m_UpdateThread, "SND_Update");
        nn::os::StartThread(m_UpdateThread);
    }
    s32 mode = g_Proxy->GetInitialOutputMode();
    AudioSystem::GetInstance()->SetOutputMode(mode, 0);
    m_LastTick = nn::os::GetSystemTick().m_Value;
}

/** Stops the threads and the audio output, after the loads still under way. */
void BaseNX::Stop() {
    if (!m_Initialized) {
        return;
    }
    if (g_Proxy->IsLoadThreadEnabled() && m_LoadThread != nullptr) {
        m_LoadThreadExit = true;
        nn::os::WaitThread(m_LoadThread);
        nn::os::DestroyThread(m_LoadThread);
        snd::Free(m_LoadThread);
        m_LoadThread = nullptr;
        m_LoadThreadStack.reset(nullptr);
        // Finishes the loads the thread left.
        while (!m_Manager->m_Group->IsDone()) {
            m_Manager->m_Group->Update();
        }
    }
    if (g_Proxy->IsUpdateThreadEnabled() && m_UpdateThread != nullptr) {
        m_UpdateThreadExit = true;
        nn::os::WaitThread(m_UpdateThread);
        nn::os::DestroyThread(m_UpdateThread);
        snd::Free(m_UpdateThread);
        m_UpdateThread = nullptr;
        m_UpdateThreadStack.reset(nullptr);
    }
}

/** Takes the sound system and its memory down. */
void BaseNX::Finalize() {
    if (!m_Initialized) {
        return;
    }
    AudioSystem::GetInstance()->StopRenderer();
    nn::atk::SoundSystem::StopCircularBufferSink();
    if (g_Proxy->IsAudioOutEnabled() && !m_AudioOutFailed) {
        {
            nn::atk::SoundThreadLock lock;
            m_AudioOutStopping = true;
        }
        // Drains the sink, then takes the audio output down.
        u32 frameSamples = AudioSystem::GetInstance()->GetFrameSampleCount();
        while (nn::atk::SoundSystem::ReadCircularBufferSink(m_SinkBuffer.get(),
                                                            static_cast<s32>(frameSamples * 12)) !=
               0) {
        }
        m_CaptureBuffer.reset();
        m_SinkBuffer.reset(nullptr);
        nn::audio::StopAudioOut(&m_AudioOut);
        while (nn::audio::GetReleasedAudioOutBuffer(&m_AudioOut) != nullptr) {
        }
        nn::audio::CloseAudioOut(&m_AudioOut);
        nn::os::DestroySystemEvent(m_AudioOutEvent.GetBase());
        for (s32 i = 0; i < 3; i++) {
            FreeFxBuffer(nn::audio::GetAudioOutBufferDataPointer(&m_AudioOutBuffers[i]));
        }
    }

    DetachMemoryPool(this, &m_DataMemoryPool);
    m_DataHeapBuffer.reset(nullptr);
    m_DataHeap.Finalize();
    DetachMemoryPool(this, &m_FxMemoryPool);
    m_FxHeapBuffer.reset(nullptr);
    m_FxHeap.Finalize();
    m_SoundHeap.Destroy();

    if (g_Proxy->IsAuxBusEnabled()) {
        for (s32 i = 0; i < g_Proxy->GetSubMixCount(); i++) {
            while (!m_Listeners[i].IsFinalizable()) {
                RenderWhileWaiting(this);
            }
            m_Listeners[i].Finalize();
        }
    }
    if (g_Proxy->IsAudioOutEnabled() && !m_AudioOutFailed) {
        nn::atk::SoundThreadLock lock;
        nn::atk::SoundSystem::SetSoundFrameUserCallback(nullptr, 0);
    }
    nn::atk::SoundSystem::Finalize();
    m_SoundHeapBuffer.reset();
    m_SoundSystemBuffer.reset();
    if (g_Proxy->IsAuxBusEnabled()) {
        for (s32 i = 0; i < g_Proxy->GetSubMixCount(); i++) {
            m_SubMixBuffers[i].reset(nullptr);
        }
    }
    m_Initialized = false;
}

/** The frame's work for the sounds of the archives, when no thread of its own does it. */
void BaseNX::Update() {
    if (!m_Initialized) {
        return;
    }
    if (!m_Manager->m_Finalized) {
        if (!g_Proxy->IsLoadThreadEnabled()) {
            m_Manager->m_Group->Update();
        }
        if (!g_Proxy->IsUpdateThreadEnabled()) {
            m_Manager->UpdateParams(GetFrameTime());
        }
        if (!g_Proxy->IsSlotUpdateOnThread()) {
            m_Manager->UpdateSlots();
        }
        if (!g_Proxy->IsUpdateThreadEnabled() || !g_Proxy->IsObjectUpdateOnThread()) {
            m_Manager->UpdateObjects();
        }
    }
    if (g_Proxy->IsUpdateThreadEnabled() && g_Proxy->IsApplyOnThread()) {
        return;
    }
    m_Manager->m_Mutex.Lock();
    m_Manager->Apply();
    for (f32 frames = GetFrameCount(); frames > 0.0f; frames -= 1.0f) {
        if (g_Target->IsArchiveOpen(0)) {
            m_Archives[0].m_Player.Update();
        }
        if (g_Target->IsArchiveOpen(1)) {
            m_Archives[1].m_Player.Update();
        }
    }
    m_Manager->m_Mutex.Unlock();
}

/** Waits `msec` milliseconds. */
void BaseNX::Sleep(s32 msec) {
    nn::os::TimerEventType timer;
    nn::os::InitializeTimerEvent(&timer, nn::os::EventClearMode_AutoClear);
    nn::os::StartOneShotTimerEvent(&timer, nn::TimeSpan::FromMilliSeconds(msec));
    nn::os::WaitTimerEvent(&timer);
    nn::os::FinalizeTimerEvent(&timer);
}

/** Measures the time since the last frame. */
void BaseNX::UpdateFrameTime() {
    s32 frameMicroSeconds = g_Proxy->GetFrameMicroSeconds();
    u64 last = m_LastTick;
    m_LastTick = nn::os::GetSystemTick().m_Value;
    nn::os::Tick elapsed = {static_cast<int64_t>(m_LastTick - last)};
    s64 nanoSeconds = nn::os::ConvertToTimeSpan(elapsed).m_NanoSeconds;
    s64 microSeconds = nanoSeconds / 1000;
    if (microSeconds > 1000000) {
        microSeconds = frameMicroSeconds;
    }
    f32 time = static_cast<f32>(microSeconds) / 1000.0f + s_FrameRemainder;
    f32 frameTime = static_cast<f32>(static_cast<s32>(time / 16.667f + 0.5f)) * 16.667f;
    s_FrameRemainder = time - frameTime;
    m_FrameTime = frameTime;
    m_FrameCount = frameTime / 16.666666f;
}

/** The milliseconds since the last frame. */
f32 BaseNX::GetFrameTime() const {
    return m_FrameTime;
}

/** How many frames of sound the time since the last frame makes. */
f32 BaseNX::GetFrameCount() const {
    return m_FrameCount;
}

/**
 * The list called `name` in the sound data, by asking the game for it. `archive`, `addon` and
 * `category` pick one of the voice lists.
 */
const void* BaseNX::FindDataList(const char* name, const void* archive, const void* addon, const void* category) {
    const void* list;
    if (strcmp(name, "snd::data::s_slotDataList") == 0) {
        list = g_Proxy->GetSlotDataList();
        return list != nullptr ? list : &data::s_DefaultSlotData;
    }
    if (strcmp(name, "snd::data::s_settingData") == 0) {
        list = g_Proxy->GetSettingData();
        return list != nullptr ? list : &data::s_DefaultSettingData;
    }
    if (strcmp(name, "snd::data::s_categoryData") == 0) {
        list = g_Proxy->GetCategoryData();
        return list != nullptr ? list : &data::s_DefaultCategoryData;
    }
    if (strcmp(name, "snd::data::s_voiceDataList") == 0) {
        return g_Proxy->GetVoiceDataList(archive, addon, static_cast<const char*>(category));
    }
    if (strcmp(name, "snd::data::s_seqVoiceDataList") == 0) {
        return g_Proxy->GetSeqVoiceDataList(archive, addon, static_cast<const char*>(category));
    }
    if (strcmp(name, "snd::data::s_finalMixDataList") == 0) {
        return g_Proxy->GetFinalMixDataList();
    }
    if (strcmp(name, "snd::data::s_surroundDataList") == 0) {
        return g_Proxy->GetSurroundDataList();
    }
    if (strcmp(name, "snd::data::s_effectDataList") == 0) {
        return g_Proxy->GetEffectDataList();
    }
    if (strcmp(name, "snd::data::s_auxBusDataList") == 0) {
        return g_Proxy->GetAuxBusDataList();
    }
    if (strcmp(name, "snd::data::s_fadeDataList") == 0) {
        return g_Proxy->GetFadeDataList();
    }
    if (strcmp(name, "snd::data::s_vibrationDataList") == 0) {
        return g_Proxy->GetVibrationDataList();
    }
    if (strcmp(name, "snd::data::s_vibrationGroupDataList") == 0) {
        return g_Proxy->GetVibrationGroupDataList();
    }
    if (strcmp(name, "snd::data::s_replaceFlagDataList") == 0) {
        list = g_Proxy->GetReplaceFlagDataList();
        return list != nullptr ? list : &data::s_DefaultReplaceFlagData;
    }
    if (strcmp(name, "snd::data::s_defineDataList") == 0) {
        return g_Proxy->GetDefineDataList();
    }
    if (strcmp(name, "snd::data::s_eventFlagDataList") == 0) {
        return g_Proxy->GetEventFlagDataList();
    }
    if (strcmp(name, "snd::data::s_eventDataList") == 0) {
        return g_Proxy->GetEventDataList();
    }
    if (strcmp(name, "snd::data::s_triggerDataList") == 0) {
        return g_Proxy->GetTriggerDataList();
    }
    if (strcmp(name, "snd::data::s_triggerSetDataList") == 0) {
        return g_Proxy->GetTriggerSetDataList();
    }
    if (strcmp(name, "snd::data::s_actionDataList") == 0) {
        return g_Proxy->GetActionDataList();
    }
    if (strcmp(name, "snd::data::s_actionSetDataList") == 0) {
        return g_Proxy->GetActionSetDataList();
    }
    return nullptr;
}

/**
 * Sets up an archive's player, data manager and 3D managers on `soundArchive`, and with the
 * first archive the toolkit pools and the output volumes.
 */
void BaseNX::SetupArchive(Archive* archive, nn::atk::SoundArchive* soundArchive) {
    size_t size = archive->m_DataManager.GetRequiredMemSize(soundArchive);
    void* buffer = ReplaceBuffer(archive->m_DataManagerBuffer, size, 8);
    archive->m_DataManager.Initialize(soundArchive, buffer, size);

    for (s32 i = 0; i < 2; i++) {
        nn::atk::Sound3DManager& manager = archive->m_Sound3DManagers[i];
        size = manager.GetRequiredMemSize(soundArchive);
        buffer = ReplaceBuffer(archive->m_Sound3DBuffers[i], size, 4);
        manager.Initialize(soundArchive, buffer, size);
        manager.m_MaxPriorityReduction = 32;
        manager.m_PanRange = 1.0f;
        manager.m_SonicVelocity = 340.0f / 60.0f;
        manager.SetBiquadFilterType(0);
    }

    size_t streamCacheSize = nn::atk::SoundArchivePlayer::GetRequiredStreamCacheSize(
        soundArchive, g_Proxy->GetStreamBufferKiloBytes() << 10);
    ReplaceBuffer(archive->m_SetupBuffer, streamCacheSize, 0x40);

    s32 streamCount = archive->m_Player.GetRequiredStreamBufferTimes(soundArchive);
    if (streamCount < g_Proxy->GetStreamCountMin()) {
        streamCount = g_Proxy->GetStreamCountMin();
    }
    size_t streamSize = archive->m_Player.GetRequiredStreamBufferSize(soundArchive) * streamCount;
    archive->m_StreamBuffer = AllocFxBuffer(streamSize, 0);
    size_t userParamSize = nn::atk::SoundArchivePlayer::GetRequiredUserParamSize(soundArchive);
    archive->m_CacheBuffer = AllocFxBuffer(userParamSize, 0);

    {
        nn::atk::SoundArchivePlayer::InitializeParam param;
        param.soundArchive = soundArchive;
        param.soundDataManager = &archive->m_DataManager;
        param.streamBuffer = archive->m_StreamBuffer;
        param.streamBufferSize = streamSize;
        param.streamCacheBuffer = archive->m_SetupBuffer.get();
        param.streamCacheBufferSize = streamCacheSize;
        param.addonSoundArchiveCount = g_Proxy->GetAddonArchiveCount();
        param.isEnableCache = false;
        param.userParamBuffer = archive->m_CacheBuffer;
        param.userParamBufferSize = userParamSize;
        size_t workSize = nn::atk::SoundArchivePlayer::GetRequiredWorkSize(param);
        void* work = ReplaceBuffer(archive->m_PlayerBuffer, workSize, 0x1000);
        param.setupBuffer = work;
        param.setupBufferSize = workSize;
        memset(work, 0, workSize);
        archive->m_Player.Initialize(param);
    }

    if (m_ArchiveCount == 1) {
        if (g_Proxy->GetOpusDecoderCount() > 0) {
            size_t poolSize = nn::atk::detail::driver::OpusDecoderManager::GetRequiredMemSize(
                g_Proxy->GetOpusDecoderCount());
            m_PoolBuffers[0].reset(static_cast<u8*>(snd::Alloc(poolSize, 0x20)));
            void* pool = m_PoolBuffers[0].get();
            nn::atk::detail::driver::OpusDecoderManager::Initialize(pool, poolSize,
                                                                    g_Proxy->GetOpusDecoderCount());
        }
        if (g_Proxy->GetHardwareOpusDecoderCount() > 0) {
            size_t poolSize = nn::atk::detail::driver::HardwareOpusDecoderManager::GetRequiredMemSize(
                g_Proxy->GetHardwareOpusDecoderCount());
            m_PoolBuffers[1].reset(static_cast<u8*>(snd::Alloc(poolSize, 0x20)));
            void* pool = m_PoolBuffers[1].get();
            nn::atk::detail::driver::HardwareOpusDecoderManager::Initialize(
                pool, poolSize, g_Proxy->GetHardwareOpusDecoderCount());
        }
        AudioSystem::GetInstance()->SetMasterVolume(1.0f, 0);
        nn::audio::AudioDeviceName names[8];
        s32 count = nn::audio::ListAudioDeviceName(names, 8);
        for (s32 i = 0; i < count; i++) {
            f32* volume;
            if (strcmp(names[i].name, "AudioTvOutput") == 0) {
                volume = &m_Manager->m_Setting.tvVolume;
            } else if (strcmp(names[i].name, "AudioStereoJackOutput") == 0) {
                volume = &m_Manager->m_Setting.headphoneVolume;
            } else if (strcmp(names[i].name, "AudioBuiltInSpeakerOutput") == 0) {
                volume = &m_Manager->m_Setting.speakerVolume;
            } else if (strcmp(names[i].name, "AudioUsbDeviceOutput") == 0) {
                volume = &m_Manager->m_Setting.usbVolume;
            } else {
                volume = &m_Manager->m_Setting.tvVolume;
            }
            nn::audio::SetAudioDeviceOutputVolume(&names[i], *volume);
        }
    }

    archive->m_Hook.m_Archive = archive->m_Index;
    archive->m_Hook.m_AddonName = nullptr;
    AttachParametersHook(&archive->m_Hook);
}

/** Puts a hook, which changes the start parameters of sounds, on the archive it names. */
void BaseNX::AttachParametersHook(SoundArchiveParametersHook* hook) {
    nn::os::LockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
    FindSoundArchive(m_Archives[hook->m_Archive], hook->m_AddonName)->m_ParametersHook = hook;
    nn::os::UnlockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
}

/**
 * Opens the sound archive `info`, a file in the sound directory, and adds it as `path`. `content`
 * says that it comes with the game and is not a user file.
 */
void BaseNX::AddArchive(const void* info, const char* path, bool content) {
    if (m_Finalized) {
        return;
    }
    const char* name = path != nullptr ? path : "noname";
    s32 index = m_Archives[0].m_IsOpen ? 1 : 0;
    bool* open = m_Archives[0].m_IsOpen ? &m_Archives[1].m_IsOpen : &m_Archives[0].m_IsOpen;
    Archive& archive = m_Archives[index];
    m_ArchiveCount++;
    *open = true;
    strcpy(archive.m_Name, name);
    archive.m_UseMemoryArchive = false;
    Sprintf(s_PathBuffer, sizeof(s_PathBuffer), "%s%s", g_Proxy->GetSoundDirectory(),
            static_cast<const char*>(info));
    archive.m_FsArchive.m_IsUserFile = !content;
    archive.m_FsArchive.Open(s_PathBuffer);
    size_t headerSize = archive.m_FsArchive.GetHeaderSize();
    archive.m_FsArchive.LoadHeader(ReplaceBuffer(archive.m_HeaderBuffer, headerSize, 0x40), headerSize);
    size_t labelSize = archive.m_FsArchive.GetLabelStringDataSize();
    void* label = snd::Alloc(labelSize, 0x40);
    archive.m_LabelBuffer.reset(static_cast<u8*>(label));
    archive.m_FsArchive.LoadLabelStringData(archive.m_LabelBuffer.get(), labelSize);
    SetupArchive(&archive, &archive.m_FsArchive);
}

/** Adds the sound archive in memory at `id` as `name`. */
void BaseNX::OpenArchive(s32* id, const char* name) {
    if (m_Finalized) {
        return;
    }
    const char* label = name != nullptr ? name : "noname";
    Archive* archive = nullptr;
    s32 index = -1;
    bool* open = &m_Archives[0].m_IsOpen;
    if (!*open) {
        index = 0;
    } else {
        open = &m_Archives[1].m_IsOpen;
        if (!*open) {
            index = 1;
        }
    }
    // BUG: with both records open this goes on with a null record.
    if (index >= 0) {
        archive = &m_Archives[index];
        m_ArchiveCount++;
        *open = true;
        strcpy(archive->m_Name, label);
    }
    archive->m_UseMemoryArchive = true;
    archive->m_MemoryArchive.Initialize(id);
    FreeBuffer(archive->m_HeaderBuffer);
    FreeBuffer(archive->m_LabelBuffer);
    SetupArchive(archive, &archive->m_MemoryArchive);
}

/** Closes the archive `name` and frees its memory. */
void BaseNX::RemoveArchive(const char* name) {
    if (m_Finalized) {
        return;
    }
    const char* label = name != nullptr ? name : "noname";
    Archive* archive = nullptr;
    for (s32 i = 0; i < 2; i++) {
        if (m_Archives[i].m_IsOpen && strcmp(m_Archives[i].m_Name, label) == 0) {
            archive = &m_Archives[i];
            break;
        }
    }
    DetachParametersHook(&archive->m_Hook);
    if (m_ArchiveCount == 1) {
        if (g_Proxy->GetOpusDecoderCount() > 0) {
            nn::atk::detail::driver::OpusDecoderManager::Finalize();
        }
        if (g_Proxy->GetHardwareOpusDecoderCount() > 0) {
            nn::atk::detail::driver::HardwareOpusDecoderManager::Finalize();
        }
    }
    archive->m_Player.Finalize();
    archive->m_Sound3DManagers[0].Finalize();
    archive->m_Sound3DManagers[1].Finalize();
    archive->m_DataManager.Finalize();
    if (!archive->m_UseMemoryArchive) {
        archive->m_FsArchive.Close();
    } else {
        archive->m_MemoryArchive.Finalize();
    }
    if (m_ArchiveCount == 1) {
        if (g_Proxy->GetOpusDecoderCount() > 0 && m_PoolBuffers[0].get() != nullptr) {
            m_PoolBuffers[0].reset(nullptr);
        }
        if (g_Proxy->GetHardwareOpusDecoderCount() > 0 && m_PoolBuffers[1].get() != nullptr) {
            m_PoolBuffers[1].reset(nullptr);
        }
    }
    if (archive->m_Sound3DBuffers[0].get() != nullptr) {
        FreeBuffer(archive->m_Sound3DBuffers[0]);
    }
    if (archive->m_Sound3DBuffers[1].get() != nullptr) {
        FreeBuffer(archive->m_Sound3DBuffers[1]);
    }
    if (archive->m_PlayerBuffer.get() != nullptr) {
        FreeBuffer(archive->m_PlayerBuffer);
    }
    if (archive->m_CacheBuffer != nullptr) {
        FreeFxBuffer(archive->m_CacheBuffer);
        archive->m_CacheBuffer = nullptr;
    }
    if (archive->m_SetupBuffer.get() != nullptr) {
        FreeBuffer(archive->m_SetupBuffer);
    }
    if (archive->m_StreamBuffer != nullptr) {
        FreeFxBuffer(archive->m_StreamBuffer);
        archive->m_StreamBuffer = nullptr;
    }
    if (archive->m_DataManagerBuffer.get() != nullptr) {
        FreeBuffer(archive->m_DataManagerBuffer);
    }
    if (archive->m_LabelBuffer.get() != nullptr) {
        FreeBuffer(archive->m_LabelBuffer);
    }
    if (archive->m_HeaderBuffer.get() != nullptr) {
        FreeBuffer(archive->m_HeaderBuffer);
    }
    if (m_Archives[0].m_IsOpen && strcmp(m_Archives[0].m_Name, label) == 0) {
        m_Archives[0].m_IsOpen = false;
        m_ArchiveCount--;
    } else if (m_Archives[1].m_IsOpen && strcmp(m_Archives[1].m_Name, label) == 0) {
        m_Archives[1].m_IsOpen = false;
        m_ArchiveCount--;
    }
}

/** Takes the hook that changes the start parameters of sounds off its archive. */
void BaseNX::DetachParametersHook(SoundArchiveParametersHook* hook) {
    nn::os::LockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
    FindSoundArchive(m_Archives[hook->m_Archive], hook->m_AddonName)->m_ParametersHook = nullptr;
    nn::os::UnlockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
}

/** Adds the archive `data` to the archive `name`, for example with the sounds of one language. */
void BaseNX::AddAddonArchive(const char* name, const void* data, size_t size, const char* path) {
    const char* label = name != nullptr ? name : "noname";
    Archive* archive;
    if (m_Archives[0].m_IsOpen && strcmp(m_Archives[0].m_Name, label) == 0) {
        archive = &m_Archives[0];
    } else if (m_Archives[1].m_IsOpen && strcmp(m_Archives[1].m_Name, label) == 0) {
        archive = &m_Archives[1];
    } else {
        return;
    }
    s32 i;
    for (i = 0; i < 8; i++) {
        if (!archive->m_Addons[i].m_IsOpen) {
            archive->m_Addons[i].m_IsOpen = true;
            break;
        }
    }
    if (i == 8) {
        return;
    }
    Archive::Addon& addon = archive->m_Addons[i];
    strcpy(addon.m_Name, path);
    void* copy = AllocDataBuffer(size, 0);
    addon.m_Data.reset(static_cast<u8*>(copy));
    memcpy(addon.m_Data.get(), data, size);
    addon.m_Archive.Initialize(addon.m_Data.get());
    addon.m_Archive.SetExternalFileRoot("content:/");
    size_t managerSize = addon.m_DataManager.GetRequiredMemSize(&addon.m_Archive);
    void* buffer = ReplaceBuffer(addon.m_DataManagerBuffer, managerSize, 8);
    addon.m_DataManager.Initialize(&addon.m_Archive, buffer, managerSize);
    archive->m_Player.AddAddonSoundArchive(path, &addon.m_Archive, &addon.m_DataManager);
    addon.m_Hook.m_AddonName = addon.m_Name;
    addon.m_Hook.m_Archive = archive->m_Index;
    AttachParametersHook(&addon.m_Hook);
}

/** Takes an added archive out of the archive `name` and frees it. */
void BaseNX::RemoveAddonArchive(const char* name, const char* addonName) {
    const char* label = name != nullptr ? name : "noname";
    Archive* archive;
    if (m_Archives[0].m_IsOpen && strcmp(m_Archives[0].m_Name, label) == 0) {
        archive = &m_Archives[0];
    } else if (m_Archives[1].m_IsOpen && strcmp(m_Archives[1].m_Name, label) == 0) {
        archive = &m_Archives[1];
    } else {
        return;
    }
    s32 i;
    for (i = 0; i < 8; i++) {
        if (archive->m_Addons[i].m_IsOpen && strcmp(archive->m_Addons[i].m_Name, addonName) == 0) {
            archive->m_Addons[i].m_IsOpen = false;
            break;
        }
    }
    if (i == 8) {
        return;
    }
    Archive::Addon& addon = archive->m_Addons[i];
    DetachParametersHook(&addon.m_Hook);
    archive->m_Player.RemoveAddonSoundArchive(&addon.m_Archive);
    addon.m_DataManager.Finalize();
    snd::Free(addon.m_DataManagerBuffer.get());
    FreeBuffer(addon.m_DataManagerBuffer);
    addon.m_Archive.Finalize();
    FreeDataBuffer(addon.m_Data.get());
    FreeBuffer(addon.m_Data);
}

/** The id of the item `name`, -1 if there is none. */
s32 BaseNX::GetItemId(const char* name) {
    if (m_Finalized) {
        return -1;
    }
    nn::os::LockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
    s32 id = m_Archives[0].GetSoundArchive()->GetItemId(name);
    nn::os::UnlockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
    return id;
}

/** The id of the item `name`, its archive and, for an added archive, that one's record; -1 if there is none. */
s32 BaseNX::GetItemIdArchive(const char* name, s32* archive, void** data) {
    *archive = 0;
    *data = nullptr;
    if (m_Finalized) {
        return -1;
    }
    nn::os::LockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
    s32 id = -1;
    // The second archive goes first: its items hide the first's.
    for (s32 a = 1; a >= 0; a--) {
        Archive* record = nullptr;
        if (m_Archives[a].m_IsOpen) {
            record = &m_Archives[a];
        }
        if (record == nullptr) {
            continue;
        }
        for (s32 i = 0; i < g_Proxy->GetAddonArchiveCount(); i++) {
            Archive::Addon& addon = record->m_Addons[i];
            if (addon.m_IsOpen && (id = addon.m_Archive.GetItemId(name)) != -1) {
                *archive = record->m_Index;
                *data = &addon;
                nn::os::UnlockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
                return id;
            }
        }
        id = record->GetSoundArchive()->GetItemId(name);
        if (id != -1) {
            *archive = record->m_Index;
            break;
        }
    }
    nn::os::UnlockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
    return id;
}

/** Where the file of an item is in memory, null if it is not. */
void* BaseNX::GetFileAddress(u32 id, s32 archive) {
    nn::atk::SoundThreadLock lock;
    Archive& record = m_Archives[archive];
    record.GetSoundArchive()->GetSoundType(id);
    u32 fileId = record.GetSoundArchive()->GetItemFileId(id);
    nn::atk::SoundArchive::FileInfo info;
    record.GetSoundArchive()->detail_ReadFileInfo(fileId, &info);
    return const_cast<void*>(info.address);
}

/** Whether an item is a streamed sound. */
bool BaseNX::IsStreamSound(u32 id, s32 archive, const char* addon) {
    nn::atk::SoundThreadLock lock;
    return FindSoundArchive(m_Archives[archive], addon)->GetSoundType(id) == nn::atk::SoundType_Stream;
}

/** Whether an item is a streamed sound whose file is in memory. */
bool BaseNX::IsLoaded(u32 id, s32 archive) {
    if (!IsStreamSound(id, archive, nullptr)) {
        return false;
    }
    Archive& record = m_Archives[archive];
    u32 fileId = record.GetSoundArchive()->GetItemFileId(id);
    nn::atk::SoundArchive::FileInfo info;
    record.GetSoundArchive()->detail_ReadFileInfo(fileId, &info);
    return info.address != nullptr;
}

/** Marks the present level of the sound heap, for LoadHeapLevel. */
s32 BaseNX::GetHeapLevel() {
    return m_SoundHeap.SaveState();
}

/** Frees everything loaded since the level was marked. */
void BaseNX::LoadHeapLevel(s32 level) {
    m_SoundHeap.LoadState(level);
}

/** Loads the data of an item into the sound heap, unless it is loaded. */
void BaseNX::LoadData(u32 id, s32 archive) {
    nn::atk::SoundDataManager& manager = m_Archives[archive].m_DataManager;
    if (!manager.IsDataLoaded(id, 0xffffffff)) {
        manager.nn::atk::SoundArchiveLoader::LoadData(id, &m_SoundHeap, 0xffffffff, 0);
    }
}

/** Has an archive use the files in the sound group at `data`. */
bool BaseNX::AddGroupFile(const void* data, size_t size, s32 archive) {
    return m_Archives[archive].m_DataManager.SetFileAddressInGroupFile(data, size);
}

/** Has an archive forget the files in the sound group at `data`. */
void BaseNX::RemoveGroupFile(const void* data, size_t size, s32 archive) {
    m_Archives[archive].m_DataManager.ClearFileAddressInGroupFile(data, size);
}

/** Allocates memory for an effect. */
void* BaseNX::AllocFxBuffer(size_t size, size_t alignment) {
    if (alignment == 0) {
        alignment = 0x1000;
    }
    m_FxHeap.GetAllocatableSize();
    return m_FxHeap.Allocate(size, alignment);
}

/** Allocates memory for an effect and copies `data` into it. */
void* BaseNX::AllocFxBuffer(const void* data, size_t size, size_t alignment) {
    if (alignment == 0) {
        alignment = 0x1000;
    }
    m_FxHeap.GetAllocatableSize();
    void* buffer = m_FxHeap.Allocate(size, alignment);
    memcpy(buffer, data, size);
    return buffer;
}

/** Frees memory of an effect. */
void BaseNX::FreeFxBuffer(void* buffer) {
    m_FxHeap.Free(buffer);
}

/** Allocates memory for wave data. */
void* BaseNX::AllocDataBuffer(size_t size, size_t alignment) {
    if (alignment == 0) {
        alignment = 0x1000;
    }
    m_DataHeap.GetAllocatableSize();
    return m_DataHeap.Allocate(size, alignment);
}

/** Allocates memory for wave data and copies `data` into it. */
void* BaseNX::AllocDataBuffer(const void* data, size_t size, size_t alignment) {
    if (alignment == 0) {
        alignment = 0x1000;
    }
    m_DataHeap.GetAllocatableSize();
    void* buffer = m_DataHeap.Allocate(size, alignment);
    memcpy(buffer, data, size);
    return buffer;
}

/** Frees memory of wave data. */
void BaseNX::FreeDataBuffer(void* buffer) {
    m_DataHeap.Free(buffer);
}

namespace {
/** Destroys `obj` and gives its slot back. */
template <typename Pool, typename T>
inline void FreeSlot(Pool& pool, T* obj) {
    obj->~T();
    auto& list = pool.m_List;
    nn::os::LockMutex(&list.m_Mutex);
    u16 index = list.IndexOf(obj);
    u16 used = list.m_Used;
    used--;
    list.m_Used = used;
    list.m_Indices[used] = index;
    nn::os::UnlockMutex(&list.m_Mutex);
}
}  // namespace

/** Takes start parameters for a sound from the pool. */
StartInfo* BaseNX::CreateStartInfo() {
    return m_StartInfos.Alloc();
}

/** Gives start parameters back to the pool. */
void BaseNX::DestroyStartInfo(StartInfo* info) {
    FreeSlot(m_StartInfos, static_cast<StartInfoNX*>(info));
}

/** Takes a sound handle from the pool. */
SoundHandle* BaseNX::CreateSoundHandle() {
    return m_SoundHandles.Alloc();
}

/** Gives a sound handle back to the pool. */
void BaseNX::DestroySoundHandle(SoundHandle* handle) {
    FreeSlot(m_SoundHandles, static_cast<SoundHandleNX*>(handle));
}

/** Makes a listener for listener group `index` of an archive. */
Sound3DListener* BaseNX::CreateSound3DListener(s32 archive, s32 index) {
    return m_Sound3DListeners.Alloc(archive, index);
}

/** Destroys a listener. */
void BaseNX::DestroySound3DListener(Sound3DListener* listener) {
    FreeSlot(m_Sound3DListeners, static_cast<Sound3DListenerNX*>(listener));
}

/** Makes an actor for listener group `index` of an archive. */
Sound3DActor* BaseNX::CreateSound3DActor(s32 archive, s32 index) {
    return m_Sound3DActors.Alloc(archive, index);
}

/** Destroys an actor. */
void BaseNX::DestroySound3DActor(Sound3DActor* actor) {
    FreeSlot(m_Sound3DActors, static_cast<Sound3DActorNX*>(actor));
}

/** Takes a voice for raw samples from the pool. */
SoundVoice* BaseNX::CreateSoundVoice() {
    return m_SoundVoices.Alloc();
}

/** Gives a voice for raw samples back to the pool. */
void BaseNX::DestroySoundVoice(SoundVoice* voice) {
    FreeSlot(m_SoundVoices, static_cast<SoundVoiceNX*>(voice));
}

/**
 * Sets what works out volume and pan from the positions, for listener group `index` of an archive.
 */
void BaseNX::SetSound3DEngine(Sound3DEngine* engine, s32 archive, s32 index) {
    m_Archives[archive].m_Sound3DManagers[index].SetEngine(static_cast<Sound3DEngineNX*>(engine)->m_Engine);
}

/** Keeps the toolkit's sound thread out, for changes that belong together. */
void BaseNX::LockSoundThread() {
    nn::os::LockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
}

/** Lets the toolkit's sound thread in again. */
void BaseNX::UnlockSoundThread() {
    nn::os::UnlockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
}

/** How far away from the listener the sound `name` can be heard, 0 if there is none. */
f32 BaseNX::GetMaxDistance(const char* name) {
    f32 distance = 0.0f;
    if (m_Finalized) {
        return distance;
    }
    nn::os::LockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
    s32 archive;
    void* addon;
    u32 id = GetItemIdArchive(name, &archive, &addon);
    if (id != 0xffffffff) {
        nn::atk::SoundArchive::SoundInfo info;
        FindSoundArchive(m_Archives[archive], static_cast<const char*>(addon))->ReadSoundInfo(&info, id);
        nn::atk::SoundArchive::Sound3DInfo info3d;
        FindSoundArchive(m_Archives[archive], static_cast<const char*>(addon))->ReadSound3DInfo(&info3d, id);
        if (info3d.decayRatio == 1.0f) {
            distance = 999999.0f;
        } else {
            distance = m_Manager->GetListenerHandle(-1).Get<Listener>()->GetInteriorSize();
            f32 step = m_Manager->GetListenerHandle(-1).Get<Listener>()->GetUnitDistance();
            f32 total = 0.0f;
            f32 level = 1.0f;
            if (info3d.decayCurve == 1) {
                do {
                    level *= info3d.decayRatio;
                    total += step;
                } while (!(level < 0.01f));
            } else {
                do {
                    level -= 1.0f - info3d.decayRatio;
                    total += step;
                } while (!(level < 0.01f));
            }
            distance += total;
        }
    }
    nn::os::UnlockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
    return distance;
}

/** The volume the sound `voice` would have at a place. */
f32 BaseNX::GetVolumeAt(const char* voice, f32 x, f32 y, f32 z) {
    nn::os::LockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
    data::VoiceInfo* info;
    const data::VoiceData* voiceData = data::FindVoiceData(voice, &info);
    s32 archive;
    void* addon;
    u32 id = GetItemIdArchive(voiceData->soundLabel, &archive, &addon);
    f32 level = 0.0f;
    if (id != 0xffffffff) {
        nn::atk::SoundArchive::SoundInfo info;
        FindSoundArchive(m_Archives[archive], static_cast<const char*>(addon))->ReadSoundInfo(&info, id);
        nn::atk::SoundArchive::Sound3DInfo info3d;
        FindSoundArchive(m_Archives[archive], static_cast<const char*>(addon))->ReadSound3DInfo(&info3d, id);
        level = 1.0f;
        if (info3d.decayRatio != 1.0f) {
            f32 lx, ly, lz;
            m_Manager->GetListenerHandle(-1).Get<Listener>()->GetPos(lx, ly, lz);
            f32 distance = fnd::Distance(lx, ly, lz, x, y, z);
            f32 reached = m_Manager->GetListenerHandle(-1).Get<Listener>()->GetInteriorSize();
            f32 step = m_Manager->GetListenerHandle(-1).Get<Listener>()->GetUnitDistance();
            // How loud the sound still is at that distance, one unit distance a step.
            if (!(distance < reached)) {
                if (info3d.decayCurve == 1) {
                    while (true) {
                        reached += step;
                        level *= info3d.decayRatio;
                        if (distance <= reached) {
                            break;
                        }
                        if (level < 0.01f) {
                            level = 0.0f;
                            break;
                        }
                    }
                } else {
                    while (true) {
                        reached += step;
                        level -= 1.0f - info3d.decayRatio;
                        if (distance <= reached) {
                            break;
                        }
                        if (level < 0.01f) {
                            level = 0.0f;
                            break;
                        }
                    }
                }
            }
        }
    }
    nn::os::UnlockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
    return level;
}

/** Sets the speed of sound for the Doppler effect. */
void BaseNX::SetSonicVelocity(f32 velocity, s32 archive, s32 index) {
    nn::os::LockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
    m_Archives[archive].m_Sound3DManagers[index].m_SonicVelocity = velocity;
    nn::os::UnlockMutex(&nn::atk::detail::driver::SoundThread::GetInstance()->m_Mutex);
}

namespace {

/** The toolkit's part of `info`. */
const nn::atk::SoundStartable::StartInfo* GetToolkitStartInfo(StartInfo* info) {
    return reinterpret_cast<const nn::atk::SoundStartable::StartInfo*>(&static_cast<StartInfoNX*>(info)->m_Flags);
}

}  // namespace

/** Starts a prepared sound. Returns the toolkit's result, 0 for success. */
s32 BaseNX::StartSound(SoundHandleNX* handle) {
    nn::atk::SoundThreadLock lock;
    if (GetActiveVoiceCount() < g_Proxy->GetPlayLimit() ||
        IsStreamSound(handle->m_SoundId, handle->m_Archive, handle->m_AddonName)) {
        return m_Archives[handle->m_Archive].m_Player.StartSound(&handle->m_Handle, handle->m_SoundId,
                                                                 handle->m_AddonName, nullptr);
    }
    // As many sounds as allowed play already; only streams may still start.
    return 0x80;
}

/** Holds a sound for this frame: it stops once it is no longer held. */
s32 BaseNX::HoldSound(SoundHandleNX* handle) {
    nn::atk::SoundThreadLock lock;
    if (GetActiveVoiceCount() < g_Proxy->GetPlayLimit() ||
        IsStreamSound(handle->m_SoundId, handle->m_Archive, handle->m_AddonName)) {
        return m_Archives[handle->m_Archive].m_Player.HoldSound(&handle->m_Handle, handle->m_SoundId,
                                                                handle->m_AddonName, nullptr);
    }
    // As many sounds as allowed play already; only streams may still start.
    return 0x80;
}

/** Loads and prepares a sound without starting it. Returns the toolkit's result, 0 for success. */
s32 BaseNX::PrepareSound(SoundHandleNX* handle, StartInfo* info, Voice* voice) {
    (void)voice;
    nn::atk::SoundThreadLock lock;
    if (GetActiveVoiceCount() < g_Proxy->GetPlayLimit() ||
        IsStreamSound(handle->m_SoundId, handle->m_Archive, handle->m_AddonName)) {
        return m_Archives[handle->m_Archive].m_Player.PrepareSound(&handle->m_Handle, handle->m_SoundId,
                                                                   handle->m_AddonName,
                                                                   GetToolkitStartInfo(info));
    }
    // As many sounds as allowed play already; only streams may still start.
    return 0x80;
}

namespace {

/** `value` within [lo, hi]. */
inline f32 ClampParam(f32 value, f32 lo, f32 hi) {
    f32 result = value;
    if (value < lo) {
        result = lo;
    } else if (value > hi) {
        result = hi;
    }
    return result;
}

/** A pan within [-2, 2]; 0 for one that is not a number. */
inline f32 ClampPan(f32 pan) {
    if (pan != pan) {
        pan = 0.0f;
    } else {
        pan = ClampParam(pan, -2.0f, 2.0f);
    }
    return pan;
}

/** A volume within [0, 128]; 0 for one that is not a number. */
inline f32 ClampVolume(f32 volume) {
    f32 result = 0.0f;
    if (volume >= 0.0f) {
        result = volume;
        if (volume > 128.0f) {
            result = 128.0f;
        }
    }
    return result;
}

/**
 * Sends the voice to bus `bus` if its sub mix has that many: the aux buses (1-3) through the fx
 * sends, the rest directly.
 */
inline void SetBusSend(nn::atk::SoundHandle& handle, s32 busCount, s32 bus, f32 send) {
    if (bus >= busCount) {
        return;
    }
    if (bus <= 3) {
        handle.SetFxSend(bus - 1, send);
    } else {
        handle.SetSend(bus, send);
    }
}

/** The toolkit's biquad filter type of each of the voice's types. */
inline s32 GetBiquadFilterType(u32 type) {
    switch (type) {
    case 0:
        return -1;
    case 1:
        return 1;
    case 2:
        return 2;
    case 3:
        return 3;
    case 4:
        return 4;
    case 5:
        return 5;
    default:
        return 0;
    }
}

}  // namespace

/**
 * Sends a voice's parameters to its toolkit sound: the volume (by the audio output), pan, pitch,
 * filters, the mix of a fixed voice and the sends to the aux and sub mix buses, which the voice's
 * switches redirect.
 */
void BaseNX::UpdateVoice(Voice* voice) {
    SoundHandleNX* sound = static_cast<SoundHandleNX*>(voice->m_Sound);
    nn::atk::SoundThreadLock lock;
    nn::atk::SoundHandle& handle = sound->m_Handle;
    if (!handle.IsAttachedSound()) {
        return;
    }
    {
        nn::atk::SoundParamCalculationValues values;
        handle.CalculateSoundParamCalculationValues(&values);
        voice->m_CurrentVolume = values.volume * values.output.volume;
    }

    Manager* manager = m_Manager;
    s32 output = g_Proxy->GetTvOutputMode();
    bool secondOutput = g_Proxy->IsHeadphoneOutput();
    f32 vol;
    if (output == TV_OUTPUT_TELEVISION) {
        vol = manager->m_Setting.outputVolumes[0] * voice->CalcOutputVolume0();
    } else {
        vol = manager->m_Setting.outputVolumes[1] * voice->CalcOutputVolume1();
    }
    vol = ClampVolume(vol);
    if (secondOutput) {
        s32 multiply = g_Proxy->IsHeadphoneVolumeCombined();
        f32 vol2 = manager->m_Setting.outputVolumes[2] * voice->CalcOutputVolume2();
        if (multiply) {
            vol *= ClampVolume(vol2);
        } else {
            vol = ClampVolume(vol2);
        }
    }
    vol = ClampVolume(vol * voice->CalcVolume());
    f32 pan = ClampPan(voice->CalcPan());
    f32 span = ClampPan(voice->CalcSpan());

    // The pitch as a frequency ratio, between the semitones of the table.
    f32 semitones = voice->CalcPitch() * 12.0f;
    s32 whole = static_cast<s32>(semitones);
    if (whole < -84) {
        whole = -84;
    }
    if (whole > 84) {
        whole = 84;
    }
    f32 frac = semitones - static_cast<f32>(static_cast<s32>(semitones));
    s32 index = whole + 84;
    f32 pitch;
    if (frac > 0.0f) {
        s32 next = whole > 83 ? 168 : whole + 85;
        pitch = g_SemitoneRatios[index] + frac * (g_SemitoneRatios[next] - g_SemitoneRatios[index]);
    } else {
        s32 previous = whole < -83 ? 0 : whole + 83;
        pitch = g_SemitoneRatios[index] + frac * (g_SemitoneRatios[index] - g_SemitoneRatios[previous]);
    }

    u32 biquadType = voice->GetBiquadType();
    f32 lpf = ClampParam(voice->CalcLpf(), 0.0f, 1.0f);
    f32 biquad = ClampParam(voice->CalcBiquad(), 0.0f, 1.0f);
    // The sends: the main bus, the aux buses A-C (1-3) and the sub mix buses A-H (4-11).
    f32 mainSend = ClampParam(voice->CalcOutputScale(), 0.0f, 1.0f);
    f32 auxA = ClampParam(voice->CalcSendAuxA(), 0.0f, 1.0f);
    f32 auxB = ClampParam(voice->CalcSendAuxB(), 0.0f, 1.0f);
    f32 auxC = ClampParam(voice->CalcSendAuxC(), 0.0f, 1.0f);
    f32 subMixA = ClampParam(voice->CalcSubMixSendA(), 0.0f, 1.0f);
    f32 subMixB = ClampParam(voice->CalcSubMixSendB(), 0.0f, 1.0f);
    f32 subMixC = ClampParam(voice->CalcSubMixSendC(), 0.0f, 1.0f);
    f32 subMixD = ClampParam(voice->CalcSubMixSendD(), 0.0f, 1.0f);
    f32 subMixE = ClampParam(voice->CalcSubMixSendE(), 0.0f, 1.0f);
    f32 subMixF = ClampParam(voice->CalcSubMixSendF(), 0.0f, 1.0f);
    f32 subMixG = ClampParam(voice->CalcSubMixSendG(), 0.0f, 1.0f);
    f32 subMixH = ClampParam(voice->CalcSubMixSendH(), 0.0f, 1.0f);

    // The buses and channels of the voice's sub mix.
    s32 busCount;
    s32 channelCount;
    if (g_Proxy->IsAuxBusEnabled()) {
        nn::atk::SubMix& subMix = m_Listeners[voice->m_ListenerIndex];
        busCount = subMix.GetBusCount();
        channelCount = subMix.GetChannelCount();
    } else {
        busCount = 4;
        channelCount = 6;
    }

    handle.SetVolume(vol, 0);
    handle.SetPan(pan);
    handle.SetSurroundPan(span);
    handle.SetPitch(pitch);
    if (sound->m_Lpf != lpf) {
        sound->m_Lpf = lpf;
        if (!(lpf > 0.0f)) {
            handle.SetLpfFreq(0.0f);
        } else {
            handle.SetLpfFreq(-lpf);
        }
    }
    if (sound->m_Biquad != biquad || sound->m_BiquadType != biquadType) {
        sound->m_Biquad = biquad;
        sound->m_BiquadType = biquadType;
        if (biquad > 0.0f) {
            handle.SetBiquadFilter(GetBiquadFilterType(biquadType), biquad);
        } else {
            handle.SetBiquadFilter(-1, 0.0f);
        }
    }

    // A voice with its own channel volumes mixes them into the sub mix.
    if (voice->IsUseMixVolume() && g_Proxy->IsAuxBusEnabled()) {
        nn::atk::OutputBusMixVolume mix;
        mix.SetChannelCount(channelCount);
        for (s32 i = 0; i < 8; i++) {
            mix.SetChannelVolume(i, voice->GetMixVolume(i));
        }
        handle.SetOutputBusMixVolumeEnabled(0, 0, true);
        handle.SetOutputBusMixVolume(0, 0, mix);
        return;
    }
    // A voice without a position plays from the centre speaker.
    if (voice->IsFixedPosition()) {
        nn::atk::MixParameter center;
        center.fC = 1.0f;
        handle.SetMixMode(1);
        handle.SetOutputMixParameter(0, center);
        return;
    }
    handle.SetMixMode(0);

    // A switch sends the voice to one bus at full and, while on, takes it off the main bus; a
    // fixed switch keeps that routing while off. Switches 0-2 are the aux buses, 3 and 4 the
    // first two sub mix buses.
    if ((voice->m_Switches[0].m_Fixed || voice->IsSwitch0()) && busCount > 3) {
        if (m_Switches[0] || voice->IsSwitch0()) {
            handle.SetMainSend(-1.0f);
            handle.SetFxSend(1, auxB);
            handle.SetFxSend(2, auxC);
            SetBusSend(handle, busCount, 4, subMixA);
            SetBusSend(handle, busCount, 5, subMixB);
        } else {
            handle.SetMainSend(mainSend);
            handle.SetFxSend(1, auxB);
            handle.SetFxSend(2, auxC);
            SetBusSend(handle, busCount, 4, subMixA);
            SetBusSend(handle, busCount, 5, subMixB);
        }
        handle.SetFxSend(0, 1.0f);
    } else if ((voice->m_Switches[1].m_Fixed || voice->IsSwitch1()) && busCount > 3) {
        if (m_Switches[1] || voice->IsSwitch1()) {
            handle.SetMainSend(-1.0f);
            handle.SetFxSend(0, auxA);
            handle.SetFxSend(2, auxC);
            SetBusSend(handle, busCount, 4, 0.0f);
            SetBusSend(handle, busCount, 5, 0.0f);
        } else {
            handle.SetMainSend(mainSend);
            handle.SetFxSend(0, auxA);
            handle.SetFxSend(2, auxC);
            SetBusSend(handle, busCount, 4, subMixA);
            SetBusSend(handle, busCount, 5, subMixB);
        }
        handle.SetFxSend(1, 1.0f);
    } else if ((voice->m_Switches[2].m_Fixed || voice->IsSwitch2()) && busCount > 3) {
        if (voice->IsSwitch2()) {
            handle.SetMainSend(-1.0f);
            handle.SetFxSend(0, auxA);
            handle.SetFxSend(1, auxB);
            SetBusSend(handle, busCount, 4, 0.0f);
            SetBusSend(handle, busCount, 5, 0.0f);
        } else {
            handle.SetMainSend(mainSend);
            handle.SetFxSend(0, auxA);
            handle.SetFxSend(1, auxB);
            SetBusSend(handle, busCount, 4, subMixA);
            SetBusSend(handle, busCount, 5, subMixB);
        }
        handle.SetFxSend(2, 1.0f);
    } else if ((voice->m_Switches[3].m_Fixed || voice->IsSwitch3()) && busCount > 4) {
        if (m_Switches[3] || voice->IsSwitch3()) {
            handle.SetMainSend(-1.0f);
            handle.SetFxSend(0, auxA);
            handle.SetFxSend(1, auxB);
            handle.SetFxSend(2, auxC);
            SetBusSend(handle, busCount, 5, 0.0f);
        } else {
            handle.SetMainSend(mainSend);
            handle.SetFxSend(0, auxA);
            handle.SetFxSend(1, auxB);
            handle.SetFxSend(2, auxC);
            SetBusSend(handle, busCount, 5, subMixB);
        }
        handle.SetSend(4, 1.0f);
    } else if ((voice->m_Switches[4].m_Fixed || voice->IsSwitch4()) && busCount > 5) {
        if (m_Switches[4] || voice->IsSwitch4()) {
            handle.SetMainSend(-1.0f);
            handle.SetFxSend(0, auxA);
            handle.SetFxSend(1, auxB);
            handle.SetFxSend(2, auxC);
            handle.SetSend(4, 0.0f);
        } else {
            handle.SetMainSend(mainSend);
            handle.SetFxSend(0, auxA);
            handle.SetFxSend(1, auxB);
            handle.SetFxSend(2, auxC);
            handle.SetSend(4, subMixA);
        }
        handle.SetSend(5, 1.0f);
    } else {
        // Every bus the sub mix has: the aux buses through the fx sends, the rest directly.
        handle.SetMainSend(mainSend);
        if (busCount <= 1) {
            return;
        }
        handle.SetFxSend(0, auxA);
        if (busCount <= 2) {
            return;
        }
        handle.SetFxSend(1, auxB);
        if (busCount <= 3) {
            return;
        }
        handle.SetFxSend(2, auxC);
        if (busCount <= 4) {
            return;
        }
        handle.SetSend(4, subMixA);
        if (busCount <= 5) {
            return;
        }
        handle.SetSend(5, subMixB);
        if (busCount <= 6) {
            return;
        }
        handle.SetSend(6, subMixC);
        if (busCount <= 7) {
            return;
        }
        handle.SetSend(7, subMixD);
        if (busCount <= 8) {
            return;
        }
        handle.SetSend(8, subMixE);
        if (busCount <= 9) {
            return;
        }
        handle.SetSend(9, subMixF);
        if (busCount <= 10) {
            return;
        }
        handle.SetSend(10, subMixG);
        if (busCount <= 11) {
            return;
        }
        handle.SetSend(11, subMixH);
    }
}

// The effects: each Create makes the back end's class for one, named `name`, in memory of its own, and each
// Destroy takes it back.

/** Makes a reverb called `name`. */
fx::FxReverb* BaseNX::CreateFxReverb(const char* name, s32 type, const fx::ReverbParam* param) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxReverbNX(manager, name, type, param);
}

/** Destroys a reverb. */
void BaseNX::DestroyFxReverb(fx::FxReverb* fx) {
    fnd::Delete(fx);
}

/** Makes a reverb called `name` that the processor computes. */
fx::FxCpuReverb* BaseNX::CreateFxCpuReverb(const char* name, s32 type, const fx::ReverbParam* param, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8f0, 0x20)) FxCpuReverbNX(manager, name, type, param, option);
}

/** Destroys a reverb that the processor computes. */
void BaseNX::DestroyFxCpuReverb(fx::FxCpuReverb* fx) {
    fnd::Delete(fx);
}

/** Makes an I3DL2 reverb called `name`. */
fx::FxI3dl2Reverb* BaseNX::CreateFxI3dl2Reverb(const char* name, s32 type, const fx::I3dl2ReverbParam* param) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxI3dl2ReverbNX(manager, name, type, param);
}

/** Destroys an I3DL2 reverb. */
void BaseNX::DestroyFxI3dl2Reverb(fx::FxI3dl2Reverb* fx) {
    fnd::Delete(fx);
}

/** Makes an I3DL2 reverb called `name` that the processor computes. */
fx::FxCpuI3dl2Reverb* BaseNX::CreateFxCpuI3dl2Reverb(const char* name, s32 type, const fx::I3dl2ReverbParam* param, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8f0, 0x20)) FxCpuI3dl2ReverbNX(manager, name, type, param, option);
}

/** Destroys an I3DL2 reverb that the processor computes. */
void BaseNX::DestroyFxCpuI3dl2Reverb(fx::FxCpuI3dl2Reverb* fx) {
    fnd::Delete(fx);
}

/** Makes a delay called `name`. */
fx::FxDelay* BaseNX::CreateFxDelay(const char* name, s32 type, const fx::DelayParam* param) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxDelayNX(manager, name, type, param);
}

/** Destroys a delay. */
void BaseNX::DestroyFxDelay(fx::FxDelay* fx) {
    fnd::Delete(fx);
}

/** Makes a delay called `name` that the processor computes. */
fx::FxCpuDelay* BaseNX::CreateFxCpuDelay(const char* name, s32 type, const fx::DelayParam* param, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8f0, 0x20)) FxCpuDelayNX(manager, name, type, param, option);
}

/** Destroys a delay that the processor computes. */
void BaseNX::DestroyFxCpuDelay(fx::FxCpuDelay* fx) {
    fnd::Delete(fx);
}

/** Makes a limiter called `name` that the processor computes. */
fx::FxCpuLimiter* BaseNX::CreateFxCpuLimiter(const char* name, s32 type, const fx::LimiterParam* param, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8f0, 0x20)) FxCpuLimiterNX(manager, name, type, param, option);
}

/** Destroys a limiter that the processor computes. */
void BaseNX::DestroyFxCpuLimiter(fx::FxCpuLimiter* fx) {
    fnd::Delete(fx);
}

/** Makes a light limiter called `name`. */
fx::FxLightLimiter* BaseNX::CreateFxLightLimiter(const char* name, s32 type, const fx::LightLimiterParam* param) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxLightLimiterNX(manager, name, type, param);
}

/** Destroys a light limiter. */
void BaseNX::DestroyFxLightLimiter(fx::FxLightLimiter* fx) {
    fnd::Delete(fx);
}

/** Makes a light limiter called `name` that the processor computes. */
fx::FxCpuLightLimiter* BaseNX::CreateFxCpuLightLimiter(const char* name, s32 type, const fx::LightLimiterParam* param, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8f0, 0x20)) FxCpuLightLimiterNX(manager, name, type, param, option);
}

/** Destroys a light limiter that the processor computes. */
void BaseNX::DestroyFxCpuLightLimiter(fx::FxCpuLightLimiter* fx) {
    fnd::Delete(fx);
}

/** Makes a compressor called `name`. */
fx::FxCompressor* BaseNX::CreateFxCompressor(const char* name, s32 type, const fx::CompressorParam* param) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxCompressorNX(manager, name, type, param);
}

/** Destroys a compressor. */
void BaseNX::DestroyFxCompressor(fx::FxCompressor* fx) {
    fnd::Delete(fx);
}

/** Makes a frequency analysis called `name` that drives the equaliser `eq`. */
fx::FxFFT* BaseNX::CreateFxFFT(const char* name, Handle eq, s32 type, s32 option) {
    Manager* manager = m_Manager;
    Handle eqCopy = eq;
    return new (snd::Alloc(0xaf0, 0x20)) FxFFTNX(manager, name, eqCopy, type, option);
}

/** Makes a frequency analysis called `name` that drives two equalisers. */
fx::FxFFT* BaseNX::CreateFxFFT(const char* name, Handle eq, Handle eq2, s32 type, s32 option) {
    Manager* manager = m_Manager;
    Handle eqCopy = eq;
    Handle eq2Copy = eq2;
    return new (snd::Alloc(0xaf0, 0x20)) FxFFTNX(manager, name, eqCopy, eq2Copy, type, option);
}

/** Destroys a frequency analysis. */
void BaseNX::DestroyFxFFT(fx::FxFFT* fx) {
    fnd::Delete(fx);
}

/** Makes an equaliser called `name`. */
fx::FxEQ* BaseNX::CreateFxEQ(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x928, 0x20)) FxEQNX(manager, name, type, option);
}

/** Destroys an equaliser. */
void BaseNX::DestroyFxEQ(fx::FxEQ* fx) {
    fnd::Delete(fx);
}

/** Makes a mid-side filter called `name`. */
fx::FxMS* BaseNX::CreateFxMS(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e8, 0x20)) FxMSNX(manager, name, type, option);
}

/** Destroys a mid-side filter. */
void BaseNX::DestroyFxMS(fx::FxMS* fx) {
    fnd::Delete(fx);
}

/** Makes the control called `name` of the mid-side effect `handle`. */
fx::FxMSCtrl* BaseNX::CreateFxMSCtrl(const char* name, Handle handle, s32 type, s32 option) {
    Manager* manager = m_Manager;
    Handle copy = handle;
    return new (snd::Alloc(0x8f8, 0x20)) FxMSCtrlNX(manager, name, copy, type, option);
}

/** Destroys a mid-side control. */
void BaseNX::DestroyFxMSCtrl(fx::FxMSCtrl* fx) {
    fnd::Delete(fx);
}

/** Makes a mid-side equaliser called `name`. */
fx::FxMSEQ* BaseNX::CreateFxMSEQ(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e8, 0x20)) FxMSEQNX(manager, name, type, option);
}

/** Destroys a mid-side equaliser. */
void BaseNX::DestroyFxMSEQ(fx::FxMSEQ* fx) {
    fnd::Delete(fx);
}

/** Makes a spectrum meter called `name`. */
fx::FxSpectrum* BaseNX::CreateFxSpectrum(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0xcc8, 0x20)) FxSpectrumNX(manager, name, type, option);
}

/** Destroys a spectrum meter. */
void BaseNX::DestroyFxSpectrum(fx::FxSpectrum* fx) {
    fnd::Delete(fx);
}

/** Makes a vibration analyser called `name`. */
fx::FxVib* BaseNX::CreateFxVib(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxVibNX(manager, name, type, option);
}

/** Destroys a vibration analyser. */
void BaseNX::DestroyFxVib(fx::FxVib* fx) {
    fnd::Delete(fx);
}

/** Makes the filter effect of the final mix, called `name`. */
fx::FxFinalMix* BaseNX::CreateFxFinalMix(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxFinalMixNX(manager, name, type, option);
}

/** Destroys the filter effect of the final mix. */
void BaseNX::DestroyFxFinalMix(fx::FxFinalMix* fx) {
    fnd::Delete(fx);
}

/** Makes a muting effect called `name`. */
fx::FxMute* BaseNX::CreateFxMute(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxMuteNX(manager, name, type, option);
}

/** Destroys a muting effect. */
void BaseNX::DestroyFxMute(fx::FxMute* fx) {
    fnd::Delete(fx);
}

/** Makes an empty effect called `name`. */
fx::FxNone* BaseNX::CreateFxNone(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxNoneNX(manager, name, type, option);
}

/** Destroys an empty effect. */
void BaseNX::DestroyFxNone(fx::FxNone* fx) {
    fnd::Delete(fx);
}

/** Makes a surround mix called `name`. */
fx::FxSurround* BaseNX::CreateFxSurround(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxSurroundNX(manager, name, type, option);
}

/** Destroys a surround mix. */
void BaseNX::DestroyFxSurround(fx::FxSurround* fx) {
    fnd::Delete(fx);
}

/** Makes a low-frequency effect called `name`. */
fx::FxLFE* BaseNX::CreateFxLFE(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxLFENX(manager, name, type, option);
}

/** Destroys a low-frequency effect. */
void BaseNX::DestroyFxLFE(fx::FxLFE* fx) {
    fnd::Delete(fx);
}

/** Makes a simple limiter called `name`. */
fx::FxSimpleLimiter* BaseNX::CreateFxSimpleLimiter(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxSimpleLimiterNX(manager, name, type, option);
}

/** Destroys a simple limiter. */
void BaseNX::DestroyFxSimpleLimiter(fx::FxSimpleLimiter* fx) {
    fnd::Delete(fx);
}

/** Makes a waveform recorder called `name`. */
fx::FxWaveform* BaseNX::CreateFxWaveform(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxWaveformNX(manager, name, type, option);
}

/** Destroys a waveform recorder. */
void BaseNX::DestroyFxWaveform(fx::FxWaveform* fx) {
    fnd::Delete(fx);
}

/** Makes a bridge called `name` for `count` effects. */
fx::FxMultiBridge* BaseNX::CreateFxMultiBridge(const char* name, s32 type, s32 option, s32 count) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x910, 0x20)) FxMultiBridgeNX(manager, name, type, option, count);
}

/** Destroys a bridge. */
void BaseNX::DestroyFxMultiBridge(fx::FxMultiBridge* fx) {
    fnd::Delete(fx);
}

/** Makes a speaker filter called `name`. */
fx::FxSpeaker* BaseNX::CreateFxSpeaker(const char* name, s32 type, s32 option) {
    Manager* manager = m_Manager;
    return new (snd::Alloc(0x8e0, 0x20)) FxSpeakerNX(manager, name, type, option);
}

/** Destroys a speaker filter. */
void BaseNX::DestroyFxSpeaker(fx::FxSpeaker* fx) {
    fnd::Delete(fx);
}
/** Puts an effect at the end of a bus. */
void BaseNX::AppendEffect(s32 bus, fx::FxBase* fx, s32 subMix) {
    if (!g_Proxy->IsAuxBusEnabled()) {
        if (static_cast<FxBase*>(fx->GetTarget())->m_Effect.get() != nullptr) {
            nn::atk::SoundSystem::AppendEffect(bus, static_cast<FxBase*>(fx->GetTarget())->m_Effect.get(),
                                               fx->m_Work, fx->m_WorkSize);
        } else if (static_cast<FxBase*>(fx->GetTarget())->m_Aux.get() != nullptr) {
            nn::atk::SoundSystem::AppendEffect(bus, static_cast<FxBase*>(fx->GetTarget())->m_Aux.get(),
                                               fx->m_Work, fx->m_WorkSize);
        }
    } else if (static_cast<FxBase*>(fx->GetTarget())->m_Effect.get() != nullptr) {
        m_Listeners[subMix].AppendEffect(static_cast<FxBase*>(fx->GetTarget())->m_Effect.get(), bus + 1,
                                         fx->m_Work, fx->m_WorkSize);
    } else if (static_cast<FxBase*>(fx->GetTarget())->m_Aux.get() != nullptr) {
        m_Listeners[subMix].AppendEffect(static_cast<FxBase*>(fx->GetTarget())->m_Aux.get(), bus + 1,
                                         fx->m_Work, fx->m_WorkSize);
    }
}

/** Takes every effect off a bus and waits until that is done. */
void BaseNX::ClearEffect(s32 bus, s32 subMix) {
    if (!g_Proxy->IsAuxBusEnabled()) {
        nn::atk::SoundSystem::ClearEffect(bus);
        while (!nn::atk::SoundSystem::IsClearEffectFinished(bus)) {
            Sleep(5);
        }
    } else {
        while (!m_Listeners[subMix].ClearEffect(bus + 1)) {
            Sleep(5);
        }
    }
}

/** Takes an effect off a bus. */
void BaseNX::RemoveEffect(s32 bus, fx::FxBase* fx, s32 subMix) {
    if (!g_Proxy->IsAuxBusEnabled()) {
        if (static_cast<FxBase*>(fx->GetTarget())->m_Effect.get() != nullptr) {
            nn::atk::SoundSystem::RemoveEffect(bus, static_cast<FxBase*>(fx->GetTarget())->m_Effect.get());
        } else if (static_cast<FxBase*>(fx->GetTarget())->m_Aux.get() != nullptr) {
            nn::atk::SoundSystem::RemoveEffect(bus, static_cast<FxBase*>(fx->GetTarget())->m_Aux.get());
        }
    } else if (static_cast<FxBase*>(fx->GetTarget())->m_Effect.get() != nullptr) {
        while (!m_Listeners[subMix].RemoveEffect(static_cast<FxBase*>(fx->GetTarget())->m_Effect.get(), bus + 1)) {
            Sleep(5);
        }
    } else if (static_cast<FxBase*>(fx->GetTarget())->m_Aux.get() != nullptr) {
        while (!m_Listeners[subMix].RemoveEffect(static_cast<FxBase*>(fx->GetTarget())->m_Aux.get(), bus + 1)) {
            Sleep(5);
        }
    }
}

/** Puts an effect at the end of a bus of a sub mix. */
void BaseNX::AppendSubMixEffect(s32 bus, fx::FxBase* fx, s32 subMix) {
    if (!g_Proxy->IsAuxBusEnabled()) {
        return;
    }
    if (static_cast<FxBase*>(fx->GetTarget())->m_Effect.get() != nullptr) {
        m_Listeners[subMix].AppendEffect(static_cast<FxBase*>(fx->GetTarget())->m_Effect.get(), bus,
                                         fx->m_Work, fx->m_WorkSize);
    } else if (static_cast<FxBase*>(fx->GetTarget())->m_Aux.get() != nullptr) {
        m_Listeners[subMix].AppendEffect(static_cast<FxBase*>(fx->GetTarget())->m_Aux.get(), bus,
                                         fx->m_Work, fx->m_WorkSize);
    }
}

/** Takes every effect off a bus of a sub mix and waits until that is done. */
void BaseNX::ClearSubMixEffect(s32 bus, s32 subMix) {
    if (!g_Proxy->IsAuxBusEnabled()) {
        return;
    }
    while (!m_Listeners[subMix].ClearEffect(bus)) {
        Sleep(5);
    }
}

/** Takes an effect off a bus of a sub mix. */
void BaseNX::RemoveSubMixEffect(s32 bus, fx::FxBase* fx, s32 subMix) {
    if (!g_Proxy->IsAuxBusEnabled()) {
        return;
    }
    if (static_cast<FxBase*>(fx->GetTarget())->m_Effect.get() != nullptr) {
        while (!m_Listeners[subMix].RemoveEffect(static_cast<FxBase*>(fx->GetTarget())->m_Effect.get(), bus)) {
            Sleep(5);
        }
    } else if (static_cast<FxBase*>(fx->GetTarget())->m_Aux.get() != nullptr) {
        while (!m_Listeners[subMix].RemoveEffect(static_cast<FxBase*>(fx->GetTarget())->m_Aux.get(), bus)) {
            Sleep(5);
        }
    }
}

/** Puts an effect at the end of the final mix. */
void BaseNX::AppendFinalMixEffect(fx::FxBase* fx) {
    if (static_cast<FxBase*>(fx->GetTarget())->m_Effect.get() == nullptr &&
        static_cast<FxBase*>(fx->GetTarget())->m_Aux.get() != nullptr) {
        nn::atk::SoundSystem::AppendEffectToFinalMix(static_cast<FxBase*>(fx->GetTarget())->m_Aux.get(),
                                                     fx->m_Work, fx->m_WorkSize);
    }
}

/** Takes every effect off the final mix and waits until that is done. */
void BaseNX::ClearFinalMixEffect() {
    nn::atk::SoundSystem::ClearEffectFromFinalMix();
    while (!nn::atk::SoundSystem::IsClearEffectFromFinalMixFinished()) {
        Sleep(5);
    }
}

/** Takes an effect off the final mix. */
void BaseNX::RemoveFinalMixEffect(fx::FxBase* fx) {
    if (static_cast<FxBase*>(fx->GetTarget())->m_Effect.get() == nullptr &&
        static_cast<FxBase*>(fx->GetTarget())->m_Aux.get() != nullptr) {
        nn::atk::SoundSystem::RemoveEffectFromFinalMix(static_cast<FxBase*>(fx->GetTarget())->m_Aux.get());
    }
}

/** Sets the extra filter that voices of filter type `type` use. */
void BaseNX::SetBiquadFilterCallback(s32 type, void* filter) {
    void* cb = static_cast<u8*>(filter) + 0x1410;
    AudioSystem::GetInstance()->SetBiquadFilterCallback(type, cb);
}

/** Sets the output mode of the television (mono, stereo or surround). */
void BaseNX::SetOutputMode(s32 mode) {
    AudioSystem::GetInstance()->SetOutputMode(mode, 0);
}

/** The output mode of the television. */
s32 BaseNX::GetOutputMode() {
    return AudioSystem::GetInstance()->m_OutputMode;
}

/** Sets the volume of the whole output. */
void BaseNX::SetMasterVolume(f32 volume) {
    AudioSystem::GetInstance()->SetMasterVolume(volume, 0);
}

/** Whether the sound heap holds memory. */
static inline bool IsHeapValid(const nn::atk::SoundHeap& heap) {
    return heap.m_FrameHeap.m_Handle != nullptr;
}

/** The free bytes of the sound heap. */
size_t BaseNX::GetSoundHeapFreeSize() {
    size_t size = 0;
    if (IsHeapValid(m_SoundHeap)) {
        nn::os::LockMutex(&m_SoundHeap.m_Mutex);
        size = m_SoundHeap.m_FrameHeap.GetFreeSize();
        nn::os::UnlockMutex(&m_SoundHeap.m_Mutex);
    }
    return size;
}

/** The size of the sound heap, 0 without one. */
size_t BaseNX::GetSoundHeapSize() {
    size_t size = 0;
    if (IsHeapValid(m_SoundHeap)) {
        nn::os::LockMutex(&m_SoundHeap.m_Mutex);
        size = m_SoundHeap.m_FrameHeap.GetSize();
        nn::os::UnlockMutex(&m_SoundHeap.m_Mutex);
    }
    return size;
}

/** The free bytes of the memory for effects. */
size_t BaseNX::GetFxBufferFreeSize() {
    if (m_Finalized) {
        return 0;
    }
    return m_FxHeap.GetTotalFreeSize();
}

/** The size of the memory for effects. */
size_t BaseNX::GetFxBufferSize() {
    return (g_Proxy->GetMemoryPoolSize() + 0xfff) & ~static_cast<size_t>(0xfff);
}

/** The free bytes of the memory for wave data. */
size_t BaseNX::GetDataBufferFreeSize() {
    if (m_Finalized) {
        return 0;
    }
    return m_DataHeap.GetTotalFreeSize();
}

/** The size of the memory for wave data. */
size_t BaseNX::GetDataBufferSize() {
    return (g_Proxy->GetDataHeapSize() + 0xfff) & ~static_cast<size_t>(0xfff);
}

/** How many of the toolkit's voices play. */
s32 BaseNX::GetActiveVoiceCount() {
    if (m_Finalized) {
        return 0;
    }
    return nn::atk::detail::driver::VoiceManager::GetInstance()->GetActiveCount();
}

/** The most voices the toolkit can play. */
s32 BaseNX::GetVoiceCountMax() {
    if (m_Finalized) {
        return 0;
    }
    return nn::atk::detail::driver::VoiceCountMax;
}

/** How many audio memory pools the renderer has let go of. */
s32 BaseNX::GetReleasedMemoryPoolCount() {
    if (m_Finalized) {
        return 0;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    s32 count = nn::audio::GetReleasedMemoryPoolCount(&AudioSystem::GetInstance()->m_RendererConfig);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    return count;
}

/** Whether the archive number `archive` is open. */
bool BaseNX::IsArchiveOpen(s32 archive) {
    return m_Archives[archive].m_IsOpen;
}

/** Whether `name` is the second archive and not the first. */
s32 BaseNX::IsSubArchive(const char* name) {
    const char* label = name != nullptr ? name : "noname";
    if (m_Archives[0].m_IsOpen && strcmp(m_Archives[0].m_Name, label) == 0) {
        return false;
    }
    if (m_Archives[1].m_IsOpen && strcmp(m_Archives[1].m_Name, label) == 0) {
        return true;
    }
    return false;
}

/** The name of the archive number `archive`, null if it is not open. */
const char* BaseNX::GetArchiveName(s32 archive) {
    if (!m_Archives[archive].m_IsOpen) {
        return nullptr;
    }
    return m_Archives[archive].m_Name;
}

/** Whether the added archive number `addon` of an archive is open. */
bool BaseNX::IsAddonArchiveOpen(s32 archive, s32 addon) {
    if (!m_Archives[archive].m_IsOpen) {
        return false;
    }
    return m_Archives[archive].m_Addons[addon].m_IsOpen;
}

/** The name of the added archive number `addon` of an archive, null if it is not open. */
const char* BaseNX::GetAddonArchiveName(s32 archive, s32 addon) {
    if (!m_Archives[archive].m_IsOpen) {
        return nullptr;
    }
    Archive::Addon& record = m_Archives[archive].m_Addons[addon];
    if (!record.m_IsOpen) {
        return nullptr;
    }
    return record.m_Name;
}

/** The number of open archives. */
s32 BaseNX::GetArchiveCount() {
    return m_ArchiveCount;
}

// The hook only changes how sounds get quieter with the distance (ReadSound3DInfo); the toolkit gets a fixed answer to
// every other question.

/** Whether the hook changes the start of the sound `label`: of none. */
bool SoundArchiveParametersHook::IsTargetItem(const char* label) {
    return false;
}

/** The fixed answers: no name, no number, 0, and nothing to set. */
const char* SoundArchiveParametersHook::GetItemLabel(u32 id) {
    return nullptr;
}
u32 SoundArchiveParametersHook::GetItemId(const char* label) {
    return 0xffffffff;
}
s32 SoundArchiveParametersHook::GetSoundType(const char* label) {
    return 0;
}
u8 SoundArchiveParametersHook::GetVolume(const char* label) {
    return 0;
}
u8 SoundArchiveParametersHook::GetPlayerPriority(const char* label) {
    return 0;
}
u8 SoundArchiveParametersHook::GetChannelPriority(const char* label) {
    return 0;
}
u8 SoundArchiveParametersHook::GetActorPlayerId(const char* label) {
    return 0;
}
u32 SoundArchiveParametersHook::GetPlayerId(const char* label) {
    return 0;
}
u32 SoundArchiveParametersHook::GetUserParam(const char* label) {
    return 0;
}
void SoundArchiveParametersHook::SetUserParam(const char* label, u32 param) {}
s32 SoundArchiveParametersHook::GetPanMode(const char* label) {
    return 0;
}

/** The 3D parameters the hook holds, if any. */
bool SoundArchiveParametersHook::ReadSound3DInfo(const char* label, void* info) {
    const nn::atk::SoundArchive::Sound3DInfo* sound3DInfo = m_Sound3DInfo;
    if (sound3DInfo != nullptr) {
        *static_cast<nn::atk::SoundArchive::Sound3DInfo*>(info) = *sound3DInfo;
    }
    return sound3DInfo != nullptr;
}

/** More fixed answers: 0 and false; the start of a sound stays as it is. */
s32 SoundArchiveParametersHook::GetPanCurve(const char* label) {
    return 0;
}
bool SoundArchiveParametersHook::GetFrontBypass(const char* label) {
    return false;
}
u8 SoundArchiveParametersHook::GetRemoteFilter(const char* label) {
    return 0;
}
s32 SoundArchiveParametersHook::GetDecodeMode(const char* label) {
    return 0;
}
bool SoundArchiveParametersHook::GetLoopFlag(const char* label) {
    return false;
}
u32 SoundArchiveParametersHook::GetStartOffset(const char* label, u32 offset) {
    return offset;
}
// FAKE: declared under the name the program has for it, but with another result type (see its definition).
s32 StartInfoNX_GetUserParamCallback(s32* param, void* handle) __asm__("_ZN3snd6target11StartInfoNX20GetUserParamCallbackEPiPv");

/**
 * Has the toolkit ask for the user parameter of the voice `handle` when its sound starts, if that
 * is a stream.
 */
void StartInfoNX::SetUserCallback(void* handle) {
    BaseNX* base = BaseNX::GetInstance();
    Voice* voice = static_cast<Voice*>(handle);
    SoundHandle* sound = voice->m_Sound;
    if (base->IsStreamSound(sound->m_SoundId, sound->m_Archive, sound->m_AddonName)) {
        m_UserCallback = reinterpret_cast<bool (*)(s32*, void*)>(StartInfoNX_GetUserParamCallback);
        m_UserCallbackArg = voice;
    }
}

/** Gives the sound library the user parameter that waits for the voice. 0 when none waits. */
// FAKE: returns an `s32` in place of a `bool`, which keeps the two returns apart.
s32 StartInfoNX_GetUserParamCallback(s32* param, void* handle) {
    Voice* voice = static_cast<Voice*>(handle);
    s32 pending = voice->m_PendingUserParam;
    if (pending >= 0) {
        *param = pending;
        voice->m_UserParam = pending;
        voice->m_PendingUserParam = -1;
        return 1;
    }
    return 0;
}

/**
 * Hands the toolkit the stream of the voice `handle` that has been read into a cache, if its sound
 * is a stream.
 */
void StartInfoNX::SetCachedStream(void* handle) {
    BaseNX* base = BaseNX::GetInstance();
    Voice* voice = static_cast<Voice*>(handle);
    SoundHandle* sound = voice->m_Sound;
    if (base->IsStreamSound(sound->m_SoundId, sound->m_Archive, sound->m_AddonName)) {
        FileStreamManager::Stream* stream = voice->m_StreamCache;
        m_StreamData = const_cast<void*>(stream->m_File->m_Handle.Get<TargetFile>()->GetData());
        m_StreamSize = static_cast<u32>(stream->m_File->m_Handle.Get<TargetFile>()->GetSize());
    }
}

/**
 * Reads the settings of sound `id` of archive `archive`, or of its added archive `addon`, into
 * m_Params.
 */
void StartInfoNX::ReadStreamParams(s32 id, s32 archive, const char* addon, bool useHardware) {
    FindSoundArchive(BaseNX::GetInstance()->m_Archives[archive], addon)
        ->ReadStreamSoundInfo(reinterpret_cast<nn::atk::SoundArchive::StreamSoundInfo*>(&m_Params), id);
    m_Params.m_DecodeMode = useHardware ? 2 : 1;
}

/**
 * For a stream whose sound user parameter names a localized path ("stream/<a>_<b>..."), builds
 * that path under the sound and stream directories into m_StreamPathBuffer.
 */
void StartInfoNX::SetStreamPath(void* params) {
    Voice* voice = static_cast<Voice*>(params);
    SoundHandle* sound = voice->m_Sound;
    BaseNX* base = BaseNX::GetInstance();
    if (!base->IsStreamSound(sound->m_SoundId, sound->m_Archive, sound->m_AddonName)) {
        return;
    }
    // The low three bits of the sound's first user parameter: how many parts of its file name
    // are directories of a localized stream.
    u32 userParam = 0;
    base->m_Archives[sound->m_Archive].GetSoundArchive()->ReadSoundUserParam(&userParam,
                                                                             sound->m_SoundId, 0);
    u32 partCount = userParam & 7;
    if (partCount == 0) {
        return;
    }
    u32 fileId = base->m_Archives[sound->m_Archive].GetSoundArchive()->GetItemFileId(sound->m_SoundId);
    nn::atk::SoundArchive::FileInfo info;
    base->m_Archives[sound->m_Archive].GetSoundArchive()->detail_ReadFileInfo(fileId, &info);
    // For a stream the file info's address is its external path.
    const char* stream = strstr(static_cast<const char*>(info.address), "stream/");
    if (stream == nullptr) {
        return;
    }

    // The file name after "stream/", and its parts up to the first '.', split at each '_'.
    char name[0x40];
    char parts[4][0x40];
    const char* s = stream + 7;
    char* d = name;
    do {
        *d++ = *s++;
    } while (*s != '\0');
    *d = '\0';
    u32 last = partCount - 1 < 3 ? partCount - 1 : 3;
    u32 count = 0;
    const char* src = stream + 7;
    u32 n = 0;
    do {
        count = n;
        char* dst = parts[count];
        char c = *src++;
        while (true) {
            *dst++ = c;
            c = *src++;
            if (c == '_') {
                break;
            }
            if (c == '.') {
                src--;
                break;
            }
        }
        *dst = '\0';
        if (count == last) {
            break;
        }
        n = count + 1;
    } while (*src != '.');

    switch (count) {
    case 0:
        Sprintf(m_StreamPathBuffer, sizeof(m_StreamPathBuffer), "%s/%s/%s/%s/%s",
                g_Proxy->GetSoundDirectory(), g_Proxy->GetStreamDirectory(), "stream/", parts[0],
                name);
        break;
    case 1:
        Sprintf(m_StreamPathBuffer, sizeof(m_StreamPathBuffer), "%s/%s/%s/%s/%s/%s",
                g_Proxy->GetSoundDirectory(), g_Proxy->GetStreamDirectory(), "stream/", parts[0],
                parts[1], name);
        break;
    case 2:
        Sprintf(m_StreamPathBuffer, sizeof(m_StreamPathBuffer), "%s/%s/%s/%s/%s/%s/%s",
                g_Proxy->GetSoundDirectory(), g_Proxy->GetStreamDirectory(), "stream/", parts[0],
                parts[1], parts[2], name);
        break;
    case 3:
        Sprintf(m_StreamPathBuffer, sizeof(m_StreamPathBuffer), "%s/%s/%s/%s/%s/%s/%s/%s",
                g_Proxy->GetSoundDirectory(), g_Proxy->GetStreamDirectory(), "stream/", parts[0],
                parts[1], parts[2], parts[3], name);
        break;
    default:
        __builtin_unreachable();
    }
    m_StreamPath = m_StreamPathBuffer;
    // The toolkit's flag for a stream path is the same bit as the one for a callback.
    AddFlags(START_FLAG_STREAM_INFO);
}

/** Lets go of the sound; it plays on. */
SoundHandleNX::~SoundHandleNX() {
    m_Handle.DetachSound();
}

/** Whether the handle still has a sound. */
bool SoundHandleNX::IsAttached() {
    nn::atk::SoundThreadLock lock;
    return m_Handle.m_pSound != nullptr;
}

/** Lets go of the sound; it plays on. */
void SoundHandleNX::Detach() {
    nn::atk::SoundThreadLock lock;
    m_Handle.DetachSound();
}

/** Whether the sound has loaded and can start. */
bool SoundHandleNX::IsPrepared() {
    nn::atk::SoundThreadLock lock;
    if (m_Handle.m_pSound != nullptr && m_Handle.m_pSound->IsPrepared()) {
        return true;
    }
    return false;
}

/** Starts the prepared sound. */
void SoundHandleNX::StartPrepared() {
    nn::atk::SoundThreadLock lock;
    if (m_Handle.m_pSound != nullptr) {
        m_Handle.m_pSound->StartPrepared();
    }
}

/** Mutes the sound or makes it heard again over `frames` audio frames. */
void SoundHandleNX::Mute(bool mute, s32 frames) {
    nn::atk::SoundThreadLock lock;
    if (m_Handle.m_pSound != nullptr) {
        m_Handle.m_pSound->Mute(mute, frames);
    }
}

/** Pauses the sound or lets it go on over `frames` audio frames. */
void SoundHandleNX::Pause(bool pause, s32 frames) {
    nn::atk::SoundThreadLock lock;
    if (m_Handle.m_pSound != nullptr) {
        m_Handle.m_pSound->Pause(pause, frames);
    }
}

/** Lets the sound fade out over `frames` audio frames. */
void SoundHandleNX::Stop(s32 frames) {
    nn::atk::SoundThreadLock lock;
    if (m_Handle.m_pSound != nullptr) {
        m_Handle.m_pSound->Stop(frames);
    }
}

/** Sets the volume of the tracks in the bit mask `tracks`, for a streamed sound. */
void SoundHandleNX::SetTrackVolume(u32 tracks, f32 volume, s32 frames) {
    nn::atk::SoundThreadLock lock;
    nn::atk::detail::StreamSoundRef stream(&m_Handle);
    if (stream.m_Sound != nullptr) {
        stream.m_Sound->SetTrackVolume(volume, tracks, frames);
    }
}

/** The place in the sound, in milliseconds, that is heard now. */
f32 SoundHandleNX::GetPlayPosition(s32 offset) {
    nn::atk::SoundThreadLock lock;
    nn::atk::detail::StreamSoundRef stream(&m_Handle);
    nn::atk::SoundInfo info;
    if (stream.m_Sound != nullptr) {
        if (!stream.m_Sound->ReadSoundInfo(&info)) {
            return 0.0f;
        }
        f32 sampleRate = static_cast<f32>(info.sampleRate);
        s64 pos = stream.m_Sound != nullptr ? stream.m_Sound->GetPlaySamplePosition(true) : -1;
        f32 position = static_cast<f32>(pos - offset);
        if (info.isLoop && info.loopEnd != 0) {
            f32 loopEnd = static_cast<f32>(info.loopEnd);
            while (!(position < loopEnd)) {
                position = position - loopEnd + static_cast<f32>(info.loopStart);
            }
        }
        return position / sampleRate * 1000.0f;
    }
    nn::atk::detail::WaveSoundRef wave(&m_Handle);
    if (wave.m_Sound == nullptr) {
        return 0.0f;
    }
    // Without the sound information, the time counted so far is all there is.
    if (!wave.m_Sound->ReadSoundInfo(&info)) {
        return GetPlayTime();
    }
    f32 sampleRate = static_cast<f32>(info.sampleRate);
    s64 pos = wave.m_Sound != nullptr ? wave.m_Sound->GetPlaySamplePosition(true) : -1;
    f32 position = static_cast<f32>(pos - offset);
    if (info.isLoop && info.loopEnd != 0) {
        f32 loopEnd = static_cast<f32>(info.loopEnd);
        while (!(position < loopEnd)) {
            position = position - loopEnd + static_cast<f32>(info.loopStart);
        }
    }
    return position / sampleRate * 1000.0f;
}

/** Whether the sound loops. */
bool SoundHandleNX::IsLoop() {
    nn::atk::SoundInfo info;
    nn::atk::SoundThreadLock lock;
    {
        nn::atk::detail::WaveSoundRef wave(&m_Handle);
        if (wave.m_Sound != nullptr) {
            wave.m_Sound->ReadSoundInfo(&info);
            return info.isLoop;
        }
    }
    nn::atk::detail::StreamSoundRef stream(&m_Handle);
    if (stream.m_Sound == nullptr) {
        return false;
    }
    stream.m_Sound->ReadSoundInfo(&info);
    return info.isLoop;
}

/** Whether another handle still has a sound. */
bool SoundHandleNX::IsHandleAttached(SoundHandle* handle) {
    nn::atk::SoundThreadLock lock;
    return handle->IsAttached();
}

/** Changes the priority of the sound. */
void SoundHandleNX::ApplyPriority(s32 priority) {
    nn::atk::SoundThreadLock lock;
    nn::atk::SoundArchive* archive =
        FindSoundArchive(BaseNX::GetInstance()->m_Archives[m_Archive], m_AddonName);
    s32 type = archive->GetSoundType(m_Handle.GetId());
    if (type == nn::atk::SoundType_Wave) {
        nn::atk::detail::WaveSoundRef wave(&m_Handle);
        if (wave.m_Sound != nullptr) {
            wave.m_Sound->SetChannelPriority(priority);
        }
    } else if (type == nn::atk::SoundType_Sequence) {
        nn::atk::detail::SequenceSoundRef sequence(&m_Handle);
        if (sequence.m_Sound != nullptr) {
            sequence.m_Sound->SetChannelPriority(priority);
        }
    }
}

/** Starts to count the time the sound plays. */
void SoundHandleNX::StartTimer() {
    m_Timing = true;
    m_LastTick = nn::os::GetSystemTick().m_Value;
}

/** The work of a frame: notices when the sound loops, and counts its time. */
void SoundHandleNX::Update() {
    // The sound has looped once its position goes back.
    if (!m_HasLooped) {
        nn::atk::SoundThreadLock lock;
        nn::atk::SoundInfo info;
        nn::atk::detail::StreamSoundRef stream(&m_Handle);
        if (stream.m_Sound != nullptr) {
            if (stream.m_Sound->ReadSoundInfo(&info)) {
                s64 pos = stream.m_Sound != nullptr
                              ? stream.m_Sound->GetPlaySamplePosition(true)
                              : -1;
                f32 position = static_cast<f32>(pos);
                if (m_LastPosition > position) {
                    m_HasLooped = true;
                }
                m_LastPosition = position;
            }
        } else {
            nn::atk::detail::WaveSoundRef wave(&m_Handle);
            if (wave.m_Sound != nullptr && wave.m_Sound->ReadSoundInfo(&info)) {
                s64 pos =
                    wave.m_Sound != nullptr ? wave.m_Sound->GetPlaySamplePosition(true) : -1;
                f32 position = static_cast<f32>(pos);
                if (m_LastPosition > position) {
                    m_HasLooped = true;
                }
                m_LastPosition = position;
            }
        }
    }
    // Adds the time since the last frame, or a frame when that was more than 500 ms.
    if (m_Timing) {
        f32 frame = g_Proxy->GetFrameMilliSeconds();
        nn::os::Tick now = nn::os::GetSystemTick();
        nn::os::Tick elapsed = {now.m_Value - m_LastTick};
        s64 nanoSeconds = nn::os::ConvertToTimeSpan(elapsed).m_NanoSeconds;
        m_LastTick = now.m_Value;
        f32 milliSeconds = static_cast<f32>(nanoSeconds / 1000 + 30) / 1000.0f;
        if (milliSeconds > 500.0f) {
            milliSeconds = frame;
        }
        m_PlayTime += milliSeconds;
    }
}

// The atk listener's parameters, set and read under the sound thread's lock.

/** Sets how strong the filter for far sounds gets at most. */
void Sound3DListenerNX::SetMaxBiquadFilterValue(f32 value) {
    nn::atk::SoundThreadLock lock;
    m_Listener->SetMaxBiquadFilterValue(value);
}

/** Sets the distance within which sounds do not fade. */
void Sound3DListenerNX::SetInteriorSize(f32 size) {
    nn::atk::SoundThreadLock lock;
    m_Listener->SetInteriorSize(size);
}

/** Sets the distance up to which sounds keep their full volume. */
void Sound3DListenerNX::SetMaxVolumeDistance(f32 distance) {
    nn::atk::SoundThreadLock lock;
    m_Listener->SetMaxVolumeDistance(distance);
}

/** Sets the distance over which sounds fall by one step. */
void Sound3DListenerNX::SetUnitDistance(f32 distance) {
    nn::atk::SoundThreadLock lock;
    m_Listener->SetUnitDistance(distance);
}

/** Sets the speed of sound, for the Doppler effect. */
void Sound3DListenerNX::SetSonicVelocity(f32 velocity) {
    BaseNX::GetInstance()->SetSonicVelocity(velocity, m_Archive, m_Index);
}

/** The distance within which sounds do not fade. */
f32 Sound3DListenerNX::GetInteriorSize() {
    nn::atk::SoundThreadLock lock;
    return m_Listener->m_InteriorSize;
}

/** The distance up to which sounds keep their full volume. */
f32 Sound3DListenerNX::GetMaxVolumeDistance() {
    nn::atk::SoundThreadLock lock;
    return m_Listener->m_MaxVolumeDistance;
}

/** The distance over which sounds fall by one step. */
f32 Sound3DListenerNX::GetUnitDistance() {
    nn::atk::SoundThreadLock lock;
    return m_Listener->m_UnitDistance;
}

/** Makes the toolkit's listener and adds it to listener group `index` of an archive. */
Sound3DListenerNX::Sound3DListenerNX(s32 archive, s32 index) : Sound3DListener(archive, index) {
    nn::atk::SoundThreadLock lock;
    m_Listener.reset(new (snd::Alloc(sizeof(nn::atk::Sound3DListener), 0x20))
                         nn::atk::Sound3DListener());
    BaseNX::GetInstance()->m_Archives[m_Archive].m_Sound3DManagers[m_Index].AddListener(
        m_Listener.get());
    m_Listener->SetMaxBiquadFilterValue(0.8f);
    m_Listener->SetInteriorSize(50.0f);
    m_Listener->SetMaxVolumeDistance(10.0f);
    m_Listener->SetUnitDistance(5.0f);
}

/** Takes the toolkit's listener out of its group and frees it. */
Sound3DListenerNX::~Sound3DListenerNX() {
    BaseNX::GetInstance()->m_Archives[m_Archive].m_Sound3DManagers[m_Index].RemoveListener(
        m_Listener.get());
    nn::atk::SoundThreadLock lock;
    m_Listener.reset(nullptr);
}

/** Gives the toolkit the place and the direction of a listener. */
void Sound3DListenerNX::UpdateMatrix(Listener* listener) {
    // A look-at matrix from the listener's position along the direction it faces, with y up.
    f32 x, y, z;
    listener->GetPos(x, y, z);
    float32x2_t frontXY;
    frontXY = vset_lane_f32(listener->m_Front.x, frontXY, 0);
    f32 frontY = listener->m_Front.y;
    float32x2_t eyeZ0 = {z, 0.0f};
    float32x2_t frontZ0 = {listener->m_Front.z, 0.0f};
    float32x2_t eyeXY = {x, y};
    // FAKE: the front's y is set here, after the eye, only for the order of the loads.
    frontXY = vset_lane_f32(frontY, frontXY, 1);
    float32x4_t front = vcombine_f32(frontXY, frontZ0);
    float32x4_t eye = vcombine_f32(eyeXY, eyeZ0);
    float32x4_t up = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);
    float32x4x4_t matrix;
    nn::util::neon::MatrixLookAtRightHanded(&matrix, eye, vaddq_f32(front, eye), up);
    vst1q_f32(m_Matrix[0], matrix.val[0]);
    vst1q_f32(m_Matrix[1], matrix.val[1]);
    vst1q_f32(m_Matrix[2], matrix.val[2]);
    vst1q_f32(m_Matrix[3], matrix.val[3]);

    nn::atk::SoundThreadLock lock;
    m_Listener->SetMatrix(m_Matrix);
}

/** Makes the toolkit's actor for listener group `index` of an archive. */
Sound3DActorNX::Sound3DActorNX(s32 archive, s32 index) : m_Index(index), m_Archive(archive) {
    BaseNX* base = BaseNX::GetInstance();
    nn::atk::SoundThreadLock lock;
    BaseNX::Archive& record = base->m_Archives[m_Archive];
    nn::atk::SoundArchivePlayer* player = &record.m_Player;
    nn::atk::Sound3DManager* manager = &record.m_Sound3DManagers[m_Index];
    // FAKE: takes both addresses before the call that allocates.
    FAKE_VALUE2(player, manager);
    m_Actor.reset(new (snd::Alloc(sizeof(nn::atk::Sound3DActor), 0x20)) nn::atk::Sound3DActor(player, manager));
}

/** Frees the toolkit's actor. */
Sound3DActorNX::~Sound3DActorNX() {
    m_Actor.reset(nullptr);
}

/** The archive `index` of `base`, or null when it is not open. */
static inline BaseNX::Archive* GetOpenArchive(BaseNX* base, s32 index) {
    return base->m_Archives[index].m_IsOpen ? &base->m_Archives[index] : nullptr;
}

/** Starts a sound at the actor. Returns the toolkit's result, 0 for success. */
s32 Sound3DActorNX::StartSound(SoundHandle* handle, StartInfo* info, Voice* voice) {
    nn::atk::SoundThreadLock lock;
    BaseNX* base = BaseNX::GetInstance();
    if (base->GetActiveVoiceCount() >= g_Proxy->GetPlayLimit() &&
        !base->IsStreamSound(handle->m_SoundId, handle->m_Archive, handle->m_AddonName)) {
        // As many sounds as allowed play already; only streams may still start.
        return 0x80;
    }
    // The 3D parameters of the voice's data, handed to the toolkit through the archive's
    // parameters hook while the sound starts.
    const data::VoiceBuffer* data = voice->m_Data;
    nn::atk::SoundArchive::Sound3DInfo sound3DInfo;
    sound3DInfo.decayCurve = data->m_DecayCurve == 1 ? 1 : 2;
    sound3DInfo.decayRatio =
        g_Proxy->GetPlayMode() == PLAY_MODE_FIELD ? data->m_DecayRatio[0] : data->m_DecayRatio[1];
    sound3DInfo.dopplerFactor = static_cast<u8>(data->m_DopplerFactor);
    sound3DInfo.flags = data->m_3DVolume != 0 ? 1 : 0;
    if (data->m_3DBiquad != 0) {
        sound3DInfo.flags |= 2;
    }
    if (data->m_3DPan != 0) {
        sound3DInfo.flags |= 4;
    }
    if (data->m_3DSpan != 0) {
        sound3DInfo.flags |= 8;
    }
    if (data->m_3DPriority != 0) {
        sound3DInfo.flags |= 0x10;
    }
    if (data->m_3DFlags >= 0) {
        sound3DInfo.flags |= data->m_3DFlags << 8;
    }
    BaseNX::Archive* archive = GetOpenArchive(base, m_Archive);
    archive->m_Hook.m_Sound3DInfo = &sound3DInfo;
    s32 result = m_Actor->PrepareSound(&static_cast<SoundHandleNX*>(handle)->m_Handle,
                                       handle->m_SoundId, handle->m_AddonName, GetToolkitStartInfo(info));
    archive = GetOpenArchive(base, m_Archive);
    archive->m_Hook.m_Sound3DInfo = nullptr;
    return result;
}

/** The velocity of the actor. */
fnd::Vec3 Sound3DActorNX::GetVelocity() {
    nn::atk::SoundThreadLock lock;
    nn::util::Vector3fType source = m_Actor->m_Velocity;
    fnd::Vec3 velocity;
    nn::util::VectorStore(reinterpret_cast<nn::util::Float3*>(&velocity.x), source);
    return velocity;
}

/** Sets the velocity of the actor, for the Doppler effect. */
void Sound3DActorNX::SetVelocity(const fnd::Vec3& velocity) {
    nn::atk::SoundThreadLock lock;
    nn::util::Float3 src = {velocity.x, velocity.y, velocity.z};
    nn::util::Vector3fType values;
    nn::util::VectorLoad(&values, src);
    m_Actor->SetVelocity(values);
}

/** Moves the actor. */
void Sound3DActorNX::SetPosition(const fnd::Vec3& position) {
    nn::atk::SoundThreadLock lock;
    nn::util::Float3 src = {position.x, position.y, position.z};
    nn::util::Vector3fType values;
    nn::util::VectorLoad(&values, src);
    m_Actor->SetPosition(values);
}

/** The place of the actor. */
fnd::Vec3 Sound3DActorNX::GetPosition() {
    nn::atk::SoundThreadLock lock;
    nn::util::Vector3fType source = m_Actor->m_Position;
    fnd::Vec3 position;
    nn::util::VectorStore(reinterpret_cast<nn::util::Float3*>(&position.x), source);
    return position;
}

/** Puts the actor back to the origin, at rest. */
void Sound3DActorNX::ResetPosition() {
    nn::atk::SoundThreadLock lock;
    m_Actor->ResetPosition();
}

/** Sets the number the engine gets with the actor. */
void Sound3DActorNX::SetUserParam(s32 param) {
    nn::atk::SoundThreadLock lock;
    m_Actor->m_UserParam = param;
}

/**
 * The 3D engine for listener group `index` of an archive. The game's class adds the toolkit's
 * engine.
 */
Sound3DEngineNX::Sound3DEngineNX(void* owner, s32 index, s32 archive) {
    m_Archive = archive;
    m_Index = index;
    m_Owner = owner;
    m_Engine = nullptr;
}

/** Allocates memory for samples, aligned to 0x1000. */
void* SoundVoiceNX::AllocBuffer(u32 size) {
    return BaseNX::GetInstance()->AllocFxBuffer(size, 0x1000);
}

/** Frees memory for samples. */
void SoundVoiceNX::FreeBuffer(void* buffer) {
    BaseNX::GetInstance()->FreeFxBuffer(buffer);
}

/** Queues a buffer of samples. False if four are waiting already or the renderer has no voice. */
bool SoundVoiceNX::AppendWaveBuffer(void* waveBuffer) {
    if (!m_Acquired) {
        return false;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    bool valid = nn::audio::IsVoiceValid(&m_Voice);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    if (!valid) {
        return false;
    }
    WaveData* data = static_cast<WaveData*>(waveBuffer);

    // A buffer queued again reuses its slot.
    for (s32 i = 0; i < 4; i++) {
        WaveData& slot = m_WaveSlots[i].m_Data;
        if (slot.m_Data == data->m_Data) {
            slot.m_WaveBuffer.buffer = data->m_Data;
            slot.m_WaveBuffer.size = data->m_Size;
            slot.m_WaveBuffer.startSampleOffset = 0;
            slot.m_WaveBuffer.endSampleOffset = data->m_Size / m_FrameSize;
            slot.m_WaveBuffer.isEndOfStream = false;
            slot.m_WaveBuffer.pContext = nullptr;
            slot.m_WaveBuffer.contextSize = 0;
            nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
            bool appended = nn::audio::AppendWaveBuffer(&m_Voice, &slot.m_WaveBuffer);
            nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
            return appended;
        }
    }

    // Else it takes a free slot.
    WaveData* slot = nullptr;
    for (s32 i = 0; i < 4; i++) {
        if (m_WaveSlots[i].m_Data.m_Data == nullptr) {
            slot = &m_WaveSlots[i].m_Data;
            break;
        }
    }
    bool appended = false;
    if (slot != nullptr) {
        memcpy(slot, data, sizeof(WaveData));
        slot->m_WaveBuffer = {};
        slot->m_WaveBuffer.buffer = data->m_Data;
        slot->m_WaveBuffer.size = data->m_Size;
        slot->m_WaveBuffer.startSampleOffset = 0;
        slot->m_WaveBuffer.endSampleOffset = data->m_Size / m_FrameSize;
        slot->m_WaveBuffer.isEndOfStream = false;
        slot->m_WaveBuffer.pContext = nullptr;
        slot->m_WaveBuffer.contextSize = 0;
        nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
        appended = nn::audio::AppendWaveBuffer(&m_Voice, &slot->m_WaveBuffer);
        nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
        if (!appended) {
            slot->m_Data = nullptr;
        }
    }
    return (slot != nullptr) & appended;
}

/** A buffer of samples that has been played and can be filled again, or null. */
void* SoundVoiceNX::GetReleasedWaveBuffer() {
    if (!m_Acquired) {
        return nullptr;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    bool valid = nn::audio::IsVoiceValid(&m_Voice);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    if (!valid) {
        return nullptr;
    }
    nn::os::LockMutex(&AudioSystem::GetInstance()->m_Mutex);
    const nn::audio::WaveBuffer* released = nn::audio::GetReleasedWaveBuffer(&m_Voice);
    nn::os::UnlockMutex(&AudioSystem::GetInstance()->m_Mutex);
    if (released == nullptr) {
        return nullptr;
    }
    // The slot of the samples it played.
    if (m_WaveSlots[0].m_Data.m_Data == released->buffer) {
        return &m_WaveSlots[0].m_Data;
    }
    if (m_WaveSlots[1].m_Data.m_Data == released->buffer) {
        return &m_WaveSlots[1].m_Data;
    }
    if (m_WaveSlots[2].m_Data.m_Data == released->buffer) {
        return &m_WaveSlots[2].m_Data;
    }
    return m_WaveSlots[3].m_Data.m_Data == released->buffer ? &m_WaveSlots[3].m_Data : nullptr;
}

}  // namespace target

namespace fnd {

// Kept (possibly original): instantiated here, the file that has the code in the original.
template class FastAlloc<target::SoundVoiceNX, 0>;
template class FastAlloc<target::Sound3DActorNX, 0>;
template class FastAlloc<target::Sound3DListenerNX, 0>;
template class FastAlloc<target::SoundHandleNX, 0>;
template class FastAlloc<target::StartInfoNX, 0>;

}  // namespace fnd
}  // namespace snd
