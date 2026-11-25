#pragma once

// snd::fx::FxLightLimiter: the light limiter (class name from RTTI); snd::target::FxLightLimiterNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

// The light limiter's parameters in the sound data: times in milliseconds.
struct LightLimiterParam {
    s32 attackTime;
    s32 releaseTime;
    s32 lookAheadTime;
    f32 threshold;
    f32 inGain;
    f32 outGain;
};

class FxLightLimiter : public FxBase {
public:
    FxLightLimiter(Manager* owner, const char* name, s32 type);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)

    // Sets the effect's parameters from its data, scaled by `rate`.
    virtual void SetParam(f32 rate, const LightLimiterParam* param) {}
};

}  // namespace fx
}  // namespace snd
