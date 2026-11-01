#pragma once

// snd::fx::FxSimpleLimiter: the simple limiter (class name from RTTI); snd::target::FxSimpleLimiterNX is its back-end version.
// Only the parts decompiled so far are declared.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxSimpleLimiter : public FxBase {
public:
    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }
};

}  // namespace fx
}  // namespace snd
