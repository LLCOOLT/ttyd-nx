#pragma once

// snd::target::FxDelayNX: the delay effect on the audio renderer in the back end (class name from RTTI), an nn::atk
// effect of the audio renderer.

#include "snd/fx/fx_delay.h"

namespace snd {
namespace target {

class FxDelayNX : public fx::FxDelay {
public:
    FxDelayNX(Manager* owner, const char* name, s32 type, const fx::DelayParam* param);
    ~FxDelayNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxDelay)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
    void SetParam(f32 rate, const fx::DelayParam* param) override;
};

}  // namespace target
}  // namespace snd
