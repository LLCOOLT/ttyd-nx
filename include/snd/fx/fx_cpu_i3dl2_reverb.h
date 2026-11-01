#pragma once

// snd::fx::FxCpuI3dl2Reverb: the I3DL2 reverb computed on the CPU (class name from RTTI); snd::target::FxCpuI3dl2ReverbNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxCpuI3dl2Reverb : public FxBase {
public:
    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
};

}  // namespace fx
}  // namespace snd
