#pragma once

// snd::target::FxVibNX: the vibration follower in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fx/atk/fx_vib.h"
#include "snd/fx/fx_vib.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

class FxVibNX : public fx::FxVib {
public:
    FxVibNX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxVibNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxVib)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    void SetHighGain(f32 gain) override { GetEffect()->m_TargetHighGain = gain; }
    void SetLowGain(f32 gain) override { GetEffect()->m_TargetLowGain = gain; }
    f32 GetHighGain() override { return GetEffect()->m_HighGain; }
    f32 GetLowGain() override { return GetEffect()->m_LowGain; }
    void SetFilterParam(s32 index, u16 frequency, f32 q) override;
    u16 GetFrequency(s32 index) override;
    f32 GetLowLevel(s32 index) override;
    f32 GetHighLevel(s32 index) override;
    void SetCallback(Callback callback) override;

    nn::atk::FxVib* GetEffect() const { return static_cast<nn::atk::FxVib*>(m_Target->m_Aux.get()); }
};

}  // namespace target
}  // namespace snd
