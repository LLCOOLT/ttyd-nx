#pragma once

// snd::target::FxI3dl2ReverbNX: the I3DL2 reverb effect on the audio renderer in the back end (class name from RTTI), an nn::atk effect of the audio renderer.

#include "snd/fx/fx_i3dl2_reverb.h"

namespace snd {
namespace target {

class FxI3dl2ReverbNX : public fx::FxI3dl2Reverb {
public:
    FxI3dl2ReverbNX(Manager* owner, const char* name, s32 type, const fx::I3dl2ReverbParam* param);
    ~FxI3dl2ReverbNX() override;

    SND_RUNTIME_TYPEINFO(fx::FxI3dl2Reverb)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
    // (0x710009a608)
    void SetParam(f32 rate, const fx::I3dl2ReverbParam* param) override;
};

}  // namespace target
}  // namespace snd
