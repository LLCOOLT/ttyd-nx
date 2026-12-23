#pragma once

// snd::fx::FxMSEQ: the mid/side equaliser (class name from RTTI); snd::target::FxMSEQNX is its back-end version.

#include "snd/fx/final_mix_data.h"
#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxMSEQ : public FxBase {
public:
    FxMSEQ(Manager* owner, const char* name, s32 type, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    /** The rate the equalised signal is mixed in at: the one to move to, and the current one. */
    virtual void SetRate(f32 rate) {}
    virtual f32 GetRate() { return 0.0f; }
    /** Switches band `index` off, or makes it a peaking equaliser. */
    virtual void ResetFilter(s32 index) {}
    virtual void SetPeakingEQ(s32 index, u16 frequency, f32 q, f32 gain) {}

    /** Sets band i from band i of `data`: a peaking equaliser, or off if its type is none. */
    void SetData(const data::FinalMixData* data);
    /** The same with the entry named `name`. */
    void SetData(const char* name);

    // Leaves the signal untouched; the back end passes it on every update.
    bool m_IsBypassed;

};

}  // namespace fx
}  // namespace snd
