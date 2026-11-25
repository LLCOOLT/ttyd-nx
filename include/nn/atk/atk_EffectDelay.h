#pragma once

// nn::atk::EffectDelay from the NintendoSDK's audio toolkit: the audio renderer's delay
// (statically linked into main). Only the parts the game's code uses are declared.

#include "nn/atk/atk_EffectBase.h"
#include "nn/os/os_Tick.h"

namespace nn {
namespace atk {

class EffectDelay : public EffectBase {
public:
    EffectDelay();

    // Fails (false) while the effect is on a bus.
    bool SetChannelMode(ChannelMode mode);
    void SetDelayTimeMax(TimeSpan time);
    void SetDelayTime(TimeSpan time);
    void SetInGain(float gain);
    void SetFeedbackGain(float gain);
    void SetDryGain(float gain);
    void SetChannelSpread(float spread);
    void SetLowPassAmount(float amount);
    bool IsEnabled() const;
    bool SetEnabled(bool enabled);

    uint8_t pad_20[0x88 - 0x20];
};

}  // namespace atk
}  // namespace nn
