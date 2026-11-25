#pragma once

// nn::atk::EffectLightLimiter from the NintendoSDK's audio toolkit: the audio renderer's light limiter
// (statically linked into main). Only the parts the game's code uses are declared.

#include "nn/atk/atk_EffectBase.h"
#include "nn/os/os_Tick.h"

namespace nn {
namespace atk {

class EffectLightLimiter : public EffectBase {
public:
    EffectLightLimiter();

    // Fails (false) while the effect is on a bus.
    bool SetChannelMode(ChannelMode mode);
    void SetAttackTime(TimeSpan time);
    void SetReleaseTime(TimeSpan time);
    void SetLookAheadTime(TimeSpan time);
    void SetThreshold(float threshold);
    void SetInGain(float gain);
    void SetOutGain(float gain);
    bool IsEnabled() const;
    bool SetEnabled(bool enabled);

    uint8_t pad_20[0x90 - 0x20];
};

}  // namespace atk
}  // namespace nn
