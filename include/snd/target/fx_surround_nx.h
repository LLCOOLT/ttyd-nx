#pragma once

// snd::target::FxSurroundNX: the surround mixer in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_surround.h"

namespace snd {
namespace target {

class FxSurroundNX : public fx::FxSurround {
public:
    ~FxSurroundNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxSurround)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
