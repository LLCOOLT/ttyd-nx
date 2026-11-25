#pragma once

// snd::target::FxCpuDelayNX: the delay computed on the CPU in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_cpu_delay.h"

namespace snd {
namespace target {

class FxCpuDelayNX : public fx::FxCpuDelay {
public:
    ~FxCpuDelayNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxCpuDelay)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
