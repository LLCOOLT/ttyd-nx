#pragma once

// snd::fx::FxSurround: the surround (class name from RTTI); snd::target::FxSurroundNX is its back-end version.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxSurround : public FxBase {
public:
    FxSurround(Manager* owner, const char* name, s32 type, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    /** Starts and stops the surround mix. */
    virtual void Start() {}
    virtual void Stop() {}
    /** The delays (in samples, 1 - 1023) and gains (in 128ths, 0 - 128) of the mix. */
    virtual void SetFrontDelay(s32 delay) {}
    virtual void SetFrontGain(s32 gain) {}
    virtual void SetSideGain(s32 gain) {}
    virtual void SetMidGain(s32 gain) {}
    virtual void SetRearDelay(s32 delay) {}
    virtual void SetRearGain(s32 gain) {}
    virtual s32 GetFrontDelay() { return 0; }
    virtual s32 GetFrontGain() { return 0; }
    virtual s32 GetSideGain() { return 0; }
    virtual s32 GetMidGain() { return 0; }
    virtual s32 GetRearDelay() { return 0; }
    virtual s32 GetRearGain() { return 0; }
    /** The Q, frequency and gain of peaking equaliser `index`. */
    virtual void SetQ(s32 index, f32 q) {}
    virtual void SetFrequency(s32 index, u16 frequency) {}
    virtual void SetGain(s32 index, f32 gain) {}
    virtual f32 GetQ(s32 index) { return 0.0f; }
    virtual u16 GetFrequency(s32 index) { return 0; }
    virtual f32 GetGain(s32 index) { return 0.0f; }
    virtual void SetCenterDelay(s32 delay) {}
    virtual s32 GetCenterDelay() { return 0; }
};

}  // namespace fx
}  // namespace snd
