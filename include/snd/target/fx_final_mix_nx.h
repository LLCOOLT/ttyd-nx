#pragma once

// snd::target::FxFinalMixNX: the final mix in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_final_mix.h"

namespace snd {
namespace target {

class FxFinalMixNX : public fx::FxFinalMix {
public:
    ~FxFinalMixNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxFinalMix)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
