#pragma once

// snd::target::FxLFENX: the low-frequency channel filter in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_lfe.h"

namespace snd {
namespace target {

class FxLFENX : public fx::FxLFE {
public:
    ~FxLFENX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxLFE)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
