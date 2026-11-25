#pragma once

// snd::target::FxCpuReverbNX: the reverb computed on the CPU in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_cpu_reverb.h"

namespace snd {
namespace target {

class FxCpuReverbNX : public fx::FxCpuReverb {
public:
    ~FxCpuReverbNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxCpuReverb)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
