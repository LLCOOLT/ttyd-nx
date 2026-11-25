#pragma once

// snd::target::FxEQNX: the equaliser in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_eq.h"

namespace snd {
namespace target {

class FxEQNX : public fx::FxEQ {
public:
    ~FxEQNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxEQ)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
