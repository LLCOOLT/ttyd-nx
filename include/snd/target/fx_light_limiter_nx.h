#pragma once

// snd::target::FxLightLimiterNX: the light limiter effect on the audio renderer in the back end (class name from
// RTTI), an nn::atk effect of the audio renderer.

#include "snd/fx/fx_light_limiter.h"

namespace snd {
namespace target {

class FxLightLimiterNX : public fx::FxLightLimiter {
public:
    FxLightLimiterNX(Manager* owner, const char* name, s32 type, const fx::LightLimiterParam* param);
    ~FxLightLimiterNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxLightLimiter)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
    void SetParam(f32 rate, const fx::LightLimiterParam* param) override;
};

}  // namespace target
}  // namespace snd
