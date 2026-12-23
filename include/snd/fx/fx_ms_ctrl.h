#pragma once

// snd::fx::FxMSCtrl: the mid/side control (class name from RTTI); snd::target::FxMSCtrlNX is its
// back-end version. It measures the level of the front pair on its own bus and, while that is
// above a threshold, switches the filtered signal of a mid/side split (snd::fx::FxMS) on.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxMSCtrl : public FxBase {
public:
    /** `handle` names the mid/side split to control. */
    FxMSCtrl(Manager* owner, const char* name, Handle handle, s32 type, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    /**
     * The level (in hundredths of the full scale, on a log scale: -100 to 0) above which the split's
     * filtered signal is on; -100 leaves the split alone.
     */
    virtual void SetThreshold(s32 threshold) {}
    virtual s32 GetThreshold() { return 0; }
    /** The level of the front pair, as above. */
    virtual s32 GetLevel() { return -100; }
    /** The split's current rate, as of the last update. */
    virtual f32 GetRate() { return 0.0f; }

    Handle m_Handle;
};

}  // namespace fx
}  // namespace snd
