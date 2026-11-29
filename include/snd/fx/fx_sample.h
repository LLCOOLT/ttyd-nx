#pragma once

// snd::fx::FxSample (class name from RTTI): an effect the game makes without a back-end class
// of its own; it holds the toolkit user effect nn::atk::FxSample itself.

#include "snd/fx/fx_base.h"

namespace snd {
namespace fx {

class FxSample : public FxBase {
public:
    // (0x7100866ddc)
    FxSample(Manager* owner, const char* name, s32 type, s32 option);
    ~FxSample() override;

    void Release() override;
    void Update() override;
    SND_RUNTIME_TYPEINFO(FxBase)
    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace fx
}  // namespace snd
