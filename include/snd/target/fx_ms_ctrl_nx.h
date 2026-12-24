#pragma once

// snd::target::FxMSCtrlNX: the mid/side control in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fx/atk/fx_ms_ctrl.h"
#include "snd/fx/fx_ms_ctrl.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

class FxMSCtrlNX : public fx::FxMSCtrl {
public:
    FxMSCtrlNX(Manager* owner, const char* name, Handle handle, s32 type, s32 option);
    ~FxMSCtrlNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxMSCtrl)
    /**
     * Sets the split's rate to 1 while the level is above the threshold and to 0 otherwise, and
     * reads its current rate back.
     */
    void UpdateTime(f32 time) override;

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    void SetThreshold(s32 threshold) override { m_Threshold = threshold; }
    s32 GetThreshold() override { return m_Threshold; }
    s32 GetLevel() override { return GetEffect()->m_Level; }
    f32 GetRate() override { return m_Rate; }

    nn::atk::FxMSCtrl* GetEffect() const { return static_cast<nn::atk::FxMSCtrl*>(m_Target->m_Aux.get()); }

    s32 m_Threshold;
    f32 m_Rate;
};

}  // namespace target
}  // namespace snd
