#pragma once

// snd::target::FxMSCtrlNX: the mid/side control in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_ms_ctrl.h"

namespace snd {
namespace target {

class FxMSCtrlNX : public fx::FxMSCtrl {
public:
    ~FxMSCtrlNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxMSCtrl)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
