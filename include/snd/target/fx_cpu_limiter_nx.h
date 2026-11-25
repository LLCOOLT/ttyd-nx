#pragma once

// snd::target::FxCpuLimiterNX: the limiter computed on the CPU in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_cpu_limiter.h"

namespace snd {
namespace target {

class FxCpuLimiterNX : public fx::FxCpuLimiter {
public:
    ~FxCpuLimiterNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxCpuLimiter)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
