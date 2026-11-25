#pragma once

// snd::fx::FxI3dl2Reverb: the I3DL2 reverb (class name from RTTI); snd::target::FxI3dl2ReverbNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

// The I3DL2 reverb's parameters in the sound data: times in milliseconds.
struct I3dl2ReverbParam {
    f32 roomGain;
    f32 roomHfGain;
    s32 lateReverbDecayTime;
    f32 lateReverbHfDecayRatio;
    f32 reflectionsGain;
    s32 reflectionDelayTime;
    f32 reverbGain;
    s32 lateReverbDelayTime;
    f32 lateReverbDiffusion;
    f32 lateReverbDensity;
    f32 hfReference;
    f32 dryGain;
};

class FxI3dl2Reverb : public FxBase {
public:
    FxI3dl2Reverb(Manager* owner, const char* name, s32 type);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)

    // Sets the effect's parameters from its data, scaled by `rate`.
    virtual void SetParam(f32 rate, const I3dl2ReverbParam* param) {}
};

}  // namespace fx
}  // namespace snd
