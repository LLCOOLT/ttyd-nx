#pragma once

// nn::atk::EffectCompressor: the sound library's compressor for the audio renderer (class name
// from RTTI; the library puts it in the audio toolkit's namespace). Only the parts decompiled so
// far are declared.

#include "nn/atk/atk_EffectBase.h"
#include "nn/os/os_Tick.h"

namespace nn {
namespace atk {

class EffectCompressor : public EffectBase {
public:
    EffectCompressor();

    // Fails (false) while the effect is on a bus.
    bool SetChannelMode(ChannelMode mode);
    // Each setter clamps its value, keeps it, and passes it to the renderer if the effect is on
    // a bus (0x71000a8f28 - 0x71000a9138).
    void SetAttackTime(TimeSpan time);
    void SetReleaseTime(TimeSpan time);
    void SetThreshold(float threshold);
    void SetRatio(float ratio);
    void SetOutGain(float gain);
    void SetMakeupGainEnabled(bool enabled);
    // (0x71000a9188, 0x71000a9190)
    bool IsEnabled() const;
    bool SetEnabled(bool enabled);

    uint8_t pad_20[0x80 - 0x20];
};

}  // namespace atk
}  // namespace nn
