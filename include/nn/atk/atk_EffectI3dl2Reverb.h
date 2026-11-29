#pragma once

// nn::atk::EffectI3dl2Reverb from the NintendoSDK's audio toolkit: the audio renderer's I3DL2 reverb
// (statically linked into main). Only the parts the game's code uses are declared.

#include "nn/atk/atk_EffectBase.h"
#include "nn/os/os_Tick.h"

namespace nn {
namespace atk {

class EffectI3dl2Reverb : public EffectBase {
public:
    EffectI3dl2Reverb();

    // Fails (false) while the effect is on a bus.
    bool SetChannelMode(ChannelMode mode);
    bool IsEnabled() const;
    bool SetEnabled(bool enabled);

    // (0x71001b0070 - 0x71001b0538)
    void SetRoomGain(float gain);
    void SetRoomHfGain(float gain);
    void SetLateReverbDecayTime(TimeSpan time);
    void SetLateReverbHfDecayRatio(float ratio);
    void SetReflectionsGain(float gain);
    void SetReflectionDelayTime(TimeSpan time);
    void SetReverbGain(float gain);
    void SetLateReverbDelayTime(TimeSpan time);
    void SetLateReverbDiffusion(float diffusion);
    void SetLateReverbDensity(float density);
    void SetHfReference(float reference);
    void SetDryGain(float gain);

    // The gain ranges, in millibels (0x7100cf3f80 - 0x7100cf3f90).
    static const float RoomGainMin;
    static const float RoomGainMax;
    static const float RoomHfGainMin;
    static const float RoomHfGainMax;
    static const float ReverbGainMin;
    static const float ReverbGainMax;

    uint8_t pad_20[0xa8 - 0x20];
};

}  // namespace atk
}  // namespace nn
