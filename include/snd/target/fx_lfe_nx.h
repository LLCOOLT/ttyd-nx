#pragma once

// snd::target::FxLFENX: the low-frequency channel filter in the back end (class name from RTTI), a user effect (nn::atk::EffectAux) of the sound library.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fx/atk/fx_lfe.h"
#include "snd/fx/fx_lfe.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

class FxLFENX : public fx::FxLFE {
public:
    FxLFENX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxLFENX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxLFE)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    void SetLfeVolume(f32 volume) override { GetEffect()->m_TargetLfeVolume = volume; }
    f32 GetLfeVolume() override { return GetEffect()->m_TargetLfeVolume; }
    void SetCenterVolume(f32 volume) override { GetEffect()->m_TargetCenterVolume = volume; }
    f32 GetCenterVolume() override { return GetEffect()->m_TargetCenterVolume; }
    void ResetFilter(s32 index) override;
    void SetFilterParam(s32 index, u16 frequency, f32 q, f32 bandwidth, bool use_bandwidth) override;
    void SetMuteOthers(bool mute) override { GetEffect()->m_IsMuteOthers = mute; }

    nn::atk::FxLFE* GetEffect() const { return static_cast<nn::atk::FxLFE*>(m_Target->m_Aux.get()); }
};

}  // namespace target
}  // namespace snd
