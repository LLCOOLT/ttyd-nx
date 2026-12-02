#pragma once

// nn::atk::EffectReverb from the NintendoSDK's audio toolkit: the audio renderer's reverb
// (statically linked into main). Only the parts the game's code uses are declared.

#include <stdint.h>

#include "nn/atk/atk_EffectBase.h"
#include "nn/os/os_Tick.h"

namespace nn {
namespace atk {

class EffectReverb : public EffectBase {
public:
    EffectReverb();
    // Fails (false) while the effect is on a bus.
    bool SetChannelMode(ChannelMode mode);
    void SetEarlyMode(int mode);
    void SetEarlyGain(float gain);
    void SetPredelayTime(TimeSpan time);
    void SetLateMode(int mode);
    void SetLateGain(float gain);
    void SetDecayTime(TimeSpan time);
    void SetHighFrequencyDecayRatio(float ratio);
    void SetColoration(float coloration);
    void SetReverbGain(float gain);
    void SetOutGain(float gain);
    void SetDryGain(float gain);
    bool IsEnabled() const;
    bool SetEnabled(bool enabled);

    uint8_t pad_20[0x98 - 0x20];
};

}  // namespace atk
}  // namespace nn
