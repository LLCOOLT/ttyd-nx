#pragma once

// snd::fx::FxI3dl2Reverb: the I3DL2 reverb (class name from RTTI); snd::target::FxI3dl2ReverbNX is its back-end version.

#include "nn/util/util_MathEst.h"
#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

/** The I3DL2 reverb's parameters in the sound data: times in milliseconds. */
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

/** An estimate of the sine of `radian`. */
// FAKE: nn::util::SinEst written out, always inlined and without debug information. The result is the same.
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

/** `degree` in radians. */
// FAKE: always_inline: the original has a copy at every use.
__attribute__((always_inline)) inline f32 FxDegToRad(f32 degree) {
    return degree * 3.1415927f / 180.0f;
}

/** Bends a rate from 0 to 1 upwards: the sine of a quarter turn, taken twice. */
__attribute__((always_inline, nodebug)) inline f32 ScaleCurve(f32 rate) {
    f32 scale = SinEstNoDebug(FxDegToRad(rate * 90.0f));
    return SinEstNoDebug(FxDegToRad(scale * 90.0f));
}

/** Moves `gain` from its value towards `min` as `rate` falls from 1 to 0, on a sine curve. */
// FAKE: always_inline: the original has a copy at every use.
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

    /** Sets the effect's parameters from its data, scaled by `rate`. */
    virtual void SetParam(f32 rate, const I3dl2ReverbParam* param) {}
};

}  // namespace fx
}  // namespace snd
