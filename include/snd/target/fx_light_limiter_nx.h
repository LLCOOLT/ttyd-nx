#pragma once

// snd::target::FxLightLimiterNX: the light limiter effect on the audio renderer in the back end (class name from RTTI), an nn::atk effect of the audio renderer.

#include "snd/fx/fx_light_limiter.h"

namespace snd {
namespace target {

class FxLightLimiterNX : public fx::FxLightLimiter {
public:
    ~FxLightLimiterNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxLightLimiter)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
