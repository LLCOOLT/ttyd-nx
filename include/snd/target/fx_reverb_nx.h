#pragma once

// snd::target::FxReverbNX: the reverb effect on the audio renderer (class name from RTTI), an
// nn::atk::EffectReverb.

#include "snd/fx/fx_reverb.h"

namespace snd {
namespace target {

class FxReverbNX : public fx::FxReverb {
public:
    // (0x71000993fc)
    FxReverbNX(Manager* owner, const char* name, s32 type, const fx::ReverbParam* param);
    ~FxReverbNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxReverb)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
    void SetParam(f32 rate, const fx::ReverbParam* param) override;
};

}  // namespace target
}  // namespace snd
