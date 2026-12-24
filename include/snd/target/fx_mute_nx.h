#pragma once

// snd::target::FxMuteNX: the mute in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the
// sound library.

#include "snd/fx/fx_mute.h"

namespace snd {
namespace target {

class FxMuteNX : public fx::FxMute {
public:
    FxMuteNX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxMuteNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxMute)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
