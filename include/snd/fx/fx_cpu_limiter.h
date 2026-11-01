#pragma once

// snd::fx::FxCpuLimiter: the limiter computed on the CPU (class name from RTTI); snd::target::FxCpuLimiterNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxCpuLimiter : public FxBase {
public:
    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
};

}  // namespace fx
}  // namespace snd
