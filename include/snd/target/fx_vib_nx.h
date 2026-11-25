#pragma once

// snd::target::FxVibNX: the vibration follower in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_vib.h"

namespace snd {
namespace target {

class FxVibNX : public fx::FxVib {
public:
    ~FxVibNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxVib)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
