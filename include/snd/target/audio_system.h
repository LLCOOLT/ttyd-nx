#pragma once

// snd::target::AudioSystem: the object the back end keeps behind a function-local static: the
// nn::audio renderer configuration and the mutex that guards every call into the renderer.

#include <atomic>
#include <stddef.h>

#include "nn/atk/atk_SoundArchivePlayer.h"
#include "nn/audio/audio_Voice.h"
#include "nn/os/os_Mutex.h"
#include "nn/os/os_SystemEvent.h"
#include "types.h"

namespace snd {
namespace target {

/** A mix bus of the renderer: the sub mix voices send their output to sits 0x58 bytes in. */
struct AudioBus {
    u8 pad_00[0x58];
    nn::audio::SubMixType m_SubMix;
};

class AudioSystem {
public:
    /** The system, made at the first call. */
    // FAKE: noinline: the original calls it.
    __attribute__((noinline)) static inline AudioSystem* GetInstance();

    AudioSystem();
    ~AudioSystem();

    /** The mix bus `index`. */
    AudioBus* GetBus(s32 index);
    /** Sets the user's biquad filter `type` (from 1). */
    void SetBiquadFilterCallback(s32 type, const void* callback);
    /** Sets the output mode (mono, stereo, surround) of the output `device`. */
    void SetOutputMode(s32 mode, s32 device);
    /** Moves the master volume to `volume` over `fadeFrames` frames. */
    void SetMasterVolume(f32 volume, s32 fadeFrames);
    /** The audio frame count. */
    u64 GetFrameCount() const { return m_FrameCount.load(); }
    /** The final mix the sub mixes mix into. */
    nn::atk::OutputReceiver* GetFinalMix() { return &m_FinalMix; }
    /** The samples of one audio frame per channel. */
    s32 GetFrameSampleCount() const { return m_FrameSampleCount; }
    /** Fades a second volume (0xfc, laid out as the master volume) to 0 in 3 frames, before the sound system ends. */
    void StopRenderer();
    /**
     * The master volume as its fade stands (start + (target - start) * frame / frames while
     * frame < frames, else the target). The movie player's audio output reads it.
     */
    f32 GetMasterVolume() const {
        if (m_MasterVolumeFadeFrame < m_MasterVolumeFadeFrames) {
            return m_MasterVolumeStart +
                   (m_MasterVolumeTarget - m_MasterVolumeStart) * m_MasterVolumeFadeFrame /
                       m_MasterVolumeFadeFrames;
        }
        return m_MasterVolumeTarget;
    }

    u8 pad_00[0x18];
    nn::audio::AudioRendererConfig m_RendererConfig;  // 0x18
    nn::os::SystemEvent m_OutputEvent;                // 0x90
    u8 pad_c0[0xc8 - 0xc0];
    std::atomic<u64> m_FrameCount;  // 0xc8
    u8 pad_d0[0xe0 - 0xd0];
    s32 m_OutputMode;  // 0xe0
    u8 pad_e4[0xec - 0xe4];
    f32 m_MasterVolumeStart;       // 0xec
    f32 m_MasterVolumeTarget;      // 0xf0
    s32 m_MasterVolumeFadeFrames;  // 0xf4
    s32 m_MasterVolumeFadeFrame;   // 0xf8
    u8 pad_fc[0x558 - 0xfc];
    nn::atk::FinalMix m_FinalMix;    // 0x558
    nn::atk::SubMix m_SubMixes[3];   // 0x5b0
    u8 pad_8b0[0x8c0 - 0x8b0];
    // Guards the toolkit's list of sub mixes at 0x8b0 (GetBus walks it).
    nn::os::Mutex m_SubMixListMutex;  // 0x8c0
    u8 pad_8e0[0x8e4 - 0x8e0];
    // The samples of one audio frame per channel.
    s32 m_FrameSampleCount;  // 0x8e4
    u8 pad_8e8[0x980 - 0x8e8];
    /**
     * Guards every call into the renderer (callers lock the MutexType itself; finalised by the
     * destructor after those below).
     */
    struct OwnedMutex : nn::os::MutexType {
        ~OwnedMutex() { nn::os::FinalizeMutex(this); }
    };
    OwnedMutex m_Mutex;  // 0x980
    // Held during the frame's update of the mixes and the volume fades.
    nn::os::Mutex m_UpdateMutex;  // 0x9a0
    // Unknown: what these three guard; the toolkit's code around this class only makes and destroys them.
    nn::os::Mutex m_Mutex_9c0;  // 0x9c0
    nn::os::Mutex m_Mutex_9e0;  // 0x9e0
    nn::os::Mutex m_Mutex_a00;  // 0xa00
};

static_assert(offsetof(AudioSystem, m_RendererConfig) == 0x18, "AudioSystem::m_RendererConfig");
static_assert(offsetof(AudioSystem, m_FrameCount) == 0xc8, "AudioSystem::m_FrameCount");
static_assert(offsetof(AudioSystem, m_OutputMode) == 0xe0, "AudioSystem::m_OutputMode");
static_assert(offsetof(AudioSystem, m_OutputEvent) == 0x90, "AudioSystem::m_OutputEvent");
static_assert(offsetof(AudioSystem, m_FinalMix) == 0x558, "AudioSystem::m_FinalMix");
static_assert(offsetof(AudioSystem, m_SubMixListMutex) == 0x8c0, "AudioSystem::m_SubMixListMutex");
static_assert(offsetof(AudioSystem, m_Mutex) == 0x980, "AudioSystem::m_Mutex");
static_assert(offsetof(AudioSystem, m_Mutex_a00) == 0xa00, "AudioSystem::m_Mutex_a00");

inline AudioSystem* AudioSystem::GetInstance() {
    static AudioSystem s_Instance;
    return &s_Instance;
}

}  // namespace target
}  // namespace snd
