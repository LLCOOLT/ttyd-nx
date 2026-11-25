#pragma once

// snd::fx::FxCpuLightLimiter: the light limiter computed on the CPU (class name from RTTI); snd::target::FxCpuLightLimiterNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"
#include "snd/fx/fx_light_limiter.h"

namespace snd {
namespace fx {

class FxCpuLightLimiter : public FxBase {
public:
    // `param` is not used here; the back-end class applies it.
    FxCpuLightLimiter(Manager* owner, const char* name, s32 type, const LightLimiterParam* param, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)

    // Sets the effect's parameters from its data, scaled by `rate`.
    virtual void SetParam(f32 rate, const LightLimiterParam* param) {}
};

}  // namespace fx
}  // namespace snd
