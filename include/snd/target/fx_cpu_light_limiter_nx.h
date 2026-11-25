#pragma once

// snd::target::FxCpuLightLimiterNX: the light limiter computed on the CPU in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_cpu_light_limiter.h"

namespace snd {
namespace target {

class FxCpuLightLimiterNX : public fx::FxCpuLightLimiter {
public:
    ~FxCpuLightLimiterNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxCpuLightLimiter)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
