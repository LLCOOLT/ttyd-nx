#pragma once

// snd::target::FxCpuI3dl2ReverbNX: the I3DL2 reverb computed on the CPU in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_cpu_i3dl2_reverb.h"

namespace snd {
namespace target {

class FxCpuI3dl2ReverbNX : public fx::FxCpuI3dl2Reverb {
public:
    // (0x710009ab30)
    FxCpuI3dl2ReverbNX(Manager* owner, const char* name, s32 type, const fx::I3dl2ReverbParam* param,
                       s32 option);
    ~FxCpuI3dl2ReverbNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxCpuI3dl2Reverb)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
    // (0x710009b004)
    void SetParam(f32 rate, const fx::I3dl2ReverbParam* param) override;

    // The work buffer of the effect itself and its size.
    size_t m_BufferSize;
    void* m_Buffer;
};

}  // namespace target
}  // namespace snd
