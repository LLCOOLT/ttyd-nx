#pragma once

// snd::fx::FxCpuReverb: the reverb computed on the CPU (class name from RTTI); snd::target::FxCpuReverbNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxCpuReverb : public FxBase {
public:
    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
};

}  // namespace fx
}  // namespace snd
