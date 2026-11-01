#pragma once

// snd::fx::FxCpuLightLimiter: the light limiter computed on the CPU (class name from RTTI); snd::target::FxCpuLightLimiterNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxCpuLightLimiter : public FxBase {
public:
    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
};

}  // namespace fx
}  // namespace snd
