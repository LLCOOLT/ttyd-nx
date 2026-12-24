#pragma once

// snd::fx::FxSimpleLimiter: the simple limiter (class name from RTTI); snd::target::FxSimpleLimiterNX is its back-end
// version.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxSimpleLimiter : public FxBase {
public:
    FxSimpleLimiter(Manager* owner, const char* name, s32 type, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    /** Starts and stops the limiting; the level is measured either way. */
    virtual void Start() {}
    virtual void Stop() {}
    /** The level of the mix in decibels. */
    virtual f32 GetLevel() { return 0.0f; }
    /** The reduction in percent. */
    virtual s32 GetReduction() { return 0; }
};

}  // namespace fx
}  // namespace snd
