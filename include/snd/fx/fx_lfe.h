#pragma once

// snd::fx::FxLFE: the low-frequency channel (class name from RTTI); snd::target::FxLFENX is its back-end version.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxLFE : public FxBase {
public:
    FxLFE(Manager* owner, const char* name, s32 type, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    /**
     * The share of the low-passed sum sent to the low-frequency channel, and of the plain sum sent
     * to the centre channel.
     */
    virtual void SetLfeVolume(f32 volume) {}
    virtual f32 GetLfeVolume() { return 0.0f; }
    virtual void SetCenterVolume(f32 volume) {}
    virtual f32 GetCenterVolume() { return 0.0f; }
    /** Switches the low-pass filter off, or sets it. */
    virtual void ResetFilter(s32 index) {}
    virtual void SetFilterParam(s32 index, u16 frequency, f32 q, f32 bandwidth, bool use_bandwidth) {}
    /** Silences the front and rear pairs, leaving the centre and low-frequency channels. */
    virtual void SetMuteOthers(bool mute) {}
};

}  // namespace fx
}  // namespace snd
