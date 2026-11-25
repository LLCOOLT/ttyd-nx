#pragma once

// snd::fx::FxMultiBridge: the multi-bus bridge (class name from RTTI); snd::target::FxMultiBridgeNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxMultiBridge : public FxBase {
public:
    // (0x71000b45a0)
    ~FxMultiBridge() override;
    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }
};

}  // namespace fx
}  // namespace snd
