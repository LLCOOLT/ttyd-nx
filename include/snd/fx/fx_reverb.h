#pragma once

// snd::fx::FxReverb: the reverb effect (class name from RTTI); snd::target::FxReverbNX is its
// back-end version.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxReverb : public FxBase {
public:
    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)

    // Sets the effect's parameters from its data, scaled by `rate`.
    virtual void SetParam(f32 rate, const void* data) {}
};

}  // namespace fx
}  // namespace snd
