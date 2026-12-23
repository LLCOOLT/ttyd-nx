#pragma once

// snd::fx::FxEQ: the equaliser (class name from RTTI); snd::target::FxEQNX is its back-end version.

#include "snd/fx/final_mix_data.h"
#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxEQ : public FxBase {
public:
    FxEQ(Manager* owner, const char* name, s32 type, s32 option);

    void Release() override;
    void Update() override {}
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override {}
    void Disable() override {}
    bool IsRemovable() override { return true; }

    /** Sets the bands from `data`, or from the entry named `name`. */
    virtual void SetData(const data::FinalMixData* data) {}
    virtual void SetData(const char* name) {}
};

}  // namespace fx
}  // namespace snd
