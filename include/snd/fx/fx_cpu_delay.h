#pragma once

// snd::fx::FxCpuDelay: the delay computed on the CPU (class name from RTTI); snd::target::FxCpuDelayNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"
#include "snd/fx/fx_delay.h"

namespace snd {
namespace fx {

class FxCpuDelay : public FxBase {
public:
    // `param` is not used here; the back-end class applies it.
    FxCpuDelay(Manager* owner, const char* name, s32 type, const DelayParam* param, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)

    // Sets the effect's parameters from its data, scaled by `rate`.
    virtual void SetParam(f32 rate, const DelayParam* param) {}
};

}  // namespace fx
}  // namespace snd
