#pragma once

// snd::fx::FxCpuLimiter: the limiter computed on the CPU (class name from RTTI); snd::target::FxCpuLimiterNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

// The limiter's parameters in the sound data: times in milliseconds.
struct LimiterParam {
    s32 attackTime;
    s32 releaseTime;
    s32 threshold;
};

class FxCpuLimiter : public FxBase {
public:
    // `param` is not used here; the back-end class applies it.
    FxCpuLimiter(Manager* owner, const char* name, s32 type, const LimiterParam* param, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)

    // Sets the effect's parameters from its data, scaled by `rate`.
    virtual void SetParam(f32 rate, const LimiterParam* param) {}
};

}  // namespace fx
}  // namespace snd
