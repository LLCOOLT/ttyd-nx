#pragma once

// snd::fx::FxMSEQ: the mid/side equaliser (class name from RTTI); snd::target::FxMSEQNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxMSEQ : public FxBase {
public:
    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    // Switches to the effect data `name` (0x710009795c).
    void SetData(const char* name);
};

}  // namespace fx
}  // namespace snd
