#pragma once

// snd::target::FxEQNX: the equaliser in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of
// the sound library.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fx/atk/fx_eq.h"
#include "snd/fx/fx_eq.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

class FxEQNX : public fx::FxEQ {
public:
    FxEQNX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxEQNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxEQ)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    /** Moves the bands' envelopes on by `time` milliseconds, switching on the requested bands. */
    void UpdateTime(f32 time) override;
    void SetBypass(bool bypass) override;
    bool IsBypassed() const override;
    void SetData(const data::FinalMixData* data) override;
    void SetData(const char* name) override;

    /** Starts and stops the bands' fades: the bits of `on` and `off` are band indices. */
    void UpdateBands(nn::atk::FxEQ* effect, u32 on, u32 off, f32 time);

    // The bands on, and the ones to switch on at the next update.
    u32 m_ActiveBands;
    u32 m_RequestedBands;
    // Copied into each band's BiQuadCoef::m_UserValue every frame.
    f32 m_BandUserValues[nn::atk::FxEQ::BAND_COUNT];
    // Added to each band's gain, in decibels.
    f32 m_BandGains[nn::atk::FxEQ::BAND_COUNT];

    nn::atk::FxEQ* GetEffect() const { return static_cast<nn::atk::FxEQ*>(m_Target->m_Aux.get()); }
};

}  // namespace target
}  // namespace snd
