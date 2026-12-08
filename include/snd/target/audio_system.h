#pragma once

// snd::target::AudioSystem: the object the back end keeps behind a function-local static
// (0x71003c03c0): the nn::audio renderer configuration and the mutex that guards every call
// into the renderer. Only the parts the back end's voices use are declared.

#include <atomic>
#include <stddef.h>

#include "nn/atk/atk_SoundArchivePlayer.h"
#include "nn/audio/audio_Voice.h"
#include "nn/os/os_Mutex.h"
#include "types.h"

namespace snd {
namespace target {

// A mix bus of the renderer: the sub mix voices send their output to sits 0x58 bytes in.
struct AudioBus {
    u8 pad_00[0x58];
    nn::audio::SubMixType m_SubMix;
};

class AudioSystem {
public:
    // The system (0x71003c03c0).
    // FAKE: noinline so callers keep the call (SetupSubMix, BaseNX); inline in header for GOT linkage of s_Instance.
    __attribute__((noinline)) static inline AudioSystem* GetInstance();

    AudioSystem();   // 0x710018e160
    ~AudioSystem();  // 0x71003c0438

    // The mix bus `index` (0x710018fa58).
    AudioBus* GetBus(s32 index);
    // A user biquad filter (types from 1; 0x710018f3cc), the output mode (0x710018f3e0) and the
    // master volume over `fadeFrames` (0x710018fc4c).
    void SetBiquadFilterCallback(s32 type, const void* callback);
    void SetOutputMode(s32 mode, s32 device);
    void SetMasterVolume(f32 volume, s32 fadeFrames);
    // The audio frame count (the u64 at +0xc8).
    u64 GetFrameCount() const { return m_FrameCount.load(); }
    // TODO: members not placed yet: the final mix the sub mixes mix into (0x558 bytes in) and the
    // samples of one audio frame per channel (the s32 at 0x8e4).
    nn::atk::OutputReceiver* GetFinalMix() { return &m_FinalMix; }
    s32 GetFrameSampleCount() const { return m_FrameSampleCount; }
    // Stops the renderer before the sound system ends (0x710018f918).
    void StopRenderer();
    // The master volume as its fade stands (start + (target - start) * frame / frames while
    // frame < frames, else the target). The movie player's audio output reads it.
    f32 GetMasterVolume() const {
        if (m_MasterVolumeFadeFrame < m_MasterVolumeFadeFrames) {
            return m_MasterVolumeStart +
                   (m_MasterVolumeTarget - m_MasterVolumeStart) * m_MasterVolumeFadeFrame /
                       m_MasterVolumeFadeFrames;
        }
        return m_MasterVolumeTarget;
    }

    u8 pad_00[0x18];
    // TODO: the renderer config's size is not declared; its storage covers 0x18-0x980, the
    // output mode at 0xe0 among it.
    union {
        nn::audio::AudioRendererConfig m_RendererConfig;  // 0x18
        struct {
            u8 pad_18[0xc8 - 0x18];
            std::atomic<u64> m_FrameCount;  // 0xc8
            u8 pad_d0[0xe0 - 0xd0];
            s32 m_OutputMode;  // 0xe0
            u8 pad_e4[0xec - 0xe4];
            f32 m_MasterVolumeStart;       // 0xec
            f32 m_MasterVolumeTarget;      // 0xf0
            s32 m_MasterVolumeFadeFrames;  // 0xf4
            s32 m_MasterVolumeFadeFrame;   // 0xf8
            u8 pad_fc[0x558 - 0xfc];
            nn::atk::OutputReceiver m_FinalMix;  // 0x558
            u8 pad_560[0x8e4 - 0x560];
            s32 m_FrameSampleCount;  // 0x8e4
        };
    };
    nn::os::MutexType m_Mutex;  // 0x980
};

static_assert(offsetof(AudioSystem, m_RendererConfig) == 0x18, "AudioSystem::m_RendererConfig");
static_assert(offsetof(AudioSystem, m_FrameCount) == 0xc8, "AudioSystem::m_FrameCount");
static_assert(offsetof(AudioSystem, m_OutputMode) == 0xe0, "AudioSystem::m_OutputMode");
static_assert(offsetof(AudioSystem, m_Mutex) == 0x980, "AudioSystem::m_Mutex");

inline AudioSystem* AudioSystem::GetInstance() {
    static AudioSystem s_Instance;
    return &s_Instance;
}

}  // namespace target
}  // namespace snd
