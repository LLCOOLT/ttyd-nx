#pragma once

// snd::fx::FxI3dl2Reverb: the I3DL2 reverb (class name from RTTI); snd::target::FxI3dl2ReverbNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "nn/util/util_MathEst.h"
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

// Moves `gain` from its value towards `min` as `rate` falls from 1 to 0, on a sine curve
// (inlined in the effects' SetParam).
// FAKE: always_inline: main has it inlined, and clang would keep a call.
// FAKE: nn::util::SinEst written out with no debug info, and the sine curve in a nodebug helper, while the
// degree-to-radian step keeps its parameter's debug value. With -g the DBG_VALUEs of SinEst's `y` and of
// `scale` sit between the sine's `x * y` and its use, so the A57 FP load balancing sees no kill there; the
// `degree` DBG_VALUE after `* 90` is what main's colouring needs.
__attribute__((always_inline, nodebug)) inline f32 SinEstNoDebug(f32 radian) {
    namespace d = nn::util::detail;
    float sign;
    float x = d::ReduceRadian(&sign, radian);
    float x2 = x * x;
    float y = d::SinCoefficients[0];
    y = d::SinCoefficients[1] - y * x2;
    y = x2 * y - d::SinCoefficients[2];
    y = d::SinCoefficients[3] + x2 * y;
    y = x2 * y - d::SinCoefficients[4];
    y = x2 * y + 1.0f;
    return x * y;
}

// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline f32 FxDegToRad(f32 degree) { return degree * 3.1415927f / 180.0f; }

__attribute__((always_inline, nodebug)) inline f32 ScaleCurve(f32 rate) {
    f32 scale = SinEstNoDebug(FxDegToRad(rate * 90.0f));
    return SinEstNoDebug(FxDegToRad(scale * 90.0f));
}

// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline f32 ScaleGain(f32 gain, f32 min, f32 max, f32 rate) {
    f32 scale = ScaleCurve(rate);
    if (max == 0.0f) {
        f32 part = (1.0f - gain / min) * scale;
        f32 result = min * (1.0f - part);
        return result;
    }
    f32 part = (1.0f - (gain - max) / (min - max)) * scale;
    f32 ratio = 1.0f - part;
    f32 offset = (min - max) * ratio;
    return max + offset;
}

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
