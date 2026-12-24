#pragma once

// snd::target::FxCpuLimiterNX: the limiter computed on the CPU in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_cpu_limiter.h"

namespace snd {
namespace target {

class FxCpuLimiterNX : public fx::FxCpuLimiter {
public:
    FxCpuLimiterNX(Manager* owner, const char* name, s32 type, const fx::LimiterParam* param, s32 option);
    ~FxCpuLimiterNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxCpuLimiter)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
    void SetParam(f32 rate, const fx::LimiterParam* param) override;

    // The work buffer of the effect itself and its size.
    size_t m_BufferSize;
    void* m_Buffer;
};

}  // namespace target
}  // namespace snd
