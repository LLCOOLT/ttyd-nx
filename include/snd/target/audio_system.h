#pragma once

// snd::target::AudioSystem: the object the back end keeps behind a function-local static
// (0x71003c03c0): the nn::audio renderer configuration and the mutex that guards every call
// into the renderer. Only the parts the back end's voices use are declared.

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
    static AudioSystem* GetInstance();

    // The mix bus `index` (0x710018fa58).
    AudioBus* GetBus(s32 index);

    u8 pad_00[0x18];
    nn::audio::AudioRendererConfig m_RendererConfig;
    nn::os::MutexType m_Mutex;
};

}  // namespace target
}  // namespace snd
