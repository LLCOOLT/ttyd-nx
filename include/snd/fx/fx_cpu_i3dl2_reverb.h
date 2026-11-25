#pragma once

// snd::fx::FxCpuI3dl2Reverb: the I3DL2 reverb computed on the CPU (class name from RTTI); snd::target::FxCpuI3dl2ReverbNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"
#include "snd/fx/fx_i3dl2_reverb.h"

namespace snd {
namespace fx {

class FxCpuI3dl2Reverb : public FxBase {
public:
    // `param` is not used here; the back-end class applies it.
    FxCpuI3dl2Reverb(Manager* owner, const char* name, s32 type, const I3dl2ReverbParam* param, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)

    // Sets the effect's parameters from its data, scaled by `rate`.
    virtual void SetParam(f32 rate, const I3dl2ReverbParam* param) {}
};

}  // namespace fx
}  // namespace snd
