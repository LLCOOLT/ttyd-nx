#pragma once

// snd::target::FxMSEQNX: the mid/side equaliser in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fx/atk/fx_mseq.h"
#include "snd/fx/fx_mseq.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

class FxMSEQNX : public fx::FxMSEQ {
public:
    FxMSEQNX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxMSEQNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxMSEQ)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    void SetRate(f32 rate) override { GetEffect()->m_TargetRate = rate; }
    f32 GetRate() override { return GetEffect()->m_Rate; }
    void ResetFilter(s32 index) override;
    void SetPeakingEQ(s32 index, u16 frequency, f32 q, f32 gain) override;

    nn::atk::FxMSEQ* GetEffect() const { return static_cast<nn::atk::FxMSEQ*>(m_Target->m_Aux.get()); }
};

}  // namespace target
}  // namespace snd
