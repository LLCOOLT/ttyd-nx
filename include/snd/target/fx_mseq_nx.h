#pragma once

// snd::target::FxMSEQNX: the mid/side equaliser in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_mseq.h"

namespace snd {
namespace target {

class FxMSEQNX : public fx::FxMSEQ {
public:
    ~FxMSEQNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxMSEQ)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
