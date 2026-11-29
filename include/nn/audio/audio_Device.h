#pragma once

// nn::audio's audio device functions from the NintendoSDK (imports from nnSdk): the output
// devices and their volume, the name of the active one and the event signalled when it changes,
// and the memory pool count.

#include "nn/audio/audio_Voice.h"
#include "nn/os/os_SystemEvent.h"

namespace nn {
namespace audio {

struct AudioDeviceName {
    char name[0x100];
};

int ListAudioDeviceName(AudioDeviceName* names, int count);
void SetAudioDeviceOutputVolume(const AudioDeviceName* name, float volume);
int GetReleasedMemoryPoolCount(const AudioRendererConfig* config);

void AcquireAudioDeviceNotificationForOutput(os::SystemEvent* event);
void GetActiveAudioDeviceName(AudioDeviceName* name);

}  // namespace audio
}  // namespace nn
