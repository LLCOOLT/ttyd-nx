#pragma once

// snd::fx::FxDelay: the delay (class name from RTTI); snd::target::FxDelayNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

// The delay's parameters in the sound data: times in milliseconds.
struct DelayParam {
    s32 delayTimeMax;
    s32 delayTime;
    f32 feedbackGain;
    f32 channelSpread;
    f32 lowPassAmount;
    f32 inGain;
    f32 dryGain;
    // Scales inGain.
    f32 volume;
};

class FxDelay : public FxBase {
public:
    FxDelay(Manager* owner, const char* name, s32 type);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)

    // Sets the effect's parameters from its data, scaled by `rate`.
    virtual void SetParam(f32 rate, const DelayParam* param) {}
};

}  // namespace fx
}  // namespace snd
