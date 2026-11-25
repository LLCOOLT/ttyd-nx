#pragma once

// snd::target::FxMultiBridgeNX: the multi-bus bridge in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_multi_bridge.h"

namespace snd {
namespace target {

class FxMultiBridgeNX : public fx::FxMultiBridge {
public:
    ~FxMultiBridgeNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxMultiBridge)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
