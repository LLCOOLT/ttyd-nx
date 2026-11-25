#pragma once

// snd::target::FxFFTNX: the spectrum analyser in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_fft.h"

namespace snd {
namespace target {

class FxFFTNX : public fx::FxFFT {
public:
    ~FxFFTNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxFFT)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
