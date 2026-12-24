#pragma once

// snd::target::FxWaveformNX: the waveform capture in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_waveform.h"

namespace snd {
namespace target {

class FxWaveformNX : public fx::FxWaveform {
public:
    FxWaveformNX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxWaveformNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxWaveform)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
    s32 ReadSamples(s32** buffers) override;
};

}  // namespace target
}  // namespace snd
