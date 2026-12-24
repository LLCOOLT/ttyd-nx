#pragma once

// snd::target::FxSimpleLimiterNX: the simple limiter in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "snd/fx/fx_simple_limiter.h"

namespace snd {
namespace target {

class FxSimpleLimiterNX : public fx::FxSimpleLimiter {
public:
    FxSimpleLimiterNX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxSimpleLimiterNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxSimpleLimiter)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    void Start() override;
    void Stop() override;
    f32 GetLevel() override;
    s32 GetReduction() override;
};

}  // namespace target
}  // namespace snd
