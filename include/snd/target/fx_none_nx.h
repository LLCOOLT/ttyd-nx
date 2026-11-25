#pragma once

// snd::target::FxNoneNX: the pass-through effect in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_none.h"

namespace snd {
namespace target {

class FxNoneNX : public fx::FxNone {
public:
    FxNoneNX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxNoneNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxNone)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;
};

}  // namespace target
}  // namespace snd
