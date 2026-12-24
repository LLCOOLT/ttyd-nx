#pragma once

// snd::target::FxFinalMixNX: the final mix in the back end (class name from RTTI), a user effect (nn::atk::EffectAux)
// of the sound library.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fx/atk/fx_final_mix.h"
#include "snd/fx/fx_final_mix.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

class FxFinalMixNX : public fx::FxFinalMix {
public:
    FxFinalMixNX(Manager* owner, const char* name, s32 type, s32 option);
    ~FxFinalMixNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxFinalMix)

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    void SetData(const data::FinalMixData* data) override;
    void SetData(const char* name) override;
    void Start() override;
    void Stop() override;

    nn::atk::FxFinalMix* GetEffect() const { return static_cast<nn::atk::FxFinalMix*>(m_Target->m_Aux.get()); }
};

}  // namespace target
}  // namespace snd
