#pragma once

// snd::fx::FxReverb: the reverb effect (class name from RTTI); snd::target::FxReverbNX is its
// back-end version.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

/** The reverb's parameters in the sound data: times in milliseconds. */
struct ReverbParam {
    s32 earlyMode;
    f32 earlyGain;
    s32 predelayTime;
    s32 lateMode;
    f32 lateGain;
    f32 coloration;
    f32 highFrequencyDecayRatio;
    s32 decayTime;
    f32 reverbGain;
    f32 dryGain;
    f32 outGain;
};

class FxReverb : public FxBase {
public:
    FxReverb(Manager* owner, const char* name, s32 type);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)

    /** Sets the effect's parameters from its data, scaled by `rate`. */
    virtual void SetParam(f32 rate, const ReverbParam* param) {}
};

}  // namespace fx
}  // namespace snd
