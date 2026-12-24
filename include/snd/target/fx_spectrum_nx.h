#pragma once

// snd::target::FxSpectrumNX: the spectrum meter in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fx/atk/fx_spectrum.h"
#include "snd/fx/fx_spectrum.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

class FxSpectrumNX : public fx::FxSpectrum {
public:
    FxSpectrumNX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxSpectrumNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxSpectrum)
    /** Takes the user effect's samples, analyses them and measures the bands. */
    void UpdateTime(f32 time) override;

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    void GetLevels(s32* levels) override;

    nn::atk::FxSpectrum* GetEffect() const { return static_cast<nn::atk::FxSpectrum*>(m_Target->m_Aux.get()); }
};

}  // namespace target
}  // namespace snd
