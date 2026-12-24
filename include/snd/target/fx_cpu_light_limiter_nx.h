#pragma once

// snd::target::FxCpuLightLimiterNX: the light limiter computed on the CPU in the back end (class name from RTTI), a
// user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_cpu_light_limiter.h"

namespace snd {
namespace target {

class FxCpuLightLimiterNX : public fx::FxCpuLightLimiter {
public:
    FxCpuLightLimiterNX(Manager* owner, const char* name, s32 type, const fx::LightLimiterParam* param, s32 option);
    ~FxCpuLightLimiterNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxCpuLightLimiter)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
    void SetParam(f32 rate, const fx::LightLimiterParam* param) override;

    // The work buffer of the effect itself and its size.
    size_t m_BufferSize;
    void* m_Buffer;
};

}  // namespace target
}  // namespace snd
