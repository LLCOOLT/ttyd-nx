#pragma once

// snd::target::FxMSNX: the mid/side split in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_ms.h"

namespace snd {
namespace target {

class FxMSNX : public fx::FxMS {
public:
    ~FxMSNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxMS)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
