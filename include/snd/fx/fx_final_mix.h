#pragma once

// snd::fx::FxFinalMix: the final mix (class name from RTTI); snd::target::FxFinalMixNX is its back-end version.

#include "snd/fx/final_mix_data.h"
#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxFinalMix : public FxBase {
public:
    FxFinalMix(Manager* owner, const char* name, s32 type, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    /** Sets the filters from `data`, or from the entry named `name`. */
    virtual void SetData(const data::FinalMixData* data) {}
    virtual void SetData(const char* name) {}
    /** Switch the filtering on and off. */
    virtual void Start() {}
    virtual void Stop() {}
};

}  // namespace fx
}  // namespace snd
