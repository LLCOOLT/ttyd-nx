#pragma once

// snd::target::FxFFTNX: the spectrum analyser in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fx/atk/fx_fft.h"
#include "snd/fx/atk/fx_eq.h"
#include "snd/fx/fx_fft.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

class FxEQNX;

class FxFFTNX : public fx::FxFFT {
public:
    /**
     * What the analyser keeps for one equaliser: the bands' frequency ranges and the values their
     * data gives for switching them on.
     */
    struct EQLink {
        // The highest level (in decibels) in each band this update.
        s32 m_Levels[nn::atk::FxEQ::BAND_COUNT];
        // The bands' edges in hertz: band i covers m_Edges[i] to m_Edges[i + 1], with the edges halfway
        // between the peaking bands' centres.
        u16 m_Edges[nn::atk::FxEQ::BAND_COUNT + 1];
        // For each band, its coefficients' two rows of user values: levels in increasing order,
        // ended by a value of zero or more, and the gain to add once the level reaches each one.
        const f32* m_Thresholds[nn::atk::FxEQ::BAND_COUNT];
        const f32* m_Gains[nn::atk::FxEQ::BAND_COUNT];
        // The gain chosen for each band this update.
        f32 m_SetGains[nn::atk::FxEQ::BAND_COUNT];
        // The levels of the last update.
        s32 m_LastLevels[nn::atk::FxEQ::BAND_COUNT];
    };

    /** With one equalizer and with two. */
    FxFFTNX(Manager* owner, const char* name, Handle eq, s32 type, s32 option);
    FxFFTNX(Manager* owner, const char* name, Handle eq, Handle eq2, s32 type, s32 option);
    ~FxFFTNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxFFT)
    /** Drives the equalisers' bands from the spectrum. */
    void UpdateTime(f32 time) override;
    /** Takes the equalisers' band frequencies and user values. */
    void Apply() override;

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    /**
     * Finds each band's level in the spectrum and switches on, with its gain, every band whose level
     * reaches one of its thresholds.
     */
    void UpdateEQ(EQLink* link, FxEQNX* eq);

    nn::atk::FxFFT* GetEffect() const { return static_cast<nn::atk::FxFFT*>(m_Target->m_Aux.get()); }

    EQLink m_Links[2];
};

}  // namespace target
}  // namespace snd
