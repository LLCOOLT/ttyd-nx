#pragma once

// snd::target::FxCpuI3dl2ReverbNX: the I3DL2 reverb computed on the CPU in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_cpu_i3dl2_reverb.h"

namespace snd {
namespace target {

class FxCpuI3dl2ReverbNX : public fx::FxCpuI3dl2Reverb {
public:
    ~FxCpuI3dl2ReverbNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxCpuI3dl2Reverb)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
