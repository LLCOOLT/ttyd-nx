#pragma once

// snd::target::FxMultiBridgeNX: the multi-bus bridge in the back end (class name from RTTI), a user effect
// (nn::atk::EffectAux) of the sound library.

#include "nn/atk/atk_EffectBase.h"
#include "snd/fx/atk/fx_multi_bridge.h"
#include "snd/fx/fx_multi_bridge.h"
#include "snd/target/fx_base.h"

namespace snd {
namespace target {

class FxMultiBridgeNX : public fx::FxMultiBridge {
public:
    FxMultiBridgeNX(Manager* owner, const char* name, s32 type, s32 option, s32 count);
    ~FxMultiBridgeNX() override;

    void Update() override;
    SND_RUNTIME_TYPEINFO(fx::FxMultiBridge)
    void UpdateTime(f32 time) override;

    void Enable() override;
    void Disable() override;
    bool IsRemovable() override;

    /**
     * Also put the effect's user effect on the bridge's, or take it off; only user effects can be on
     * a bridge.
     */
    bool Add(Handle handle) override;
    bool Remove(Handle handle) override;

    nn::atk::FxMultiBridge* GetEffect() const { return static_cast<nn::atk::FxMultiBridge*>(m_Target->m_Aux.get()); }
};

}  // namespace target
}  // namespace snd
