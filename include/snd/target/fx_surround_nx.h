#pragma once

// snd::target::FxSurroundNX: the surround mixer in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fx/atk/fx_surround.h"
#include "snd/fx/fx_surround.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

class FxSurroundNX : public fx::FxSurround {
public:
    FxSurroundNX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxSurroundNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxSurround)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    void Start() override;
    void Stop() override;
    void SetFrontDelay(s32 delay) override;
    void SetFrontGain(s32 gain) override;
    void SetSideGain(s32 gain) override;
    void SetMidGain(s32 gain) override;
    void SetRearDelay(s32 delay) override;
    void SetRearGain(s32 gain) override;
    s32 GetFrontDelay() override;
    s32 GetFrontGain() override;
    s32 GetSideGain() override;
    s32 GetMidGain() override;
    s32 GetRearDelay() override;
    s32 GetRearGain() override;
    void SetQ(s32 index, f32 q) override;
    void SetFrequency(s32 index, u16 frequency) override;
    void SetGain(s32 index, f32 gain) override;
    f32 GetQ(s32 index) override;
    u16 GetFrequency(s32 index) override;
    f32 GetGain(s32 index) override;
    void SetCenterDelay(s32 delay) override;
    s32 GetCenterDelay() override;

    nn::atk::FxSurround* GetEffect() const { return static_cast<nn::atk::FxSurround*>(m_Target->m_Aux.get()); }
};

}  // namespace target
}  // namespace snd
