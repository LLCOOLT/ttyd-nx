#pragma once

// snd::fx::FxVib: the vibration (class name from RTTI); snd::target::FxVibNX is its back-end version.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxVib : public FxBase {
public:
    FxVib(Manager* owner, const char* name, s32 type, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    typedef void (*Callback)(void* user);

    /** The gains of the high and the low band: the ones to move to, and the current ones. */
    virtual void SetHighGain(f32 gain) {}
    virtual void SetLowGain(f32 gain) {}
    virtual f32 GetHighGain() { return 0.0f; }
    virtual f32 GetLowGain() { return 0.0f; }
    /** The frequency and Q of band `index` (0 low, 1 high). */
    virtual void SetFilterParam(s32 index, u16 frequency, f32 q) {}
    virtual u16 GetFrequency(s32 index) { return 0; }
    /** The levels the bands measured (0 - 1). */
    virtual f32 GetLowLevel(s32 index) { return 0.0f; }
    virtual f32 GetHighLevel(s32 index) { return 0.0f; }
    /** Called with the effect after every frame. */
    virtual void SetCallback(Callback callback) {}
};

}  // namespace fx
}  // namespace snd
