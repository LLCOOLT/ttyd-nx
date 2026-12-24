#pragma once

// snd::target::FxCpuReverbNX: the reverb computed on the CPU in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_cpu_reverb.h"

namespace snd {
namespace target {

class FxCpuReverbNX : public fx::FxCpuReverb {
public:
    FxCpuReverbNX(Manager* owner, const char* name, s32 type, const fx::ReverbParam* param, s32 option);
    ~FxCpuReverbNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxCpuReverb)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
    void SetParam(f32 rate, const fx::ReverbParam* param) override;

    // The work buffer of the effect itself and its size.
    size_t m_BufferSize;
    void* m_Buffer;
};

}  // namespace target
}  // namespace snd
