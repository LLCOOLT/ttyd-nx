#pragma once

// snd::target::FxSpectrumNX: the spectrum meter in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_spectrum.h"

namespace snd {
namespace target {

class FxSpectrumNX : public fx::FxSpectrum {
public:
    ~FxSpectrumNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxSpectrum)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
