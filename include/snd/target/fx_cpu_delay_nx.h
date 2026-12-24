#pragma once

// snd::target::FxCpuDelayNX: the delay computed on the CPU in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_cpu_delay.h"

namespace snd {
namespace target {

class FxCpuDelayNX : public fx::FxCpuDelay {
public:
    FxCpuDelayNX(Manager* owner, const char* name, s32 type, const fx::DelayParam* param, s32 option);
    ~FxCpuDelayNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxCpuDelay)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
    void SetParam(f32 rate, const fx::DelayParam* param) override;

    // The work buffer of the effect itself and its size.
    size_t m_BufferSize;
    void* m_Buffer;
};

}  // namespace target
}  // namespace snd
